/*******************************************************************************

                      版权所有 (C), 2025-2026, NCU_Roboteam

 *******************************************************************************
  文 件 名: data_def.h
  版 本 号: 1.0.0
  作    者: Xuan
  生成日期: 2026-02-11
  功能描述: 通信协议数据结构定义与PID分配
  补    充: 此文件需与PC端完全一致，协议版本 2.0.0

*******************************************************************************/

#ifndef __DATA_DEF_H
#define __DATA_DEF_H

#include <stdint.h>
#include <string.h>

/******************************** 设备ID定义 ************************************/

typedef enum
{
    PC_MASTER = 0x01,    /* 主控PC */
    MCU_CHASSIS = 0x03,    /* 底盘MCU */
    MCU_ARM = 0x04,    /* 机械臂MCU */
    MCU_ONE = 0x05    /* 一体化MCU（包含所有功能） */
} DeviceID_t;

/******************************* 控制面共享枚举 **********************************/
typedef enum
{
    CONTROL_PLANE_IMU_STATE_DISABLED = 0,    /* IMU 状态 */
    CONTROL_PLANE_IMU_STATE_OK = 1,    /* IMU 状态 */
    CONTROL_PLANE_IMU_STATE_FAULT = 2    /* IMU 状态 */
} ControlPlaneImuState_e;

typedef enum
{
    CONTROL_PLANE_CHASSIS_CTRL_MODE_RELAX = 0,    /* 底盘控制模式 */
    CONTROL_PLANE_CHASSIS_CTRL_MODE_MANUAL = 1,    /* 底盘控制模式 */
    CONTROL_PLANE_CHASSIS_CTRL_MODE_CMD_VEL = 2,    /* 底盘控制模式 */
    CONTROL_PLANE_CHASSIS_CTRL_MODE_BRAKE_STOP = 3    /* 底盘控制模式 */
} ControlPlaneChassisCtrlMode_e;

typedef enum
{
    CONTROL_PLANE_HEADING_MODE_DISABLED = 0,    /* 车头控制模式 */
    CONTROL_PLANE_HEADING_MODE_LOCK_ZERO = 1,    /* 车头控制模式 */
    CONTROL_PLANE_HEADING_MODE_TARGET_HEADING = 2,    /* 车头控制模式 */
    CONTROL_PLANE_HEADING_MODE_FOLLOW_TARGET = 3    /* 车头控制模式 */
} ControlPlaneHeadingMode_e;

typedef enum
{
    CONTROL_PLANE_VELOCITY_FRAME_WORLD = 0,    /* 速度参考系 */
    CONTROL_PLANE_VELOCITY_FRAME_BODY = 1    /* 速度参考系 */
} ControlPlaneVelocityFrame_e;

typedef enum
{
    CONTROL_PLANE_SERVICE_ID_NONE = 0,    /* 轻量服务标识 */
    CONTROL_PLANE_SERVICE_ID_SET_CTRL_MODE = 1,    /* 轻量服务标识 */
    CONTROL_PLANE_SERVICE_ID_SET_HEADING_MODE = 2,    /* 轻量服务标识 */
    CONTROL_PLANE_SERVICE_ID_SET_VELOCITY_FRAME = 3    /* 轻量服务标识 */
} ControlPlaneServiceId_e;

typedef enum
{
    CONTROL_PLANE_SERVICE_RESULT_NONE = 0,    /* 轻量服务执行结果 */
    CONTROL_PLANE_SERVICE_RESULT_OK = 1,    /* 轻量服务执行结果 */
    CONTROL_PLANE_SERVICE_RESULT_REJECT = 2,    /* 轻量服务执行结果 */
    CONTROL_PLANE_SERVICE_RESULT_ERROR = 3    /* 轻量服务执行结果 */
} ControlPlaneServiceResult_e;

typedef enum
{
    CONTROL_PLANE_ACTION_ID_NONE = 0,    /* 轻量动作标识 */
    CONTROL_PLANE_ACTION_ID_STEP_TRANSITION = 1,    /* 轻量动作标识 */
    CONTROL_PLANE_ACTION_ID_ACQUIRE_KFS = 2,    /* 轻量动作标识 */
    CONTROL_PLANE_ACTION_ID_PLACE_KFS = 3    /* 轻量动作标识 */
} ControlPlaneActionId_e;

