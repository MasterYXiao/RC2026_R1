/*******************************************************************************

                      版权所有 (C), 2025-2026, NCU_Roboteam

*******************************************************************************
  文 件 名: robot_task.h
  版 本 号: V20260408.1
  作    者: Xuan
  生成日期: 2026-04-08
  功能描述: 机器人任务创建与入口定义（FreeRTOS）
  补    充: 仅由 robot.c 包含，负责创建核心控制、通信与传感器发布任务

*******************************************************************************/

/* 注意该文件应只用于任务初始化,只能被robot.c包含 */
#pragma once

// FreeRTOS 基础头文件与任务管理
#include "FreeRTOS.h"
#include "task.h"
#include "main.h"
#include "cmsis_os2.h"

// 机器人核心接口与各模块任务
#include "robot.h"
#include "motor_task.h"
#include "daemon.h"
#include "HT04.h"
#include "buzzer.h"
#include "robot_interface.h"
#include "led.h"
#include "servo_motor.h"
#include "mhall.h"
#include "IMU.h"

// 日志输出接口
#include "bsp_log.h"
#if defined(RSCF_C_PROJECT)
#include "mechanism_motor.h"
#else
#include "chassis.h"
#endif

// /* 姿态解算任务句柄 */
// osThreadId_t insTaskHandle;
/* 机器人核心控制任务句柄 */
osThreadId_t robotTaskHandle;
/* 电机控制任务句柄 */
osThreadId_t motorTaskHandle;
/* 舵机控制任务句柄 */
osThreadId_t servoTaskHandle;
/* 霍尔磁敏计数任务句柄 */
osThreadId_t mhallTaskHandle;
/* 守护与蜂鸣器任务句柄 */
osThreadId_t daemonTaskHandle;
// /* UI/裁判系统通信任务句柄 */
// osThreadId_t uiTaskHandle;
/* 机器人USB通信任务句柄 */
osThreadId_t robotCommRxTaskHandle;
osThreadId_t robotCommTxTaskHandle;
/* Saber IMU topic 发布任务句柄 */
osThreadId_t saberImuTopicTaskHandle;

#if !defined(RSCF_C_PROJECT)
/* 机器人底盘运动控制任务 */
osThreadId_t chassisTaskHandle;
/* 机器人底盘里程计任务 */
osThreadId_t chassisOdomTaskHandle;
#endif

#ifndef RSCF_ENABLE_MCU_LINK_BUZZER_ALARM
#define RSCF_ENABLE_MCU_LINK_BUZZER_ALARM 1
#endif

#ifndef RSCF_MCU_LINK_BUZZER_LEVEL
#define RSCF_MCU_LINK_BUZZER_LEVEL ALARM_LEVEL_ABOVE_MEDIUM
#endif

#ifndef RSCF_MCU_LINK_BUZZER_OCTAVE
#define RSCF_MCU_LINK_BUZZER_OCTAVE OCTAVE_6
#endif

#ifndef RSCF_MCU_LINK_BUZZER_LOUDNESS
#define RSCF_MCU_LINK_BUZZER_LOUDNESS 0.08f
#endif

#if RSCF_ENABLE_MCU_LINK_BUZZER_ALARM
static BuzzzerInstance *s_mcu_link_alarm = NULL;
#endif

/**
 * @brief 初始化 MCU 通信离线蜂鸣器
 */
static void RobotInitMcuLinkAlarm(void)
{
#if RSCF_ENABLE_MCU_LINK_BUZZER_ALARM
    if (s_mcu_link_alarm == NULL)
    {
        Buzzer_config_s buzzer_config = {
            .alarm_level = (AlarmLevel_e)RSCF_MCU_LINK_BUZZER_LEVEL,
            .octave = (octave_e)RSCF_MCU_LINK_BUZZER_OCTAVE,
            .loudness = RSCF_MCU_LINK_BUZZER_LOUDNESS,
        };

        s_mcu_link_alarm = BuzzerRegister(&buzzer_config);
    }
#endif
}

/**
 * @brief 按当前 MCU 通信状态刷新蜂鸣器告警
 */
static void RobotUpdateMcuLinkAlarm(void)
{
#if RSCF_ENABLE_MCU_LINK_BUZZER_ALARM
    if (s_mcu_link_alarm == NULL)
    {
        return;
    }

    AlarmSetStatus(s_mcu_link_alarm, RobotPeerCommIsOnline() ? ALARM_OFF : ALARM_ON);
#endif
}

