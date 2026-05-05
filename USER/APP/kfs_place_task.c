/*******************************************************************************

                      Copyright (C), 2025-2026, NCU_Roboteam

*******************************************************************************
  File Name    : kfs_place_task.c
  Version      : V20260505.1
  Author       : Codex
  Created Date : 2026-05-05
  Description  : KFS放置任务状态机
  Supplement   : 复用抓取任务的机构目标值完成两次KFS放置

*******************************************************************************/

#include "kfs_place_task.h"

#include "FreeRTOS.h"
#include "semphr.h"
#include "bsp_log.h"
#include "dual_dm_motor_ctrl.h"
#include "kfs_task.h"
#include "main.h"
#include "mechanism_actuator.h"
#include "mechanism_cfg.h"
#include "mechanism_motor.h"

/*============================== 宏定义 ================================*/

#define KFS_PLACE_ROTATE_CMD_VEL_RADPS       1.0f
#define KFS_PLACE_ROTATE_END_POS_A_RAD       1.7f
#define KFS_PLACE_ROTATE_END_POS_B_RAD       (-1.9f)
#define KFS_PLACE_ROTATE_INIT_POS_A_RAD      (-1.5f)
#define KFS_PLACE_ROTATE_INIT_POS_B_RAD      1.3f
#define KFS_PLACE_FIRST_TEST_MODE            1U
#define KFS_PLACE_SECOND_TEST_MODE           1U
#define KFS_PLACE_RELEASE_TEST_MODE          1U
#define KFS_PLACE_TEST_SIGNAL_DELAY_MS       1000U
#define KFS_PLACE_MID_ROTATE_DELAY_MS        2000U
#define KFS_PLACE_TELESCOPE_ARRIVE_OFFSET_RAD 0.7f
#define KFS_PLACE_ROTATE_ARRIVE_OFFSET_RAD   0.02f
#define KFS_PLACE_TELESCOPE_MID_POS_RAD      2.8f

/*============================ 类型定义 ==============================*/

typedef enum
{
    KFS_PLACE_JOB_NONE = 0U,
    KFS_PLACE_JOB_FIRST,
    KFS_PLACE_JOB_SECOND
} KfsPlaceJob_e;

typedef enum
{
    KFS_PLACE_STATE_IDLE = 0U,
    KFS_PLACE_STATE_VACUUM_ON,
    KFS_PLACE_STATE_MOVE_TELESCOPE_TO_MID,
    KFS_PLACE_STATE_WAIT_TELESCOPE_TO_MID,
    KFS_PLACE_STATE_WAIT_TELESCOPE_MID_DELAY,
    KFS_PLACE_STATE_MOVE_TELESCOPE_MID_TO_HOME,
    KFS_PLACE_STATE_WAIT_TELESCOPE_MID_TO_HOME,
    KFS_PLACE_STATE_MOVE_ROTATE_TO_INIT,
    KFS_PLACE_STATE_WAIT_ROTATE_TO_INIT,
    KFS_PLACE_STATE_MOVE_TELESCOPE_TO_END,
    KFS_PLACE_STATE_WAIT_TELESCOPE_TO_END,
    KFS_PLACE_STATE_WAIT_RELEASE,
    KFS_PLACE_STATE_VACUUM_OFF,
    KFS_PLACE_STATE_MOVE_TELESCOPE_TO_HOME,
    KFS_PLACE_STATE_WAIT_TELESCOPE_TO_HOME,
    KFS_PLACE_STATE_MOVE_ROTATE_TO_END,
    KFS_PLACE_STATE_WAIT_ROTATE_TO_END,
    KFS_PLACE_STATE_DONE
} KfsPlaceState_e;

/*============================ 静态变量 ==============================*/

