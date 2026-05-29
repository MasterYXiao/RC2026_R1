/*******************************************************************************

                      Copyright (C), 2025-2026, NCU_Roboteam

*******************************************************************************
  File Name    : kfs_flow.h
  Version      : V20260527.1
  Author       : Codex
  Created Date : 2026-05-27
  Description  : KFS 取放总流程状态接口
  Supplement   : 为抓取与放置状态机提供统一的阶段状态读写

*******************************************************************************/

#ifndef KFS_FLOW_H
#define KFS_FLOW_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
    KFS_FLOW_STATE_IDLE = 0U,
    KFS_FLOW_STATE_PICK_FIRST_RUNNING,
    KFS_FLOW_STATE_PICK_FIRST_DONE,
    KFS_FLOW_STATE_PICK_SECOND_RUNNING,
    KFS_FLOW_STATE_PICK_SECOND_DONE,
    KFS_FLOW_STATE_PLACE_FIRST_RUNNING,
    KFS_FLOW_STATE_PLACE_FIRST_DONE,
    KFS_FLOW_STATE_PLACE_SECOND_RUNNING,
    KFS_FLOW_STATE_PLACE_SECOND_DONE
} KfsFlowState_e;

void KfsFlowInit(void);

KfsFlowState_e KfsFlowGetState(void);

void KfsFlowSetState(KfsFlowState_e state);

#ifdef __cplusplus
}
#endif

#endif

/******************************** END OF FILE *********************************/
