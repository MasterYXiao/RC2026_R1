/*******************************************************************************

                      Copyright (C), 2025-2026, NCU_Roboteam

*******************************************************************************
  File Name    : dual_dm_motor_ctrl.c
  Version      : V20260420.1
  Author       : Codex
  Created Date : 2026-04-20
  Description  : 独立双 DM 电机控制实现
  Supplement   : 仅复用 dm_motor 底层驱动，不沿用 mechanism_motor 旧封装

*******************************************************************************/

#include "dual_dm_motor_ctrl.h"

#include <string.h>

#include "IMU.h"
#include "bsp_dwt.h"
#include "bsp_log.h"
#include "can.h"
#include "daemon.h"
#include "dm_motor.h"
#include "kfs_cfg.h"
#include "kfs_uart_cmd.h"
#include "robot_interface.h"

#define DUAL_DM_MOTOR_CAN_BUS                (&hcan2)
#define DUAL_DM_MOTOR_FEEDBACK_CAN_BASE      0x20U
#define DUAL_DM_MOTOR_ENABLE_RETRY_MS        100U

static DMMotorDevInstance *s_dmMotor[DUAL_DM_MOTOR_COUNT] = {0};
static float s_targetPosRad[DUAL_DM_MOTOR_COUNT] = {0.0f};
static uint32_t s_enableRetryMs[DUAL_DM_MOTOR_COUNT] = {0U};
static uint8_t s_dualDmMotorInited = 0U;
static float s_imuPitchOffsetRad = 0.0f;
static float s_manualOffsetRad = 0.0f;
static float s_lastBaseMotorAPosRad = 0.0f;
static float s_lastBaseMotorBPosRad = 0.0f;
static float s_lastVelRadps = DUAL_DM_MOTOR_DEFAULT_VEL_RADPS;
static float s_lastTargetRollDeg = 0.0f;
static uint8_t s_dualTargetCached = 0U;

static float DualDMMotorCtrlAbs(float value)
{
    return (value >= 0.0f) ? value : -value;
}

static uint8_t DualDMMotorCtrlFeedbackNum(uint8_t motor_index)
{
    static const uint8_t s_canId[DUAL_DM_MOTOR_COUNT] =
    {
        DUAL_DM_MOTOR_CAN_ID_A,
        DUAL_DM_MOTOR_CAN_ID_B
    };

    return (uint8_t)(DUAL_DM_MOTOR_FEEDBACK_CAN_BASE + s_canId[motor_index]);
}

static uint8_t DualDMMotorCtrlIndexOnline(uint8_t motor_index)
{
    if ((motor_index >= DUAL_DM_MOTOR_COUNT) ||
        (s_dmMotor[motor_index] == NULL) ||
        (s_dmMotor[motor_index]->daemon == NULL))
    {
        return 0U;
    }

    return DaemonIsOnline(s_dmMotor[motor_index]->daemon);
}

static void DualDMMotorCtrlFillConfig(DM_MotorDev_Init_Config_s *cfg,
                                      uint16_t can_id,
                                      uint16_t master_id)
{
    memset(cfg, 0, sizeof(*cfg));

    cfg->can_init_config.can_handle = DUAL_DM_MOTOR_CAN_BUS;
    cfg->motor_can_id = can_id;
    cfg->master_id = master_id;
    cfg->p_max_abs = DM_DEFAULT_P_MAX_ABS;
    cfg->v_max_abs = DM_DEFAULT_V_MAX_ABS;
    cfg->t_max_abs = DM_DEFAULT_T_MAX_ABS;
}

static void DualDMMotorCtrlSetSingle(uint8_t motor_index, float pos_rad, float vel_radps)
{
    DMMotorDevInstance *motor = NULL;

    if (motor_index >= DUAL_DM_MOTOR_COUNT)
    {
        return;
    }

    motor = s_dmMotor[motor_index];
    if (motor == NULL)
    {
        return;
    }

    s_targetPosRad[motor_index] = pos_rad;

    DMMotorDevResume(motor);
    DMMotorDevSetPosSpeed(motor, pos_rad, vel_radps);
}

