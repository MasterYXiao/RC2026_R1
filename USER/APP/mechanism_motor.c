/*******************************************************************************

                      Copyright (C), 2025-2026, NCU_Roboteam

*******************************************************************************
  File Name    : mechanism_motor.c
  Version      : V20260420.1
  Author       : Codex
  Created Date : 2026-04-20
  Description  : 机构 M2006 电机控制实现
  Supplement   : 仅保留伸缩与龙门对应的 DJI 电机控制

*******************************************************************************/

#include "mechanism_motor.h"

#include <string.h>

#include "bsp_dwt.h"
#include "bsp_log.h"
#include "can.h"
#include "daemon.h"
#include "dji_motor.h"
#include "robot_interface.h"
#include "unit_convert.h"

#define MECHANISM_DJI_CAN_BUS                 (&hcan1)
#define MECHANISM_GANTRY_CMD_MAX_DVEL_UP_RADPS \
    (MECHANISM_GANTRY_CMD_MAX_ACC_UP_RADPS2 * MECHANISM_GANTRY_CTRL_PERIOD_S)
#define MECHANISM_GANTRY_CMD_MAX_DVEL_DOWN_RADPS \
    (MECHANISM_GANTRY_CMD_MAX_DEC_DOWN_RADPS2 * MECHANISM_GANTRY_CTRL_PERIOD_S)
#define MECHANISM_TELESCOPE_CMD_MAX_DVEL_UP_RADPS \
    (MECHANISM_TELESCOPE_CMD_MAX_ACC_UP_RADPS2 * MECHANISM_GANTRY_CTRL_PERIOD_S)
#define MECHANISM_TELESCOPE_CMD_MAX_DVEL_DOWN_RADPS \
    (MECHANISM_TELESCOPE_CMD_MAX_DEC_DOWN_RADPS2 * MECHANISM_GANTRY_CTRL_PERIOD_S)
#define MECHANISM_STARTUP_READY_DELAY_MS      (500U)

static DJIMotorInstance *s_djiMotor[MECHANISM_DJI_2006_COUNT] = {0};
static float s_motorRef[MECHANISM_MOTOR_COUNT] = {0.0f};
static uint8_t s_motorInited = 0U;

static float s_telescopeTargetRad = MECHANISM_TELESCOPE_MIN_POS_RAD;
static float s_telescopeCmdRad = MECHANISM_TELESCOPE_MIN_POS_RAD;
static float s_telescopeCmdVelRadps = 0.0f;
static float s_gantryTargetRad = MECHANISM_GANTRY_POS_MIN_RAD;
static float s_gantryCmdRad = MECHANISM_GANTRY_POS_MIN_RAD;
static float s_gantryCmdVelRadps = 0.0f;
static float s_gantrySyncBlend = 0.0f;
static float s_gantrySyncErrorRad = 0.0f;
static uint8_t s_telescopeArmed = 0U;
static uint8_t s_gantryArmed = 0U;
static uint8_t s_telescopeNeedReseed = 1U;
static uint8_t s_gantryNeedReseed = 1U;
static uint8_t s_mechanismStartupReady = 0U;
static uint32_t s_mechanismStartupBeginMs = 0U;
static const uint8_t s_djiCanId[MECHANISM_DJI_2006_COUNT] = {1U, 2U, 3U};

static float MechanismMotorClamp(float value, float min_value, float max_value)
{
    if (value <= min_value)
    {
        return min_value;
    }

    if (value >= max_value)
    {
        return max_value;
    }

    return value;
}

static float MechanismMotorAbs(float value)
{
    return (value >= 0.0f) ? value : -value;
}

static float MechanismMotorStepToward(float current, float target, float max_step)
{
    float delta = target - current;

    if (max_step <= 0.0f)
    {
        return current;
    }

    if (delta >= max_step)
    {
        return current + max_step;
    }

    if (delta <= -max_step)
    {
        return current - max_step;
    }

    return target;
}

static uint8_t MechanismMotorFeedbackNumForDji(uint8_t index)
{
    return (uint8_t)(MECHANISM_MOTOR_FEEDBACK_CAN1_BASE + s_djiCanId[index]);
}

