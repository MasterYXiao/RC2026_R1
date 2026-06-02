/*******************************************************************************

                      Copyright (C), 2025-2026, NCU_Roboteam

*******************************************************************************
  File Name    : kfs_uart_cmd.h
  Version      : V20260527.1
  Author       : Codex
  Created Date : 2026-05-27
  Description  : USART1 KFS 命令解析接口

*******************************************************************************/

#ifndef KFS_UART_CMD_H
#define KFS_UART_CMD_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

extern float s_kfsManualOffsetCmdRad;

void KfsUartCmdInit(void);

void KfsUartCmdProcess(void);

void KfsUartCmdDecode(const uint8_t *data, uint16_t len);

#ifdef __cplusplus
}
#endif

#endif

/******************************** END OF FILE *********************************/