typedef enum
{
    CONTROL_PLANE_ACTION_CMD_START = 0,    /* 轻量动作控制命令 */
    CONTROL_PLANE_ACTION_CMD_CANCEL = 1,    /* 轻量动作控制命令 */
    CONTROL_PLANE_ACTION_CMD_QUERY = 2,    /* 轻量动作控制命令 */
    CONTROL_PLANE_ACTION_CMD_RESERVED = 3    /* 轻量动作控制命令 */
} ControlPlaneActionCmd_e;

typedef enum
{
    CONTROL_PLANE_ACTION_STATE_IDLE = 0,    /* 轻量动作执行状态 */
    CONTROL_PLANE_ACTION_STATE_ACCEPTED = 1,    /* 轻量动作执行状态 */
    CONTROL_PLANE_ACTION_STATE_RUNNING = 2,    /* 轻量动作执行状态 */
    CONTROL_PLANE_ACTION_STATE_CANCELING = 3,    /* 轻量动作执行状态 */
    CONTROL_PLANE_ACTION_STATE_SUCCEEDED = 4,    /* 轻量动作执行状态 */
    CONTROL_PLANE_ACTION_STATE_CANCELED = 5,    /* 轻量动作执行状态 */
    CONTROL_PLANE_ACTION_STATE_ABORTED = 6,    /* 轻量动作执行状态 */
    CONTROL_PLANE_ACTION_STATE_REJECTED = 7    /* 轻量动作执行状态 */
} ControlPlaneActionState_e;

typedef enum
{
    CONTROL_PLANE_ACTION_RESULT_NONE = 0,    /* 轻量动作最终结果 */
    CONTROL_PLANE_ACTION_RESULT_OK = 1,    /* 轻量动作最终结果 */
    CONTROL_PLANE_ACTION_RESULT_FAIL = 2,    /* 轻量动作最终结果 */
    CONTROL_PLANE_ACTION_RESULT_TIMEOUT = 3    /* 轻量动作最终结果 */
} ControlPlaneActionResult_e;

typedef enum
{
    CONTROL_PLANE_STEP_TRANSITION_GOAL_UP_STEP = 0,    /* 上下台阶目标 */
    CONTROL_PLANE_STEP_TRANSITION_GOAL_DOWN_STEP = 1    /* 上下台阶目标 */
} ControlPlaneStepTransitionGoal_e;

typedef enum
{
    CONTROL_PLANE_STEP_TRANSITION_TASK_STATE_IDLE = 0,    /* 上下台阶动作阶段 */
    CONTROL_PLANE_STEP_TRANSITION_TASK_STATE_UP_STEP = 1,    /* 上下台阶动作阶段 */
    CONTROL_PLANE_STEP_TRANSITION_TASK_STATE_DOWN_STEP = 2,    /* 上下台阶动作阶段 */
    CONTROL_PLANE_STEP_TRANSITION_TASK_STATE_UP_STEP_DONE = 3,    /* 上下台阶动作阶段 */
    CONTROL_PLANE_STEP_TRANSITION_TASK_STATE_DOWN_STEP_DONE = 4    /* 上下台阶动作阶段 */
} ControlPlaneStepTransitionTaskState_e;

typedef enum
{
    CONTROL_PLANE_ACQUIRE_KFS_GOAL_PLUS_20CM = 0,    /* 取 KFS 目标位置 */
    CONTROL_PLANE_ACQUIRE_KFS_GOAL_MINUS_20CM = 1,    /* 取 KFS 目标位置 */
    CONTROL_PLANE_ACQUIRE_KFS_GOAL_PLUS_40CM = 2    /* 取 KFS 目标位置 */
} ControlPlaneAcquireKfsGoal_e;

