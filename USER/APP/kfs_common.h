/*******************************************************************************

                      Copyright (C), 2025-2026, NCU_Roboteam

*******************************************************************************
  File Name    : kfs_common.h
  Version      : V20260527.1
  Author       : Codex
  Created Date : 2026-05-27
  Description  : KFS 任务公共辅助函数

*******************************************************************************/

#ifndef KFS_COMMON_H
#define KFS_COMMON_H

#include <stdint.h>

#include "FreeRTOS.h"
#include "semphr.h"
#include "mechanism_motor.h"

static inline float KfsCommonAbs(float value)
{
    return (value >= 0.0f) ? value : -value;
}

static inline uint8_t KfsCommonHasPermit(SemaphoreHandle_t semaphore)
{
    if (semaphore == NULL)
    {
        return 0U;
    }

    return (uxSemaphoreGetCount(semaphore) > 0U) ? 1U : 0U;
}

static inline void KfsCommonConsumePermit(SemaphoreHandle_t semaphore)
{
    if (semaphore == NULL)
    {
        return;
    }

    (void)xSemaphoreTake(semaphore, 0U);
}

static inline void KfsCommonDrainSemaphore(SemaphoreHandle_t semaphore)
{
    if (semaphore == NULL)
    {
        return;
    }

    while (xSemaphoreTake(semaphore, 0U) == pdTRUE)
    {
    }
}

static inline uint8_t KfsCommonDelayElapsed(TickType_t start_tick, uint32_t delay_ms)
{
    if (start_tick == 0U)
    {
        return 0U;
    }

    return ((TickType_t)(xTaskGetTickCount() - start_tick) >= pdMS_TO_TICKS(delay_ms)) ? 1U : 0U;
}

static inline float KfsCommonResolveGantryPosRad(const MechanismMotorState_t *state,
                                                 float zero_rad,
                                                 float dir_sign)
{
    if (state == NULL)
    {
        return 0.0f;
    }

    return dir_sign * (state->pos_rad - zero_rad);
}

static inline uint8_t KfsCommonIsTelescopeAtTarget(float target_rad, float arrive_offset_rad)
{
    MechanismMotorState_t telescope_state = {0};
    float target_min_rad = target_rad - arrive_offset_rad;
    float target_max_rad = target_rad + arrive_offset_rad;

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

#endif

/******************************** END OF FILE *********************************/
