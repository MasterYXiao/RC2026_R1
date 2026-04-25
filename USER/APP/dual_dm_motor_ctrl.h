/*******************************************************************************

                      Copyright (C), 2025-2026, NCU_Roboteam

*******************************************************************************
  File Name    : dual_dm_motor_ctrl.h
  Version      : V20260420.1
  Author       : Codex
  Created Date : 2026-04-20
  Description  : 独立双 DM 电机控制接口
  Supplement   : 使用 dm_motor 底层驱动管理两台旋转 DM 电机

*******************************************************************************/

#ifndef DUAL_DM_MOTOR_CTRL_H
#define DUAL_DM_MOTOR_CTRL_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DUAL_DM_MOTOR_INDEX_A                0U
#define DUAL_DM_MOTOR_INDEX_B                1U
#define DUAL_DM_MOTOR_COUNT                  2U
#define DUAL_DM_MOTOR_CAN_ID_A               0x01U
#define DUAL_DM_MOTOR_CAN_ID_B               0x02U
#define DUAL_DM_MOTOR_MASTER_ID_A            0x11U
#define DUAL_DM_MOTOR_MASTER_ID_B            0x12U
#define DUAL_DM_MOTOR_BOOT_POS_A_RAD         (-1.517f)
#define DUAL_DM_MOTOR_BOOT_POS_B_RAD         (1.258f)
#define DUAL_DM_MOTOR_INIT_POS_A_RAD         (-1.5f)
#define DUAL_DM_MOTOR_INIT_POS_B_RAD         (1.3f)
#define DUAL_DM_MOTOR_END_POS_A_RAD          (1.6f)
#define DUAL_DM_MOTOR_END_POS_B_RAD          (-1.8f)
#define DUAL_DM_MOTOR_DEFAULT_VEL_RADPS      (1.0f)

typedef struct
{
    uint8_t online;
    float target_pos_rad;
    float pos_rad;
    float vel_radps;
    float tor_nm;
} DualDMMotorState_t;

void DualDMMotorCtrlInit(void);
void DualDMMotorCtrlTick(void);
void DualDMMotorCtrlPublishTick(void);

void DualDMMotorCtrlEnable(void);
void DualDMMotorCtrlDisable(void);

void DualDMMotorCtrlSetDualPos(float motor_a_pos_rad, float motor_b_pos_rad, float vel_radps);
void DualDMMotorCtrlGotoInitPos(float vel_radps);
void DualDMMotorCtrlGotoEndPos(float vel_radps);

uint8_t DualDMMotorCtrlIsInitialized(void);
uint8_t DualDMMotorCtrlAnyOnline(void);
uint8_t DualDMMotorCtrlAllOnline(void);

uint8_t DualDMMotorCtrlGetState(uint8_t motor_index, DualDMMotorState_t *state_out);
uint8_t DualDMMotorCtrlIsMotorATargetReached(float pos_tol_rad);
uint8_t DualDMMotorCtrlIsMotorBTargetReached(float pos_tol_rad);
uint8_t DualDMMotorCtrlIsTargetReached(float pos_tol_rad);

#ifdef __cplusplus
}
#endif

#endif

/******************************** END OF FILE *********************************/