static uint8_t MechanismMotorResolveIndex(uint8_t motor_num, uint8_t *index_out)
{
    uint8_t i = 0U;

    if (index_out == NULL)
    {
        return 0U;
    }

    if (motor_num < MECHANISM_MOTOR_COUNT)
    {
        *index_out = motor_num;
        return 1U;
    }

    for (i = 0U; i < MECHANISM_DJI_2006_COUNT; ++i)
    {
        if (motor_num == MechanismMotorFeedbackNumForDji(i))
        {
            *index_out = i;
            return 1U;
        }
    }

    return 0U;
}

static void MechanismMotorFill2006Config(Motor_Init_Config_s *cfg, uint8_t can_id)
{
    memset(cfg, 0, sizeof(*cfg));

    cfg->motor_type = M2006;
    cfg->controller_setting_init_config.outer_loop_type = ANGLE_LOOP;
    cfg->controller_setting_init_config.close_loop_type = ANGLE_AND_SPEED_LOOP;
    cfg->controller_setting_init_config.motor_reverse_flag = MOTOR_DIRECTION_NORMAL;
    cfg->controller_setting_init_config.feedback_reverse_flag = FEEDBACK_DIRECTION_NORMAL;
    cfg->controller_setting_init_config.angle_feedback_source = MOTOR_FEED;
    cfg->controller_setting_init_config.speed_feedback_source = MOTOR_FEED;
    cfg->controller_setting_init_config.feedforward_flag = FEEDFORWARD_NONE;

    cfg->controller_param_init_config.speed_PID.Kp = 2800.0f;
    cfg->controller_param_init_config.speed_PID.Ki = 18.0f;
    cfg->controller_param_init_config.speed_PID.Kd = 0.0f;
    cfg->controller_param_init_config.speed_PID.MaxOut = MECHANISM_DJI_SPEED_MAX_OUT_MA;
    cfg->controller_param_init_config.speed_PID.IntegralLimit = MECHANISM_DJI_SPEED_INTEGRAL_LIMIT_MA;
    cfg->controller_param_init_config.speed_PID.Improve = PID_Integral_Limit;
    cfg->controller_param_init_config.speed_PID.DeadBand = 0.05f;

    cfg->controller_param_init_config.angle_PID.Kp = 10.0f;
    cfg->controller_param_init_config.angle_PID.Ki = 0.0f;
    cfg->controller_param_init_config.angle_PID.Kd = 0.0f;
    cfg->controller_param_init_config.angle_PID.MaxOut = MECHANISM_DJI_ANGLE_MAX_OUT_RADPS;
    cfg->controller_param_init_config.angle_PID.IntegralLimit = MECHANISM_DJI_ANGLE_MAX_OUT_RADPS;
    cfg->controller_param_init_config.angle_PID.Improve = PID_Integral_Limit;
    cfg->controller_param_init_config.angle_PID.DeadBand = UnitDegToRad(0.2f);

    cfg->can_init_config.can_handle = MECHANISM_DJI_CAN_BUS;
    cfg->can_init_config.tx_id = can_id;
}

static uint8_t MechanismMotorDjiIndexOnline(uint8_t index)
{
    if ((index >= MECHANISM_DJI_2006_COUNT) ||
        (s_djiMotor[index] == NULL) ||
        (s_djiMotor[index]->daemon == NULL))
    {
        return 0U;
    }

    return DaemonIsOnline(s_djiMotor[index]->daemon);
}

static float MechanismMotorDjiPosRad(uint8_t index)
{
    if ((index >= MECHANISM_DJI_2006_COUNT) || (s_djiMotor[index] == NULL))
    {
        return 0.0f;
    }

    return s_djiMotor[index]->fb.out.pos_rad;
}

static float MechanismMotorDjiVelRadps(uint8_t index)
{
    if ((index >= MECHANISM_DJI_2006_COUNT) || (s_djiMotor[index] == NULL))
    {
        return 0.0f;
    }

    return s_djiMotor[index]->fb.out.vel_radps;
}

static float MechanismMotorGantryMeasuredRad(uint8_t index, float zero_rad, float dir_sign)
{
    return dir_sign * (MechanismMotorDjiPosRad(index) - zero_rad);
}

