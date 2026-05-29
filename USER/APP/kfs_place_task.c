/*******************************************************************************

                      Copyright (C), 2025-2026, NCU_Roboteam

*******************************************************************************
  File Name    : kfs_place_task.c
  Version      : V20260527.1
  Author       : Codex
  Created Date : 2026-05-27
  Description  : KFS 放置任务状态机
  Supplement   : 支持测试模式自动推进和串口控制模式释放信号量推进

*******************************************************************************/

#include "kfs_place_task.h"

#include "FreeRTOS.h"
#include "semphr.h"
#include "bsp_log.h"
#include "dual_dm_motor_ctrl.h"
#include "kfs_cfg.h"
#include "kfs_common.h"
#include "kfs_flow.h"
#include "main.h"
#include "mechanism_actuator.h"
#include "mechanism_motor.h"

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
    KFS_PLACE_STATE_WAIT_RELEASE_STABLE,
    KFS_PLACE_STATE_MOVE_TELESCOPE_TO_HOME,
    KFS_PLACE_STATE_WAIT_TELESCOPE_TO_HOME,
    KFS_PLACE_STATE_MOVE_ROTATE_TO_END,
    KFS_PLACE_STATE_WAIT_ROTATE_TO_END,
    KFS_PLACE_STATE_DONE
} KfsPlaceState_e;

static SemaphoreHandle_t s_kfsPlaceFirstStartSemaphore = NULL;
static SemaphoreHandle_t s_kfsPlaceSecondStartSemaphore = NULL;
static SemaphoreHandle_t s_kfsPlaceReleaseSemaphore = NULL;
static KfsPlaceState_e s_kfsPlaceState = KFS_PLACE_STATE_IDLE;
static uint8_t s_kfsPlaceInited = 0U;
static TickType_t s_kfsPlaceIdleEntryTick = 0U;
static TickType_t s_kfsPlaceStateEntryTick = 0U;

static void KfsPlaceTaskSetState(KfsPlaceState_e next_state);
static void KfsPlaceTaskResetRuntime(void);
static void KfsPlaceTaskEnforceIsolation(void);
static void KfsPlaceTaskStartFirstJob(void);
static void KfsPlaceTaskStartSecondJob(void);
#if KFS_CTL
static uint8_t KfsPlaceTaskCanTriggerFirstStart(void);
static uint8_t KfsPlaceTaskCanTriggerSecondStart(void);
static uint8_t KfsPlaceTaskCanTriggerRelease(void);
#endif
static void KfsPlaceTaskFinishCurrentJob(void);
static void KfsPlaceTaskAbortCurrentJob(void);
static uint8_t KfsPlaceTaskIsPlaceRunning(KfsFlowState_e flow_state);
static uint8_t KfsPlaceTaskIsSecondPlaceRunning(KfsFlowState_e flow_state);

static void KfsPlaceTaskSetState(KfsPlaceState_e next_state)
{
    s_kfsPlaceState = next_state;
    s_kfsPlaceStateEntryTick = xTaskGetTickCount();
}

static void KfsPlaceTaskResetRuntime(void)
{
    s_kfsPlaceState = KFS_PLACE_STATE_IDLE;
    s_kfsPlaceIdleEntryTick = 0U;
    s_kfsPlaceStateEntryTick = 0U;

    VacuumPumpOff();
    KfsCommonDrainSemaphore(s_kfsPlaceReleaseSemaphore);
}

static uint8_t KfsPlaceTaskIsPlaceRunning(KfsFlowState_e flow_state)
{
    return ((flow_state == KFS_FLOW_STATE_PLACE_FIRST_RUNNING) ||
            (flow_state == KFS_FLOW_STATE_PLACE_SECOND_RUNNING))
               ? 1U
               : 0U;
}

static uint8_t KfsPlaceTaskIsSecondPlaceRunning(KfsFlowState_e flow_state)
{
    return (flow_state == KFS_FLOW_STATE_PLACE_SECOND_RUNNING) ? 1U : 0U;
}

