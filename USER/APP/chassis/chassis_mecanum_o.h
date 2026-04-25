/*******************************************************************************

                      版权所有 (C), 2025-2026, NCU_Roboteam

*******************************************************************************
  文 件 名: chassis_mecanum_o.h
  版 本 号: V20260409.1
  作    者: Xuan
  生成日期: 2026-04-09
  功能描述: O 型麦轮底盘专用接口
  补    充: 收口 3508 电机初始化、反馈采样、正逆运动学与车体里程计

*******************************************************************************/

#ifndef CHASSIS_MECANUM_O_H
#define CHASSIS_MECANUM_O_H

/********************************包含头文件************************************/
#include "chassis.h"

/********************************类型定义**************************************/
typedef struct
{
    float right_front_wheel;
    float right_rear_wheel;
    float left_front_wheel;
    float left_rear_wheel;
} ChassisModelMecanumOWheels_t;

/********************************接口声明**************************************/
/**
 * @brief   初始化 O 型麦轮底盘的几何参数与轮组状态
 * @param   无
 * @retval  无
 */
void ChassisMecanumOInit(void);
/**
 * @brief   注册 O 型麦轮使用的四个 3508 驱动电机
 * @param   can_handle: CAN 句柄指针
 * @retval  无
 */
void ChassisMecanumORegisterMotors(void* can_handle);
/**
 * @brief   统一设置 O 型麦轮驱动电机使能状态
 * @param   enable: 使能标志，非零表示使能
 * @retval  无
 */
void ChassisMecanumOSetEnable(uint8_t enable);
/**
 * @brief   下发零速度并停止当前 O 型麦轮驱动输出
 * @param   无
 * @retval  无
 */
void ChassisMecanumOStop(void);
/**
 * @brief   更新 O 型麦轮电机反馈到轮组状态
 * @param   无
 * @retval  无
 */
void ChassisMecanumOUpdateFeedback(void);
/**
 * @brief   使用麦轮正解更新车体坐标系里程计
 * @param   body_odom: 车体里程计输出指针
 * @retval  无
 */
void ChassisMecanumOUpdateBodyOdom(ChassisBodyOdom_t* body_odom);
/**
 * @brief   使用麦轮逆解计算并下发四个驱动轮目标
 * @param   vx_mps: 车体坐标系 x 向速度指令
 * @param   vy_mps: 车体坐标系 y 向速度指令
 * @param   yaw_rate_degps: 偏航角速度指令，单位为度每秒
 * @retval  无
 */
void ChassisMecanumOSetTarget(float vx_mps, float vy_mps, float yaw_rate_degps);
/**
 * @brief   查询是否存在任意在线的 O 型麦轮驱动电机
 * @param   无
 * @retval  存在在线电机返回 1，否则返回 0
 */
uint8_t ChassisMecanumOAnyMotorOnline(void);
/**
 * @brief   查询当前已注册的 O 型麦轮驱动电机是否全部在线
 * @param   无
 * @retval  全部在线返回 1，否则返回 0
 */
uint8_t ChassisMecanumOAllMotorsOnline(void);

/**
 * @brief   将轮组线速度换算为轮组目标转速
 * @param   wheel_linear_mps: 轮组线速度，单位为米每秒
 * @retval  对应轮组目标转速，单位为转每分钟
 */
float ChassisModelMecanumOWheelLinearSpeedToMotorRpm(float wheel_linear_mps);
/**
 * @brief   O 型麦轮正运动学解算
 * @param   v_fl: 左前轮线速度或位移增量
 * @param   v_fr: 右前轮线速度或位移增量
 * @param   v_rl: 左后轮线速度或位移增量
 * @param   v_rr: 右后轮线速度或位移增量
 * @param   out_vx: 车体坐标系 x 向输出指针
 * @param   out_vy: 车体坐标系 y 向输出指针
 * @retval  无
 */
void ChassisModelMecanumOForwardKinematics(float v_fl,
                                           float v_fr,
                                           float v_rl,
                                           float v_rr,
                                           float* out_vx,
                                           float* out_vy);
/**
 * @brief   O 型麦轮逆运动学解算
 * @param   vx: 车体坐标系 x 向速度指令
 * @param   vy: 车体坐标系 y 向速度指令
 * @param   yaw_rate_degps: 偏航角速度指令，单位为度每秒
 * @param   out_wheel: 四轮解算结果输出指针
 * @retval  无
 */
void ChassisModelMecanumOInverseKinematics(float vx,
                                           float vy,
                                           float yaw_rate_degps,
                                           ChassisModelMecanumOWheels_t* out_wheel);

#endif /* CHASSIS_MECANUM_O_H */
