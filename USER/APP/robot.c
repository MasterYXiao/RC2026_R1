/*******************************************************************************

                      Copyright (C), 2025-2026, NCU_Roboteam

*******************************************************************************
  File Name    : robot.c
  Version      : V20260527.1
  Author       : Codex
  Created Date : 2026-05-27
  Description  : 机器人系统初始化与主任务调度

*******************************************************************************/

#include "bsp_init.h"
#include "bsp_dwt.h"
#include "robot.h"
#include "robot_def.h"
#include "robot_task.h"
#include "robot_interface.h"
#include "cmd/robot_cmd.h"

#if defined(RSCF_C_PROJECT)
#include "dual_dm_motor_ctrl.h"
#include "kfs_cfg.h"
#include "kfs_flow.h"
#include "kfs_place_task.h"
#include "kfs_task.h"
#include "kfs_uart_cmd.h"
#include "mechanism_actuator.h"
#include "mechanism_motor.h"
#endif

#ifndef ROBOT_DEF_PARAM_WARNING
#define ROBOT_DEF_PARAM_WARNING
#pragma message "check if you have configured the parameters in robot_def.h, IF NOT, please refer to the comments AND DO IT, otherwise the robot will have FATAL ERRORS!!!"
#endif

#if defined(ONE_BOARD) || defined(CHASSIS_BOARD)
#include "chassis.h"
#endif

static uint8_t s_robot_inited = 0U;
static uint32_t s_robot_task_start_ms = 0U;
SemaphoreHandle_t xCommDataAvailableSemaphore = NULL;
volatile uint32_t g_robot_init_stage = 0U;

void SemaphoreInit(void)
{
    xCommDataAvailableSemaphore = xSemaphoreCreateBinary();
    if (xCommDataAvailableSemaphore == NULL)
    {
        LOGBOOTERROR("[FATAL] Failed to create communication data semaphore!");
        Error_Handler();
    }

    LOGBOOTINFO("[freeRTOS] Communication data semaphore created successfully.");
}

void RobotInit(void)
{
    g_robot_init_stage = 1U;
    if (s_robot_inited != 0U)
    {
        LOGWARNING("Robot Init already completed, skip re-entry");
        return;
    }

    __disable_irq();
    g_robot_init_stage = 2U;

    LOGINFO("Robot Init Started");

    BSPInit();
    g_robot_init_stage = 3U;
    LOGINFO("BSP Init Completed");

    LedStatusInit();
    g_robot_init_stage = 4U;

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

    //SaberInit();
    LOGINFO("BMI088 Init Completed");

    KfsFlowInit();
    g_robot_init_stage = 9U;
    LOGINFO("KFS Flow Init Completed");

    KfsTaskInit();
    g_robot_init_stage = 10U;
    LOGINFO("KFS Task Init Completed");

    KfsPlaceTaskInit();
    g_robot_init_stage = 11U;
    LOGINFO("KFS Place Task Init Completed");

#if KFS_CTL
    KfsUartCmdInit();
    g_robot_init_stage = 12U;
    LOGINFO("KFS UART Cmd Init Completed");
#endif
#else
    DTOF2510GroupInit();
#endif

    DebugFaultInit();
    g_robot_init_stage = 13U;

#if !defined(RSCF_C_PROJECT) && (defined(ONE_BOARD) || defined(GIMBAL_BOARD) || defined(CHASSIS_BOARD))
    RobotCmdInit();
#endif

#if !defined(RSCF_C_PROJECT) && (defined(ONE_BOARD) || defined(CHASSIS_BOARD))
    Chassis();
#endif

    OSTaskInit();
    g_robot_init_stage = 14U;

    if (!RobotInterfaceInit())
    {
        LOGBOOTERROR("[FATAL] RobotInterfaceInit failed!");
        Error_Handler();
    }
    g_robot_init_stage = 15U;

    LedStatusSetHealthy(LED_STATUS_BOOT, 1U);

    __enable_irq();
    s_robot_inited = 1U;
    g_robot_init_stage = 16U;

    LOGINFO("Robot Init Completed");
}

void RobotTask(void)
{
    if (s_robot_task_start_ms == 0U)
    {
        s_robot_task_start_ms = (uint32_t)DWT_GetTimeline_ms();
    }

#if !defined(RSCF_C_PROJECT) && (defined(ONE_BOARD) || defined(GIMBAL_BOARD) || defined(CHASSIS_BOARD))
    RobotCmdTask();
#endif

#if defined(RSCF_C_PROJECT)
    MechanismMotorControlTick();
    DualDMMotorCtrlTick();

#if KFS_CTL
    KfsUartCmdProcess();
#endif
    KfsTask();
    KfsPlaceTask();
#endif

    DebugFaultTask();
}

/******************************** END OF FILE *********************************/
