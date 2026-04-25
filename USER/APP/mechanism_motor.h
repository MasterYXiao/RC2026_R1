/*******************************************************************************

                      Copyright (C), 2025-2026, NCU_Roboteam

*******************************************************************************
  File Name    : mechanism_motor.h
  Version      : V20260420.1
  Author       : Codex
  Created Date : 2026-04-20
  Description  : 机构 DJI 电机控制接口
  Supplement   : 仅保留 3 个 M2006 电机控制，DM 电机已拆分到独立模块

*******************************************************************************/

#ifndef MECHANISM_MOTOR_H
#define MECHANISM_MOTOR_H

#include <stdint.h>

#include "data_def.h"
#include "mechanism_cfg.h"

#ifdef __cplusplus
extern "C" {
#endif

#define MECHANISM_DJI_2006_COUNT         3U
#define MECHANISM_MOTOR_COUNT            (MECHANISM_DJI_2006_COUNT)
#define MECHANISM_MOTOR_FEEDBACK_CAN1_BASE 0x10U

typedef struct
{
    uint8_t online;
    float ref_pos_rad;
    float pos_rad;
    float vel_radps;
    float tor_nm;
} MechanismMotorState_t;

void MechanismMotorInit(void);
void MechanismMotorPublishTick(void);
void MechanismMotorControlTick(void);

void MechanismMotorSetPositionRef(uint8_t motor_num, float position_rad);
void MechanismMotorSetTelescopeHome(void);
void MechanismMotorSetTelescopeEnd(void);
void MechanismMotorSetTelescopePositionRad(float position_rad);
void MechanismMotorSetGantryPositionRad(float position_rad);
void MechanismMotorStopAll(void);

uint8_t MechanismMotorAnyOnline(void);
uint8_t MechanismMotorAllOnline(void);
uint8_t MechanismMotorIsInitialized(void);
uint8_t MechanismMotorGetState(uint8_t motor_num, MechanismMotorState_t *state_out);

float MechanismMotorGetTelescopeTargetRad(void);
float MechanismMotorGetGantryTargetPositionRad(void);
float MechanismMotorGetGantrySyncErrorRad(void);
uint8_t MechanismMotorStartupReady(void);

void MotorDataCallback(void* data);

#ifdef __cplusplus
}
#endif

#endif

/******************************** END OF FILE *********************************/