static float MechanismMotorGantryMeasuredVelRadps(uint8_t index, float dir_sign)
{
    return dir_sign * MechanismMotorDjiVelRadps(index);
}

static void MechanismMotorApplyResolvedRef(uint8_t resolved_index, float position_rad)
{
    DJIMotorInstance *motor = NULL;

    if (resolved_index >= MECHANISM_DJI_2006_COUNT)
    {
        return;
    }

    s_motorRef[resolved_index] = position_rad;
    motor = s_djiMotor[resolved_index];
    if (motor == NULL)
    {
        return;
    }

    DJIMotorEnable(motor);
    DJIMotorOuterLoop(motor, ANGLE_LOOP);
    DJIMotorSetRef(motor, position_rad);
}

static void MechanismMotorDisarmSemanticOwner(uint8_t resolved_index)
{
    if (resolved_index == MECHANISM_TELESCOPE_MOTOR_INDEX)
    {
        s_telescopeArmed = 0U;
        return;
    }

    if ((resolved_index == MECHANISM_GANTRY_MOTOR_A_INDEX) ||
        (resolved_index == MECHANISM_GANTRY_MOTOR_B_INDEX))
    {
        s_gantryArmed = 0U;
        s_gantryCmdVelRadps = 0.0f;
        s_gantrySyncBlend = 0.0f;
        s_gantryNeedReseed = 1U;
    }
}