static SemaphoreHandle_t s_kfsPlaceFirstStartSemaphore = NULL;
static SemaphoreHandle_t s_kfsPlaceSecondStartSemaphore = NULL;
static SemaphoreHandle_t s_kfsPlaceReleaseSemaphore = NULL;
static KfsPlaceJob_e s_kfsPlaceCurrentJob = KFS_PLACE_JOB_NONE;
static KfsPlaceState_e s_kfsPlaceState = KFS_PLACE_STATE_IDLE;
static uint8_t s_kfsPlaceInited = 0U;
static uint8_t s_kfsPlaceTaskActive = 0U;
static TickType_t s_kfsPlaceIdleEntryTick = 0U;
static TickType_t s_kfsPlaceStateEntryTick = 0U;

/*========================== 静态函数声明 ============================*/

static uint8_t KfsPlaceTaskHasPermit(SemaphoreHandle_t semaphore);
static void KfsPlaceTaskConsumePermit(SemaphoreHandle_t semaphore);
static void KfsPlaceTaskDrainSemaphore(SemaphoreHandle_t semaphore);
static void KfsPlaceTaskSetState(KfsPlaceState_e next_state);
static void KfsPlaceTaskResetRuntime(void);
static void KfsPlaceTaskEnforceIsolation(void);
static void KfsPlaceTaskStartJob(KfsPlaceJob_e job);
static uint8_t KfsPlaceTaskCanTriggerFirstStart(void);
static uint8_t KfsPlaceTaskCanTriggerSecondStart(void);
static uint8_t KfsPlaceTaskCanTriggerRelease(void);
static uint8_t KfsPlaceTaskIsTelescopeAtTarget(float target_rad);
static uint8_t KfsPlaceTaskDelayElapsed(TickType_t start_tick, uint32_t delay_ms);
static void KfsPlaceTaskFinishCurrentJob(void);
static void KfsPlaceTaskAbortCurrentJob(void);

/*========================== 静态函数实现 ============================*/

/**
 * @brief   检查信号量是否已有许可
 * @param   semaphore: 二值信号量句柄
 * @retval  1-已有许可 0-无许可
 */
static uint8_t KfsPlaceTaskHasPermit(SemaphoreHandle_t semaphore)
{
    if (semaphore == NULL)
    {
        return 0U;
    }

    return (uxSemaphoreGetCount(semaphore) > 0U) ? 1U : 0U;
}

/**
 * @brief   消耗一次信号量许可
 * @param   semaphore: 二值信号量句柄
 * @retval  无
 */
static void KfsPlaceTaskConsumePermit(SemaphoreHandle_t semaphore)
{
    if (semaphore == NULL)
    {
        return;
    }

    (void)xSemaphoreTake(semaphore, 0U);
}

/**
 * @brief   清空信号量中残留许可
 * @param   semaphore: 二值信号量句柄
 * @retval  无
 */
static void KfsPlaceTaskDrainSemaphore(SemaphoreHandle_t semaphore)
{
    if (semaphore == NULL)
    {
        return;
    }

    while (xSemaphoreTake(semaphore, 0U) == pdTRUE)
    {
    }
}

/**
 * @brief   切换放置任务状态
 * @param   next_state: 下一个状态
 * @retval  无
 */
static void KfsPlaceTaskSetState(KfsPlaceState_e next_state)
{
    s_kfsPlaceState = next_state;
    s_kfsPlaceStateEntryTick = xTaskGetTickCount();
}

/**
 * @brief   重置放置任务运行态
 * @retval  无
 */
static void KfsPlaceTaskResetRuntime(void)
{
    s_kfsPlaceTaskActive = 0U;
    s_kfsPlaceCurrentJob = KFS_PLACE_JOB_NONE;
    s_kfsPlaceState = KFS_PLACE_STATE_IDLE;
    s_kfsPlaceIdleEntryTick = 0U;
    s_kfsPlaceStateEntryTick = 0U;

    VacuumPumpOff();
    KfsPlaceTaskDrainSemaphore(s_kfsPlaceReleaseSemaphore);
}

/**
 * @brief   清理当前流程不允许的启动信号
 * @retval  无
 */
