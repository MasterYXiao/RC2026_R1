/**
 * @file motor_def.h
 * @author neozng
 * @brief  电机通用的数据结构定义
 * @version beta
 * @date 2022-11-01
 *
 * @copyright Copyright (c) 2022 HNU YueLu EC all rights reserved
 *
 */

#ifndef MOTOR_DEF_H
#define MOTOR_DEF_H

#include "controller.h"
#include "bsp_can.h"
#include "stdint.h"

#define LIMIT_MIN_MAX(x, min, max) (x) = (((x) <= (min)) ? (min) : (((x) >= (max)) ? (max) : (x)))

/**
 * @brief 闭环类型,如果需要多个闭环,则使用或运算
 *        例如需要速度环和电流环: CURRENT_LOOP|SPEED_LOOP
 */
typedef enum
{
    OPEN_LOOP = 0b0000,
    CURRENT_LOOP = 0b0001,
    SPEED_LOOP = 0b0010,
    ANGLE_LOOP = 0b0100,

    // only for checking
    SPEED_AND_CURRENT_LOOP = 0b0011,
    ANGLE_AND_SPEED_LOOP = 0b0110,
    ALL_THREE_LOOP = 0b0111,
} Closeloop_Type_e;

typedef enum
{
    FEEDFORWARD_NONE = 0b00,
    CURRENT_FEEDFORWARD = 0b01,
    SPEED_FEEDFORWARD = 0b10,
    CURRENT_AND_SPEED_FEEDFORWARD = CURRENT_FEEDFORWARD | SPEED_FEEDFORWARD,
} Feedfoward_Type_e;

/* 反馈来源设定,若设为OTHER_FEED则需要指定数据来源指针,详见Motor_Controller_s*/
typedef enum
{
    MOTOR_FEED = 0,
    OTHER_FEED,
} Feedback_Source_e;

/* 电机正反转标志 */
typedef enum
{
    MOTOR_DIRECTION_NORMAL = 0,
    MOTOR_DIRECTION_REVERSE = 1
} Motor_Reverse_Flag_e;

/* 反馈量正反标志 */
typedef enum
{
    FEEDBACK_DIRECTION_NORMAL = 0,
    FEEDBACK_DIRECTION_REVERSE = 1
} Feedback_Reverse_Flag_e;

typedef enum
{
    MOTOR_STOP = 0,
    MOTOR_ENALBED = 1,
} Motor_Working_Type_e;

/**
 * @brief 电机控制发送频率枚举
 *        不同应用场景对响应速度要求不同，通过此枚举设置控制频率
 */
typedef enum
{
    MOTOR_FREQ_1000HZ = 0, // 1ms周期
    MOTOR_FREQ_500HZ = 1,  // 2ms周期
    MOTOR_FREQ_200HZ = 2,  // 5ms周期
    MOTOR_FREQ_100HZ = 3,  // 10ms周期
} Motor_Control_Freq_e;

/* 电机控制设置,包括闭环类型,反转标志和反馈来源 */
typedef struct
{
    Closeloop_Type_e outer_loop_type; // 最外层的闭环,未设置时默认为最高级的闭环
    Closeloop_Type_e close_loop_type; // 使用几个闭环(串级)
    Motor_Reverse_Flag_e motor_reverse_flag; // 是否反转
    Feedback_Reverse_Flag_e feedback_reverse_flag; // 反馈是否反向
    Feedback_Source_e angle_feedback_source; // 角度反馈类型
    Feedback_Source_e speed_feedback_source; // 速度反馈类型
    Feedfoward_Type_e feedforward_flag; // 前馈标志
} Motor_Control_Setting_s;

/* 电机控制器,包括其他来源的反馈数据指针,3环控制器和电机的参考输入*/
typedef struct
{
    float* other_angle_feedback_ptr; // 其他角度反馈来源指针,单位 rad
    float* other_speed_feedback_ptr; // 其他速度反馈来源指针,单位 rad/s
    float* speed_feedforward_ptr;    // 速度前馈指针,单位 mA
    float* current_feedforward_ptr;  // 电流前馈指针,单位 mA

    PIDInstance current_PID;
    PIDInstance speed_PID;
    PIDInstance angle_PID;

    float pid_ref; // 将会作为每个环的输入和输出顺次通过串级闭环

    /* 控制发送频率，默认MOTOR_FREQ_1000HZ */
    Motor_Control_Freq_e control_freq;

    /* 控制值缓存，用于多频率发送时保持上一帧值 */
    int16_t control_cache;
} Motor_Controller_s;

/* 电机类型枚举 */
typedef enum
{
    MOTOR_TYPE_NONE = 0,
    GM6020,
    M3508,
    M2006,
    DM3519,
    DM2325,
    DM4340,
    DM4310,
    DM8009,
    LK9025,
    HT04,
} Motor_Type_e;

/* 统一物理量反馈结构 */
typedef struct
{
    float pos_rad;
    float vel_radps;
    float cur_ma;
    float tor_nm;
    float tmp_c;
} MotorPhy_t;

/* 统一反馈结构: rot 表示转子侧, out 表示输出轴侧 */
typedef struct
{
    MotorPhy_t rot;
    MotorPhy_t out;
    uint8_t has_rot;
    uint8_t has_out;
} MotorFb_t;

/* 电机机械/单位配置 */
typedef struct
{
    float ratio;            // 减速比，输出轴 = 转子 / ratio
    float cur_ma_per_raw;   // 原始电流反馈每个计数对应的 mA
    float cur_mv_per_raw;   // 原始电压反馈每个计数对应的 mV
    float tor_nm_per_ma;    // 输出轴侧力矩常数，单位 Nm/mA
    uint8_t raw_is_out;     // 原始反馈是否已是输出轴量
} MotorPhyCfg_t;

/**
 * @brief 电机控制器初始化结构体,包括三环PID的配置以及两个反馈数据来源指针
 *        如果不需要某个控制环,可以不设置对应的pid config
 *        需要其他数据来源进行反馈闭环,不仅要设置这里的指针还需要在Motor_Control_Setting_s启用其他数据来源标志
 */
typedef struct
{
    float* other_angle_feedback_ptr; // 角度反馈数据指针,单位 rad
    float* other_speed_feedback_ptr; // 速度反馈数据指针,单位 rad/s

    float* speed_feedforward_ptr;   // 速度前馈数据指针,单位 mA
    float* current_feedforward_ptr; // 电流前馈数据指针,单位 mA

    PID_Init_Config_s current_PID;
    PID_Init_Config_s speed_PID;
    PID_Init_Config_s angle_PID;
} Motor_Controller_Init_s;

/* 用于初始化CAN电机的结构体,各类电机通用 */
typedef struct
{
    Motor_Controller_Init_s controller_param_init_config;
    Motor_Control_Setting_s controller_setting_init_config;
    MotorPhyCfg_t phy_cfg;
    Motor_Type_e motor_type;
    CAN_Init_Config_s can_init_config;
} Motor_Init_Config_s;

#endif // !MOTOR_DEF_H