typedef enum
{
    CONTROL_PLANE_ACQUIRE_KFS_TASK_STATE_IDLE = 0,    /* 取 KFS 动作阶段 */
    CONTROL_PLANE_ACQUIRE_KFS_TASK_STATE_STARTED = 1,    /* 取 KFS 动作阶段 */
    CONTROL_PLANE_ACQUIRE_KFS_TASK_STATE_APPROACHING = 2,    /* 取 KFS 动作阶段 */
    CONTROL_PLANE_ACQUIRE_KFS_TASK_STATE_ACQUIRING = 3,    /* 取 KFS 动作阶段 */
    CONTROL_PLANE_ACQUIRE_KFS_TASK_STATE_ACQUIRE_SUCCESS = 4,    /* 取 KFS 动作阶段 */
    CONTROL_PLANE_ACQUIRE_KFS_TASK_STATE_ACQUIRE_FAIL = 5,    /* 取 KFS 动作阶段 */
    CONTROL_PLANE_ACQUIRE_KFS_TASK_STATE_PLACING = 6,    /* 取 KFS 动作阶段 */
    CONTROL_PLANE_ACQUIRE_KFS_TASK_STATE_PLACE_SUCCESS = 7,    /* 取 KFS 动作阶段 */
    CONTROL_PLANE_ACQUIRE_KFS_TASK_STATE_PLACE_FAIL = 8,    /* 取 KFS 动作阶段 */
    CONTROL_PLANE_ACQUIRE_KFS_TASK_STATE_TASK_DONE = 9,    /* 取 KFS 动作阶段 */
    CONTROL_PLANE_ACQUIRE_KFS_TASK_STATE_TASK_FAIL = 10    /* 取 KFS 动作阶段 */
} ControlPlaneAcquireKfsTaskState_e;

typedef enum
{
    CONTROL_PLANE_PLACE_KFS_GOAL_PICK_KFS = 0,    /* 放置 KFS 动作命令 */
    CONTROL_PLANE_PLACE_KFS_GOAL_OPEN_SUCTION = 1,    /* 放置 KFS 动作命令 */
    CONTROL_PLANE_PLACE_KFS_GOAL_CLOSE_SUCTION = 2,    /* 放置 KFS 动作命令 */
    CONTROL_PLANE_PLACE_KFS_GOAL_LIFT_KFS = 3    /* 放置 KFS 动作命令 */
} ControlPlanePlaceKfsGoal_e;

typedef enum
{
    CONTROL_PLANE_PLACE_KFS_TASK_STATE_IDLE = 0,    /* 放置 KFS 动作阶段 */
    CONTROL_PLANE_PLACE_KFS_TASK_STATE_PICKING_KFS = 1,    /* 放置 KFS 动作阶段 */
    CONTROL_PLANE_PLACE_KFS_TASK_STATE_ACQUIRE_SUCCESS = 2,    /* 放置 KFS 动作阶段 */
    CONTROL_PLANE_PLACE_KFS_TASK_STATE_ACQUIRE_FAIL = 3,    /* 放置 KFS 动作阶段 */
    CONTROL_PLANE_PLACE_KFS_TASK_STATE_PLACING = 4,    /* 放置 KFS 动作阶段 */
    CONTROL_PLANE_PLACE_KFS_TASK_STATE_PLACE_SUCCESS = 5,    /* 放置 KFS 动作阶段 */
    CONTROL_PLANE_PLACE_KFS_TASK_STATE_PLACE_FAIL = 6,    /* 放置 KFS 动作阶段 */
    CONTROL_PLANE_PLACE_KFS_TASK_STATE_OPEN_SUCTION = 7,    /* 放置 KFS 动作阶段 */
    CONTROL_PLANE_PLACE_KFS_TASK_STATE_CLOSE_SUCTION = 8    /* 放置 KFS 动作阶段 */
} ControlPlanePlaceKfsTaskState_e;


/******************************** PID 分配表 ************************************/
/* 0x00 保留 */
#define PID_CHASSIS_CTRL        0x01    /* 底盘控制指令 */
#define PID_CHASSIS_FEEDBACK        0x02    /* 底盘运动状态反馈 */
#define PID_MOTOR_DATA        0x03    /* 电机控制指令/反馈 */
#define PID_IMU_EULER        0x04    /* IMU欧拉角原始数据（deg） */
#define PID_IMU_QUATERNION        0x05    /* IMU四元数数据 */
#define PID_ROBOT_SWITCH        0x06    /* 机器人开关量 */
#define PID_SYSTEM_STATUS        0x07    /* 系统状态反馈/同步 */
#define PID_SYSTEM_CMD        0x09    /* 系统控制命令 */

/******************************* SYSTEM_STATUS 元数据 ****************************/

#define SYSTEM_STATUS_NUM_BYTES              5U
#define SYSTEM_STATUS_DIR_MCU_TO_PC          0U
#define SYSTEM_STATUS_DIR_PC_TO_MCU          1U
#define SYSTEM_STATUS_DIR_BIDIRECTIONAL      2U
#define SYSTEM_STATUS_APPLY_AUTHORITATIVE    0U
#define SYSTEM_STATUS_APPLY_PASSIVE          1U


