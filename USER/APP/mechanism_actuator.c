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

#include "main.h"

static uint8_t s_vacuum_pump_state = 0U;

void ActuatorInit(void)
{
    VacuumPumpOff();
}

void VacuumPumpSet(uint8_t enable)
{
    GPIO_PinState pin_state = (enable != 0U) ? GPIO_PIN_SET : GPIO_PIN_RESET;

    HAL_GPIO_WritePin(VACUUM_PUMP_RELAY_GPIO_Port, VACUUM_PUMP_RELAY_Pin, pin_state);
    s_vacuum_pump_state = (enable != 0U) ? 1U : 0U;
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
    GPIO_PinState pin_state = HAL_GPIO_ReadPin(VACUUM_PUMP_RELAY_GPIO_Port, VACUUM_PUMP_RELAY_Pin);

    s_vacuum_pump_state = (pin_state == GPIO_PIN_SET) ? 1U : 0U;
    return s_vacuum_pump_state;
}

/******************************** 文件结束 ************************************/
