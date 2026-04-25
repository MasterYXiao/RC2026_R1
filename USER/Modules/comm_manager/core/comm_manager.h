/*******************************************************************************

                      版权所有 (C), 2025-2026, NCU_Roboteam

 *******************************************************************************
  文 件 名: comm_manager.h
  版 本 号: 1.0.0
  作    者: Xuan
  生成日期: 2026-02-11
  功能描述: 通信管理模块头文件
  补    充: 协议版本 2.0.0

*******************************************************************************/

#ifndef __COMM_MANAGER_H
#define __COMM_MANAGER_H

#include <stdint.h>
#include <stdbool.h>
#include "transport_interface.h"
#include "protocol.h"

/********************************自定义函数************************************/

void Comm_Init(Transport_interface_t* transport);

void Comm_Send(uint8_t mid, uint8_t pid, const uint8_t* data, uint8_t len);

void Comm_Batch_Begin(void);

void Comm_Batch_End(void);

void Comm_ProcessRx(void);

void Comm_Process(void);

bool Comm_IsConnected(void);

bool Comm_HasRxOverflow(void);

/**
 * @brief 查询最近一段时间内是否收到过通信数据
 * @param timeout_ms 超时时间，单位毫秒
 * @return true 最近 timeout_ms 内收到过数据
 */
bool Comm_HasRecentRx(uint32_t timeout_ms);

#endif /* __COMM_MANAGER_H */

/******************************** 文件结束 ************************************/