static void MechanismMotorUpdateGantryTargets(void)
{
    float target_mech_rad = 0.0f;
    float max_cmd_vel_radps = 0.0f;
    float max_cmd_dvel_up_radps = 0.0f;
    float max_cmd_dvel_down_radps = 0.0f;
    float vel_step_radps = 0.0f;
    float remaining_rad = 0.0f;
    float abs_remaining_rad = 0.0f;
    float abs_cmd_vel_radps = 0.0f;
    float brake_dist_rad = 0.0f;
    float desired_cmd_vel_radps = 0.0f;
    float sync_corr_rad = 0.0f;
    float shared_cmd_rad = 0.0f;
    float measured_center_rad = 0.0f;
    float center_track_err_rad = 0.0f;
    float motor_a_ref_mech_rad = 0.0f;
    float motor_b_ref_mech_rad = 0.0f;
    float motor_a_mech_rad = 0.0f;
    float motor_b_mech_rad = 0.0f;
    float motor_a_mech_vel_radps = 0.0f;
    float motor_b_mech_vel_radps = 0.0f;
    float pos_sync_err_rad = 0.0f;
    float vel_sync_err_radps = 0.0f;
    float motor_a_target_rad = 0.0f;
    float motor_b_target_rad = 0.0f;

    target_mech_rad = MechanismMotorClamp(s_gantryTargetRad,
                                          MECHANISM_GANTRY_POS_MIN_RAD,
                                          MECHANISM_GANTRY_POS_MAX_RAD);

    motor_a_mech_rad = MechanismMotorGantryMeasuredRad(MECHANISM_GANTRY_MOTOR_A_INDEX,
                                                       MECHANISM_GANTRY_POS_MIN_RAD,
                                                       MECHANISM_GANTRY_MOTOR_A_DIR_SIGN);
    motor_b_mech_rad = MechanismMotorGantryMeasuredRad(MECHANISM_GANTRY_MOTOR_B_INDEX,
                                                       MECHANISM_GANTRY_POS_MIN_RAD,
                                                       MECHANISM_GANTRY_MOTOR_B_DIR_SIGN);
    motor_a_mech_vel_radps = MechanismMotorGantryMeasuredVelRadps(MECHANISM_GANTRY_MOTOR_A_INDEX,
                                                                  MECHANISM_GANTRY_MOTOR_A_DIR_SIGN);
    motor_b_mech_vel_radps = MechanismMotorGantryMeasuredVelRadps(MECHANISM_GANTRY_MOTOR_B_INDEX,
                                                                  MECHANISM_GANTRY_MOTOR_B_DIR_SIGN);
    measured_center_rad = 0.5f * (motor_a_mech_rad + motor_b_mech_rad);

    if (s_gantryNeedReseed != 0U)
    {
        s_gantryCmdRad = MechanismMotorClamp(measured_center_rad,
                                             MECHANISM_GANTRY_POS_MIN_RAD,
                                             MECHANISM_GANTRY_POS_MAX_RAD);
        s_gantryCmdVelRadps = 0.0f;
        s_gantrySyncBlend = 0.0f;
        s_gantryNeedReseed = 0U;
    }

    pos_sync_err_rad = motor_a_mech_rad - motor_b_mech_rad;
    vel_sync_err_radps = motor_a_mech_vel_radps - motor_b_mech_vel_radps;
    s_gantrySyncErrorRad = pos_sync_err_rad;
    max_cmd_vel_radps = MECHANISM_GANTRY_CMD_MAX_VEL_RADPS;
    max_cmd_dvel_up_radps = MECHANISM_GANTRY_CMD_MAX_DVEL_UP_RADPS;
    max_cmd_dvel_down_radps = MECHANISM_GANTRY_CMD_MAX_DVEL_DOWN_RADPS;
    remaining_rad = target_mech_rad - s_gantryCmdRad;
    abs_remaining_rad = MechanismMotorAbs(remaining_rad);
    abs_cmd_vel_radps = MechanismMotorAbs(s_gantryCmdVelRadps);
    brake_dist_rad = (MECHANISM_GANTRY_CMD_MAX_DEC_DOWN_RADPS2 > 0.0f) ?
                     ((abs_cmd_vel_radps * abs_cmd_vel_radps) / (2.0f * MECHANISM_GANTRY_CMD_MAX_DEC_DOWN_RADPS2)) :
                     0.0f;

    if ((abs_remaining_rad <= MECHANISM_GANTRY_CMD_STOP_POS_RAD) &&
        (abs_cmd_vel_radps <= max_cmd_dvel_down_radps))
    {
        s_gantryCmdRad = target_mech_rad;
        s_gantryCmdVelRadps = 0.0f;
    }
    else
    {
        if (remaining_rad * s_gantryCmdVelRadps < 0.0f)
        {
            desired_cmd_vel_radps = 0.0f;
        }
        else if (abs_remaining_rad <= brake_dist_rad)
        {
            desired_cmd_vel_radps = 0.0f;
        }
        else if (remaining_rad > 0.0f)
        {
            desired_cmd_vel_radps = max_cmd_vel_radps;
        }
        else
        {
            desired_cmd_vel_radps = -max_cmd_vel_radps;
        }

        if (MechanismMotorAbs(desired_cmd_vel_radps) > abs_cmd_vel_radps)
        {
            vel_step_radps = max_cmd_dvel_up_radps;
        }
        else
        {
            vel_step_radps = max_cmd_dvel_down_radps;
        }

        s_gantryCmdVelRadps = MechanismMotorStepToward(s_gantryCmdVelRadps,
                                                       desired_cmd_vel_radps,
                                                       vel_step_radps);
        s_gantryCmdRad = MechanismMotorClamp(s_gantryCmdRad +
                                             s_gantryCmdVelRadps * MECHANISM_GANTRY_CTRL_PERIOD_S,
                                             MECHANISM_GANTRY_POS_MIN_RAD,
                                             MECHANISM_GANTRY_POS_MAX_RAD);
    }

    if (s_gantrySyncBlend < 1.0f)
    {
        s_gantrySyncBlend = MechanismMotorClamp(s_gantrySyncBlend + MECHANISM_GANTRY_SYNC_BLEND_STEP,
                                                0.0f,
                                                1.0f);
    }

    sync_corr_rad = MechanismMotorClamp((pos_sync_err_rad * MECHANISM_GANTRY_SYNC_KP +
                                         vel_sync_err_radps * MECHANISM_GANTRY_SYNC_VEL_KP) *
                                        s_gantrySyncBlend,
                                        -MECHANISM_GANTRY_SYNC_MAX_CORR_RAD,
                                        MECHANISM_GANTRY_SYNC_MAX_CORR_RAD);
    shared_cmd_rad = MechanismMotorClamp(s_gantryCmdRad,
                                         MECHANISM_GANTRY_POS_MIN_RAD,
                                         MECHANISM_GANTRY_POS_MAX_RAD);
    center_track_err_rad = shared_cmd_rad - measured_center_rad;
    motor_a_ref_mech_rad = MechanismMotorClamp(motor_a_mech_rad + center_track_err_rad - sync_corr_rad,
                                               MECHANISM_GANTRY_POS_MIN_RAD,
                                               MECHANISM_GANTRY_POS_MAX_RAD);
    motor_b_ref_mech_rad = MechanismMotorClamp(motor_b_mech_rad + center_track_err_rad + sync_corr_rad,
                                               MECHANISM_GANTRY_POS_MIN_RAD,
                                               MECHANISM_GANTRY_POS_MAX_RAD);

    motor_a_target_rad = MECHANISM_GANTRY_POS_MIN_RAD +
                         MECHANISM_GANTRY_MOTOR_A_DIR_SIGN * motor_a_ref_mech_rad;
    motor_b_target_rad = MECHANISM_GANTRY_POS_MIN_RAD +
                         MECHANISM_GANTRY_MOTOR_B_DIR_SIGN * motor_b_ref_mech_rad;

    MechanismMotorApplyResolvedRef(MECHANISM_GANTRY_MOTOR_A_INDEX, motor_a_target_rad);
    MechanismMotorApplyResolvedRef(MECHANISM_GANTRY_MOTOR_B_INDEX, motor_b_target_rad);
}

