/*******************************************************************************

                      版权所有 (C), 2025-2026, NCU_Roboteam

*******************************************************************************
  文 件 名: transport_can.c
  版 本 号: 1.0.0
  作    者: Xuan
  生成日期: 2026-04-04
  功能描述: CAN传输层桩实现（当前MCU未启用CAN通信）
  补    充: 协议版本 2.0.0

*******************************************************************************/

#include "transport_can.h"

static bool CAN_TransportIsConnected(void)
{
    return false;
}

int CAN_TransportInit(void)
{
    return -1;
}

static int CAN_TransportSend(uint8_t* data, uint16_t len)
{
    (void)data;
    (void)len;
    return -1;
}

static int CAN_TransportReceive(uint8_t* buffer, uint16_t len)
{
    (void)buffer;
    (void)len;
    return 0;
}

Transport_interface_t g_can_transport = {
    .init = CAN_TransportInit,
    .send = CAN_TransportSend,
    .receive = CAN_TransportReceive,
    .rx_overflowed = NULL,
    .clear_rx_overflow = NULL,
    .is_connected = CAN_TransportIsConnected,
};