static uint8_t DualDMMotorCtrlIsSingleTargetReached(uint8_t motor_index, float pos_tol_rad)
{
    DMMotorDevInstance *motor = NULL;

    if ((motor_index >= DUAL_DM_MOTOR_COUNT) || (pos_tol_rad < 0.0f))
    {
        return 0U;
    }

    motor = s_dmMotor[motor_index];
    if ((motor == NULL) || (DualDMMotorCtrlIndexOnline(motor_index) == 0U))
    {
        return 0U;
    }

    return (DualDMMotorCtrlAbs(motor->measure.position - s_targetPosRad[motor_index]) <= pos_tol_rad) ? 1U : 0U;
}

static void DualDMMotorCtrlUpdateImuOffset(float target_roll_deg)
{
#if IMU_OFFSET
    BMI088Frame_t latest_frame = {0};

    if (BMI088TryGetLatestFrame(&latest_frame) == 0U)
    {
        return;
    }

    s_imuPitchOffsetRad =
        (target_roll_deg - latest_frame.euler_data.roll) *
        KFS_IMU_ROLL_TO_MOTOR_RAD_PER_DEG;
#else
    (void)target_roll_deg;
    s_imuPitchOffsetRad = 0.0f;
#endif
}

static void DualDMMotorCtrlSetDualPosInternal(float motor_a_pos_rad,
                                              float motor_b_pos_rad,
                                              float vel_radps,
                                              float target_roll_deg,
                                              float manual_offset_rad,
                                              uint8_t update_cache)
{
    if (s_dualDmMotorInited == 0U)
    {
        return;
    }

    if (update_cache != 0U)
    {
        s_lastBaseMotorAPosRad = motor_a_pos_rad;
        s_lastBaseMotorBPosRad = motor_b_pos_rad;
        s_lastVelRadps = vel_radps;
        s_lastTargetRollDeg = target_roll_deg;
        s_dualTargetCached = 1U;
        s_manualOffsetRad = 0.0f;
    }


#if IMU_OFFSET
    DualDMMotorCtrlUpdateImuOffset(target_roll_deg);
    motor_a_pos_rad += s_imuPitchOffsetRad;
    motor_b_pos_rad -= s_imuPitchOffsetRad;
#endif

#if MANUAL_OFFSET
    s_manualOffsetRad = manual_offset_rad;
    motor_a_pos_rad += manual_offset_rad;
    motor_b_pos_rad -= manual_offset_rad;
#else
    (void)manual_offset_rad;
    s_manualOffsetRad = 0.0f;
#endif

    DualDMMotorCtrlSetSingle(DUAL_DM_MOTOR_INDEX_A, motor_a_pos_rad, vel_radps);
    DualDMMotorCtrlSetSingle(DUAL_DM_MOTOR_INDEX_B, motor_b_pos_rad, vel_radps);
}

void DualDMMotorCtrlSetSinglePos(uint8_t motor_index, float pos_rad, float vel_radps)
{
    if (s_dualDmMotorInited == 0U)
    {
        return;
    }

    DualDMMotorCtrlSetSingle(motor_index, pos_rad, vel_radps);
}

void DualDMMotorCtrlInit(void)
{
    uint8_t i = 0U;
    static const uint16_t s_canId[DUAL_DM_MOTOR_COUNT] =
    {
        DUAL_DM_MOTOR_CAN_ID_A,
        DUAL_DM_MOTOR_CAN_ID_B
    };
    static const uint16_t s_masterId[DUAL_DM_MOTOR_COUNT] =
    {
        DUAL_DM_MOTOR_MASTER_ID_A,
        DUAL_DM_MOTOR_MASTER_ID_B
    };

    if (s_dualDmMotorInited != 0U)
    {
        return;
    }

    memset(s_enableRetryMs, 0, sizeof(s_enableRetryMs));
    s_imuPitchOffsetRad = 0.0f;
    s_manualOffsetRad = 0.0f;
    s_lastBaseMotorAPosRad = 0.0f;
    s_lastBaseMotorBPosRad = 0.0f;
    s_lastVelRadps = DUAL_DM_MOTOR_DEFAULT_VEL_RADPS;
    s_lastTargetRollDeg = 0.0f;
    s_dualTargetCached = 0U;

    for (i = 0U; i < DUAL_DM_MOTOR_COUNT; ++i)
    {
        DM_MotorDev_Init_Config_s cfg = {0};

        DualDMMotorCtrlFillConfig(&cfg, s_canId[i], s_masterId[i]);
        s_dmMotor[i] = DMMotorDevInit(&cfg);
        if (s_dmMotor[i] != NULL)
        {
            DMMotorDevSetMode(s_dmMotor[i], DM_MODE_POS);
            DMMotorDevStop(s_dmMotor[i]);
            LOGBOOTINFO("[dual_dm_motor] init can2 id=%d master=%d",
                        (int)s_canId[i],
                        (int)s_masterId[i]);
        }
    }

    s_dualDmMotorInited = 1U;
}

