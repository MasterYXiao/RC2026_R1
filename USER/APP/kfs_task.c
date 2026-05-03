/*******************************************************************************

                      Copyright (C), 2025-2026, NCU_Roboteam

*******************************************************************************
  File Name    : kfs_task.c
  Version      : V20260418.2
  Author       : Codex
  Created Date : 2026-04-15
  Description  : KFS抓取任务状态机
  Supplement   : 实现抓取第一个KFS与第二个KFS的顺序门控流程
*******************************************************************************/

#include "kfs_task.h"

#include "FreeRTOS.h"
#include "semphr.h"
#include "bsp_log.h"
#include "dual_dm_motor_ctrl.h"
#include "main.h"
#include "mechanism_actuator.h"
#include "mechanism_cfg.h"
#include "mechanism_motor.h"

/*============================== 宏定义 ===============================*/

#define KFS_ROTATE_CMD_VEL_RADPS            1.0f
#define KFS_ROTATE_END_POS_A_RAD            1.6f
#define KFS_ROTATE_END_POS_B_RAD            (-1.8f)
#define KFS_ROTATE_INIT_POS_A_RAD           (-1.5f)
#define KFS_ROTATE_INIT_POS_B_RAD           1.3f
/* 龙门到位阈值 */
#define KFS_GANTRY_ARRIVE_OFFSET_RAD        0.7f
#define KFS_GANTRY_SYNC_TOL_RAD             0.5f
/* 伸缩到位阈值 */
#define KFS_TELESCOPE_ARRIVE_OFFSET_RAD     0.7f
/* 双 DM 旋转到位阈值 */
#define KFS_ROTATE_ARRIVE_OFFSET_RAD        0.02f
#define KFS_ROTATE_SYNC_TOL_RAD             0.08f
#define KFS_FIRST_PICK_TEST_MODE            1U
#define KFS_SECOND_PICK_TEST_MODE           1U
#define KFS_SECOND_PICK_TEST_DELAY_MS       2000U
#define KFS_TEST_STEP_DELAY_MS              1000U
#define KFS_VACUUM_TEST_DELAY_MS            3000U

/*============================ 类型定义 ==============================*/

typedef enum
{
    KFS_PICK_JOB_NONE = 0U,
    KFS_PICK_JOB_FIRST,
    KFS_PICK_JOB_SECOND
} KfsPickJob_e;

typedef enum
{
    KFS_STATE_IDLE = 0U,
    KFS_STATE_MOVE_GANTRY_TO_END,
    KFS_STATE_WAIT_GANTRY_TO_END,
    KFS_STATE_MOVE_TELESCOPE_TO_END,
    KFS_STATE_WAIT_TELESCOPE_TO_END,
    KFS_STATE_WAIT_MANUAL_VACUUM_PERMIT,
    KFS_STATE_VACUUM_ON_AND_CHECK,
    KFS_STATE_MOVE_TELESCOPE_TO_HOME,
    KFS_STATE_WAIT_TELESCOPE_TO_HOME,
    KFS_STATE_MOVE_ROTATE_TO_PI,
    KFS_STATE_WAIT_ROTATE_TO_PI,
    KFS_STATE_RELEASE_KFS,
    KFS_STATE_MOVE_ROTATE_TO_HOME,
    KFS_STATE_WAIT_ROTATE_TO_HOME,
    KFS_STATE_MOVE_TELESCOPE_TO_END_RESTORE,
    KFS_STATE_WAIT_TELESCOPE_TO_END_RESTORE,
    KFS_STATE_DONE
} KfsState_e;

/*============================ 全局变量 ==============================*/

volatile uint8_t g_kfsTaskFlowState = (uint8_t)KFS_TASK_FLOW_STATE_IDLE;

/*============================ 静态变量 ==============================*/

static SemaphoreHandle_t s_kfsPickFirstStartSemaphore = NULL;
static SemaphoreHandle_t s_kfsPickSecondStartSemaphore = NULL;
static SemaphoreHandle_t s_kfsVacuumPermitSemaphore = NULL;
static KfsPickJob_e s_kfsCurrentJob = KFS_PICK_JOB_NONE;
static KfsState_e s_kfsState = KFS_STATE_IDLE;
static uint8_t s_kfsInited = 0U;
static uint8_t s_kfsTaskActive = 0U;
static uint8_t s_kfsStateEntered = 0U;
static TickType_t s_kfsStateEntryTick = 0U;
static TickType_t s_kfsIdleEntryTick = 0U;

