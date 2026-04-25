/*******************************************************************************

                      Copyright (C), 2025-2026, NCU_Roboteam

*******************************************************************************
  File Name    : kfs_task.h
  Version      : V20260418.2
  Author       : Codex
  Created Date : 2026-04-15
  Description  : KFS任务状态机头文件
  Supplement   : 负责抓取KFS顺序任务的阶段状态与触发接口

*******************************************************************************/

#ifndef KFS_TASK_H
#define KFS_TASK_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
    KFS_TASK_FLOW_STATE_IDLE = 0U,
    KFS_TASK_FLOW_STATE_PICK_FIRST_KFS_DONE = 1U,
    KFS_TASK_FLOW_STATE_PICK_SECOND_KFS_DONE = 2U,
    KFS_TASK_FLOW_STATE_PLACE_FIRST_KFS_DONE = 3U,
    KFS_TASK_FLOW_STATE_PLACE_SECOND_KFS_DONE = 4U,
    KFS_TASK_FLOW_STATE_LIFT_R2_DONE = 5U
} KfsTaskFlowState_e;

extern volatile uint8_t g_kfsTaskFlowState;

void KfsTaskInit(void);

void KfsTask(void);

uint8_t KfsTaskTriggerStart(void);

uint8_t KfsTaskTriggerSecondStart(void);

uint8_t KfsTaskTriggerVacuumPermit(void);

#ifdef __cplusplus
}
#endif

#endif

/******************************** END OF FILE *********************************/