/**
 * @brief 初始化机器人任务,所有持续运行的任务都在这里初始化
 *
 */
/**
 * @brief 初始化机器人任务,所有持续运行的任务都在这里初始化
 * @note 线程优先级与栈大小依据模块实时性需求配置：
 *       - INS: osPriorityAboveNormal, stack 1024
 *       - MOTOR: osPriorityNormal, stack 256
 *       - DAEMON: osPriorityNormal, stack 128
 *       - ROBOT: osPriorityNormal, stack 1024
 *       - UI: osPriorityNormal, stack 512
 */

/* 底盘里程计任务：500Hz 采样反馈、正解与 map odom 快照发布 */
#if !defined(RSCF_C_PROJECT)
__attribute__((noreturn)) void StartChassisOdomTask(void* argument)
{
    (void)argument;
    LOGBOOTINFO("[FreeRTOS]: ChassisOdomTask Start");
    ChassisOdomTask();
    for (;;)
    {
        osDelay(1000);
    }
}

/* 底盘运动控制任务：运行底盘运动学正解以及逆解，根据指令进行运动 */
__attribute__((noreturn)) void ChassisTask(void* argument)
{
    (void)argument;
    LOGBOOTINFO("[FreeRTOS]: ChassisTask Start");

    TickType_t lastWakeTime = xTaskGetTickCount();

    for (;;)
    {
        Chassis();

        vTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(5));
    }
}
#endif


/** 电机控制任务体：性能监测并保持周期执行 */
__attribute__((noreturn)) void StartMOTORTASK(void* argument)
{
    static float motor_dt;
    static float motor_start;
    TickType_t lastWakeTime = xTaskGetTickCount();
    (void)argument;
    LOGBOOTINFO("[freeRTOS] MOTOR Task Start");
    for (;;)
    {
        // 起始时间，用于性能监测
        motor_start = DWT_GetTimeline_ms();
        // 电机控制逻辑
        MotorControlTask();
        // 计算任务耗时
        motor_dt = DWT_GetTimeline_ms() - motor_start;
        if (motor_dt > 1)
            LOGERROR("[freeRTOS] MOTOR Task is being DELAY! dt = [%f]", &motor_dt);
        // 固定周期调度，避免任务执行时间累积到 1ms 基准周期里。
        vTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(1));
    }
}

/** 舵机控制任务体：10ms 周期、按步长渐进到目标角度 */
__attribute__((noreturn)) void StartSERVOTASK(void* argument)
{
    TickType_t lastWakeTime = xTaskGetTickCount();
    (void)argument;
    LOGBOOTINFO("[freeRTOS] SERVO Task Start");
    for (;;)
    {
        ServoControlTask();
        vTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(SERVO_PWM_CONTROL_TASK_PERIOD_MS));
    }
}

/** 守护与蜂鸣器任务体：100Hz，健康监测与提示音控制 */
__attribute__((noreturn)) void StartMHALLTASK(void* argument)
{
    TickType_t lastWakeTime = xTaskGetTickCount();
    (void)argument;
    LOGBOOTINFO("[freeRTOS] MHALL Task Start");
    for (;;)
    {
        MHallTask();
        vTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(MHALL_TASK_PERIOD_MS));
    }
}

/** 守护与蜂鸣器任务体：100Hz，健康监测与提示音控制 */
__attribute__((noreturn)) void StartDAEMONTASK(void* argument)
{
    static float daemon_dt;
    static float daemon_start;
    (void)argument;
#if RSCF_ENABLE_MCU_LINK_BUZZER_ALARM
    // 蜂鸣器初始化
    BuzzerInit();
#endif
    RobotInitMcuLinkAlarm();
    LOGBOOTINFO("[freeRTOS] Daemon Task Start");
    for (;;)
    {
        // 100Hz
        // 起始时间，用于性能监测
        daemon_start = DWT_GetTimeline_ms();
        /* 上报守护任务心跳 */
        LedStatusBeat(LED_STATUS_DAEMON);
        // 系统守护（看门狗/心跳等）
        DaemonTask();
        /* 依据真实反馈状态更新电机/底盘/通信状态灯 */
#if defined(RSCF_C_PROJECT)
        LedStatusSetHealthy(LED_STATUS_MOTOR, MechanismMotorAnyOnline());
        LedStatusSetHealthy(LED_STATUS_CHASSIS, 0U);
#else
        LedStatusSetHealthy(LED_STATUS_MOTOR, ChassisAnyMotorOnline());
        LedStatusSetHealthy(LED_STATUS_CHASSIS, ChassisAllMotorsOnline());
#endif
        LedStatusSetHealthy(LED_STATUS_COMM, RobotIsConnected());
        RobotUpdateMcuLinkAlarm();
#if RSCF_ENABLE_MCU_LINK_BUZZER_ALARM
        // 蜂鸣器任务
        BuzzerTask();
#endif
        /* 统一刷新所有状态灯 */
        LedStatusRefresh10ms();
        // 计算任务耗时
        daemon_dt = DWT_GetTimeline_ms() - daemon_start;
        if (daemon_dt > 10)
            LOGERROR("[freeRTOS] Daemon Task is being DELAY! dt = [%f]", &daemon_dt);
        // 周期延时10ms（100Hz）
        osDelay(10);
    }
}