/*========================== 静态函数声明 ============================*/

static float KfsTaskAbs(float value);
static uint8_t KfsTaskHasPermit(SemaphoreHandle_t semaphore);
static void KfsTaskConsumePermit(SemaphoreHandle_t semaphore);
static void KfsTaskDrainSemaphore(SemaphoreHandle_t semaphore);
static void KfsTaskSetState(KfsState_e next_state);
static void KfsTaskResetRuntime(void);
static void KfsTaskEnforceIsolation(void);
static void KfsTaskStartJob(KfsPickJob_e job);
static uint8_t KfsTaskCanTriggerFirstStart(void);
static uint8_t KfsTaskCanTriggerSecondStart(void);
static uint8_t KfsTaskCanTriggerVacuumPermit(void);
static float KfsTaskResolveGantryPosRad(const MechanismMotorState_t *state, float zero_rad, float dir_sign);
static uint8_t KfsTaskIsGantryAtTarget(float target_rad);
static uint8_t KfsTaskIsTelescopeAtTarget(float target_rad);
static uint8_t KfsTaskDelayElapsed(TickType_t start_tick, uint32_t delay_ms);
static void KfsTaskFinishCurrentJob(void);
static void KfsTaskAbortCurrentJob(void);

/*========================== 静态函数实现 ============================*/

/**
 * @brief   计算浮点数绝对值
 * @param   value: 输入数值
 * @retval  数值绝对值
 * @note    用于位置误差与同步误差判断
 */
static float KfsTaskAbs(float value)
{
    return (value >= 0.0f) ? value : -value;
}

/**
 * @brief   查询二值信号量是否已有许可
 * @param   semaphore: 目标信号量
 * @retval  1-有许可 0-无许可
 * @note    该函数只读，不消费信号量
 */
static uint8_t KfsTaskHasPermit(SemaphoreHandle_t semaphore)
{
    if (semaphore == NULL)
    {
        return 0U;
    }

    return (uxSemaphoreGetCount(semaphore) > 0U) ? 1U : 0U;
}

/**
 * @brief   消费一次信号量许可
 * @param   semaphore: 目标信号量
 * @retval  无
 * @note    主要用于任务完成或任务中止后的清理
 */
static void KfsTaskConsumePermit(SemaphoreHandle_t semaphore)
{
    if (semaphore == NULL)
    {
        return;
    }

    (void)xSemaphoreTake(semaphore, 0U);
}

/**
 * @brief   清空信号量中的所有残留许可
 * @param   semaphore: 目标信号量
 * @retval  无
 * @note    用于阶段隔离，避免后续误触发
 */
static void KfsTaskDrainSemaphore(SemaphoreHandle_t semaphore)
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
 * @brief   切换状态机状态
 * @param   next_state: 下一状态
 * @retval  无
 * @note    切换状态时同时刷新进入标志与进入时间
 */
static void KfsTaskSetState(KfsState_e next_state)
{
    s_kfsState = next_state;
    s_kfsStateEntered = 0U;
    s_kfsStateEntryTick = xTaskGetTickCount();
}

/**
 * @brief   复位当前任务运行态
 * @retval  无
 * @note    不修改总流程状态，仅清理当前任务上下文
 */
static void KfsTaskResetRuntime(void)
{
    s_kfsTaskActive = 0U;
    s_kfsStateEntered = 0U;
    s_kfsCurrentJob = KFS_PICK_JOB_NONE;
    s_kfsState = KFS_STATE_IDLE;
    s_kfsStateEntryTick = 0U;
    s_kfsIdleEntryTick = 0U;

    VacuumPumpOff();
    KfsTaskDrainSemaphore(s_kfsVacuumPermitSemaphore);
}

/**
 * @brief   执行第一抓与第二抓之间的隔离保护
 * @retval  无
 * @note    当前阶段非法的启动许可会在这里被主动清掉
 */