static void KfsPlaceTaskEnforceIsolation(void)
{
    KfsFlowState_e flow_state = KfsFlowGetState();

    if (KfsPlaceTaskIsPlaceRunning(flow_state) != 0U)
    {
        if (flow_state == KFS_FLOW_STATE_PLACE_FIRST_RUNNING)
        {
            KfsCommonDrainSemaphore(s_kfsPlaceSecondStartSemaphore);
        }
        else if (flow_state == KFS_FLOW_STATE_PLACE_SECOND_RUNNING)
        {
            KfsCommonDrainSemaphore(s_kfsPlaceFirstStartSemaphore);
        }

        if (s_kfsPlaceState != KFS_PLACE_STATE_WAIT_RELEASE)
        {
            KfsCommonDrainSemaphore(s_kfsPlaceReleaseSemaphore);
        }
        return;
    }

    switch (flow_state)
    {
    case KFS_FLOW_STATE_PICK_SECOND_DONE:
        KfsCommonDrainSemaphore(s_kfsPlaceSecondStartSemaphore);
        break;

    case KFS_FLOW_STATE_PLACE_FIRST_DONE:
        KfsCommonDrainSemaphore(s_kfsPlaceFirstStartSemaphore);
        break;

    default:
        KfsCommonDrainSemaphore(s_kfsPlaceFirstStartSemaphore);
        KfsCommonDrainSemaphore(s_kfsPlaceSecondStartSemaphore);
        break;
    }

    KfsCommonDrainSemaphore(s_kfsPlaceReleaseSemaphore);
}

static void KfsPlaceTaskStartFirstJob(void)
{
    s_kfsPlaceIdleEntryTick = 0U;
    KfsCommonDrainSemaphore(s_kfsPlaceReleaseSemaphore);
    KfsFlowSetState(KFS_FLOW_STATE_PLACE_FIRST_RUNNING);
    KfsPlaceTaskSetState(KFS_PLACE_STATE_MOVE_TELESCOPE_TO_END);
    LOGINFO("[kfs_place] first place task started");
}

static void KfsPlaceTaskStartSecondJob(void)
{
    s_kfsPlaceIdleEntryTick = 0U;
    KfsCommonDrainSemaphore(s_kfsPlaceReleaseSemaphore);
    KfsFlowSetState(KFS_FLOW_STATE_PLACE_SECOND_RUNNING);
    KfsPlaceTaskSetState(KFS_PLACE_STATE_VACUUM_ON);
    LOGINFO("[kfs_place] second place task started");
}

#if KFS_CTL
static uint8_t KfsPlaceTaskCanTriggerFirstStart(void)
{
    if ((s_kfsPlaceInited == 0U) || (s_kfsPlaceFirstStartSemaphore == NULL))
    {
        return 0U;
    }

    if (KfsFlowGetState() != KFS_FLOW_STATE_PICK_SECOND_DONE)
    {
        return 0U;
    }

    if (s_kfsPlaceState != KFS_PLACE_STATE_IDLE)
    {
        return 0U;
    }

    if (KfsCommonHasPermit(s_kfsPlaceFirstStartSemaphore) != 0U)
    {
        return 0U;
    }

    return 1U;
}

static uint8_t KfsPlaceTaskCanTriggerSecondStart(void)
{
    if ((s_kfsPlaceInited == 0U) || (s_kfsPlaceSecondStartSemaphore == NULL))
    {
        return 0U;
    }

    if (KfsFlowGetState() != KFS_FLOW_STATE_PLACE_FIRST_DONE)
    {
        return 0U;
    }

    if (s_kfsPlaceState != KFS_PLACE_STATE_IDLE)
    {
        return 0U;
    }

    if (KfsCommonHasPermit(s_kfsPlaceSecondStartSemaphore) != 0U)
    {
        return 0U;
    }

    return 1U;
}

static uint8_t KfsPlaceTaskCanTriggerRelease(void)
{
    if ((s_kfsPlaceInited == 0U) || (s_kfsPlaceReleaseSemaphore == NULL))
    {
        return 0U;
    }

    if ((KfsPlaceTaskIsPlaceRunning(KfsFlowGetState()) == 0U) ||
        (s_kfsPlaceState != KFS_PLACE_STATE_WAIT_RELEASE))
    {
        return 0U;
    }

    if (KfsCommonHasPermit(s_kfsPlaceReleaseSemaphore) != 0U)
    {
        return 0U;
    }

    return 1U;
}
#endif

static void KfsPlaceTaskFinishCurrentJob(void)
{
    KfsFlowState_e flow_state = KfsFlowGetState();

    if (flow_state == KFS_FLOW_STATE_PLACE_FIRST_RUNNING)
    {
        KfsFlowSetState(KFS_FLOW_STATE_PLACE_FIRST_DONE);
        KfsCommonConsumePermit(s_kfsPlaceFirstStartSemaphore);
        KfsPlaceTaskResetRuntime();
        LOGINFO("[kfs_place] first place task completed");
        return;
    }

    if (flow_state == KFS_FLOW_STATE_PLACE_SECOND_RUNNING)
    {
        KfsFlowSetState(KFS_FLOW_STATE_PLACE_SECOND_DONE);
        KfsCommonConsumePermit(s_kfsPlaceSecondStartSemaphore);
        KfsPlaceTaskResetRuntime();
        LOGINFO("[kfs_place] second place task completed");
        return;
    }

    KfsPlaceTaskResetRuntime();
}