static void KfsPlaceTaskEnforceIsolation(void)
{
    if (s_kfsPlaceTaskActive != 0U)
    {
        if (s_kfsPlaceCurrentJob == KFS_PLACE_JOB_FIRST)
        {
            KfsPlaceTaskDrainSemaphore(s_kfsPlaceSecondStartSemaphore);
        }
        else if (s_kfsPlaceCurrentJob == KFS_PLACE_JOB_SECOND)
        {
            KfsPlaceTaskDrainSemaphore(s_kfsPlaceFirstStartSemaphore);
        }

        if (s_kfsPlaceState != KFS_PLACE_STATE_WAIT_RELEASE)
        {
            KfsPlaceTaskDrainSemaphore(s_kfsPlaceReleaseSemaphore);
        }
        return;
    }

    switch ((KfsTaskFlowState_e)g_kfsTaskFlowState)
    {
    case KFS_TASK_FLOW_STATE_PICK_SECOND_KFS_DONE:
        KfsPlaceTaskDrainSemaphore(s_kfsPlaceSecondStartSemaphore);
        break;

    case KFS_TASK_FLOW_STATE_PLACE_FIRST_KFS_DONE:
        KfsPlaceTaskDrainSemaphore(s_kfsPlaceFirstStartSemaphore);
        break;

    default:
        KfsPlaceTaskDrainSemaphore(s_kfsPlaceFirstStartSemaphore);
        KfsPlaceTaskDrainSemaphore(s_kfsPlaceSecondStartSemaphore);
        break;
    }

    KfsPlaceTaskDrainSemaphore(s_kfsPlaceReleaseSemaphore);
}

/**
 * @brief   启动一次KFS放置任务
 * @param   job: 放置任务编号
 * @retval  无
 */
static void KfsPlaceTaskStartJob(KfsPlaceJob_e job)
{
    s_kfsPlaceTaskActive = 1U;
    s_kfsPlaceCurrentJob = job;
    s_kfsPlaceIdleEntryTick = 0U;
    KfsPlaceTaskDrainSemaphore(s_kfsPlaceReleaseSemaphore);
    KfsPlaceTaskSetState(KFS_PLACE_STATE_VACUUM_ON);

    if (job == KFS_PLACE_JOB_FIRST)
    {
        LOGINFO("[kfs_place] first kfs place task started");
    }
    else if (job == KFS_PLACE_JOB_SECOND)
    {
        LOGINFO("[kfs_place] second kfs place task started");
    }
}

/**
 * @brief   判断能否触发第一个KFS放置任务
 * @retval  1-允许触发 0-拒绝触发
 */
static uint8_t KfsPlaceTaskCanTriggerFirstStart(void)
{
    if ((s_kfsPlaceInited == 0U) ||
        (s_kfsPlaceFirstStartSemaphore == NULL))
    {
        return 0U;
    }

    if (g_kfsTaskFlowState != (uint8_t)KFS_TASK_FLOW_STATE_PICK_SECOND_KFS_DONE)
    {
        return 0U;
    }

    if ((s_kfsPlaceTaskActive != 0U) || (s_kfsPlaceCurrentJob != KFS_PLACE_JOB_NONE))
    {
        return 0U;
    }

    if (KfsPlaceTaskHasPermit(s_kfsPlaceFirstStartSemaphore) != 0U)
    {
        return 0U;
    }

    return 1U;
}

/**
 * @brief   判断能否触发第二个KFS放置任务
 * @retval  1-允许触发 0-拒绝触发
 */
static uint8_t KfsPlaceTaskCanTriggerSecondStart(void)
{
    if ((s_kfsPlaceInited == 0U) ||
        (s_kfsPlaceSecondStartSemaphore == NULL))
    {
        return 0U;
    }

    if (g_kfsTaskFlowState != (uint8_t)KFS_TASK_FLOW_STATE_PLACE_FIRST_KFS_DONE)
    {
        return 0U;
    }

    if ((s_kfsPlaceTaskActive != 0U) || (s_kfsPlaceCurrentJob != KFS_PLACE_JOB_NONE))
    {
        return 0U;
    }

    if (KfsPlaceTaskHasPermit(s_kfsPlaceSecondStartSemaphore) != 0U)
    {
        return 0U;
    }

    return 1U;
}