static void KfsTaskEnforceIsolation(void)
{
    if (s_kfsTaskActive != 0U)
    {
        if (s_kfsCurrentJob == KFS_PICK_JOB_FIRST)
        {
            KfsTaskDrainSemaphore(s_kfsPickSecondStartSemaphore);
        }
        else if (s_kfsCurrentJob == KFS_PICK_JOB_SECOND)
        {
            KfsTaskDrainSemaphore(s_kfsPickFirstStartSemaphore);
        }
        return;
    }

    switch ((KfsTaskFlowState_e)g_kfsTaskFlowState)
    {
    case KFS_TASK_FLOW_STATE_IDLE:
        KfsTaskDrainSemaphore(s_kfsPickSecondStartSemaphore);
        break;

    case KFS_TASK_FLOW_STATE_PICK_FIRST_KFS_DONE:
        KfsTaskDrainSemaphore(s_kfsPickFirstStartSemaphore);
        break;

    default:
        KfsTaskDrainSemaphore(s_kfsPickFirstStartSemaphore);
        KfsTaskDrainSemaphore(s_kfsPickSecondStartSemaphore);
        break;
    }
}

/**
 * @brief   启动指定抓取任务
 * @param   job: 抓取任务类型
 * @retval  无
 * @note    所有抓取任务都从龙门到末端状态开始
 */
static void KfsTaskStartJob(KfsPickJob_e job)
{
    s_kfsTaskActive = 1U;
    s_kfsCurrentJob = job;
    s_kfsIdleEntryTick = 0U;

    /* 第二抓复用第一抓结束姿态，直接等待真空许可 */
    if (job == KFS_PICK_JOB_SECOND)
    {
        KfsTaskSetState(KFS_STATE_WAIT_MANUAL_VACUUM_PERMIT);
    }
    else
    {
        KfsTaskSetState(KFS_STATE_MOVE_GANTRY_TO_END);
    }

    if (job == KFS_PICK_JOB_FIRST)
    {
        LOGINFO("[kfs] pick first kfs task started");
    }
    else if (job == KFS_PICK_JOB_SECOND)
    {
        LOGINFO("[kfs] pick second kfs task started");
    }
}

/**
 * @brief   判断当前是否允许触发第一抓
 * @retval  1-允许 0-不允许
 */
static uint8_t KfsTaskCanTriggerFirstStart(void)
{
    if ((s_kfsInited == 0U) ||
        (s_kfsPickFirstStartSemaphore == NULL))
    {
        return 0U;
    }

    if (g_kfsTaskFlowState != (uint8_t)KFS_TASK_FLOW_STATE_IDLE)
    {
        return 0U;
    }

    if ((s_kfsTaskActive != 0U) || (s_kfsCurrentJob != KFS_PICK_JOB_NONE))
    {
        return 0U;
    }

    if (KfsTaskHasPermit(s_kfsPickFirstStartSemaphore) != 0U)
    {
        return 0U;
    }

    return 1U;
}

/**
 * @brief   判断当前是否允许触发第二抓
 * @retval  1-允许 0-不允许
 */
static uint8_t KfsTaskCanTriggerSecondStart(void)
{
    if ((s_kfsInited == 0U) ||
        (s_kfsPickSecondStartSemaphore == NULL))
    {
        return 0U;
    }

    if (g_kfsTaskFlowState != (uint8_t)KFS_TASK_FLOW_STATE_PICK_FIRST_KFS_DONE)
    {
        return 0U;
    }

    if ((s_kfsTaskActive != 0U) || (s_kfsCurrentJob != KFS_PICK_JOB_NONE))
    {
        return 0U;
    }

    if (KfsTaskHasPermit(s_kfsPickSecondStartSemaphore) != 0U)
    {
        return 0U;
    }

    return 1U;
}

/**
 * @brief   判断当前是否允许触发真空许可
 * @retval  1-允许 0-不允许
 * @note    仅在等待真空许可状态下有效
 */
