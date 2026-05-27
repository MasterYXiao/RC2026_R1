/*******************************************************************************

                      Copyright (C), 2025-2026, NCU_Roboteam

*******************************************************************************
  File Name    : mechanism_cfg.h
  Version      : V20260527.1
  Author       : Codex
  Created Date : 2026-05-27
  Description  : 机构控制用户可调参数
  Supplement   : 仅保留机构标定值和坐标映射系数

*******************************************************************************/

#ifndef MECHANISM_CFG_H
#define MECHANISM_CFG_H

#ifdef __cplusplus
extern "C" {
#endif

/* 真空泵继电器有效电平 */
#define MECHANISM_VACUUM_PUMP_ACTIVE_LEVEL 1U

/* 机构逻辑电机编号 */
#define MECHANISM_TELESCOPE_MOTOR_INDEX 0U
#define MECHANISM_GANTRY_MOTOR_A_INDEX  1U
#define MECHANISM_GANTRY_MOTOR_B_INDEX  2U
#define MECHANISM_ROTATE_MOTOR_A_INDEX  3U
#define MECHANISM_ROTATE_MOTOR_B_INDEX  4U

/* 伸缩机构坐标 */
#define MECHANISM_TELESCOPE_MIN_POS_RAD   0.0f
#define MECHANISM_TELESCOPE_MAX_POS_RAD   13.89f
#define MECHANISM_TELESCOPE_HOME_POS_RAD  0.0f
#define MECHANISM_TELESCOPE_END_POS_RAD   14.1f

/* 龙门机构坐标 */
#define MECHANISM_GANTRY_POS_MIN_RAD      0.0f
#define MECHANISM_GANTRY_POS_MAX_RAD      13.4f
#define MECHANISM_GANTRY_ZERO_POS_RAD     0.0f
#define MECHANISM_GANTRY_MOTOR_A_ZERO_RAD 0.0f
#define MECHANISM_GANTRY_MOTOR_B_ZERO_RAD 0.0f
#define MECHANISM_GANTRY_MOTOR_A_DIR_SIGN 1.0f
#define MECHANISM_GANTRY_MOTOR_B_DIR_SIGN (-1.0f)

/* 龙门同步补偿 */
#define MECHANISM_GANTRY_SYNC_KP          0.2f
#define MECHANISM_GANTRY_SYNC_VEL_KP      0.02f
#define MECHANISM_GANTRY_SYNC_MAX_CORR_RAD 0.2f

/* 航向辅助补偿 */
#define MECHANISM_GANTRY_USE_YAW_ASSIST   0
#define MECHANISM_GANTRY_YAW_ZERO_RAD     0.0f
#define MECHANISM_GANTRY_YAW_KP           0.0f
#define MECHANISM_GANTRY_YAW_MAX_CORR_RAD 0.0f

#ifdef __cplusplus
}
#endif

#endif

/******************************** END OF FILE *********************************/
