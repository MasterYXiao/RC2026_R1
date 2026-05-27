/*******************************************************************************

                      Copyright (C), 2025-2026, NCU_Roboteam

*******************************************************************************
  File Name    : kfs_task.h
  Version      : V20260527.1
  Author       : Codex
  Created Date : 2026-05-27
  Description  : KFS 抓取任务状态机接口

*******************************************************************************/

#ifndef KFS_TASK_H
#define KFS_TASK_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void KfsTaskInit(void);

void KfsTask(void);

uint8_t KfsTaskTriggerStart(void);

uint8_t KfsTaskTriggerVacuumPermit(void);

#ifdef __cplusplus
}
#endif

#endif

/******************************** END OF FILE *********************************/
