/*******************************************************************************

                      Copyright (C), 2025-2026, NCU_Roboteam

*******************************************************************************
  File Name    : vacuum_pump_motor.c
  Version      : V20260419.1
  Author       : Codex
  Created Date : 2026-04-19
  Description  : 真空泵M3508电机控制实现
  Supplement   : 使用CAN1 ID4的M3508速度环驱动真空泵，当前开启即视为吸住

*******************************************************************************/

#include "vacuum_pump_motor.h"

#include "can.h"
#include "dji_motor.h"
#include "daemon.h"
#include "unit_convert.h"

/*============================== 宏定义 ===============================*/

#define VACUUM_PUMP_MOTOR_CAN_HANDLE            (&hcan1)
#define VACUUM_PUMP_MOTOR_CAN_ID                4U
#define VACUUM_PUMP_MOTOR_DEFAULT_SPEED_RPM     8000.0f
#define VACUUM_PUMP_MOTOR_CTRL_FREQ             MOTOR_FREQ_200HZ

/*============================ 静态变量 ==============================*/

static DJIMotorInstance *s_vacuum_pump_motor = NULL;
static float s_vacuum_pump_target_rpm = 0.0f;
static uint8_t s_vacuum_pump_enabled = 0U;
static uint8_t s_vacuum_pump_inited = 0U;

/*========================== 静态函数声明 ============================*/

static float VacuumPumpMotorLegacySpeedPidGainScale(void);
static void VacuumPumpMotorApplyM3508Pid(Motor_Init_Config_s *cfg);

/*========================== 静态函数实现 ============================*/

static float VacuumPumpMotorLegacySpeedPidGainScale(void)
{
    return DJIMotorGetDefaultCurMaPerRaw(M3508) * DJIMotorGetDefaultRatio(M3508) * UnitRadToDeg(1.0f);
}

static void VacuumPumpMotorApplyM3508Pid(Motor_Init_Config_s *cfg)
{
    const float speed_pid_gain_scale = VacuumPumpMotorLegacySpeedPidGainScale();

    if (cfg == NULL)
    {
        return;
    }

    cfg->controller_param_init_config.speed_PID.Kp = 1.8f * speed_pid_gain_scale;
    cfg->controller_param_init_config.speed_PID.Kd = 0.0f * speed_pid_gain_scale;
    cfg->controller_param_init_config.speed_PID.Ki = 0.003f * speed_pid_gain_scale;
    cfg->controller_param_init_config.speed_PID.IntegralLimit = 1200.0f * DJIMotorGetDefaultCurMaPerRaw(M3508);
    cfg->controller_param_init_config.speed_PID.Improve = PID_Integral_Limit;
    cfg->controller_param_init_config.speed_PID.MaxOut = 16000.0f * DJIMotorGetDefaultCurMaPerRaw(M3508);
    cfg->controller_param_init_config.speed_PID.DeadBand =
        UnitRotorToOutputVelRadps(UnitDegToRad(60.0f), DJIMotorGetDefaultRatio(M3508));
}

/*========================== 对外接口实现 ============================*/

void VacuumPumpMotorInit(void)
{
    Motor_Init_Config_s cfg = {0};

    if (s_vacuum_pump_inited != 0U)
    {
        return;
    }

    cfg.motor_type = M3508;
    cfg.controller_setting_init_config.outer_loop_type = SPEED_LOOP;
    cfg.controller_setting_init_config.close_loop_type = SPEED_LOOP;
    cfg.controller_setting_init_config.motor_reverse_flag = MOTOR_DIRECTION_NORMAL;
    cfg.controller_setting_init_config.feedback_reverse_flag = FEEDBACK_DIRECTION_NORMAL;
    cfg.controller_setting_init_config.angle_feedback_source = MOTOR_FEED;
    cfg.controller_setting_init_config.speed_feedback_source = MOTOR_FEED;
    cfg.controller_setting_init_config.feedforward_flag = FEEDFORWARD_NONE;
    cfg.can_init_config.can_handle = VACUUM_PUMP_MOTOR_CAN_HANDLE;
    cfg.can_init_config.tx_id = VACUUM_PUMP_MOTOR_CAN_ID;

    VacuumPumpMotorApplyM3508Pid(&cfg);

    s_vacuum_pump_motor = DJIMotorInit(&cfg);
    if (s_vacuum_pump_motor != NULL)
    {
        DJIMotorSetFreq(s_vacuum_pump_motor, VACUUM_PUMP_MOTOR_CTRL_FREQ);
        DJIMotorEnable(s_vacuum_pump_motor);
    }

    s_vacuum_pump_target_rpm = 0.0f;
    s_vacuum_pump_enabled = 0U;
    s_vacuum_pump_inited = 1U;
}

void VacuumPumpMotorSetEnable(uint8_t enable)
{
    if (enable != 0U)
    {
        VacuumPumpMotorSetSpeedRpm(VACUUM_PUMP_MOTOR_DEFAULT_SPEED_RPM);
    }
    else
    {
        VacuumPumpMotorStop();
    }
}

void VacuumPumpMotorSetSpeedRpm(float target_rpm)
{
    if ((s_vacuum_pump_inited == 0U) || (s_vacuum_pump_motor == NULL))
    {
        return;
    }

    s_vacuum_pump_target_rpm = target_rpm;
    s_vacuum_pump_enabled = (target_rpm > 0.0f) ? 1U : 0U;

    if (s_vacuum_pump_enabled != 0U)
    {
        DJIMotorEnable(s_vacuum_pump_motor);
    }

    DJIMotorSetRef(s_vacuum_pump_motor, UnitRpmToRadps(target_rpm));
}

void VacuumPumpMotorStop(void)
{
    if ((s_vacuum_pump_inited == 0U) || (s_vacuum_pump_motor == NULL))
    {
        return;
    }

    s_vacuum_pump_target_rpm = 0.0f;
    s_vacuum_pump_enabled = 0U;
    DJIMotorSetRef(s_vacuum_pump_motor, 0.0f);
}

uint8_t VacuumPumpMotorGetState(void)
{
    if ((s_vacuum_pump_inited == 0U) || (s_vacuum_pump_motor == NULL))
    {
        return 0U;
    }

    if ((s_vacuum_pump_enabled == 0U) ||
        (s_vacuum_pump_motor->daemon == NULL) ||
        (DaemonIsOnline(s_vacuum_pump_motor->daemon) == 0U))
    {
        return 0U;
    }

    return 1U;
}

float VacuumPumpMotorGetTargetSpeedRpm(void)
{
    return s_vacuum_pump_target_rpm;
}

/******************************** END OF FILE *********************************/