static void KfsPlaceTaskAbortCurrentJob(void)
{
    if (KfsFlowGetState() == KFS_FLOW_STATE_PLACE_FIRST_RUNNING)
    {
        KfsCommonConsumePermit(s_kfsPlaceFirstStartSemaphore);
    }
    else if (KfsFlowGetState() == KFS_FLOW_STATE_PLACE_SECOND_RUNNING)
    {
        KfsCommonConsumePermit(s_kfsPlaceSecondStartSemaphore);
    }

    KfsPlaceTaskResetRuntime();
}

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

uint8_t KfsPlaceTaskTriggerFirstStart(void)
{
#if KFS_CTL
    if (KfsPlaceTaskCanTriggerFirstStart() == 0U)
    {
        return 0U;
    }

    return (xSemaphoreGive(s_kfsPlaceFirstStartSemaphore) == pdTRUE) ? 1U : 0U;
#else
    return 0U;
#endif
}

uint8_t KfsPlaceTaskTriggerSecondStart(void)
{
#if KFS_CTL
    if (KfsPlaceTaskCanTriggerSecondStart() == 0U)
    {
        return 0U;
    }

    return (xSemaphoreGive(s_kfsPlaceSecondStartSemaphore) == pdTRUE) ? 1U : 0U;
#else
    return 0U;
#endif
}

