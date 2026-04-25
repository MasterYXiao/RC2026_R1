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
#define PID_MOTOR_DATA        0x03    /* 电机控制指令/反馈 */
#define PID_ROBOT_SWITCH        0x06    /* 机器人开关量 */


/******************************* 数据结构定义 ***********************************/

#pragma pack(1) /* 1字节对齐 */

/* PID: 0x03 电机控制指令/反馈 (13字节) */
typedef struct
{
    float speed_radps; /* 电机速度，单位: rad/s */
    float position_rad; /* 电机位置，单位: rad */
    float torque_nm; /* 电机力矩，单位: Nm */
    uint8_t motor_num; /* 电机编号 */
} motorData_t;

/* PID: 0x06 机器人开关量 (2字节) */
typedef struct
{
    uint16_t switch_mask; /* 开关掩码，bit0-bit15分别对应16个开关 */
} robotSwitch_t;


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

extern motorData_t g_motor_data;
extern robotSwitch_t g_robot_switch;

/******************************** PID注册表函数 ************************************/

void PID_Registry_Init(void);
void PID_RegisterCallback(uint8_t pid, PID_Callback_t callback);

/******************************** 序列化函数 ************************************/

uint16_t motor_data_serialize(const motorData_t* data, uint8_t* buf);

uint16_t robot_switch_serialize(const robotSwitch_t* data, uint8_t* buf);


/******************************** 字节序说明 ************************************/

/* 协议统一使用小端序，STM32和PC均为小端序机器，无需转换 */

#endif /* __DATA_DEF_H */

/******************************** 文件结束 ************************************/