/** 机器人核心控制任务体：200–500Hz，根据需要可提升到1kHz */
__attribute__((noreturn)) void StartROBOTTASK(void* argument)
{
    static float robot_dt;
    static float robot_start;
    TickType_t lastWakeTime = xTaskGetTickCount();
    (void)argument;
    LOGBOOTINFO("[freeRTOS] ROBOT core Task Start");
    // 200Hz-500Hz,若有额外的控制任务如平衡步兵可能需要提升至1kHz
    for (;;)
    {
        // 起始时间，用于性能监测
        robot_start = DWT_GetTimeline_ms();
        /* 上报机器人核心任务心跳 */
        LedStatusBeat(LED_STATUS_ROBOT);
        // 核心控制逻辑（CMD/云台/射击/底盘）
        RobotTask();
        // 计算任务耗时
        robot_dt = DWT_GetTimeline_ms() - robot_start;
        if (robot_dt > 5)
            LOGERROR("[freeRTOS] ROBOT core Task is being DELAY! dt = [%f]", &robot_dt);
        /* 固定 200Hz 周期推进机器人核心控制与 action 状态机。 */
        vTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(5));
    }
}

/** 机器人通信接收任务体：仅负责收包、解析与回调分发 */
__attribute__((noreturn)) void StartRobotCommRxTask(void* argument)
{
    static float robotComm_dt;
    static float robotComm_start;

    (void)argument;
    LOGBOOTINFO("[freeRTOS] ROBOT comm RX Task Start");
    for (;;)
    {
        if (xCommDataAvailableSemaphore != NULL)
        {
            if (xSemaphoreTake(xCommDataAvailableSemaphore, pdMS_TO_TICKS(5)) == pdTRUE)
            {
                while (xSemaphoreTake(xCommDataAvailableSemaphore, 0) == pdTRUE)
                {
                }
            }
        }
        else
        {
            osDelay(5);
            continue;
        }

        robotComm_start = DWT_GetTimeline_ms();
        RobotInterfaceProcessRx();

        if ((RobotIsConnected() != false) && (RobotRxOverflowed() == false))
        {
            LedStatusMarkActivity(LED_STATUS_COMM, 250U);
        }

        robotComm_dt = DWT_GetTimeline_ms() - robotComm_start;

        if (robotComm_dt > 5)
        {
            //LOGINFO("[freeRTOS] dt = [%f]", &robotComm_dt);
        }
    }
}

/** 机器人通信发送任务体：按配置周期发送，并响应事件型补发 */
__attribute__((noreturn)) void StartRobotCommTxTask(void* argument)
{
    static float robotComm_dt;
    static float robotComm_start;
    const TickType_t txPeriodTicks = pdMS_TO_TICKS(ROBOT_COMM_TX_TASK_PERIOD_MS);
    TickType_t nextReleaseTick = xTaskGetTickCount();

    (void)argument;
    RobotInterfaceBindTxTask(xTaskGetCurrentTaskHandle());
    LOGBOOTINFO("[freeRTOS] ROBOT comm TX Task Start (%lu ms Periodic)", (unsigned long)ROBOT_COMM_TX_TASK_PERIOD_MS);

    for (;;)
    {
        uint32_t txEvents = 0U;

        robotComm_start = DWT_GetTimeline_ms();
        RobotInterfaceProcessTxPeriodic();
        robotComm_dt = DWT_GetTimeline_ms() - robotComm_start;

        if (robotComm_dt > 5)
        {
            //LOGINFO("[freeRTOS] dt = [%f]", &robotComm_dt);
        }

        nextReleaseTick += txPeriodTicks;

        for (;;)
        {
            TickType_t nowTick = xTaskGetTickCount();
            TickType_t waitTicks = 0U;

            if (nextReleaseTick > nowTick)
            {
                waitTicks = nextReleaseTick - nowTick;
            }
            else
            {
                break;
            }

            if (xTaskNotifyWait(0U, 0xFFFFFFFFUL, &txEvents, waitTicks) != pdTRUE)
            {
                break;
            }

            robotComm_start = DWT_GetTimeline_ms();
            RobotInterfaceProcessTxEvent(txEvents);
            robotComm_dt = DWT_GetTimeline_ms() - robotComm_start;

            if (robotComm_dt > 5)
            {
                //LOGINFO("[freeRTOS] dt = [%f]", &robotComm_dt);
            }
        }
    }
}

