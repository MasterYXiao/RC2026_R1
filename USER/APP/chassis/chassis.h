/*******************************************************************************

                      版权所有 (C), 2025-2026, NCU_Roboteam

*******************************************************************************
  文 件 名: chassis.h
  版 本 号: V20260409.1
  作    者: Xuan
  生成日期: 2026-04-09
  功能描述: 底盘公共结构体与接口
  补    充: 仅保留麦轮底盘控制、轮式里程计与通信更新所需的最小接口

*******************************************************************************/

#ifndef CHASSIS_H
#define CHASSIS_H

/********************************包含头文件************************************/
#include "chassis_def.h"
#include "arm_math.h"
#include "../../Modules/algorithm/pid/PID.h"
#include "../../Modules/imu/IMU.h"
#include "../../Modules/motor/DJImotor/dji_motor.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/********************************类型定义**************************************/
typedef enum
{
    CHASSIS_VELOCITY_FRAME_WORLD = 0U,
    CHASSIS_VELOCITY_FRAME_BODY = 1U,
} ChassisVelocityFrame_e;

typedef enum
{
    CHASSIS_YAW_MODE_HOLD = 0U,
    CHASSIS_YAW_MODE_SPIN = 1U,
    CHASSIS_YAW_MODE_FREE = 2U,
} ChassisYawMode_e;

typedef enum
{
    CHASSIS_CTRL_MODE_RELAX = 0U,
    CHASSIS_CTRL_MODE_MANUAL = 1U,
    CHASSIS_CTRL_MODE_CMD_VEL = 2U,
    CHASSIS_CTRL_MODE_BRAKE_STOP = 3U,
} ChassisCtrlMode_e;

typedef struct
{
    float wheel_perimeter;
    float wheeltrack;
    float wheelbase;
    float Radius;
} MechanicalStructure_t;

typedef struct
{
    float Linear_velocity;
    float Direction_velocity;
    float Linear_velocity_X;
    float Linear_velocity_Y;
    float Linear_position;
    float Linear_position_X;
    float Linear_position_Y;
} Chassis_Feedback_t;

typedef struct
{
    float Linear_velocity;
    float Heading_angle;
    float Move_direction_rad;
    float Linear_velocity_X;
    float Linear_velocity_Y;
    float Angular_velocity;
    float yaw_target;
    float angle;
    float linear_x_mps;
    float linear_y_mps;
    float yaw_rate_degps;
    uint8_t feedback_enable;
    uint8_t velocity_frame;
    uint8_t yaw_mode;
    uint8_t operator_flag;
    uint8_t feedback_flag;
    uint8_t yaw_lock_enable;
    uint8_t heading_mode;
} Chassis_Set_t;

typedef struct __attribute__((packed))
{
    double x;
    double y;
    double z;
    float Vx;
    float Vy;
    float Vz;
    uint8_t On_flag;
} odometer_t;

typedef struct
{
    float PID_Linear_velocity_X;
    float PID_Linear_velocity_Y;
    float PID_Angular_velocity;
    float wheel_rpm[CHASSIS_WHEEL_COUNT];
} Chassis_Output_t;

typedef struct
{
    float Linear_velocity;
    float Linear_velocity_X;
    float Linear_velocity_Y;
    float Linear_position_X;
    float Linear_position_Y;
} FK_t;

typedef struct
{
    float acc_x;
    float acc_y;
    float acc_z;
    float roll;
    float pitch;
    float yaw;
    float GYRO_Z;
} Chassis_IMU_t;

typedef struct
{
    int direction_inv;
    float speed_rpm;
    float speed_mps;
    int32_t encoder_pos_base;
    int32_t encoder_pos;
    int32_t encoder_pos_last;
    int32_t number_of_turns;
    float position_base;
    float position;
    float odometer_m;
    int16_t motor_output;
} Wheel_Group_t;

typedef struct
{
    float vx_mps;
    float vy_mps;
    float wz_radps;
    float delta_x_m;
    float delta_y_m;
    float delta_yaw_rad;
} ChassisBodyOdom_t;

typedef struct
{
    float x_m;
    float y_m;
    float yaw_rad;
    float vx_mps;
    float vy_mps;
    float wz_radps;
} ChassisMapOdom_t;

typedef struct
{
    uint8_t init_flag;
    ChassisCtrlMode_e ctrl_mode;
    MechanicalStructure_t structure;
    float Target_speed;
    Chassis_Set_t Chassis_Set;
    Chassis_Feedback_t Chassis_Feedback;
    FK_t FK;
    Chassis_Output_t Chassis_Output;
    Wheel_Group_t Wheel_Group[CHASSIS_WHEEL_COUNT];
    Chassis_IMU_t IMU;
    void* hub_[CHASSIS_WHEEL_COUNT];
    void* steer_[CHASSIS_WHEEL_COUNT];
} chassis_parameter_struct;

/********************************全局变量**************************************/
extern chassis_parameter_struct chassis_parameter;

/********************************接口声明**************************************/
/**
 * @brief   底盘主控制入口
 * @param   无
 * @retval  无
 */
void Chassis(void);
/**
 * @brief   底盘里程计任务入口
 * @param   无
 * @retval  无
 */
void ChassisOdomTask(void);
/**
 * @brief   周期更新并发送底盘反馈数据
 * @param   无
 * @retval  无
 */
void ChassisCommPublishTick(void);
/**
 * @brief   接收并解析底盘控制指令
 * @param   data: 底盘控制报文指针，可为空
 * @retval  无
 */
void ChassisCtrlCallback(void* data);
/**
 * @brief   处理机器人开关量并切换底盘参考系
 * @param   data: 机器人开关量报文指针，可为空
 * @retval  无
 */
void RobotSwitchCallback(void* data);
/**
 * @brief   更新底盘使用的 IMU 状态镜像
 * @param   无
 * @retval  无
 */
void ChassisUpdateImuStateLegacy(void);
/**
 * @brief   查询是否存在任意在线底盘驱动电机
 * @param   无
 * @retval  存在在线电机返回 1，否则返回 0
 */
uint8_t ChassisAnyMotorOnline(void);
/**
 * @brief   查询当前底盘驱动电机是否全部在线
 * @param   无
 * @retval  全部在线返回 1，否则返回 0
 */
uint8_t ChassisAllMotorsOnline(void);

#ifdef __cplusplus
}
#endif

#endif /* CHASSIS_H */