#define SYSTEM_STATUS_INIT_DONE_OFFSET          0U
#define SYSTEM_STATUS_INIT_DONE_WIDTH           1U
#define SYSTEM_STATUS_INIT_DONE_SYNC_DIRECTION  SYSTEM_STATUS_DIR_MCU_TO_PC
#define SYSTEM_STATUS_INIT_DONE_APPLY_MODE      SYSTEM_STATUS_APPLY_PASSIVE


#define SYSTEM_STATUS_ODOM_OK_OFFSET          1U
#define SYSTEM_STATUS_ODOM_OK_WIDTH           1U
#define SYSTEM_STATUS_ODOM_OK_SYNC_DIRECTION  SYSTEM_STATUS_DIR_MCU_TO_PC
#define SYSTEM_STATUS_ODOM_OK_APPLY_MODE      SYSTEM_STATUS_APPLY_PASSIVE


#define SYSTEM_STATUS_TASK_ALL_OK_OFFSET          2U
#define SYSTEM_STATUS_TASK_ALL_OK_WIDTH           1U
#define SYSTEM_STATUS_TASK_ALL_OK_SYNC_DIRECTION  SYSTEM_STATUS_DIR_MCU_TO_PC
#define SYSTEM_STATUS_TASK_ALL_OK_APPLY_MODE      SYSTEM_STATUS_APPLY_PASSIVE


#define SYSTEM_STATUS_PEER_MCU_COMM_OK_OFFSET          3U
#define SYSTEM_STATUS_PEER_MCU_COMM_OK_WIDTH           1U
#define SYSTEM_STATUS_PEER_MCU_COMM_OK_SYNC_DIRECTION  SYSTEM_STATUS_DIR_MCU_TO_PC
#define SYSTEM_STATUS_PEER_MCU_COMM_OK_APPLY_MODE      SYSTEM_STATUS_APPLY_PASSIVE

typedef enum
{
    SYSTEM_STATUS_IMU_STATE_DISABLED = 0,    /* IMU 状态 */
    SYSTEM_STATUS_IMU_STATE_OK = 1,    /* IMU 状态 */
    SYSTEM_STATUS_IMU_STATE_FAULT = 2    /* IMU 状态 */
} SystemStatusImuState_e;

#define SYSTEM_STATUS_IMU_STATE_OFFSET          4U
#define SYSTEM_STATUS_IMU_STATE_WIDTH           2U
#define SYSTEM_STATUS_IMU_STATE_SYNC_DIRECTION  SYSTEM_STATUS_DIR_MCU_TO_PC
#define SYSTEM_STATUS_IMU_STATE_APPLY_MODE      SYSTEM_STATUS_APPLY_PASSIVE

typedef enum
{
    SYSTEM_STATUS_CTRL_MODE_RELAX = 0,    /* 当前底盘控制模式 */
    SYSTEM_STATUS_CTRL_MODE_MANUAL = 1,    /* 当前底盘控制模式 */
    SYSTEM_STATUS_CTRL_MODE_CMD_VEL = 2,    /* 当前底盘控制模式 */
    SYSTEM_STATUS_CTRL_MODE_BRAKE_STOP = 3    /* 当前底盘控制模式 */
} SystemStatusCtrlMode_e;

#define SYSTEM_STATUS_CTRL_MODE_OFFSET          6U
#define SYSTEM_STATUS_CTRL_MODE_WIDTH           2U
#define SYSTEM_STATUS_CTRL_MODE_SYNC_DIRECTION  SYSTEM_STATUS_DIR_MCU_TO_PC
#define SYSTEM_STATUS_CTRL_MODE_APPLY_MODE      SYSTEM_STATUS_APPLY_PASSIVE

typedef enum
{
    SYSTEM_STATUS_HEADING_MODE_DISABLED = 0,    /* 当前车头控制模式 */
    SYSTEM_STATUS_HEADING_MODE_LOCK_ZERO = 1,    /* 当前车头控制模式 */
    SYSTEM_STATUS_HEADING_MODE_TARGET_HEADING = 2,    /* 当前车头控制模式 */
    SYSTEM_STATUS_HEADING_MODE_FOLLOW_TARGET = 3    /* 当前车头控制模式 */
} SystemStatusHeadingMode_e;