/** Saber IMU topic 发布任务体：事件驱动，把最新姿态数据发布到 message_center */
__attribute__((noreturn)) void StartSaberImuTopicTask(void* argument)
{
    (void)argument;
    LOGBOOTINFO("[freeRTOS] Saber IMU Topic Task Start");
    SaberPublishTask(NULL);
    for (;;)
    {
        osDelay(1000);
    }
}


void OSTaskInit(void)
{
    // 电机控制任务
    motorTaskHandle = osThreadNew(StartMOTORTASK, NULL, &(osThreadAttr_t){
                                      .name = "motortask",
                                      .priority = osPriorityNormal,
                                      .stack_size = 256 * 4 // 单位 byte，v2 里直接给字节数
                                  });

    servoTaskHandle = osThreadNew(StartSERVOTASK, NULL, &(osThreadAttr_t){
                                      .name = "servotask",
                                      .priority = osPriorityNormal,
                                      .stack_size = 256 * 4
                                  });

    mhallTaskHandle = osThreadNew(StartMHALLTASK, NULL, &(osThreadAttr_t){
                                      .name = "mhalltask",
                                      .priority = osPriorityNormal,
                                      .stack_size = 256 * 4
                                  });

    // 守护任务
    daemonTaskHandle = osThreadNew(StartDAEMONTASK, NULL, &(osThreadAttr_t){
                                       .name = "daemontask",
                                       .priority = osPriorityNormal,
                                       .stack_size = 128 * 4
                                   });

    // 机器人核心任务
    robotTaskHandle = osThreadNew(StartROBOTTASK, NULL, &(osThreadAttr_t){
                                      .name = "robottask",
                                      .priority = osPriorityNormal,
                                      .stack_size = 1024 * 4
                                  });

    // USB通信接收任务
    robotCommRxTaskHandle = osThreadNew(StartRobotCommRxTask, NULL, &(osThreadAttr_t){
                                            .name = "robotcommrx",
                                            .priority = osPriorityNormal,
                                            .stack_size = 512 * 4
                                        });

    // USB通信发送任务
    robotCommTxTaskHandle = osThreadNew(StartRobotCommTxTask, NULL, &(osThreadAttr_t){
                                            .name = "robotcommtx",
                                            .priority = osPriorityNormal,
                                            .stack_size = 512 * 4
                                        });

#if !defined(RSCF_C_PROJECT)
    saberImuTopicTaskHandle = osThreadNew(StartSaberImuTopicTask, NULL, &(osThreadAttr_t){
                                              .name = "saberimutopic",
                                              .priority = osPriorityNormal,
                                              .stack_size = 256 * 4
                                          });
    if (saberImuTopicTaskHandle == NULL)
    {
        LOGERROR("[freeRTOS] SaberImuTopicTask create failed");
    }
#endif

#if !defined(RSCF_C_PROJECT)
    chassisOdomTaskHandle = osThreadNew(StartChassisOdomTask, NULL, &(osThreadAttr_t){
                                            .name = "chassisodomtask",
                                            .priority = osPriorityAboveNormal,
                                            .stack_size = 256 * 4
                                        });
    if (chassisOdomTaskHandle == NULL)
    {
        LOGERROR("[freeRTOS] ChassisOdomTask create failed");
    }

    chassisTaskHandle = osThreadNew(ChassisTask,NULL, &(osThreadAttr_t){
                                        .name = "chassistask",
                                        .priority = osPriorityNormal,
                                        .stack_size = 256 * 4
                                    });
    if (chassisTaskHandle == NULL)
    {
        LOGERROR("[freeRTOS] ChassisTask create failed");
    }
#endif

    /* 其他初始化 ... */
    // 高速电机控制初始化（若未注册HT电机则不会执行）
    HTMotorControlInit(); // 没有注册HT电机则不会执行
}