/**
 * @brief   判断能否触发当前KFS释放动作
 * @retval  1-允许触发 0-拒绝触发
 */
static uint8_t KfsPlaceTaskCanTriggerRelease(void)
{
    if ((s_kfsPlaceInited == 0U) ||
        (s_kfsPlaceReleaseSemaphore == NULL))
    {
        return 0U;
    }

    if ((s_kfsPlaceTaskActive == 0U) ||
        (s_kfsPlaceCurrentJob == KFS_PLACE_JOB_NONE) ||
        (s_kfsPlaceState != KFS_PLACE_STATE_WAIT_RELEASE))
    {
        return 0U;
    }

    if (KfsPlaceTaskHasPermit(s_kfsPlaceReleaseSemaphore) != 0U)
    {
        return 0U;
    }

    return 1U;
}

/**
 * @brief   判断伸缩机构是否到达目标位置
 * @param   target_rad: 目标位置
 * @retval  1-已到达 0-未到达
 */
static uint8_t KfsPlaceTaskIsTelescopeAtTarget(float target_rad)
{
    MechanismMotorState_t telescope_state = {0};
    float target_min_rad = target_rad - KFS_PLACE_TELESCOPE_ARRIVE_OFFSET_RAD;
    float target_max_rad = target_rad + KFS_PLACE_TELESCOPE_ARRIVE_OFFSET_RAD;

    if (MechanismMotorGetState(MECHANISM_TELESCOPE_MOTOR_INDEX, &telescope_state) == 0U)
    {
        return 0U;
    }

    if ((telescope_state.pos_rad >= target_min_rad) &&
        (telescope_state.pos_rad <= target_max_rad))
    {
        return 1U;
    }

    return 0U;
}

/**
 * @brief   判断指定延时是否已经到达
 * @param   start_tick: 起始tick
 * @param   delay_ms: 延时时间
 * @retval  1-已到达 0-未到达
 */
static uint8_t KfsPlaceTaskDelayElapsed(TickType_t start_tick, uint32_t delay_ms)
{
    if (start_tick == 0U)
    {
        return 0U;
    }

    return ((TickType_t)(xTaskGetTickCount() - start_tick) >= pdMS_TO_TICKS(delay_ms)) ? 1U : 0U;
}

/**
 * @brief   完成当前KFS放置任务
 * @retval  无
 */
static void KfsPlaceTaskFinishCurrentJob(void)
{
    KfsPlaceJob_e finished_job = s_kfsPlaceCurrentJob;

    if (finished_job == KFS_PLACE_JOB_FIRST)
    {
        g_kfsTaskFlowState = (uint8_t)KFS_TASK_FLOW_STATE_PLACE_FIRST_KFS_DONE;
        KfsPlaceTaskConsumePermit(s_kfsPlaceFirstStartSemaphore);
        KfsPlaceTaskResetRuntime();
        LOGINFO("[kfs_place] first kfs place task completed");
        return;
    }

    if (finished_job == KFS_PLACE_JOB_SECOND)
    {
        g_kfsTaskFlowState = (uint8_t)KFS_TASK_FLOW_STATE_PLACE_SECOND_KFS_DONE;
        KfsPlaceTaskConsumePermit(s_kfsPlaceSecondStartSemaphore);
        KfsPlaceTaskResetRuntime();
        LOGINFO("[kfs_place] second kfs place task completed");
        return;
    }

    KfsPlaceTaskResetRuntime();
}

/**
 * @brief   异常中止当前KFS放置任务
 * @retval  无
 */
static void KfsPlaceTaskAbortCurrentJob(void)
{
    if (s_kfsPlaceCurrentJob == KFS_PLACE_JOB_FIRST)
    {
        KfsPlaceTaskConsumePermit(s_kfsPlaceFirstStartSemaphore);
    }
    else if (s_kfsPlaceCurrentJob == KFS_PLACE_JOB_SECOND)
    {
        KfsPlaceTaskConsumePermit(s_kfsPlaceSecondStartSemaphore);
    }

    KfsPlaceTaskResetRuntime();
}

/*========================== 公共函数实现 ============================*/