#define SYSTEM_STATUS_HEADING_MODE_OFFSET          8U
#define SYSTEM_STATUS_HEADING_MODE_WIDTH           2U
#define SYSTEM_STATUS_HEADING_MODE_SYNC_DIRECTION  SYSTEM_STATUS_DIR_MCU_TO_PC
#define SYSTEM_STATUS_HEADING_MODE_APPLY_MODE      SYSTEM_STATUS_APPLY_PASSIVE

typedef enum
{
    SYSTEM_STATUS_VELOCITY_FRAME_WORLD = 0,    /* 当前速度参考系 */
    SYSTEM_STATUS_VELOCITY_FRAME_BODY = 1    /* 当前速度参考系 */
} SystemStatusVelocityFrame_e;

#define SYSTEM_STATUS_VELOCITY_FRAME_OFFSET          10U
#define SYSTEM_STATUS_VELOCITY_FRAME_WIDTH           1U
#define SYSTEM_STATUS_VELOCITY_FRAME_SYNC_DIRECTION  SYSTEM_STATUS_DIR_MCU_TO_PC
#define SYSTEM_STATUS_VELOCITY_FRAME_APPLY_MODE      SYSTEM_STATUS_APPLY_PASSIVE

typedef enum
{
    SYSTEM_STATUS_SERVICE_ID_NONE = 0,    /* 服务回显标识 */
    SYSTEM_STATUS_SERVICE_ID_SET_CTRL_MODE = 1,    /* 服务回显标识 */
    SYSTEM_STATUS_SERVICE_ID_SET_HEADING_MODE = 2,    /* 服务回显标识 */
    SYSTEM_STATUS_SERVICE_ID_SET_VELOCITY_FRAME = 3    /* 服务回显标识 */
} SystemStatusServiceId_e;

#define SYSTEM_STATUS_SERVICE_ID_OFFSET          16U
#define SYSTEM_STATUS_SERVICE_ID_WIDTH           2U
#define SYSTEM_STATUS_SERVICE_ID_SYNC_DIRECTION  SYSTEM_STATUS_DIR_MCU_TO_PC
#define SYSTEM_STATUS_SERVICE_ID_APPLY_MODE      SYSTEM_STATUS_APPLY_PASSIVE

typedef enum
{
    SYSTEM_STATUS_SERVICE_RESULT_NONE = 0,    /* 服务执行结果 */
    SYSTEM_STATUS_SERVICE_RESULT_OK = 1,    /* 服务执行结果 */
    SYSTEM_STATUS_SERVICE_RESULT_REJECT = 2,    /* 服务执行结果 */
    SYSTEM_STATUS_SERVICE_RESULT_ERROR = 3    /* 服务执行结果 */
} SystemStatusServiceResult_e;

#define SYSTEM_STATUS_SERVICE_RESULT_OFFSET          18U
#define SYSTEM_STATUS_SERVICE_RESULT_WIDTH           2U
#define SYSTEM_STATUS_SERVICE_RESULT_SYNC_DIRECTION  SYSTEM_STATUS_DIR_MCU_TO_PC
#define SYSTEM_STATUS_SERVICE_RESULT_APPLY_MODE      SYSTEM_STATUS_APPLY_PASSIVE


#define SYSTEM_STATUS_SERVICE_TICKET_OFFSET          20U
#define SYSTEM_STATUS_SERVICE_TICKET_WIDTH           2U
#define SYSTEM_STATUS_SERVICE_TICKET_SYNC_DIRECTION  SYSTEM_STATUS_DIR_MCU_TO_PC
#define SYSTEM_STATUS_SERVICE_TICKET_APPLY_MODE      SYSTEM_STATUS_APPLY_PASSIVE

typedef enum
{
    SYSTEM_STATUS_ACTION_ID_NONE = 0,    /* 当前动作标识 */
    SYSTEM_STATUS_ACTION_ID_STEP_TRANSITION = 1,    /* 当前动作标识 */
    SYSTEM_STATUS_ACTION_ID_ACQUIRE_KFS = 2,    /* 当前动作标识 */
    SYSTEM_STATUS_ACTION_ID_PLACE_KFS = 3    /* 当前动作标识 */
} SystemStatusActionId_e;

#define SYSTEM_STATUS_ACTION_ID_OFFSET          24U
#define SYSTEM_STATUS_ACTION_ID_WIDTH           2U
#define SYSTEM_STATUS_ACTION_ID_SYNC_DIRECTION  SYSTEM_STATUS_DIR_MCU_TO_PC
#define SYSTEM_STATUS_ACTION_ID_APPLY_MODE      SYSTEM_STATUS_APPLY_PASSIVE

