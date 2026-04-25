/**
 ******************************************************************************
 * @file	 controller.h
 * @author  Wang Hongxi
 * @version V1.1.3
 * @date    2021/7/3
 * @brief
 ******************************************************************************
 * @attention
 *
 ******************************************************************************
 */
#ifndef _CONTROLLER_H
#define _CONTROLLER_H

#include "main.h"
#include "stdint.h"
#include <string.h>  /* for memcpy, memset */
#include "stdlib.h"
#include "bsp_dwt.h"
#include "arm_math.h"
#include <math.h>

#ifndef abs
#define abs(x) ((x > 0) ? x : -x)
#endif

// PID 优化环节使能标志位,通过位与可以判断启用的优化环节;也可以改成位域的形式
/**
 * @brief PID优化算法使能标志位枚举
 * @details
 * 该枚举使用位标志 的方式定义了各种PID改进算法。
 * 每个标志代表一个独立的优化功能，其值为2的幂，确保它们之间不会相互干扰。
 *
 * **使用方法:**
 * 1. **组合使能**: 使用按位或 `|` 操作符来同时启用多个改进算法。
 *    @code{.c}
 *    // 示例：同时使能积分限幅、微分先行和微分滤波
 *    PID_Init_Config_s my_pid_config;
 *    my_pid_config.Improve = PID_Integral_Limit | PID_Derivative_On_Measurement | PID_DerivativeFilter;
 *    @endcode
 *
 * 2. **状态检查**: 使用按位与 `&` 操作符来判断某个特定的改进算法是否被启用。
 *    @code{.c}
 *    // 示例：在PID计算中检查是否需要执行积分限幅
 *    if (my_pid_config.Improve & PID_Integral_Limit) {
 *        // 执行积分限幅逻辑
 *        ...
 *    }
 *    @endcode
 *
 * **关于位域:**
 * 注释中提到“也可以改成位域的形式”。位域可以节省内存，但在这种需要灵活组合多个标志的场景下，
 * 位标志是更常用、更灵活且更具可移植性的做法。
 */
typedef enum
{
    PID_IMPROVE_NONE = 0b00000000, // 0000 0000
    PID_Integral_Limit = 0b00000001, // 0000 0001
    PID_Derivative_On_Measurement = 0b00000010, // 0000 0010
    PID_Trapezoid_Intergral = 0b00000100, // 0000 0100
    PID_Proportional_On_Measurement = 0b00001000, // 0000 1000
    PID_OutputFilter = 0b00010000, // 0001 0000
    PID_ChangingIntegrationRate = 0b00100000, // 0010 0000
    PID_DerivativeFilter = 0b01000000, // 0100 0000
    PID_ErrorHandle = 0b10000000, // 1000 0000
} PID_Improvement_e;

/* PID 报错类型枚举*/
typedef enum errorType_e
{
    PID_ERROR_NONE = 0x00U,
    PID_MOTOR_BLOCKED_ERROR = 0x01U
} ErrorType_e;

typedef struct
{
    uint64_t ERRORCount;
    ErrorType_e ERRORType;
} PID_ErrorHandler_t;

/* PID结构体 */
typedef struct
{
    //---------------------------------- init config block
    // config parameter
    float Kp;
    float Ki;
    float Kd;
    float MaxOut;
    float DeadBand;

    // improve parameter
    PID_Improvement_e Improve;
    float IntegralLimit; // 积分限幅
    float CoefA; // 变速积分 For Changing Integral
    float CoefB; // 变速积分 ITerm = Err*((A-abs(err)+B)/A)  when B<|err|<A+B
    float Output_LPF_RC; // 输出滤波器 RC = 1/omegac
    float Derivative_LPF_RC; // 微分滤波器系数

    //-----------------------------------
    // for calculating
    float Measure;
    float Last_Measure;
    float Err;
    float Last_Err;
    float Last_ITerm;

    float Pout;
    float Iout;
    float Dout;
    float ITerm;

    float Output;
    float Last_Output;
    float Last_Dout;

    float Ref;

    uint32_t DWT_CNT;
    float dt;

    PID_ErrorHandler_t ERRORHandler;
} PIDInstance;

/* 用于PID初始化的结构体*/
typedef struct // config parameter
{
    // basic parameter
    float Kp;
    float Ki;
    float Kd;
    float MaxOut; // 输出限幅
    float DeadBand; // 死区

    // improve parameter
    PID_Improvement_e Improve;
    float IntegralLimit; // 积分限幅
    float CoefA; // AB为变速积分参数,变速积分实际上就引入了积分分离
    float CoefB; // ITerm = Err*((A-abs(err)+B)/A)  when B<|err|<A+B
    float Output_LPF_RC; // RC = 1/omegac
    float Derivative_LPF_RC;
} PID_Init_Config_s;

/**
 * @brief 初始化PID实例
 * @todo 待修改为统一的PIDRegister风格
 * @param pid    PID实例指针
 * @param config PID初始化配置
 */
void PIDInit(PIDInstance* pid, PID_Init_Config_s* config);

/**
 * @brief 计算PID输出
 *
 * @param pid     PID实例指针
 * @param measure 反馈值
 * @param ref     设定值
 * @return float  PID计算输出
 */
float PIDCalculate(PIDInstance* pid, float measure, float ref);

#endif