void DualDMMotorCtrlTick(void)
{
    uint8_t i = 0U;
    uint32_t now_ms = 0U;

    if (s_dualDmMotorInited == 0U)
    {
        return;
    }

    now_ms = (uint32_t)DWT_GetTimeline_ms();
    for (i = 0U; i < DUAL_DM_MOTOR_COUNT; ++i)
    {
        if (s_dmMotor[i] == NULL)
        {
            continue;
        }

        if (DualDMMotorCtrlIndexOnline(i) != 0U)
        {
            s_enableRetryMs[i] = now_ms;
            continue;
        }

        if ((s_enableRetryMs[i] != 0U) &&
            ((uint32_t)(now_ms - s_enableRetryMs[i]) < DUAL_DM_MOTOR_ENABLE_RETRY_MS))
        {
            continue;
        }

        DMMotorDevEnable(s_dmMotor[i]);
        DMMotorDevSetPosSpeed(s_dmMotor[i], s_targetPosRad[i], DUAL_DM_MOTOR_DEFAULT_VEL_RADPS);
        s_enableRetryMs[i] = now_ms;
    }
}

void DualDMMotorCtrlPublishTick(void)
{
    uint8_t i = 0U;

    if (s_dualDmMotorInited == 0U)
    {
        return;
    }

    for (i = 0U; i < DUAL_DM_MOTOR_COUNT; ++i)
    {
        if (s_dmMotor[i] == NULL)
        {
            continue;
        }

        RobotSendMotorData(s_dmMotor[i]->measure.velocity,
                           s_dmMotor[i]->measure.position,
                           s_dmMotor[i]->measure.torque,
                           DualDMMotorCtrlFeedbackNum(i));
    }
}

void DualDMMotorCtrlSetDualPos(float motor_a_pos_rad,
                               float motor_b_pos_rad,
                               float vel_radps,
                               float target_roll_deg)
{
#if MANUAL_OFFSET
    s_kfsManualOffsetCmdRad = 0.0f;
#endif

    DualDMMotorCtrlSetDualPosInternal(motor_a_pos_rad,
                                      motor_b_pos_rad,
                                      vel_radps,
                                      target_roll_deg,
                                      0.0f,
                                      1U);
}

uint8_t DualDMMotorCtrlApplyManualOffset(float manual_offset_rad)
{
    if ((s_dualDmMotorInited == 0U) || (s_dualTargetCached == 0U))
    {
        return 0U;
    }

    DualDMMotorCtrlSetDualPosInternal(s_lastBaseMotorAPosRad,
                                      s_lastBaseMotorBPosRad,
                                      s_lastVelRadps,
                                      s_lastTargetRollDeg,
                                      manual_offset_rad,
                                      0U);

    return 1U;
}

uint8_t DualDMMotorCtrlAllOnline(void)
{
    uint8_t i = 0U;

    if (s_dualDmMotorInited == 0U)
    {
        return 0U;
    }

    for (i = 0U; i < DUAL_DM_MOTOR_COUNT; ++i)
    {
        if ((s_dmMotor[i] == NULL) || (DualDMMotorCtrlIndexOnline(i) == 0U))
        {
            return 0U;
        }
    }

    return 1U;
}

uint8_t DualDMMotorCtrlIsTargetReached(float pos_tol_rad)
{
    if ((DualDMMotorCtrlIsSingleTargetReached(DUAL_DM_MOTOR_INDEX_A, pos_tol_rad) == 0U) ||
        (DualDMMotorCtrlIsSingleTargetReached(DUAL_DM_MOTOR_INDEX_B, pos_tol_rad) == 0U))
    {
        return 0U;
    }

    return 1U;
}

/******************************** END OF FILE *********************************/