typedef enum
{
    SYSTEM_STATUS_ACTION_STATE_IDLE = 0,    /* 当前动作状态 */
    SYSTEM_STATUS_ACTION_STATE_ACCEPTED = 1,    /* 当前动作状态 */
    SYSTEM_STATUS_ACTION_STATE_RUNNING = 2,    /* 当前动作状态 */
    SYSTEM_STATUS_ACTION_STATE_CANCELING = 3,    /* 当前动作状态 */
    SYSTEM_STATUS_ACTION_STATE_SUCCEEDED = 4,    /* 当前动作状态 */
    SYSTEM_STATUS_ACTION_STATE_CANCELED = 5,    /* 当前动作状态 */
    SYSTEM_STATUS_ACTION_STATE_ABORTED = 6,    /* 当前动作状态 */
    SYSTEM_STATUS_ACTION_STATE_REJECTED = 7    /* 当前动作状态 */
} SystemStatusActionState_e;

#define SYSTEM_STATUS_ACTION_STATE_OFFSET          26U
#define SYSTEM_STATUS_ACTION_STATE_WIDTH           3U
#define SYSTEM_STATUS_ACTION_STATE_SYNC_DIRECTION  SYSTEM_STATUS_DIR_MCU_TO_PC
#define SYSTEM_STATUS_ACTION_STATE_APPLY_MODE      SYSTEM_STATUS_APPLY_PASSIVE


#define SYSTEM_STATUS_ACTION_TICKET_OFFSET          29U
#define SYSTEM_STATUS_ACTION_TICKET_WIDTH           2U
#define SYSTEM_STATUS_ACTION_TICKET_SYNC_DIRECTION  SYSTEM_STATUS_DIR_MCU_TO_PC
#define SYSTEM_STATUS_ACTION_TICKET_APPLY_MODE      SYSTEM_STATUS_APPLY_PASSIVE

typedef enum
{
    SYSTEM_STATUS_ACTION_RESULT_NONE = 0,    /* 动作结果 */
    SYSTEM_STATUS_ACTION_RESULT_OK = 1,    /* 动作结果 */
    SYSTEM_STATUS_ACTION_RESULT_FAIL = 2,    /* 动作结果 */
    SYSTEM_STATUS_ACTION_RESULT_TIMEOUT = 3    /* 动作结果 */
} SystemStatusActionResult_e;

#define SYSTEM_STATUS_ACTION_RESULT_OFFSET          32U
#define SYSTEM_STATUS_ACTION_RESULT_WIDTH           2U
#define SYSTEM_STATUS_ACTION_RESULT_SYNC_DIRECTION  SYSTEM_STATUS_DIR_MCU_TO_PC
#define SYSTEM_STATUS_ACTION_RESULT_APPLY_MODE      SYSTEM_STATUS_APPLY_PASSIVE


#define SYSTEM_STATUS_ACTION_PROGRESS_OFFSET          34U
#define SYSTEM_STATUS_ACTION_PROGRESS_WIDTH           6U
#define SYSTEM_STATUS_ACTION_PROGRESS_SYNC_DIRECTION  SYSTEM_STATUS_DIR_MCU_TO_PC
#define SYSTEM_STATUS_ACTION_PROGRESS_APPLY_MODE      SYSTEM_STATUS_APPLY_PASSIVE

/******************************* SYSTEM_CMD 元数据 ****************************/

#define SYSTEM_CMD_NUM_BYTES              3U
#define SYSTEM_CMD_DIR_MCU_TO_PC          0U
#define SYSTEM_CMD_DIR_PC_TO_MCU          1U
#define SYSTEM_CMD_DIR_BIDIRECTIONAL      2U
#define SYSTEM_CMD_APPLY_AUTHORITATIVE    0U
#define SYSTEM_CMD_APPLY_PASSIVE          1U

typedef enum
{
    SYSTEM_CMD_SERVICE_ID_NONE = 0,    /* 服务标识 */
    SYSTEM_CMD_SERVICE_ID_SET_CTRL_MODE = 1,    /* 服务标识 */
    SYSTEM_CMD_SERVICE_ID_SET_HEADING_MODE = 2,    /* 服务标识 */
    SYSTEM_CMD_SERVICE_ID_SET_VELOCITY_FRAME = 3    /* 服务标识 */
} SystemCmdServiceId_e;

