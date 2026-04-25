/*******************************************************************************

                      Copyright (C), 2025-2026, NCU_Roboteam

*******************************************************************************
  File Name    : vacuum_pump_motor.h
  Version      : V20260419.1
  Author       : Codex
  Created Date : 2026-04-19
  Description  : 真空泵M3508电机控制头文件
  Supplement   : 使用CAN1 ID4的M3508速度环控制真空泵启停与吸力档位

*******************************************************************************/

#ifndef VACUUM_PUMP_MOTOR_H
#define VACUUM_PUMP_MOTOR_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void VacuumPumpMotorInit(void);

void VacuumPumpMotorSetEnable(uint8_t enable);

void VacuumPumpMotorSetSpeedRpm(float target_rpm);

void VacuumPumpMotorStop(void);

uint8_t VacuumPumpMotorGetState(void);

float VacuumPumpMotorGetTargetSpeedRpm(void);

#ifdef __cplusplus
}
#endif

#endif

/******************************** END OF FILE *********************************/
