/*******************************************************************************

                      Copyright (C), 2025-2026, NCU_Roboteam

*******************************************************************************
  File Name    : kfs_task.c
  Version      : V20260527.1
  Author       : Codex
  Created Date : 2026-05-27
  Description  : KFS 抓取任务状态机
  Supplement   : 第一抓可由测试模式或串口控制触发，第二抓保持自动延时启动

*******************************************************************************/

#include "kfs_task.h"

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
#include "kfs_uart_cmd.h"

typedef enum
{
    KFS_STATE_IDLE = 0U,
    KFS_STATE_MOVE_ROTATE_TO_INIT_BEFORE_PICK,
    KFS_STATE_WAIT_ROTATE_TO_INIT_BEFORE_PICK,
    KFS_STATE_MOVE_GANTRY_TO_END,
    KFS_STATE_WAIT_GANTRY_TO_END,
    KFS_STATE_MOVE_TELESCOPE_TO_END,
    KFS_STATE_WAIT_TELESCOPE_TO_END,
    KFS_STATE_WAIT_VACUUM_ATTACHED,
    KFS_STATE_MOVE_TELESCOPE_TO_HOME,
    KFS_STATE_WAIT_TELESCOPE_TO_HOME,
    KFS_STATE_MOVE_ROTATE_TO_MID,
    KFS_STATE_WAIT_ROTATE_TO_MID,
    KFS_STATE_MOVE_ROTATE_TO_PLACE,
    KFS_STATE_WAIT_ROTATE_TO_PLACE,
    KFS_STATE_RELEASE_KFS,
    KFS_STATE_MOVE_ROTATE_TO_HOME,
    KFS_STATE_WAIT_ROTATE_TO_HOME,
    KFS_STATE_DONE
} KfsState_e;

static SemaphoreHandle_t s_kfsPickStartSemaphore = NULL;
static SemaphoreHandle_t s_kfsVacuumPermitSemaphore = NULL;
static KfsState_e s_kfsState = KFS_STATE_IDLE;
static uint8_t s_kfsInited = 0U;
static uint8_t s_kfsStateEntered = 0U;
static TickType_t s_kfsStateEntryTick = 0U;
static TickType_t s_kfsIdleEntryTick = 0U;

static void KfsTaskSetState(KfsState_e next_state);
static void KfsTaskResetRuntime(uint8_t keep_vacuum_on);
static void KfsTaskEnforceIsolation(void);
static void KfsTaskStartFirstJob(void);
static void KfsTaskStartSecondJob(void);
#if KFS_CTL
static uint8_t KfsTaskCanTriggerStart(void);
static uint8_t KfsTaskCanTriggerVacuumPermit(void);
#endif
static uint8_t KfsTaskIsGantryAtTarget(float target_rad);
static void KfsTaskFinishCurrentJob(void);
static void KfsTaskAbortCurrentJob(void);
static uint8_t KfsTaskIsPickRunning(KfsFlowState_e flow_state);
static uint8_t KfsTaskIsSecondPickRunning(KfsFlowState_e flow_state);

static void KfsTaskSetState(KfsState_e next_state)
{
    s_kfsState = next_state;
    s_kfsStateEntered = 0U;
    s_kfsStateEntryTick = xTaskGetTickCount();
}

static void KfsTaskResetRuntime(uint8_t keep_vacuum_on)
{
    s_kfsStateEntered = 0U;
    s_kfsState = KFS_STATE_IDLE;
    s_kfsStateEntryTick = 0U;
    s_kfsIdleEntryTick = 0U;

    if (keep_vacuum_on == 0U)
    {
        VacuumPumpOff();
    }
    KfsCommonDrainSemaphore(s_kfsVacuumPermitSemaphore);
}

static uint8_t KfsTaskIsPickRunning(KfsFlowState_e flow_state)
{
    return ((flow_state == KFS_FLOW_STATE_PICK_FIRST_RUNNING) ||
            (flow_state == KFS_FLOW_STATE_PICK_SECOND_RUNNING))
               ? 1U
               : 0U;
}

static uint8_t KfsTaskCanStartByFlow(KfsFlowState_e flow_state)
{
    return ((flow_state == KFS_FLOW_STATE_IDLE) ||
            (flow_state == KFS_FLOW_STATE_PICK_FIRST_DONE))
               ? 1U
               : 0U;
}