#define SYSTEM_CMD_SERVICE_ID_OFFSET          0U
#define SYSTEM_CMD_SERVICE_ID_WIDTH           2U
#define SYSTEM_CMD_SERVICE_ID_SYNC_DIRECTION  SYSTEM_CMD_DIR_PC_TO_MCU
#define SYSTEM_CMD_SERVICE_ID_APPLY_MODE      SYSTEM_CMD_APPLY_PASSIVE


#define SYSTEM_CMD_SERVICE_ARG_OFFSET          2U
#define SYSTEM_CMD_SERVICE_ARG_WIDTH           2U
#define SYSTEM_CMD_SERVICE_ARG_SYNC_DIRECTION  SYSTEM_CMD_DIR_PC_TO_MCU
#define SYSTEM_CMD_SERVICE_ARG_APPLY_MODE      SYSTEM_CMD_APPLY_PASSIVE


#define SYSTEM_CMD_SERVICE_TICKET_OFFSET          4U
#define SYSTEM_CMD_SERVICE_TICKET_WIDTH           2U
#define SYSTEM_CMD_SERVICE_TICKET_SYNC_DIRECTION  SYSTEM_CMD_DIR_PC_TO_MCU
#define SYSTEM_CMD_SERVICE_TICKET_APPLY_MODE      SYSTEM_CMD_APPLY_PASSIVE

typedef enum
{
    SYSTEM_CMD_ACTION_ID_NONE = 0,    /* 动作标识 */
    SYSTEM_CMD_ACTION_ID_STEP_TRANSITION = 1,    /* 动作标识 */
    SYSTEM_CMD_ACTION_ID_ACQUIRE_KFS = 2,    /* 动作标识 */
    SYSTEM_CMD_ACTION_ID_PLACE_KFS = 3    /* 动作标识 */
} SystemCmdActionId_e;

#define SYSTEM_CMD_ACTION_ID_OFFSET          8U
#define SYSTEM_CMD_ACTION_ID_WIDTH           2U
#define SYSTEM_CMD_ACTION_ID_SYNC_DIRECTION  SYSTEM_CMD_DIR_PC_TO_MCU
#define SYSTEM_CMD_ACTION_ID_APPLY_MODE      SYSTEM_CMD_APPLY_PASSIVE

typedef enum
{
    SYSTEM_CMD_ACTION_CMD_START = 0,    /* 动作命令 */
    SYSTEM_CMD_ACTION_CMD_CANCEL = 1,    /* 动作命令 */
    SYSTEM_CMD_ACTION_CMD_QUERY = 2,    /* 动作命令 */
    SYSTEM_CMD_ACTION_CMD_RESERVED = 3    /* 动作命令 */
} SystemCmdActionCmd_e;

#define SYSTEM_CMD_ACTION_CMD_OFFSET          10U
#define SYSTEM_CMD_ACTION_CMD_WIDTH           2U
#define SYSTEM_CMD_ACTION_CMD_SYNC_DIRECTION  SYSTEM_CMD_DIR_PC_TO_MCU
#define SYSTEM_CMD_ACTION_CMD_APPLY_MODE      SYSTEM_CMD_APPLY_PASSIVE


#define SYSTEM_CMD_ACTION_TICKET_OFFSET          12U
#define SYSTEM_CMD_ACTION_TICKET_WIDTH           2U
#define SYSTEM_CMD_ACTION_TICKET_SYNC_DIRECTION  SYSTEM_CMD_DIR_PC_TO_MCU
#define SYSTEM_CMD_ACTION_TICKET_APPLY_MODE      SYSTEM_CMD_APPLY_PASSIVE


#define SYSTEM_CMD_ACTION_PARAM_OFFSET          16U
#define SYSTEM_CMD_ACTION_PARAM_WIDTH           8U
#define SYSTEM_CMD_ACTION_PARAM_SYNC_DIRECTION  SYSTEM_CMD_DIR_PC_TO_MCU
#define SYSTEM_CMD_ACTION_PARAM_APPLY_MODE      SYSTEM_CMD_APPLY_PASSIVE


/******************************* 数据结构定义 ***********************************/

#pragma pack(1) /* 1字节对齐 */