static void MechanismMotorUpdateTelescopeTarget(void)
{
    float target_rad = 0.0f;
    float measured_rad = 0.0f;
    float max_cmd_vel_radps = 0.0f;
    float max_cmd_dvel_up_radps = 0.0f;
    float max_cmd_dvel_down_radps = 0.0f;
    float vel_step_radps = 0.0f;
    float remaining_rad = 0.0f;
    float abs_remaining_rad = 0.0f;
    float abs_cmd_vel_radps = 0.0f;
    float brake_dist_rad = 0.0f;
    float desired_cmd_vel_radps = 0.0f;

    target_rad = MechanismMotorClamp(s_telescopeTargetRad,
                                     MECHANISM_TELESCOPE_MIN_POS_RAD,
                                     MECHANISM_TELESCOPE_MAX_POS_RAD);
    measured_rad = MechanismMotorDjiPosRad(MECHANISM_TELESCOPE_MOTOR_INDEX);

    if (s_telescopeNeedReseed != 0U)
    {
        s_telescopeCmdRad = MechanismMotorClamp(measured_rad,
                                                MECHANISM_TELESCOPE_MIN_POS_RAD,
                                                MECHANISM_TELESCOPE_MAX_POS_RAD);
        s_telescopeCmdVelRadps = 0.0f;
        s_telescopeNeedReseed = 0U;
    }

    max_cmd_vel_radps = MECHANISM_TELESCOPE_CMD_MAX_VEL_RADPS;
    max_cmd_dvel_up_radps = MECHANISM_TELESCOPE_CMD_MAX_DVEL_UP_RADPS;
    max_cmd_dvel_down_radps = MECHANISM_TELESCOPE_CMD_MAX_DVEL_DOWN_RADPS;
    remaining_rad = target_rad - s_telescopeCmdRad;
    abs_remaining_rad = MechanismMotorAbs(remaining_rad);
    abs_cmd_vel_radps = MechanismMotorAbs(s_telescopeCmdVelRadps);
    brake_dist_rad = (MECHANISM_TELESCOPE_CMD_MAX_DEC_DOWN_RADPS2 > 0.0f) ?
                     ((abs_cmd_vel_radps * abs_cmd_vel_radps) / (2.0f * MECHANISM_TELESCOPE_CMD_MAX_DEC_DOWN_RADPS2)) :
                     0.0f;

    if ((abs_remaining_rad <= MECHANISM_TELESCOPE_CMD_STOP_POS_RAD) &&
        (abs_cmd_vel_radps <= max_cmd_dvel_down_radps))
    {
        s_telescopeCmdRad = target_rad;
        s_telescopeCmdVelRadps = 0.0f;
    }
    else
    {
        if (remaining_rad * s_telescopeCmdVelRadps < 0.0f)
        {
            desired_cmd_vel_radps = 0.0f;
        }
        else if (abs_remaining_rad <= brake_dist_rad)
        {
            desired_cmd_vel_radps = 0.0f;
        }
        else if (remaining_rad > 0.0f)
        {
            desired_cmd_vel_radps = max_cmd_vel_radps;
        }
        else
        {
            desired_cmd_vel_radps = -max_cmd_vel_radps;
        }

        if (MechanismMotorAbs(desired_cmd_vel_radps) > abs_cmd_vel_radps)
        {
            vel_step_radps = max_cmd_dvel_up_radps;
        }
        else
        {
            vel_step_radps = max_cmd_dvel_down_radps;
        }

        s_telescopeCmdVelRadps = MechanismMotorStepToward(s_telescopeCmdVelRadps,
                                                          desired_cmd_vel_radps,
                                                          vel_step_radps);
        s_telescopeCmdRad = MechanismMotorClamp(s_telescopeCmdRad +
                                                s_telescopeCmdVelRadps * MECHANISM_GANTRY_CTRL_PERIOD_S,
                                                MECHANISM_TELESCOPE_MIN_POS_RAD,
                                                MECHANISM_TELESCOPE_MAX_POS_RAD);
    }

    MechanismMotorApplyResolvedRef(MECHANISM_TELESCOPE_MOTOR_INDEX, s_telescopeCmdRad);
}