static uint8_t KfsTaskIsSecondPickRunning(KfsFlowState_e flow_state)
{
    return (flow_state == KFS_FLOW_STATE_PICK_SECOND_RUNNING) ? 1U : 0U;
}

static void KfsTaskEnforceIsolation(void)
{
    KfsFlowState_e flow_state = KfsFlowGetState();

    if (KfsTaskIsPickRunning(flow_state) != 0U)
    {
        return;
    }

    if (KfsTaskCanStartByFlow(flow_state) == 0U)
    {
        KfsCommonDrainSemaphore(s_kfsPickStartSemaphore);
    }
}

static void KfsTaskStartFirstJob(void)
{
    s_kfsIdleEntryTick = 0U;
    KfsFlowSetState(KFS_FLOW_STATE_PICK_FIRST_RUNNING);
    KfsTaskSetState(KFS_STATE_MOVE_ROTATE_TO_INIT_BEFORE_PICK);
    LOGINFO("[kfs] pick first task started");
}

static void KfsTaskStartSecondJob(void)
{
    s_kfsIdleEntryTick = 0U;
    KfsFlowSetState(KFS_FLOW_STATE_PICK_SECOND_RUNNING);
    KfsCommonDrainSemaphore(s_kfsVacuumPermitSemaphore);
    KfsTaskSetState(KFS_STATE_MOVE_TELESCOPE_TO_END);
    LOGINFO("[kfs] pick second task started");
}

#if KFS_CTL
static uint8_t KfsTaskCanTriggerStart(void)
{
    if ((s_kfsInited == 0U) || (s_kfsPickStartSemaphore == NULL))
    {
        return 0U;
    }

    if (KfsTaskCanStartByFlow(KfsFlowGetState()) == 0U)
    {
        return 0U;
    }

    if (s_kfsState != KFS_STATE_IDLE)
    {
        return 0U;
    }

    if (KfsCommonHasPermit(s_kfsPickStartSemaphore) != 0U)
    {
        return 0U;
    }

    return 1U;
}

static uint8_t KfsTaskCanTriggerVacuumPermit(void)
{
    if ((s_kfsInited == 0U) || (s_kfsVacuumPermitSemaphore == NULL))
    {
        return 0U;
    }

    if ((KfsTaskIsPickRunning(KfsFlowGetState()) == 0U) ||
        (s_kfsState != KFS_STATE_WAIT_VACUUM_ATTACHED))
    {
        return 0U;
    }

    if (KfsCommonHasPermit(s_kfsVacuumPermitSemaphore) != 0U)
    {
        return 0U;
    }

    return 1U;
}
#endif

static uint8_t KfsTaskIsGantryAtTarget(float target_rad)
{
    MechanismMotorState_t motor_a_state = {0};
    MechanismMotorState_t motor_b_state = {0};
    float motor_a_pos_rad = 0.0f;
    float motor_b_pos_rad = 0.0f;
    float center_pos_rad = 0.0f;
    float sync_err_rad = 0.0f;
    float target_min_rad = target_rad - KFS_GANTRY_ARRIVE_OFFSET_RAD;
    float target_max_rad = target_rad + KFS_GANTRY_ARRIVE_OFFSET_RAD;

    if ((MechanismMotorGetState(MECHANISM_GANTRY_MOTOR_A_INDEX, &motor_a_state) == 0U) ||
        (MechanismMotorGetState(MECHANISM_GANTRY_MOTOR_B_INDEX, &motor_b_state) == 0U))
    {
        return 0U;
    }

    motor_a_pos_rad = KfsCommonResolveGantryPosRad(&motor_a_state,
                                                   MECHANISM_GANTRY_POS_MIN_RAD,
                                                   MECHANISM_GANTRY_MOTOR_A_DIR_SIGN);
    motor_b_pos_rad = KfsCommonResolveGantryPosRad(&motor_b_state,
                                                   MECHANISM_GANTRY_POS_MIN_RAD,
                                                   MECHANISM_GANTRY_MOTOR_B_DIR_SIGN);
    center_pos_rad = 0.5f * (motor_a_pos_rad + motor_b_pos_rad);
    sync_err_rad = KfsCommonAbs(motor_a_pos_rad - motor_b_pos_rad);

    if ((center_pos_rad >= target_min_rad) &&
        (center_pos_rad <= target_max_rad) &&
        (sync_err_rad <= KFS_GANTRY_SYNC_TOL_RAD))
    {
        return 1U;
    }

    return 0U;
}