static uint8_t KfsTaskCanTriggerVacuumPermit(void)
{
    if ((s_kfsInited == 0U) ||
        (s_kfsVacuumPermitSemaphore == NULL))
    {
        return 0U;
    }

    if ((s_kfsTaskActive == 0U) ||
        (s_kfsCurrentJob == KFS_PICK_JOB_NONE) ||
        (s_kfsState != KFS_STATE_WAIT_MANUAL_VACUUM_PERMIT))
    {
        return 0U;
    }

    if (KfsTaskHasPermit(s_kfsVacuumPermitSemaphore) != 0U)
    {
        return 0U;
    }

    return 1U;
}

/**
 * @brief   计算龙门机构在机构坐标系下的位置
 * @param   state: 电机反馈状态
 * @param   zero_rad: 零位偏置
 * @param   dir_sign: 方向符号
 * @retval  机构坐标下的位置值
 */
static float KfsTaskResolveGantryPosRad(const MechanismMotorState_t *state, float zero_rad, float dir_sign)
{
    if (state == NULL)
    {
        return 0.0f;
    }

    return dir_sign * (state->pos_rad - zero_rad);
}

/**
 * @brief   计算旋转机构在机构坐标系下的角度
 * @param   state: 电机反馈状态
 * @param   zero_rad: 零位偏置
 * @param   dir_sign: 方向符号
 * @retval  机构坐标下的角度值
 */

/**
 * @brief   判断龙门机构是否到位
 * @param   target_rad: 目标位置
 * @retval  1-到位 0-未到位
 * @note    同时检查中心位置误差与双电机同步误差
 */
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

    motor_a_pos_rad = KfsTaskResolveGantryPosRad(&motor_a_state,
                                                 MECHANISM_GANTRY_MOTOR_A_ZERO_RAD,
                                                 MECHANISM_GANTRY_MOTOR_A_DIR_SIGN);
    motor_b_pos_rad = KfsTaskResolveGantryPosRad(&motor_b_state,
                                                 MECHANISM_GANTRY_MOTOR_B_ZERO_RAD,
                                                 MECHANISM_GANTRY_MOTOR_B_DIR_SIGN);
    center_pos_rad = 0.5f * (motor_a_pos_rad + motor_b_pos_rad);
    sync_err_rad = KfsTaskAbs(motor_a_pos_rad - motor_b_pos_rad);

    if ((center_pos_rad >= target_min_rad) &&
        (center_pos_rad <= target_max_rad) &&
        (sync_err_rad <= KFS_GANTRY_SYNC_TOL_RAD))
    {
        return 1U;
    }

    return 0U;
}

/**
 * @brief   判断伸缩机构是否到位
 * @param   target_rad: 目标位置
 * @retval  1-到位 0-未到位
 */
