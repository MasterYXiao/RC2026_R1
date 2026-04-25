/*******************************************************************************

                      版权所有 (C), 2025-2026, NCU_Roboteam

*******************************************************************************
  文 件 名: chassis_def.h
  版 本 号: V20260408.1
  作    者: Xuan
  生成日期: 2026-04-08
  功能描述: 底盘公共宏定义
  补    充: 仅保留车型、几何、限幅、轮序和任务相关宏

*******************************************************************************/

#ifndef CHASSIS_DEF_H
#define CHASSIS_DEF_H

#include <stdint.h>

/* 底盘车型编号与维度相关宏 */

/* 底盘车型编号定义 */

#ifndef PI
#ifdef ARM_MATH_PI
#define PI ARM_MATH_PI
#else
#define PI 3.14159265358979323846f
#endif
#endif

#define CHASSIS_MODEL_MECANUM_O    1U
#define CHASSIS_MODEL_MECANUM_X    2U
#define CHASSIS_MODEL_OMNI3        3U
#define CHASSIS_MODEL_SWERVE       4U
#define CHASSIS_MODEL_DIFFERENTIAL 5U

#define CHASSIS_MODEL_OMNI     CHASSIS_MODEL_OMNI3
#define CHASSIS_MODEL_STEERING CHASSIS_MODEL_SWERVE

/* 工程级默认车型，可由外部编译宏覆盖。 */
#ifndef CHASSIS_PROJECT_SELECTED_MODEL
#define CHASSIS_PROJECT_SELECTED_MODEL CHASSIS_MODEL_MECANUM_O
#endif

/* 统一车型选择入口，兼容 CHASSIS_MODEL/SELECTED_CHASSIS 历史宏。 */
#ifndef CHASSIS_SELECTED_MODEL
#if defined(CHASSIS_MODEL)
#define CHASSIS_SELECTED_MODEL CHASSIS_MODEL
#elif defined(SELECTED_CHASSIS)
#define CHASSIS_SELECTED_MODEL SELECTED_CHASSIS
#else
#define CHASSIS_SELECTED_MODEL CHASSIS_PROJECT_SELECTED_MODEL
#endif
#endif

#ifndef CHASSIS_MODEL
#define CHASSIS_MODEL CHASSIS_SELECTED_MODEL
#endif

#ifndef SELECTED_CHASSIS
#define SELECTED_CHASSIS CHASSIS_SELECTED_MODEL
#endif

/* 根据车型派生轮子数量和转向执行器存在标志。 */
#if (CHASSIS_SELECTED_MODEL == CHASSIS_MODEL_MECANUM_O)
#define CHASSIS_WHEEL_COUNT 4U
#define CHASSIS_HAS_STEER   0U
#elif (CHASSIS_SELECTED_MODEL == CHASSIS_MODEL_MECANUM_X)
#define CHASSIS_WHEEL_COUNT 4U
#define CHASSIS_HAS_STEER   0U
#elif (CHASSIS_SELECTED_MODEL == CHASSIS_MODEL_OMNI3)
#define CHASSIS_WHEEL_COUNT 3U
#define CHASSIS_HAS_STEER   0U
#elif (CHASSIS_SELECTED_MODEL == CHASSIS_MODEL_SWERVE)
#define CHASSIS_WHEEL_COUNT 4U
#define CHASSIS_HAS_STEER   1U
#elif (CHASSIS_SELECTED_MODEL == CHASSIS_MODEL_DIFFERENTIAL)
#define CHASSIS_WHEEL_COUNT 2U
#define CHASSIS_HAS_STEER   0U
#else
#error "Unknown CHASSIS_SELECTED_MODEL"
#endif