uint8_t KfsPlaceTaskTriggerRelease(void)
{
#if KFS_CTL
    if (KfsPlaceTaskCanTriggerRelease() == 0U)
    {
        return 0U;
    }

    return (xSemaphoreGive(s_kfsPlaceReleaseSemaphore) == pdTRUE) ? 1U : 0U;
#else
    return 0U;
#endif
}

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

    if (KfsPlaceTaskIsPlaceRunning(KfsFlowGetState()) == 0U)
    {
        KfsFlowState_e flow_state = KfsFlowGetState();

        if (flow_state == KFS_FLOW_STATE_PICK_SECOND_DONE)
        {
#if KFS_TEST
            if (s_kfsPlaceIdleEntryTick == 0U)
            {
                s_kfsPlaceIdleEntryTick = xTaskGetTickCount();
                return;
            }

            if (KfsCommonDelayElapsed(s_kfsPlaceIdleEntryTick,
                                      KFS_TEST_PLACE_FIRST_START_DELAY_MS) != 0U)
            {
                KfsPlaceTaskStartFirstJob();
            }
            else
            {
                return;
            }
#else
            if (KfsCommonHasPermit(s_kfsPlaceFirstStartSemaphore) != 0U)
            {
                KfsPlaceTaskStartFirstJob();
            }
            else
            {
                return;
            }
#endif
        }
        else if (flow_state == KFS_FLOW_STATE_PLACE_FIRST_DONE)
        {
#if KFS_TEST
            if (s_kfsPlaceIdleEntryTick == 0U)
            {
                s_kfsPlaceIdleEntryTick = xTaskGetTickCount();
                return;
            }

            if (KfsCommonDelayElapsed(s_kfsPlaceIdleEntryTick,
                                      KFS_TEST_PLACE_SECOND_START_DELAY_MS) != 0U)
            {
                KfsPlaceTaskStartSecondJob();
            }
            else
            {
                return;
            }
#else
            if (KfsCommonHasPermit(s_kfsPlaceSecondStartSemaphore) != 0U)
            {
                KfsPlaceTaskStartSecondJob();
            }
            else
            {
                return;
            }
#endif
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
        if (KfsCommonIsTelescopeAtTarget(KFS_PLACE_TELESCOPE_MID_POS_RAD,
                                         KFS_TELESCOPE_ARRIVE_OFFSET_RAD) != 0U)
        {
            KfsPlaceTaskSetState(KFS_PLACE_STATE_WAIT_TELESCOPE_MID_DELAY);
        }
        break;

    case KFS_PLACE_STATE_WAIT_TELESCOPE_MID_DELAY:
        if (KfsCommonDelayElapsed(s_kfsPlaceStateEntryTick,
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
        if (KfsCommonIsTelescopeAtTarget(MECHANISM_TELESCOPE_MIN_POS_RAD,
                                         KFS_TELESCOPE_ARRIVE_OFFSET_RAD) != 0U)
        {
            KfsPlaceTaskSetState(KFS_PLACE_STATE_MOVE_ROTATE_TO_INIT);
        }
        break;

    case KFS_PLACE_STATE_MOVE_ROTATE_TO_INIT:
        DualDMMotorCtrlSetDualPos(KFS_ROTATE_INIT_POS_A_RAD,
                                  KFS_ROTATE_INIT_POS_B_RAD,
                                  KFS_ROTATE_CMD_VEL_RADPS);
        KfsPlaceTaskSetState(KFS_PLACE_STATE_WAIT_ROTATE_TO_INIT);
        break;

    case KFS_PLACE_STATE_WAIT_ROTATE_TO_INIT:
        if (DualDMMotorCtrlIsTargetReached(KFS_ROTATE_ARRIVE_OFFSET_RAD) != 0U)
        {
            KfsPlaceTaskSetState(KFS_PLACE_STATE_MOVE_TELESCOPE_TO_END);
            break;
        }

        DualDMMotorCtrlSetDualPos(KFS_ROTATE_INIT_POS_A_RAD,
                                  KFS_ROTATE_INIT_POS_B_RAD,
                                  KFS_ROTATE_CMD_VEL_RADPS);
        break;

    case KFS_PLACE_STATE_MOVE_TELESCOPE_TO_END:
        MechanismMotorSetTelescopePositionRad(MECHANISM_TELESCOPE_MAX_POS_RAD);
        KfsPlaceTaskSetState(KFS_PLACE_STATE_WAIT_TELESCOPE_TO_END);
        break;

    case KFS_PLACE_STATE_WAIT_TELESCOPE_TO_END:
        if (KfsCommonIsTelescopeAtTarget(MECHANISM_TELESCOPE_MAX_POS_RAD,
                                         KFS_TELESCOPE_ARRIVE_OFFSET_RAD) != 0U)
        {
            KfsPlaceTaskSetState(KFS_PLACE_STATE_WAIT_RELEASE);
        }
        break;

    case KFS_PLACE_STATE_WAIT_RELEASE:
#if KFS_CTL
        if (xSemaphoreTake(s_kfsPlaceReleaseSemaphore, 0U) == pdTRUE)
        {
            KfsPlaceTaskSetState(KFS_PLACE_STATE_VACUUM_OFF);
        }
#else
        if (KfsCommonDelayElapsed(s_kfsPlaceStateEntryTick,
                                  KFS_TEST_PLACE_RELEASE_DELAY_MS) != 0U)
        {
            KfsPlaceTaskSetState(KFS_PLACE_STATE_VACUUM_OFF);
        }
#endif
        break;

    case KFS_PLACE_STATE_VACUUM_OFF:
        VacuumPumpOff();
        KfsPlaceTaskSetState(KFS_PLACE_STATE_WAIT_RELEASE_STABLE);
        break;

    case KFS_PLACE_STATE_WAIT_RELEASE_STABLE:
        if (KfsCommonDelayElapsed(s_kfsPlaceStateEntryTick,
                                  KFS_RELEASE_STABLE_DELAY_MS) != 0U)
        {
            KfsPlaceTaskSetState(KFS_PLACE_STATE_MOVE_TELESCOPE_TO_HOME);
        }
        break;

    case KFS_PLACE_STATE_MOVE_TELESCOPE_TO_HOME:
        MechanismMotorSetTelescopePositionRad(MECHANISM_TELESCOPE_MIN_POS_RAD);
        KfsPlaceTaskSetState(KFS_PLACE_STATE_WAIT_TELESCOPE_TO_HOME);
        break;

    case KFS_PLACE_STATE_WAIT_TELESCOPE_TO_HOME:
        if (KfsCommonIsTelescopeAtTarget(MECHANISM_TELESCOPE_MIN_POS_RAD,
                                         KFS_TELESCOPE_ARRIVE_OFFSET_RAD) != 0U)
        {
            if (KfsPlaceTaskIsSecondPlaceRunning(KfsFlowGetState()) != 0U)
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
        DualDMMotorCtrlSetDualPos(KFS_ROTATE_END_POS_A_RAD,
                                  KFS_ROTATE_END_POS_B_RAD,
                                  KFS_ROTATE_CMD_VEL_RADPS);
        KfsPlaceTaskSetState(KFS_PLACE_STATE_WAIT_ROTATE_TO_END);
        break;

    case KFS_PLACE_STATE_WAIT_ROTATE_TO_END:
        if (DualDMMotorCtrlIsTargetReached(KFS_ROTATE_ARRIVE_OFFSET_RAD) != 0U)
        {
            KfsPlaceTaskSetState(KFS_PLACE_STATE_DONE);
            break;
        }

        DualDMMotorCtrlSetDualPos(KFS_ROTATE_END_POS_A_RAD,
                                  KFS_ROTATE_END_POS_B_RAD,
                                  KFS_ROTATE_CMD_VEL_RADPS);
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