static uint8_t KfsTaskIsTelescopeAtTarget(float target_rad)
{
    MechanismMotorState_t telescope_state = {0};
    float target_min_rad = target_rad - KFS_TELESCOPE_ARRIVE_OFFSET_RAD;
    float target_max_rad = target_rad + KFS_TELESCOPE_ARRIVE_OFFSET_RAD;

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
 * @brief   判断延时是否到达
 * @param   start_tick: 起始 tick
 * @param   delay_ms: 延时时间，单位 ms
 * @retval  1-到时 0-未到时
 */
static uint8_t KfsTaskDelayElapsed(TickType_t start_tick, uint32_t delay_ms)
{
    if (start_tick == 0U)
    {
        return 0U;
    }

    return ((TickType_t)(xTaskGetTickCount() - start_tick) >= pdMS_TO_TICKS(delay_ms)) ? 1U : 0U;
}

/**
 * @brief   完成当前抓取任务并推进总流程
 * @retval  无
 * @note    第一抓和第二抓会在此更新不同的总流程阶段
 */
static void KfsTaskFinishCurrentJob(void)
{
    KfsPickJob_e finished_job = s_kfsCurrentJob;

    if (finished_job == KFS_PICK_JOB_FIRST)
    {
        g_kfsTaskFlowState = (uint8_t)KFS_TASK_FLOW_STATE_PICK_FIRST_KFS_DONE;
        KfsTaskConsumePermit(s_kfsPickFirstStartSemaphore);
        KfsTaskResetRuntime();
        LOGINFO("[kfs] first kfs task completed");
        return;
    }

    if (finished_job == KFS_PICK_JOB_SECOND)
    {
        g_kfsTaskFlowState = (uint8_t)KFS_TASK_FLOW_STATE_PICK_SECOND_KFS_DONE;
        KfsTaskConsumePermit(s_kfsPickSecondStartSemaphore);
        KfsTaskResetRuntime();
        LOGINFO("[kfs] second kfs task completed");
        return;
    }

    KfsTaskResetRuntime();
}

/**
 * @brief   中止当前任务并清理许可
 * @retval  无
 * @note    发生非法状态时用于收尾，避免残留许可再次触发
 */
static void KfsTaskAbortCurrentJob(void)
{
    if (s_kfsCurrentJob == KFS_PICK_JOB_FIRST)
    {
        KfsTaskConsumePermit(s_kfsPickFirstStartSemaphore);
    }
    else if (s_kfsCurrentJob == KFS_PICK_JOB_SECOND)
    {
        KfsTaskConsumePermit(s_kfsPickSecondStartSemaphore);
    }

    KfsTaskResetRuntime();
}

/*========================== 对外接口实现 ============================*/

/**
 * @brief   初始化KFS任务状态机
 * @retval  无
 * @note    创建启动信号量和真空许可信号量，并复位运行时状态
 */
void KfsTaskInit(void)
{
    if (s_kfsInited != 0U)
    {
        return;
    }

    s_kfsPickFirstStartSemaphore = xSemaphoreCreateBinary();
    s_kfsPickSecondStartSemaphore = xSemaphoreCreateBinary();
    s_kfsVacuumPermitSemaphore = xSemaphoreCreateBinary();

    if ((s_kfsPickFirstStartSemaphore == NULL) ||
        (s_kfsPickSecondStartSemaphore == NULL) ||
        (s_kfsVacuumPermitSemaphore == NULL))
    {
        LOGBOOTERROR("[kfs] failed to create task semaphores");
        Error_Handler();
    }

    g_kfsTaskFlowState = (uint8_t)KFS_TASK_FLOW_STATE_IDLE;
    KfsTaskResetRuntime();
    s_kfsInited = 1U;
}

/**
 * @brief   触发第一抓启动许可
 * @retval  1-成功 0-失败
 */
uint8_t KfsTaskTriggerStart(void)
{
    if (KfsTaskCanTriggerFirstStart() == 0U)
    {
        return 0U;
    }

    if (xSemaphoreGive(s_kfsPickFirstStartSemaphore) != pdTRUE)
    {
        return 0U;
    }

    return 1U;
}

/**
 * @brief   触发第二抓启动许可
 * @retval  1-成功 0-失败
 */
uint8_t KfsTaskTriggerSecondStart(void)
{
    if (KfsTaskCanTriggerSecondStart() == 0U)
    {
        return 0U;
    }

    if (xSemaphoreGive(s_kfsPickSecondStartSemaphore) != pdTRUE)
    {
        return 0U;
    }

    return 1U;
}

/**
 * @brief   触发真空动作许可
 * @retval  1-成功 0-失败
 */
uint8_t KfsTaskTriggerVacuumPermit(void)
{
    if (KfsTaskCanTriggerVacuumPermit() == 0U)
    {
        return 0U;
    }

    if (xSemaphoreGive(s_kfsVacuumPermitSemaphore) != pdTRUE)
    {
        return 0U;
    }

    return 1U;
}

/**
 * @brief   KFS任务状态机周期函数
 * @retval  无
 * @note    每个控制周期调用一次，按总流程阶段推进第一抓或第二抓
 */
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

    /* 空闲时根据总流程阶段选择可执行的抓取任务 */
    if (s_kfsTaskActive == 0U)
    {
        if ((KfsTaskFlowState_e)g_kfsTaskFlowState == KFS_TASK_FLOW_STATE_IDLE)
        {
            /* 第一抓测试模式下，上电后立即自动启动 */
            if (KFS_FIRST_PICK_TEST_MODE != 0U)
            {
                KfsTaskStartJob(KFS_PICK_JOB_FIRST);
            }
            /* 正常模式下，由第一抓启动信号量触发 */
            else if (KfsTaskHasPermit(s_kfsPickFirstStartSemaphore) != 0U)
            {
                KfsTaskStartJob(KFS_PICK_JOB_FIRST);
            }
        }
        /* 第二抓测试模式下，第一抓完成后延时自动启动 */
        else if (((KfsTaskFlowState_e)g_kfsTaskFlowState == KFS_TASK_FLOW_STATE_PICK_FIRST_KFS_DONE) &&
                 (KFS_SECOND_PICK_TEST_MODE != 0U))
        {
            if (s_kfsIdleEntryTick == 0U)
            {
                s_kfsIdleEntryTick = xTaskGetTickCount();
                return;
            }

            if (KfsTaskDelayElapsed(s_kfsIdleEntryTick, KFS_SECOND_PICK_TEST_DELAY_MS) != 0U)
            {
                KfsTaskStartJob(KFS_PICK_JOB_SECOND);
            }
        }
        /* 正常模式下，第二抓仍由启动信号量触发 */
        else if (((KfsTaskFlowState_e)g_kfsTaskFlowState == KFS_TASK_FLOW_STATE_PICK_FIRST_KFS_DONE) &&
                 (KfsTaskHasPermit(s_kfsPickSecondStartSemaphore) != 0U))
        {
            KfsTaskStartJob(KFS_PICK_JOB_SECOND);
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

    case KFS_STATE_MOVE_GANTRY_TO_END:
        /* 龙门先伸到末端，为后续抓取动作预留空间 */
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
        /* 伸缩机构伸到末端，靠近目标KFS */
        MechanismMotorSetTelescopePositionRad(MECHANISM_TELESCOPE_MAX_POS_RAD);
        KfsTaskSetState(KFS_STATE_WAIT_TELESCOPE_TO_END);
        break;

    case KFS_STATE_WAIT_TELESCOPE_TO_END:
        if (KfsTaskIsTelescopeAtTarget(13.8f) != 0U)
        {
            KfsTaskSetState(KFS_STATE_WAIT_MANUAL_VACUUM_PERMIT);
        }
        break;

    case KFS_STATE_WAIT_MANUAL_VACUUM_PERMIT:
        /* 抓取测试模式下自动延时放行真空许可 */
        if (((KFS_FIRST_PICK_TEST_MODE != 0U) &&
             (s_kfsCurrentJob == KFS_PICK_JOB_FIRST)) ||
            ((KFS_SECOND_PICK_TEST_MODE != 0U) &&
             (s_kfsCurrentJob == KFS_PICK_JOB_SECOND)))
        {
            if ((s_kfsStateEntered == 0U) || (s_kfsStateEntryTick == 0U))
            {
                s_kfsStateEntered = 1U;
                s_kfsStateEntryTick = xTaskGetTickCount();
                break;
            }

            if (KfsTaskDelayElapsed(s_kfsStateEntryTick, KFS_TEST_STEP_DELAY_MS) != 0U)
            {
                KfsTaskSetState(KFS_STATE_VACUUM_ON_AND_CHECK);
            }
        }
        else if (xSemaphoreTake(s_kfsVacuumPermitSemaphore, 0U) == pdTRUE)
        {
            KfsTaskSetState(KFS_STATE_VACUUM_ON_AND_CHECK);
        }
        break;

    case KFS_STATE_VACUUM_ON_AND_CHECK:
        /* 先开真空泵，再检查是否吸附成功 */
        if (s_kfsStateEntered == 0U)
        {
            // VacuumPumpOn();
            s_kfsStateEntered = 1U;
            s_kfsStateEntryTick = xTaskGetTickCount();
            break;
        }

        if (KfsTaskDelayElapsed(s_kfsStateEntryTick, KFS_VACUUM_TEST_DELAY_MS) != 0U)
        {
            // if (VacuumPumpGetState() != 0U)
            // {
            KfsTaskSetState(KFS_STATE_MOVE_TELESCOPE_TO_HOME);
            // }
            // else
            // {
            //     VacuumPumpOff();
            //     KfsTaskSetState(KFS_STATE_WAIT_MANUAL_VACUUM_PERMIT);
            // }
        }
        break;

    case KFS_STATE_MOVE_TELESCOPE_TO_HOME:
        /* 吸附成功后先回收伸缩机构 */
        MechanismMotorSetTelescopePositionRad(MECHANISM_TELESCOPE_MIN_POS_RAD);
        KfsTaskSetState(KFS_STATE_WAIT_TELESCOPE_TO_HOME);
        break;

    case KFS_STATE_WAIT_TELESCOPE_TO_HOME:
        if (KfsTaskIsTelescopeAtTarget(0.5f) != 0U)
        {
            KfsTaskSetState(KFS_STATE_MOVE_ROTATE_TO_PI);
        }
        break;

    case KFS_STATE_MOVE_ROTATE_TO_PI:
        /* 机械臂旋转到放置角度 */
        DualDMMotorCtrlSetDualPos(KFS_ROTATE_END_POS_A_RAD,
                                  KFS_ROTATE_END_POS_B_RAD,
                                  KFS_ROTATE_CMD_VEL_RADPS);
        KfsTaskSetState(KFS_STATE_WAIT_ROTATE_TO_PI);
        break;

    case KFS_STATE_WAIT_ROTATE_TO_PI:
        if (DualDMMotorCtrlIsTargetReached(KFS_ROTATE_ARRIVE_OFFSET_RAD) != 0U)
        {
            KfsTaskSetState(KFS_STATE_RELEASE_KFS);
            break;
        }
        DualDMMotorCtrlSetDualPos(KFS_ROTATE_END_POS_A_RAD,
                                  KFS_ROTATE_END_POS_B_RAD,
                                  KFS_ROTATE_CMD_VEL_RADPS);
        break;

    case KFS_STATE_RELEASE_KFS:
        /* 关闭真空泵释放KFS，第一抓之后还需要恢复姿态 */
        if (s_kfsStateEntered == 0U)
        {
            // VacuumPumpOff();
            s_kfsStateEntered = 1U;
            s_kfsStateEntryTick = xTaskGetTickCount();
            break;
        }

        if (KfsTaskDelayElapsed(s_kfsStateEntryTick, KFS_VACUUM_TEST_DELAY_MS) == 0U)
        {
            break;
        }

        if (s_kfsCurrentJob == KFS_PICK_JOB_FIRST)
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
                                  KFS_ROTATE_CMD_VEL_RADPS);
        KfsTaskSetState(KFS_STATE_WAIT_ROTATE_TO_HOME);
        break;

    case KFS_STATE_WAIT_ROTATE_TO_HOME:
        if (DualDMMotorCtrlIsTargetReached(KFS_ROTATE_ARRIVE_OFFSET_RAD) != 0U)
        {
            KfsTaskSetState(KFS_STATE_MOVE_TELESCOPE_TO_END_RESTORE);
            break;
        }
        DualDMMotorCtrlSetDualPos(KFS_ROTATE_INIT_POS_A_RAD,
                                  KFS_ROTATE_INIT_POS_B_RAD,
                                  KFS_ROTATE_CMD_VEL_RADPS);
        break;

    case KFS_STATE_MOVE_TELESCOPE_TO_END_RESTORE:
        /* 第一抓完成后再把伸缩机构伸回末端 */
        MechanismMotorSetTelescopePositionRad(MECHANISM_TELESCOPE_MAX_POS_RAD);
        KfsTaskSetState(KFS_STATE_WAIT_TELESCOPE_TO_END_RESTORE);
        break;

    case KFS_STATE_WAIT_TELESCOPE_TO_END_RESTORE:
        if (KfsTaskIsTelescopeAtTarget(MECHANISM_TELESCOPE_MAX_POS_RAD) != 0U)
        {
            KfsTaskSetState(KFS_STATE_DONE);
        }
        break;

    case KFS_STATE_DONE:
        /* 当前抓取任务完成，推进总流程并清理运行态 */
        KfsTaskFinishCurrentJob();
        break;

    default:
        LOGWARNING("[kfs] invalid state=%u", (unsigned int)s_kfsState);
        KfsTaskAbortCurrentJob();
        break;
    }
}

/******************************** END OF FILE *********************************/
