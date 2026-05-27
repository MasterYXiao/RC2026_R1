/*******************************************************************************

                      Copyright (C), 2025-2026, NCU_Roboteam

*******************************************************************************
  File Name    : kfs_uart_cmd.h
  Version      : V20260504.1
  Author       : Codex
  Created Date : 2026-05-04
  Description  : USART1 KFS信号解析头文件
  Supplement   : 解析外部MCU发送的ASCII短命令并触发KFS任务信号

*******************************************************************************/

#ifndef KFS_UART_CMD_H
#define KFS_UART_CMD_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void KfsUartCmdInit(void);

void KfsUartCmdProcess(void);

void KfsUartCmdDecode(const uint8_t *data, uint16_t len);

#ifdef __cplusplus
}
#endif

#endif

/******************************** END OF FILE *********************************/