static void KfsTaskFinishCurrentJob(void)
{
    KfsFlowState_e flow_state = KfsFlowGetState();

    if (flow_state == KFS_FLOW_STATE_PICK_FIRST_RUNNING)
    {
        KfsFlowSetState(KFS_FLOW_STATE_PICK_FIRST_DONE);
        KfsCommonConsumePermit(s_kfsPickStartSemaphore);
        KfsTaskResetRuntime(1U);
        LOGINFO("[kfs] pick first task completed");
        return;
    }

    if (flow_state == KFS_FLOW_STATE_PICK_SECOND_RUNNING)
    {
        KfsFlowSetState(KFS_FLOW_STATE_PICK_SECOND_DONE);
        KfsTaskResetRuntime(1U);
        LOGINFO("[kfs] pick second task completed");
        return;
    }

    KfsTaskResetRuntime(0U);
}

static void KfsTaskAbortCurrentJob(void)
{
    if (KfsFlowGetState() == KFS_FLOW_STATE_PICK_FIRST_RUNNING)
    {
        KfsCommonConsumePermit(s_kfsPickStartSemaphore);
    }

    KfsTaskResetRuntime(0U);
}

void KfsTaskInit(void)
{
    if (s_kfsInited != 0U)
    {
        return;
    }

    s_kfsPickStartSemaphore = xSemaphoreCreateBinary();
    s_kfsVacuumPermitSemaphore = xSemaphoreCreateBinary();

    if ((s_kfsPickStartSemaphore == NULL) || (s_kfsVacuumPermitSemaphore == NULL))
    {
        LOGBOOTERROR("[kfs] failed to create task semaphores");
        Error_Handler();
    }

    KfsTaskResetRuntime(0U);
    KfsCommonDrainSemaphore(s_kfsPickStartSemaphore);
    s_kfsInited = 1U;
}

uint8_t KfsTaskTriggerStart(void)
{
#if KFS_CTL
    if (KfsTaskCanTriggerStart() == 0U)
    {
        return 0U;
    }

    return (xSemaphoreGive(s_kfsPickStartSemaphore) == pdTRUE) ? 1U : 0U;
#else
    return 0U;
#endif
}

uint8_t KfsTaskTriggerVacuumPermit(void)
{
#if KFS_CTL
    if (KfsTaskCanTriggerVacuumPermit() == 0U)
    {
        return 0U;
    }

    return (xSemaphoreGive(s_kfsVacuumPermitSemaphore) == pdTRUE) ? 1U : 0U;
#else
    return 0U;
#endif
}