/* 机械结构参数（单位：mm，除非特别说明）。 */
#define WHEELTRACK 500.0f
#define WHEELBASE 500.0f
#define Rx (WHEELTRACK / 2.0f / 1000.0f)
#define Ry (WHEELBASE / 2.0f / 1000.0f)
#define WHEEL_TO_CORE_DISTANCE 275.0f
#define WHEEL_RADIUS (105.0f * 0.5f)
#define WHEEL_PERIMETER (WHEEL_RADIUS * 2.0f * PI)
#define WHEEL_PERIMETER_M (WHEEL_PERIMETER * 0.001f)
#define M3508_RATIO 19.21f
#define M2006_RATIO 36.0f
#define WHEEL_MOTOR_RATIO 19.21f
#define ENC_TICKS_PER_REV 8192

/* 不同轮数车型下的轮序索引定义。 */
#if CHASSIS_WHEEL_COUNT == 4
#define IDX_FL 0U
#define IDX_FR 1U
#define IDX_RL 2U
#define IDX_RR 3U
#elif CHASSIS_WHEEL_COUNT == 3
#define IDX_F  0U
#define IDX_RL 1U
#define IDX_RR 2U
#elif CHASSIS_WHEEL_COUNT == 2
#define IDX_L 0U
#define IDX_R 1U
#endif

/* 四轮车型默认轮向符号定义。 */
#define CHASSIS_WHEEL_DIR_FL (1)
#define CHASSIS_WHEEL_DIR_FR (-1)
#define CHASSIS_WHEEL_DIR_RL (1)
#define CHASSIS_WHEEL_DIR_RR (-1)

/* 控制与任务周期参数。 */
#define CTRL_DT 0.01f
#define CHASSIS_CTRL_PERIOD_MS 5U
#define CHASSIS_ODOM_TASK_PERIOD_MS 2U
#define CHASSIS_ODOM_SNAPSHOT_READ_RETRY_MAX 4U

/* 运动学限幅参数。 */
#define MAX_LINEAR_VEL 5.0f
#define MAX_LINEAR_VEL_X 5.0f
#define MAX_LINEAR_VEL_Y 5.0f
#define MAX_YAW_RATE_DEG 180.0f
#define MAX_YAW_RATE_RAD 3.1415926f

/* 常用单位转换与限幅工具宏。 */
#define DEG_TO_RAD(deg) ((deg) * 0.0174532925f)
#define RAD_TO_DEG(rad) ((rad) * 57.2957795f)
#define CLAMP(value, min, max) (((value) < (min)) ? (min) : (((value) > (max)) ? (max) : (value)))

/* 偏航环 PID 参数。 */
#define YAW_KP 10.0f
#define YAW_KI 0.01f
#define YAW_KD 0.1f
#define YAW_RATE_KP 1.0f
#define YAW_RATE_KI 0.01f
#define YAW_RATE_KD 0.0f

#define COM_HEIGHT 0.25f
#define MASS 25.0f
#define INERTIA_Z 0.5f

/* 开关位掩码与航向解析阈值。 */
#define CHASSIS_SWITCH_RESET_MASK      (0x0001U)
#define CHASSIS_SWITCH_FRAME_BODY_MASK (0x0002U)
#define CHASSIS_YAW_RATE_EPS_DEG       (0.01f)
#define CHASSIS_HEADING_CMD_EPS_DEG    (0.01f)

/* 航向目标角限制范围。 */
#define CHASSIS_HEADING_TARGET_MIN_DEG            (-360.0f)
#define CHASSIS_HEADING_TARGET_MAX_DEG            (360.0f)

/* 自检流程参数。 */
#define CHASSIS_SELFTEST_ENABLE 0
#define CHASSIS_SELFTEST_LINEAR_MPS 0.30f
#define CHASSIS_SELFTEST_YAW_RATE_DEG 30.0f
#define CHASSIS_SELFTEST_SETTLE_CYCLES 100U
#define CHASSIS_SELFTEST_SAMPLE_CYCLES 300U
#define CHASSIS_SELFTEST_LOG_DIVIDER 40U


#endif