/**
 * @brief   初始化KFS放置任务
 * @retval  无
 */
void KfsPlaceTaskInit(void)
{
    if (s_kfsPlaceInited != 0U)
    {
        return;
    }

    s_kfsPlaceFirstStartSemaphore = xSemaphoreCreateBinary();
    s_kfsPlaceSecondStartSemaphore = xSemaphoreCreateBinary();
    s_kfsPlaceReleaseSemaphore = xSemaphoreCreateBinary();

    if ((s_kfsPlaceFirstStartSemaphore == NULL) ||
        (s_kfsPlaceSecondStartSemaphore == NULL) ||
        (s_kfsPlaceReleaseSemaphore == NULL))
    {
        LOGBOOTERROR("[kfs_place] failed to create task semaphores");
        Error_Handler();
    }

    KfsPlaceTaskResetRuntime();
    s_kfsPlaceInited = 1U;
}

/**
 * @brief   触发第一个KFS放置任务
 * @retval  1-触发成功 0-触发失败
 */
uint8_t KfsPlaceTaskTriggerFirstStart(void)
{
    if (KfsPlaceTaskCanTriggerFirstStart() == 0U)
    {
        return 0U;
    }

    if (xSemaphoreGive(s_kfsPlaceFirstStartSemaphore) != pdTRUE)
    {
        return 0U;
    }

    return 1U;
}

/**
 * @brief   触发第二个KFS放置任务
 * @retval  1-触发成功 0-触发失败
 */
uint8_t KfsPlaceTaskTriggerSecondStart(void)
{
    if (KfsPlaceTaskCanTriggerSecondStart() == 0U)
    {
        return 0U;
    }

    if (xSemaphoreGive(s_kfsPlaceSecondStartSemaphore) != pdTRUE)
    {
        return 0U;
    }

    return 1U;
}

/**
 * @brief   触发当前KFS释放动作
 * @retval  1-触发成功 0-触发失败
 */
uint8_t KfsPlaceTaskTriggerRelease(void)
{
    if (KfsPlaceTaskCanTriggerRelease() == 0U)
    {
        return 0U;
    }

    if (xSemaphoreGive(s_kfsPlaceReleaseSemaphore) != pdTRUE)
    {
        return 0U;
    }

    return 1U;
}

/**
 * @brief   KFS放置任务周期函数
 * @retval  无
 */
