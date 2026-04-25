/*******************************************************************************

                      版权所有 (C), 2025-2026, NCU_Roboteam

*******************************************************************************
  文 件 名: mechanism_cfg.h
  版 本 号: V1.0.0
  作    者: Codex
  生成日期: 2026-04-14
  功能描述: 机构控制用户可调参数
  补    充: 集中放置机构标定值、映射系数和外部继电器极性

*******************************************************************************/

#ifndef MECHANISM_CFG_H
#define MECHANISM_CFG_H

#ifdef __cplusplus
extern "C" {
#endif

/* 真空泵外部继电器有效电平 */
#ifndef MECHANISM_VACUUM_PUMP_ACTIVE_LEVEL
#define MECHANISM_VACUUM_PUMP_ACTIVE_LEVEL 1U
#endif

/* 电机逻辑编号 */
#define MECHANISM_TELESCOPE_MOTOR_INDEX 0U
#define MECHANISM_GANTRY_MOTOR_A_INDEX  1U
#define MECHANISM_GANTRY_MOTOR_B_INDEX  2U
#define MECHANISM_ROTATE_MOTOR_A_INDEX  3U
#define MECHANISM_ROTATE_MOTOR_B_INDEX  4U

/* 伸缩机构标定参数 */
#ifndef MECHANISM_TELESCOPE_MIN_POS_RAD
#define MECHANISM_TELESCOPE_MIN_POS_RAD 0.0f
#endif

#ifndef MECHANISM_TELESCOPE_MAX_POS_RAD
#define MECHANISM_TELESCOPE_MAX_POS_RAD 14.1f
#endif

#ifndef MECHANISM_TELESCOPE_HOME_POS_RAD
#define MECHANISM_TELESCOPE_HOME_POS_RAD 0.0f
#endif

#ifndef MECHANISM_TELESCOPE_END_POS_RAD
#define MECHANISM_TELESCOPE_END_POS_RAD 14.1f
#endif

/* 龙门 X 轴位置参数，统一使用机构侧弧度 */
#ifndef MECHANISM_GANTRY_POS_MIN_RAD
#define MECHANISM_GANTRY_POS_MIN_RAD 0.0f
#endif

#ifndef MECHANISM_GANTRY_POS_MAX_RAD
#define MECHANISM_GANTRY_POS_MAX_RAD 16.0f
#endif

#ifndef MECHANISM_GANTRY_ZERO_POS_RAD
#define MECHANISM_GANTRY_ZERO_POS_RAD 0.0f
#endif

#ifndef MECHANISM_GANTRY_MOTOR_A_ZERO_RAD
#define MECHANISM_GANTRY_MOTOR_A_ZERO_RAD 0.0f
#endif

#ifndef MECHANISM_GANTRY_MOTOR_B_ZERO_RAD
#define MECHANISM_GANTRY_MOTOR_B_ZERO_RAD 0.0f
#endif
//id:2 0 ~ -16.8
#ifndef MECHANISM_GANTRY_MOTOR_A_DIR_SIGN
#define MECHANISM_GANTRY_MOTOR_A_DIR_SIGN -1.0f
#endif
//id:3 0 ~ 16.8
#ifndef MECHANISM_GANTRY_MOTOR_B_DIR_SIGN
#define MECHANISM_GANTRY_MOTOR_B_DIR_SIGN 1.0f
#endif

#ifndef MECHANISM_GANTRY_SYNC_KP
#define MECHANISM_GANTRY_SYNC_KP 0.2f
#endif

#ifndef MECHANISM_GANTRY_SYNC_VEL_KP
#define MECHANISM_GANTRY_SYNC_VEL_KP 0.02f
#endif

#ifndef MECHANISM_GANTRY_SYNC_MAX_CORR_RAD
#define MECHANISM_GANTRY_SYNC_MAX_CORR_RAD 0.2f
#endif

#ifndef MECHANISM_GANTRY_USE_YAW_ASSIST
#define MECHANISM_GANTRY_USE_YAW_ASSIST 0
#endif

#ifndef MECHANISM_GANTRY_YAW_ZERO_RAD
#define MECHANISM_GANTRY_YAW_ZERO_RAD 0.0f
#endif

#ifndef MECHANISM_GANTRY_YAW_KP
#define MECHANISM_GANTRY_YAW_KP 0.0f
#endif

#ifndef MECHANISM_GANTRY_YAW_MAX_CORR_RAD
#define MECHANISM_GANTRY_YAW_MAX_CORR_RAD 0.0f
#endif

/* 双 DM4340P 旋转机构参数，统一使用 rad */
#ifndef MECHANISM_ROTATE_MIN_ANGLE_RAD
#define MECHANISM_ROTATE_MIN_ANGLE_RAD 0.0f
#endif

#ifndef MECHANISM_ROTATE_MAX_ANGLE_RAD
#define MECHANISM_ROTATE_MAX_ANGLE_RAD 3.14159265358979323846f
#endif
//右 0x01
#ifndef MECHANISM_ROTATE_MOTOR_A_ZERO_RAD
#define MECHANISM_ROTATE_MOTOR_A_ZERO_RAD -1.57f
#endif
//左 0x02
#ifndef MECHANISM_ROTATE_MOTOR_B_ZERO_RAD
#define MECHANISM_ROTATE_MOTOR_B_ZERO_RAD 1.25f
#endif

#ifndef MECHANISM_ROTATE_MOTOR_A_DIR_SIGN
#define MECHANISM_ROTATE_MOTOR_A_DIR_SIGN 1.0f
#endif

#ifndef MECHANISM_ROTATE_MOTOR_B_DIR_SIGN
#define MECHANISM_ROTATE_MOTOR_B_DIR_SIGN -1.0f
#endif

#ifdef __cplusplus
}
#endif

#endif

/******************************** 文件结束 ************************************/
