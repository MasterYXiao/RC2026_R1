/**
 * @file dji_motor.h
 * @author neozng
 * @brief DJI智能电机头文件
 * @version 0.2
 * @date 2022-11-01
 *
 * @todo  1. 给不同的电机设置不同的低通滤波器惯性系数而不是统一使用宏
          2. 为M2006和M3508增加开环的零位校准函数,并在初始化时调用(根据用户配置决定是否调用)
 *
 * @copyright Copyright (c) 2022 HNU YueLu EC all rights reserved
 *
 */

#ifndef DJI_MOTOR_H
#define DJI_MOTOR_H

#include "bsp_can.h"
#include "controller.h"
#include "motor_def.h"
#include "stdint.h"
#include "daemon.h"
#include "unit_convert.h"

#define DJI_MOTOR_CNT 12

/* 滤波系数设置为1的时候即关闭滤波 */
#define SPEED_SMOOTH_COEF 0.85f
#define CURRENT_SMOOTH_COEF 0.9f

/* DJI电机CAN反馈信息*/
typedef struct
{
    uint16_t last_ecd;    // 上一次读取的编码器值
    uint16_t ecd;         // 0-8191,刻度总共有8192格
    int16_t speed_rpm;    // 角速度，单位为：转/分钟
    int16_t real_current; // 实际电流原始值
    uint8_t temperature;  // 温度 Celsius
} DJI_Motor_Measure_s;

/**
 * @brief DJI intelligent motor typedef
 */
typedef struct
{
    DJI_Motor_Measure_s measure;            // 原始反馈
    MotorFb_t fb;                           // 统一反馈
    MotorPhyCfg_t phy_cfg;                  // 物理参数配置
    Motor_Control_Setting_s motor_settings; // 电机设置
    Motor_Controller_s motor_controller;    // 电机控制器

    CANInstance* motor_can_instance; // 电机CAN实例
    uint8_t sender_group;
    uint8_t message_num;

    Motor_Type_e motor_type;        // 电机类型
    Motor_Working_Type_e stop_flag; // 启停标志

    DaemonInstance* daemon;
    uint32_t feed_cnt;
    float dt;
    int32_t total_round;

    UnitLpf1_t vel_lpf;
    UnitLpf1_t cur_lpf;
    UnitLpf1_t tor_lpf;
} DJIMotorInstance;

float DJIMotorGetDefaultRatio(Motor_Type_e motor_type);
float DJIMotorGetDefaultCurMaPerRaw(Motor_Type_e motor_type);
float DJIMotorGetDefaultTorNmPerMa(Motor_Type_e motor_type);
void DJIMotorNormalizePhyCfg(Motor_Type_e motor_type, MotorPhyCfg_t *phy_cfg);

DJIMotorInstance *DJIMotorInit(Motor_Init_Config_s *config);
void DJIMotorSetRef(DJIMotorInstance *motor, float ref);
void DJIMotorChangeFeed(DJIMotorInstance *motor, Closeloop_Type_e loop, Feedback_Source_e type);
void DJIMotorControl();
void DJIMotorStop(DJIMotorInstance *motor);
void DJIMotorEnable(DJIMotorInstance *motor);
void DJIMotorOuterLoop(DJIMotorInstance *motor, Closeloop_Type_e outer_loop);
void DJIMotorSetFreq(DJIMotorInstance *motor, Motor_Control_Freq_e freq);

#endif // !DJI_MOTOR_H