/* PID: 0x01 底盘控制指令 (8字节) */
typedef struct
{
    int16_t speed_mps; /* 速度大小，单位: m/s * 1000 */
    int16_t direction_cdeg; /* 速度方向，单位: cdeg */
    int16_t yaw_rate_radps; /* 旋转速度，单位: rad/s * 1000 */
    int16_t heading_cdeg; /* 目标朝向，单位: cdeg；在 TARGET_HEADING/FOLLOW_TARGET 模式下使用 */
} chassisCtrl_t;

/* PID: 0x02 底盘运动状态反馈 (16字节) */
typedef struct
{
    float vx_mps; /* X方向速度，单位: m/s */
    float vy_mps; /* Y方向速度，单位: m/s */
    float odom_x_mm; /* 里程计X坐标，单位: mm */
    float odom_y_mm; /* 里程计Y坐标，单位: mm */
} chassisFeedback_t;

/* PID: 0x03 电机控制指令/反馈 (13字节) */
typedef struct
{
    float speed_radps; /* 电机速度，单位: rad/s */
    float position_rad; /* 电机位置，单位: rad */
    float torque_nm; /* 电机力矩，单位: Nm */
    uint8_t motor_num; /* 电机编号 */
} motorData_t;

/* PID: 0x04 IMU欧拉角原始数据（deg） (12字节) */
typedef struct
{
    float roll; /* 翻滚角，单位: deg */
    float pitch; /* 俯仰角，单位: deg */
    float yaw; /* 偏航角，单位: deg */
} imuEuler_t;

/* PID: 0x05 IMU四元数数据 (16字节) */
typedef struct
{
    float q0; /* 四元数w */
    float q1; /* 四元数x */
    float q2; /* 四元数y */
    float q3; /* 四元数z */
} imuQuaternion_t;

/* PID: 0x06 机器人开关量 (2字节) */
typedef struct
{
    uint16_t switch_mask; /* 开关掩码，bit0-bit15分别对应16个开关 */
} robotSwitch_t;

/* PID: 0x07 系统状态反馈/同步 (5字节) */
typedef struct
{
    uint8_t status_bytes[SYSTEM_STATUS_NUM_BYTES]; /* 控制面原始字节数组 */
} systemStatus_t;

/* PID: 0x09 系统控制命令 (3字节) */
typedef struct
{
    uint8_t cmd_bytes[SYSTEM_CMD_NUM_BYTES]; /* 控制面原始字节数组 */
} systemCmd_t;


#pragma pack()

/******************************** PID注册表定义 ************************************/

typedef void (*PID_Callback_t)(void* data);

typedef struct {
    uint8_t target_mid;       /* 目标设备ID */
    uint8_t data_len;         /* 数据长度(字节) */
    PID_Callback_t callback;  /* 回调函数指针 */
    void* data_ptr;           /* 结构体数据指针 */
} PID_Entry_t;

extern PID_Entry_t pid_registry[256];

/******************************** 全局数据结构体实例 ************************************/

extern chassisCtrl_t g_chassis_ctrl;
extern chassisFeedback_t g_chassis_feedback;
extern motorData_t g_motor_data;
extern imuEuler_t g_imu_euler;
extern imuQuaternion_t g_imu_quaternion;
extern robotSwitch_t g_robot_switch;
extern systemStatus_t g_system_status;
extern systemCmd_t g_system_cmd;

/******************************** PID注册表函数 ************************************/

void PID_Registry_Init(void);
void PID_RegisterCallback(uint8_t pid, PID_Callback_t callback);

/******************************** 序列化函数 ************************************/

uint16_t chassis_ctrl_serialize(const chassisCtrl_t* data, uint8_t* buf);

uint16_t chassis_feedback_serialize(const chassisFeedback_t* data, uint8_t* buf);

uint16_t motor_data_serialize(const motorData_t* data, uint8_t* buf);

uint16_t imu_euler_serialize(const imuEuler_t* data, uint8_t* buf);

uint16_t imu_quaternion_serialize(const imuQuaternion_t* data, uint8_t* buf);

uint16_t robot_switch_serialize(const robotSwitch_t* data, uint8_t* buf);

uint16_t system_status_serialize(const systemStatus_t* data, uint8_t* buf);

uint16_t system_cmd_serialize(const systemCmd_t* data, uint8_t* buf);


/******************************** 字节序说明 ************************************/

/* 协议统一使用小端序，STM32和PC均为小端序机器，无需转换 */

#endif /* __DATA_DEF_H */

/******************************** 文件结束 ************************************/
