/*******************************************************************************

                      Copyright (C), 2025-2026, NCU_Roboteam

*******************************************************************************
  File Name    : kfs_place_task.h
  Version      : V20260505.1
  Author       : Codex
  Created Date : 2026-05-05
  Description  : KFS放置任务状态机接口
  Supplement   : 通过USART6指令触发两次KFS放置流程

*******************************************************************************/

#ifndef KFS_PLACE_TASK_H
#define KFS_PLACE_TASK_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void KfsPlaceTaskInit(void);

void KfsPlaceTask(void);

uint8_t KfsPlaceTaskTriggerFirstStart(void);

uint8_t KfsPlaceTaskTriggerSecondStart(void);

uint8_t KfsPlaceTaskTriggerRelease(void);

#ifdef __cplusplus
}
#endif

#endif

/******************************** END OF FILE *********************************/
