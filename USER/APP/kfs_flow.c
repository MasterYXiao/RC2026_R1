/*******************************************************************************

                      Copyright (C), 2025-2026, NCU_Roboteam

*******************************************************************************
  File Name    : kfs_flow.c
  Version      : V20260527.1
  Author       : Codex
  Created Date : 2026-05-27
  Description  : KFS 取放总流程状态实现

*******************************************************************************/

#include "kfs_flow.h"

static volatile uint8_t s_kfsFlowState = (uint8_t)KFS_FLOW_STATE_IDLE;

void KfsFlowInit(void)
{
    s_kfsFlowState = (uint8_t)KFS_FLOW_STATE_IDLE;
}

KfsFlowState_e KfsFlowGetState(void)
{
    return (KfsFlowState_e)s_kfsFlowState;
}

void KfsFlowSetState(KfsFlowState_e state)
{
    s_kfsFlowState = (uint8_t)state;
}

/******************************** END OF FILE *********************************/
