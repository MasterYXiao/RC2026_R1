/*******************************************************************************

                      版权所有 (C), 2025-2026, NCU_Roboteam

 *******************************************************************************
  文 件 名: transport_can.c
  版 本 号: 1.0.0
  作    者: Xuan
  生成日期: 2026-03-09
  功能描述: CAN传输层实现，基于 can_comm 字节流桥接
  补    充: 协议版本 2.0.0

*******************************************************************************/

/********************************包含头文件************************************/
#include "transport_can.h"
#include "can_comm.h"

/*******************************文件内变量************************************/
static CANCommInstance* g_can_comm_instance = NULL;
static uint8_t g_can_transport_inited = 0;

/********************************自定义函数************************************/
int CAN_TransportInit(void)
{
    CANComm_Init_Config_s can_comm_config = {
        .can_config = {
            .can_handle = &hcan1,
            .tx_id = 0x302,
            .rx_id = 0x301,
        },
        .send_data_len = 128,
        .recv_data_len = 128,
        .daemon_count = 10,
        .work_mode = CAN_COMM_MODE_STREAM,
        .stream_buffer_bytes = 128,
        .rx_timeout_ms = 10.0,
    };

    if (g_can_transport_inited != 0u)
    {
        return 0;
    }

    g_can_comm_instance = CANCommInit(&can_comm_config);
    if (g_can_comm_instance == NULL)
    {
        return -1;
    }

    g_can_transport_inited = 1u;
    return 0;
}

static int CAN_TransportSend(uint8_t* data, uint16_t len)
{
    if ((g_can_transport_inited == 0u) || (g_can_comm_instance == NULL))
    {
        return -1;
    }

    return CANCommSendEx(g_can_comm_instance, data, len) ? 0 : -1;
}

static int CAN_TransportReceive(uint8_t* buffer, uint16_t len)
{
    if ((g_can_transport_inited == 0u) || (g_can_comm_instance == NULL))
    {
        return 0;
    }

    return (int)CANCommRead(g_can_comm_instance, buffer, len);
}

Transport_interface_t g_can_transport = {
    .init = CAN_TransportInit,
    .send = CAN_TransportSend,
    .receive = CAN_TransportReceive,
    .rx_overflowed = NULL,
    .clear_rx_overflow = NULL,
};