void KfsPlaceTask(void)
{
    if (s_kfsPlaceInited == 0U)
    {
        return;
    }

    if ((MechanismMotorStartupReady() == 0U) ||
        (DualDMMotorCtrlAllOnline() == 0U))
    {
        return;
    }

    KfsPlaceTaskEnforceIsolation();

    if (s_kfsPlaceTaskActive == 0U)
    {
        if ((KfsTaskFlowState_e)g_kfsTaskFlowState == KFS_TASK_FLOW_STATE_PICK_SECOND_KFS_DONE)
        {
            if (KfsPlaceTaskHasPermit(s_kfsPlaceFirstStartSemaphore) != 0U)
            {
                KfsPlaceTaskStartJob(KFS_PLACE_JOB_FIRST);
            }
            else if (KFS_PLACE_FIRST_TEST_MODE != 0U)
            {
                if (s_kfsPlaceIdleEntryTick == 0U)
                {
                    s_kfsPlaceIdleEntryTick = xTaskGetTickCount();
                    return;
                }

                if (KfsPlaceTaskDelayElapsed(s_kfsPlaceIdleEntryTick,
                                             KFS_PLACE_TEST_SIGNAL_DELAY_MS) != 0U)
                {
                    KfsPlaceTaskStartJob(KFS_PLACE_JOB_FIRST);
                }
                else
                {
                    return;
                }
            }
            else
            {
                return;
            }
        }
        else if ((KfsTaskFlowState_e)g_kfsTaskFlowState == KFS_TASK_FLOW_STATE_PLACE_FIRST_KFS_DONE)
        {
            if (KfsPlaceTaskHasPermit(s_kfsPlaceSecondStartSemaphore) != 0U)
            {
                KfsPlaceTaskStartJob(KFS_PLACE_JOB_SECOND);
            }
            else if (KFS_PLACE_SECOND_TEST_MODE != 0U)
            {
                if (s_kfsPlaceIdleEntryTick == 0U)
                {
                    s_kfsPlaceIdleEntryTick = xTaskGetTickCount();
                    return;
                }

                if (KfsPlaceTaskDelayElapsed(s_kfsPlaceIdleEntryTick,
                                             KFS_PLACE_TEST_SIGNAL_DELAY_MS) != 0U)
                {
                    KfsPlaceTaskStartJob(KFS_PLACE_JOB_SECOND);
                }
                else
                {
                    return;
                }
            }
            else
            {
                return;
            }
        }
        else
        {
            s_kfsPlaceIdleEntryTick = 0U;
            return;
        }
    }

    switch (s_kfsPlaceState)
    {
    case KFS_PLACE_STATE_IDLE:
        break;

    case KFS_PLACE_STATE_VACUUM_ON:
        VacuumPumpOn();
        KfsPlaceTaskSetState(KFS_PLACE_STATE_MOVE_TELESCOPE_TO_MID);
        break;

    case KFS_PLACE_STATE_MOVE_TELESCOPE_TO_MID:
        MechanismMotorSetTelescopePositionRad(KFS_PLACE_TELESCOPE_MID_POS_RAD);
        KfsPlaceTaskSetState(KFS_PLACE_STATE_WAIT_TELESCOPE_TO_MID);
        break;

    case KFS_PLACE_STATE_WAIT_TELESCOPE_TO_MID:
        if (KfsPlaceTaskIsTelescopeAtTarget(KFS_PLACE_TELESCOPE_MID_POS_RAD) != 0U)
        {
            KfsPlaceTaskSetState(KFS_PLACE_STATE_WAIT_TELESCOPE_MID_DELAY);
        }
        break;

    case KFS_PLACE_STATE_WAIT_TELESCOPE_MID_DELAY:
        if (KfsPlaceTaskDelayElapsed(s_kfsPlaceStateEntryTick,
                                     KFS_PLACE_MID_ROTATE_DELAY_MS) != 0U)
        {
            KfsPlaceTaskSetState(KFS_PLACE_STATE_MOVE_TELESCOPE_MID_TO_HOME);
        }
        break;

    case KFS_PLACE_STATE_MOVE_TELESCOPE_MID_TO_HOME:
        MechanismMotorSetTelescopePositionRad(MECHANISM_TELESCOPE_MIN_POS_RAD);
        KfsPlaceTaskSetState(KFS_PLACE_STATE_WAIT_TELESCOPE_MID_TO_HOME);
        break;

    case KFS_PLACE_STATE_WAIT_TELESCOPE_MID_TO_HOME:
        if (KfsPlaceTaskIsTelescopeAtTarget(MECHANISM_TELESCOPE_MIN_POS_RAD) != 0U)
        {
            KfsPlaceTaskSetState(KFS_PLACE_STATE_MOVE_ROTATE_TO_INIT);
        }
        break;

    case KFS_PLACE_STATE_MOVE_ROTATE_TO_INIT:
        DualDMMotorCtrlSetDualPos(KFS_PLACE_ROTATE_INIT_POS_A_RAD,
                                  KFS_PLACE_ROTATE_INIT_POS_B_RAD,
                                  KFS_PLACE_ROTATE_CMD_VEL_RADPS);
        KfsPlaceTaskSetState(KFS_PLACE_STATE_WAIT_ROTATE_TO_INIT);
        break;

    case KFS_PLACE_STATE_WAIT_ROTATE_TO_INIT:
        if (DualDMMotorCtrlIsTargetReached(KFS_PLACE_ROTATE_ARRIVE_OFFSET_RAD) != 0U)
        {
            KfsPlaceTaskSetState(KFS_PLACE_STATE_MOVE_TELESCOPE_TO_END);
            break;
        }
        DualDMMotorCtrlSetDualPos(KFS_PLACE_ROTATE_INIT_POS_A_RAD,
                                  KFS_PLACE_ROTATE_INIT_POS_B_RAD,
                                  KFS_PLACE_ROTATE_CMD_VEL_RADPS);
        break;

    case KFS_PLACE_STATE_MOVE_TELESCOPE_TO_END:
        MechanismMotorSetTelescopePositionRad(MECHANISM_TELESCOPE_MAX_POS_RAD);
        KfsPlaceTaskSetState(KFS_PLACE_STATE_WAIT_TELESCOPE_TO_END);
        break;

    case KFS_PLACE_STATE_WAIT_TELESCOPE_TO_END:
        if (KfsPlaceTaskIsTelescopeAtTarget(MECHANISM_TELESCOPE_MAX_POS_RAD) != 0U)
        {
            KfsPlaceTaskSetState(KFS_PLACE_STATE_WAIT_RELEASE);
        }
        break;

    case KFS_PLACE_STATE_WAIT_RELEASE:
        if ((xSemaphoreTake(s_kfsPlaceReleaseSemaphore, 0U) == pdTRUE) ||
            ((KFS_PLACE_RELEASE_TEST_MODE != 0U) &&
             (KfsPlaceTaskDelayElapsed(s_kfsPlaceStateEntryTick,
                                       KFS_PLACE_TEST_SIGNAL_DELAY_MS) != 0U)))
        {
            KfsPlaceTaskSetState(KFS_PLACE_STATE_VACUUM_OFF);
        }
        break;

    case KFS_PLACE_STATE_VACUUM_OFF:
        VacuumPumpOff();
        KfsPlaceTaskSetState(KFS_PLACE_STATE_MOVE_TELESCOPE_TO_HOME);
        break;

    case KFS_PLACE_STATE_MOVE_TELESCOPE_TO_HOME:
        MechanismMotorSetTelescopePositionRad(MECHANISM_TELESCOPE_MIN_POS_RAD);
        KfsPlaceTaskSetState(KFS_PLACE_STATE_WAIT_TELESCOPE_TO_HOME);
        break;

    case KFS_PLACE_STATE_WAIT_TELESCOPE_TO_HOME:
        if (KfsPlaceTaskIsTelescopeAtTarget(MECHANISM_TELESCOPE_MIN_POS_RAD) != 0U)
        {
            if (s_kfsPlaceCurrentJob == KFS_PLACE_JOB_SECOND)
            {
                KfsPlaceTaskSetState(KFS_PLACE_STATE_DONE);
            }
            else
            {
                KfsPlaceTaskSetState(KFS_PLACE_STATE_MOVE_ROTATE_TO_END);
            }
        }
        break;

    case KFS_PLACE_STATE_MOVE_ROTATE_TO_END:
        DualDMMotorCtrlSetDualPos(KFS_PLACE_ROTATE_END_POS_A_RAD,
                                  KFS_PLACE_ROTATE_END_POS_B_RAD,
                                  KFS_PLACE_ROTATE_CMD_VEL_RADPS);
        KfsPlaceTaskSetState(KFS_PLACE_STATE_WAIT_ROTATE_TO_END);
        break;

    case KFS_PLACE_STATE_WAIT_ROTATE_TO_END:
        if (DualDMMotorCtrlIsTargetReached(KFS_PLACE_ROTATE_ARRIVE_OFFSET_RAD) != 0U)
        {
            KfsPlaceTaskSetState(KFS_PLACE_STATE_DONE);
            break;
        }
        DualDMMotorCtrlSetDualPos(KFS_PLACE_ROTATE_END_POS_A_RAD,
                                  KFS_PLACE_ROTATE_END_POS_B_RAD,
                                  KFS_PLACE_ROTATE_CMD_VEL_RADPS);
        break;

    case KFS_PLACE_STATE_DONE:
        KfsPlaceTaskFinishCurrentJob();
        break;

    default:
        LOGWARNING("[kfs_place] invalid state=%u", (unsigned int)s_kfsPlaceState);
        KfsPlaceTaskAbortCurrentJob();
        break;
    }
}

/******************************** END OF FILE *********************************/