void KfsTask(void)
{
    if (s_kfsInited == 0U)
    {
        return;
    }

    if ((MechanismMotorStartupReady() == 0U) ||
        (DualDMMotorCtrlAllOnline() == 0U))
    {
        return;
    }

    KfsTaskEnforceIsolation();

    if (KfsTaskIsPickRunning(KfsFlowGetState()) == 0U)
    {
        KfsFlowState_e flow_state = KfsFlowGetState();

        if (flow_state == KFS_FLOW_STATE_IDLE)
        {
#if KFS_TEST
            if (s_kfsIdleEntryTick == 0U)
            {
                s_kfsIdleEntryTick = xTaskGetTickCount();
                return;
            }

            if (KfsCommonDelayElapsed(s_kfsIdleEntryTick,
                                      KFS_TEST_PICK_FIRST_START_DELAY_MS) != 0U)
            {
                KfsTaskStartFirstJob();
            }
            else
            {
                return;
            }
#else
            if (KfsCommonHasPermit(s_kfsPickStartSemaphore) != 0U)
            {
                KfsTaskStartFirstJob();
            }
            else
            {
                return;
            }
#endif
        }
        else if (flow_state == KFS_FLOW_STATE_PICK_FIRST_DONE)
        {
#if KFS_TEST
            if (s_kfsIdleEntryTick == 0U)
            {
                s_kfsIdleEntryTick = xTaskGetTickCount();
                return;
            }

            if (KfsCommonDelayElapsed(s_kfsIdleEntryTick, KFS_PICK_SECOND_DELAY_MS) != 0U)
            {
                KfsTaskStartSecondJob();
            }
            else
            {
                return;
            }
#else
            VacuumPumpOn();
            if (KfsCommonHasPermit(s_kfsPickStartSemaphore) != 0U)
            {

                KfsTaskStartSecondJob();
            }
            else
            {
                return;
            }
#endif
        }
        else
        {
            return;
        }
    }

    switch (s_kfsState)
    {
    case KFS_STATE_IDLE:
        break;

    case KFS_STATE_MOVE_ROTATE_TO_INIT_BEFORE_PICK:
        DualDMMotorCtrlSetDualPos(KFS_ROTATE_INIT_POS_A_RAD,
                                  KFS_ROTATE_INIT_POS_B_RAD,
                                  KFS_ROTATE_CMD_VEL_RADPS,
                                  KFS_IMU_INIT_TARGET_ROLL_DEG);
        KfsTaskSetState(KFS_STATE_WAIT_ROTATE_TO_INIT_BEFORE_PICK);
        break;

    case KFS_STATE_WAIT_ROTATE_TO_INIT_BEFORE_PICK:
        if (DualDMMotorCtrlIsTargetReached(KFS_ROTATE_ARRIVE_OFFSET_RAD) != 0U)
        {
            KfsTaskSetState(KFS_STATE_MOVE_GANTRY_TO_END);
            break;
        }

        DualDMMotorCtrlSetDualPos(KFS_ROTATE_INIT_POS_A_RAD,
                                  KFS_ROTATE_INIT_POS_B_RAD,
                                  KFS_ROTATE_CMD_VEL_RADPS,
                                  KFS_IMU_INIT_TARGET_ROLL_DEG);
        break;

    case KFS_STATE_MOVE_GANTRY_TO_END:
        MechanismMotorSetGantryPositionRad(MECHANISM_GANTRY_POS_MAX_RAD);
        KfsTaskSetState(KFS_STATE_WAIT_GANTRY_TO_END);
        break;

    case KFS_STATE_WAIT_GANTRY_TO_END:
        if (KfsTaskIsGantryAtTarget(MECHANISM_GANTRY_POS_MAX_RAD) != 0U)
        {
            KfsTaskSetState(KFS_STATE_MOVE_TELESCOPE_TO_END);
        }
        break;

    case KFS_STATE_MOVE_TELESCOPE_TO_END:
        KfsCommonDrainSemaphore(s_kfsVacuumPermitSemaphore);
        VacuumPumpOn();
        MechanismMotorSetTelescopePositionRad(MECHANISM_TELESCOPE_MAX_POS_RAD);
        KfsTaskSetState(KFS_STATE_WAIT_TELESCOPE_TO_END);
        break;

    case KFS_STATE_WAIT_TELESCOPE_TO_END:
        if (KfsCommonIsTelescopeAtTarget(MECHANISM_TELESCOPE_MAX_POS_RAD,
                                         KFS_TELESCOPE_ARRIVE_OFFSET_RAD) != 0U)
        {
            KfsTaskSetState(KFS_STATE_WAIT_VACUUM_ATTACHED);
        }
        break;

    case KFS_STATE_WAIT_VACUUM_ATTACHED:
#if KFS_CTL
        //手动调节偏移量，直到真空吸附稳定
        DualDMMotorCtrlApplyManualOffset(s_kfsManualOffsetCmdRad);
        if (xSemaphoreTake(s_kfsVacuumPermitSemaphore, 0U) == pdTRUE)
        {
            KfsTaskSetState(KFS_STATE_MOVE_TELESCOPE_TO_HOME);
        }
#else
        if (KfsCommonDelayElapsed(s_kfsStateEntryTick,
                                  KFS_TEST_VACUUM_PERMIT_DELAY_MS) != 0U)
        {
            KfsTaskSetState(KFS_STATE_MOVE_TELESCOPE_TO_HOME);
        }
#endif
        break;

    case KFS_STATE_MOVE_TELESCOPE_TO_HOME:
        MechanismMotorSetTelescopePositionRad(MECHANISM_TELESCOPE_MIN_POS_RAD);
        KfsTaskSetState(KFS_STATE_WAIT_TELESCOPE_TO_HOME);
        break;

    case KFS_STATE_WAIT_TELESCOPE_TO_HOME:
        if (KfsCommonIsTelescopeAtTarget(MECHANISM_TELESCOPE_MIN_POS_RAD,
                                         KFS_TELESCOPE_ARRIVE_OFFSET_RAD) != 0U)
        {
            if (KfsTaskIsSecondPickRunning(KfsFlowGetState()) != 0U)
            {
                KfsTaskSetState(KFS_STATE_MOVE_ROTATE_TO_MID);
            }
            else
            {
                KfsTaskSetState(KFS_STATE_MOVE_ROTATE_TO_PLACE);
            }
        }
        break;

    case KFS_STATE_MOVE_ROTATE_TO_MID:
        DualDMMotorCtrlSetDualPos(KFS_ROTATE_MID_POS_A_RAD,
                                  KFS_ROTATE_MID_POS_B_RAD,
                                  KFS_ROTATE_CMD_VEL_RADPS,
                                  KFS_IMU_INIT_TARGET_ROLL_DEG);
        KfsTaskSetState(KFS_STATE_WAIT_ROTATE_TO_MID);
        break;

    case KFS_STATE_WAIT_ROTATE_TO_MID:
        if (DualDMMotorCtrlIsTargetReached(KFS_ROTATE_ARRIVE_OFFSET_RAD) != 0U)
        {
            KfsTaskSetState(KFS_STATE_DONE);
            break;
        }

        DualDMMotorCtrlSetDualPos(KFS_ROTATE_MID_POS_A_RAD,
                                  KFS_ROTATE_MID_POS_B_RAD,
                                  KFS_ROTATE_CMD_VEL_RADPS,
                                  KFS_IMU_INIT_TARGET_ROLL_DEG);
        break;

    case KFS_STATE_MOVE_ROTATE_TO_PLACE:
        DualDMMotorCtrlSetDualPos(KFS_ROTATE_END_POS_A_RAD,
                                  KFS_ROTATE_END_POS_B_RAD,
                                  KFS_ROTATE_CMD_VEL_RADPS,
                                  KFS_IMU_END_TARGET_ROLL_DEG);
        KfsTaskSetState(KFS_STATE_WAIT_ROTATE_TO_PLACE);
        break;

    case KFS_STATE_WAIT_ROTATE_TO_PLACE:
        if (DualDMMotorCtrlIsTargetReached(KFS_ROTATE_ARRIVE_OFFSET_RAD) != 0U)
        {
            KfsTaskSetState(KFS_STATE_RELEASE_KFS);
            break;
        }

        DualDMMotorCtrlSetDualPos(KFS_ROTATE_END_POS_A_RAD,
                                  KFS_ROTATE_END_POS_B_RAD,
                                  KFS_ROTATE_CMD_VEL_RADPS,
                                  KFS_IMU_END_TARGET_ROLL_DEG);
        break;

    case KFS_STATE_RELEASE_KFS:
        if (s_kfsStateEntered == 0U)
        {
            VacuumPumpOff();
            s_kfsStateEntered = 1U;
            s_kfsStateEntryTick = xTaskGetTickCount();
            break;
        }

        if (KfsCommonDelayElapsed(s_kfsStateEntryTick,
                                  KFS_RELEASE_STABLE_DELAY_MS) == 0U)
        {
            break;
        }

        if (KfsFlowGetState() == KFS_FLOW_STATE_PICK_FIRST_RUNNING)
        {
            KfsTaskSetState(KFS_STATE_MOVE_ROTATE_TO_HOME);
        }
        else
        {
            KfsTaskSetState(KFS_STATE_DONE);
        }
        break;

    case KFS_STATE_MOVE_ROTATE_TO_HOME:
        DualDMMotorCtrlSetDualPos(KFS_ROTATE_INIT_POS_A_RAD,
                                  KFS_ROTATE_INIT_POS_B_RAD,
                                  KFS_ROTATE_CMD_VEL_RADPS,
                                  KFS_IMU_INIT_TARGET_ROLL_DEG);
        KfsTaskSetState(KFS_STATE_WAIT_ROTATE_TO_HOME);
        break;

    case KFS_STATE_WAIT_ROTATE_TO_HOME:
        if (DualDMMotorCtrlIsTargetReached(KFS_ROTATE_ARRIVE_OFFSET_RAD) != 0U)
        {
            KfsTaskSetState(KFS_STATE_DONE);
            break;
        }

        DualDMMotorCtrlSetDualPos(KFS_ROTATE_INIT_POS_A_RAD,
                                  KFS_ROTATE_INIT_POS_B_RAD,
                                  KFS_ROTATE_CMD_VEL_RADPS,
                                  KFS_IMU_INIT_TARGET_ROLL_DEG);
        break;

    case KFS_STATE_DONE:
        KfsTaskFinishCurrentJob();
        break;

    default:
        LOGWARNING("[kfs] invalid state=%u", (unsigned int)s_kfsState);
        KfsTaskAbortCurrentJob();
        break;
    }
}

/******************************** END OF FILE *********************************/
