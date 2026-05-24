/*******************************************************************************

                      版权所有 (C), 2025-2026, NCU_Roboteam

*******************************************************************************
  文 件 名: robot.c
  版 本 号: V20260408.1
  作    者: Xuan
  生成日期: 2026-04-08
  功能描述: 机器人系统初始化与主任务调度
  补    充: 负责模块初始化、通信任务创建与核心控制主循环

*******************************************************************************/
// 板级支持包初始化
#include "bsp_init.h"
#include "bsp_dwt.h"
// 机器人核心接口定义
#include "robot.h"
// 机器人参数与类型定义
#include "robot_def.h"
// 任务创建与任务入口定义
#include "robot_task.h"
#include "robot_interface.h"
#include "cmd/robot_cmd.h"

#if defined(RSCF_C_PROJECT)
#include "dual_dm_motor_ctrl.h"
#include "mechanism_actuator.h"
#include "kfs_place_task.h"
#include "kfs_task.h"
#include "kfs_uart_cmd.h"
#include "mechanism_motor.h"
#endif

// 编译warning,提醒开发者修改机器人参数
#ifndef ROBOT_DEF_PARAM_WARNING
#define ROBOT_DEF_PARAM_WARNING
#pragma message "check if you have configured the parameters in robot_def.h, IF NOT, please refer to the comments AND DO IT, otherwise the robot will have FATAL ERRORS!!!"
#endif // !ROBOT_DEF_PARAM_WARNING

#if defined(ONE_BOARD) || defined(CHASSIS_BOARD)
#include "chassis.h"
#endif

#if defined(ONE_BOARD) || defined(GIMBAL_BOARD)
// #include "gimbal.h"
// #include "robot_cmd.h"
#endif

/* 机器人初始化防重入标志 */
static uint8_t s_robot_inited = 0U;
static uint32_t s_robot_task_start_ms = 0U;
SemaphoreHandle_t xCommDataAvailableSemaphore = NULL;
volatile uint32_t g_robot_init_stage = 0U;

#define ROBOT_KFS_START_DELAY_MS            2000U

// --- 新增：实现信号量初始化函数 ---
void SemaphoreInit(void)
{
    // @Todo: 统一信号量创建与初始化
    // 创建二进制信号量
    xCommDataAvailableSemaphore = xSemaphoreCreateBinary();

    // 检查是否创建成功
    if (xCommDataAvailableSemaphore == NULL)
    {
        // 创建失败，记录致命错误并停止系统
        LOGBOOTERROR("[FATAL] Failed to create communication data semaphore!");
        Error_Handler();
    }
    LOGBOOTINFO("[freeRTOS] Communication data semaphore created successfully.");
}


void RobotInit()
{
    g_robot_init_stage = 1U;
    if (s_robot_inited != 0U)
    {
        LOGWARNING("Robot Init already completed, skip re-entry");
        return;
    }

    // 关闭中断,防止在初始化过程中发生中断
    // 请不要在初始化过程中使用中断和延时函数！
    // 若必须,则只允许使用DWT_Delay()
    __disable_irq();
    g_robot_init_stage = 2U;

    LOGINFO("Robot Init Started");

    // 板级初始化（时钟/外设/通信等）
    BSPInit();
    g_robot_init_stage = 3U;
    LOGINFO("BSP Init Completed");

    /* 初始化板载 LED 状态灯控制器 */
    LedStatusInit();
    g_robot_init_stage = 4U;

    /* 相关传感器初始化 */
    SemaphoreInit();
    g_robot_init_stage = 5U;
    LOGINFO("Semaphore Init Completed");

#if defined(RSCF_C_PROJECT)
    ActuatorInit();
    g_robot_init_stage = 6U;
    LOGINFO("Mechanism Actuator Init Completed");

    MechanismMotorInit();
    g_robot_init_stage = 7U;
    LedStatusSetHealthy(LED_STATUS_CHASSIS, 0U);
    LOGINFO("Mechanism Motor Init Completed");

    DualDMMotorCtrlInit();
    g_robot_init_stage = 8U;
    LOGINFO("Dual DM Motor Init Completed");
    
    //取KFS任务
    KfsTaskInit();
    g_robot_init_stage = 9U;
    LOGINFO("KFC Task Init Completed");
    KfsPlaceTaskInit();
    g_robot_init_stage = 10U;
    LOGINFO("KFS Place Task Init Completed");
    //与下层通信
    KfsUartCmdInit();
    g_robot_init_stage = 11U;
    LOGINFO("KFS UART Cmd Init Completed");
#endif

#if !defined(RSCF_C_PROJECT)
    DTOF2510GroupInit();
#endif

    DebugFaultInit();
    g_robot_init_stage = 12U;

#if !defined(RSCF_C_PROJECT) && (defined(ONE_BOARD) || defined(GIMBAL_BOARD) || defined(CHASSIS_BOARD))
    /* 控制面命令/状态业务挂接初始化 */
    RobotCmdInit();

    // 命令处理与云台/射击模块初始化
    // GimbalInit();
    // ShootInit();
#endif

#if !defined(RSCF_C_PROJECT) && (defined(ONE_BOARD) || defined(CHASSIS_BOARD))
    // 底盘模块初始化
    Chassis();
#endif

    // 创建基础任务（INS/电机/守护/核心控制/UI）
    OSTaskInit();
    g_robot_init_stage = 13U;

    // 初始化USB通信接口
    if (!RobotInterfaceInit())
    {
        LOGBOOTERROR("[FATAL] RobotInterfaceInit failed!");
        Error_Handler();
    }
    g_robot_init_stage = 14U;

    /* 启动路径全部完成后，点亮启动状态灯 */
    LedStatusSetHealthy(LED_STATUS_BOOT, 1U);

    // 初始化完成，开启中断，进入正常任务调度
    __enable_irq();
    s_robot_inited = 1U;
    g_robot_init_stage = 15U;

    LOGINFO("Robot Init Completed");
}
void RobotTask()
{
    if (s_robot_task_start_ms == 0U)
    {
        s_robot_task_start_ms = (uint32_t)DWT_GetTimeline_ms();
    }

#if !defined(RSCF_C_PROJECT) && (defined(ONE_BOARD) || defined(GIMBAL_BOARD) || defined(CHASSIS_BOARD))
    // 命令处理/云台/射击任务轮询执行
    RobotCmdTask();
    // GimbalTask();
    // ShootTask();
#endif

#if !defined(RSCF_C_PROJECT) && (defined(ONE_BOARD) || defined(CHASSIS_BOARD))
    // ChassisTask();
#endif

#if defined(RSCF_C_PROJECT)
    MechanismMotorControlTick();
    DualDMMotorCtrlTick();


    KfsUartCmdProcess();
    KfsTask();
    KfsPlaceTask();


    //VacuumPumpOn();
    //DualDMMotorCtrlSetSinglePos(DUAL_DM_MOTOR_INDEX_A, 1.0f, 0.2f);

#endif
    //
    DebugFaultTask();
}