void MechanismMotorInit(void)
{
    uint8_t i = 0U;

    if (s_motorInited != 0U)
    {
        return;
    }

    s_telescopeTargetRad = MechanismMotorClamp(MECHANISM_TELESCOPE_MIN_POS_RAD,
                                               MECHANISM_TELESCOPE_MIN_POS_RAD,
                                               MECHANISM_TELESCOPE_MAX_POS_RAD);
    s_telescopeCmdRad = s_telescopeTargetRad;
    s_telescopeCmdVelRadps = 0.0f;
    s_telescopeNeedReseed = 1U;
    s_gantryTargetRad = MechanismMotorClamp(MECHANISM_GANTRY_POS_MIN_RAD,
                                            MECHANISM_GANTRY_POS_MIN_RAD,
                                            MECHANISM_GANTRY_POS_MAX_RAD);
    s_gantryCmdRad = s_gantryTargetRad;
    s_gantryCmdVelRadps = 0.0f;
    s_gantrySyncBlend = 0.0f;
    s_gantryNeedReseed = 1U;
    s_mechanismStartupReady = 0U;
    s_mechanismStartupBeginMs = (uint32_t)DWT_GetTimeline_ms();

    for (i = 0U; i < MECHANISM_DJI_2006_COUNT; ++i)
    {
        Motor_Init_Config_s cfg = {0};

        MechanismMotorFill2006Config(&cfg, s_djiCanId[i]);
        s_djiMotor[i] = DJIMotorInit(&cfg);
        if (s_djiMotor[i] != NULL)
        {
            DJIMotorSetFreq(s_djiMotor[i], MOTOR_FREQ_500HZ);
            DJIMotorStop(s_djiMotor[i]);
            LOGBOOTINFO("[mechanism_motor] M2006 init can1 id=%d", s_djiCanId[i]);
        }
    }

    s_motorInited = 1U;
}

void MechanismMotorSetPositionRef(uint8_t motor_num, float position_rad)
{
    uint8_t resolved_index = 0U;

    if (MechanismMotorResolveIndex(motor_num, &resolved_index) == 0U)
    {
        return;
    }

    MechanismMotorDisarmSemanticOwner(resolved_index);
    MechanismMotorApplyResolvedRef(resolved_index, position_rad);
}

void MechanismMotorSetTelescopePositionRad(float position_rad)
{
    if (s_telescopeArmed == 0U)
    {
        s_telescopeCmdVelRadps = 0.0f;
        s_telescopeNeedReseed = 1U;
    }

    s_telescopeTargetRad = MechanismMotorClamp(position_rad,
                                               MECHANISM_TELESCOPE_MIN_POS_RAD,
                                               MECHANISM_TELESCOPE_MAX_POS_RAD);
    s_telescopeArmed = 1U;
    MechanismMotorUpdateTelescopeTarget();
}

