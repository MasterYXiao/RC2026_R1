/*******************************************************************************

                      版权所有 (C), 2025-2026, NCU_Roboteam

*******************************************************************************
  文 件 名: mechanism_actuator.c
  版 本 号: V1.0.0
  作    者: Codex
  生成日期: 2026-04-14
  功能描述: 机构执行器接口实现
  补    充: 使用 GPIO 控制外部继电器，实现真空泵开关

*******************************************************************************/

#include "mechanism_actuator.h"

#include "vacuum_pump_motor.h"

static uint8_t s_vacuum_pump_state = 0U;

void ActuatorInit(void)
{
    VacuumPumpMotorInit();
    VacuumPumpOff();
}

void VacuumPumpSet(uint8_t enable)
{
    VacuumPumpMotorSetEnable(enable);
    s_vacuum_pump_state = (enable != 0U) ? 1U : 0U;
}

void VacuumPumpSetSpeedRpm(float target_rpm)
{
    VacuumPumpMotorSetSpeedRpm(target_rpm);
    s_vacuum_pump_state = (target_rpm > 0.0f) ? 1U : 0U;
}

void VacuumPumpOn(void)
{
    VacuumPumpSet(1U);
}

void VacuumPumpOff(void)
{
    VacuumPumpSet(0U);
}

uint8_t VacuumPumpGetState(void)
{
    s_vacuum_pump_state = VacuumPumpMotorGetState();
    return s_vacuum_pump_state;
}

/******************************** 文件结束 ************************************/