void MechanismMotorSetGantryPositionRad(float position_rad)
{
    if (s_gantryArmed == 0U)
    {
        s_gantryCmdVelRadps = 0.0f;
        s_gantrySyncBlend = 0.0f;
        s_gantryNeedReseed = 1U;
    }

    s_gantryTargetRad = MechanismMotorClamp(position_rad,
                                            MECHANISM_GANTRY_POS_MIN_RAD,
                                            MECHANISM_GANTRY_POS_MAX_RAD);
    s_gantryArmed = 1U;
    MechanismMotorUpdateGantryTargets();
}

void MechanismMotorPublishTick(void)
{
    uint8_t i = 0U;

    if (s_motorInited == 0U)
    {
        return;
    }

    for (i = 0U; i < MECHANISM_DJI_2006_COUNT; ++i)
    {
        if (s_djiMotor[i] == NULL)
        {
            continue;
        }

        RobotSendMotorData(s_djiMotor[i]->fb.out.vel_radps,
                           s_djiMotor[i]->fb.out.pos_rad,
                           s_djiMotor[i]->fb.out.tor_nm,
                           MechanismMotorFeedbackNumForDji(i));
    }
}

void MechanismMotorControlTick(void)
{
    if (s_motorInited == 0U)
    {
        return;
    }

    if (s_telescopeArmed != 0U)
    {
        MechanismMotorUpdateTelescopeTarget();
    }

    if (s_gantryArmed != 0U)
    {
        MechanismMotorUpdateGantryTargets();
    }

    if ((s_mechanismStartupReady == 0U) &&
        ((uint32_t)(DWT_GetTimeline_ms() - s_mechanismStartupBeginMs) >= MECHANISM_STARTUP_READY_DELAY_MS))
    {
        s_mechanismStartupReady = 1U;
    }
}

uint8_t MechanismMotorAnyOnline(void)
{
    uint8_t i = 0U;

    for (i = 0U; i < MECHANISM_DJI_2006_COUNT; ++i)
    {
        if (MechanismMotorDjiIndexOnline(i) != 0U)
        {
            return 1U;
        }
    }

    return 0U;
}

uint8_t MechanismMotorAllOnline(void)
{
    uint8_t configured_count = 0U;
    uint8_t online_count = 0U;
    uint8_t i = 0U;

    for (i = 0U; i < MECHANISM_DJI_2006_COUNT; ++i)
    {
        if (s_djiMotor[i] != NULL)
        {
            configured_count++;
            online_count += MechanismMotorDjiIndexOnline(i);
        }
    }

    if (configured_count == 0U)
    {
        return 0U;
    }

    return (configured_count == online_count) ? 1U : 0U;
}

uint8_t MechanismMotorGetState(uint8_t motor_num, MechanismMotorState_t *state_out)
{
    uint8_t resolved_index = 0U;
    DJIMotorInstance *motor = NULL;

    if ((state_out == NULL) || (MechanismMotorResolveIndex(motor_num, &resolved_index) == 0U))
    {
        return 0U;
    }

    motor = s_djiMotor[resolved_index];
    if (motor == NULL)
    {
        return 0U;
    }

    memset(state_out, 0, sizeof(*state_out));
    state_out->ref_pos_rad = s_motorRef[resolved_index];
    state_out->online = MechanismMotorDjiIndexOnline(resolved_index);
    state_out->pos_rad = motor->fb.out.pos_rad;
    state_out->vel_radps = motor->fb.out.vel_radps;
    state_out->tor_nm = motor->fb.out.tor_nm;
    return 1U;
}

uint8_t MechanismMotorStartupReady(void)
{
    return s_mechanismStartupReady;
}

void MotorDataCallback(void* data)
{
    const motorData_t *motor_data = (const motorData_t *)data;
    uint8_t resolved_index = 0U;

    if (motor_data == NULL)
    {
        motor_data = &g_motor_data;
    }

    if (MechanismMotorResolveIndex(motor_data->motor_num, &resolved_index) == 0U)
    {
        return;
    }

    MechanismMotorSetPositionRef(resolved_index, motor_data->position_rad);
}

/******************************** END OF FILE *********************************/
