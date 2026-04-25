/**
 * @file can_comm.h
 * @author Neo neozng1@hnu.edu.cn
 * @brief  用于多机CAN通信的收发模块
 * @version 0.1
 * @date 2022-11-27
 *
 * @copyright Copyright (c) 2022 HNUYueLu EC all rights reserved
 *
 */
#ifndef CAN_COMM_H
#define CAN_COMM_H

#include "bsp_can.h"
#include "daemon.h"

#define MX_CAN_COMM_COUNT 4 // 注意均衡负载,一条总线上不要挂载过多的外设

#define CAN_COMM_LEGACY_MAX_BUFFSIZE 60U
#define CAN_COMM_STREAM_BUFFER_BYTES 128U
#define CAN_COMM_FRAME_QUEUE_DEPTH 4U
#define CAN_COMM_MAX_BUFFSIZE CAN_COMM_STREAM_BUFFER_BYTES
#define CAN_COMM_HEADER 's'
#define CAN_COMM_TAIL 'e'
#define CAN_COMM_OFFSET_BYTES 4U
#define CAN_COMM_STREAM_RX_TIMEOUT_MS 10.0f

typedef enum
{
    CAN_COMM_MODE_LEGACY = 0,
    CAN_COMM_MODE_STREAM = 1,
} CANComm_Mode_e;

#ifndef CAN_COMM_DEFAULT_WORK_MODE
#define CAN_COMM_DEFAULT_WORK_MODE CAN_COMM_MODE_LEGACY
#endif

/* CAN comm 结构体, 拥有CAN comm的app应该包含一个CAN comm指针 */
typedef struct
{
    CANInstance *can_ins;
    uint16_t send_data_len;
    uint16_t send_buf_len;
    uint8_t raw_sendbuf[CAN_COMM_MAX_BUFFSIZE + CAN_COMM_OFFSET_BYTES]; // 额外4个bytes保存帧头帧尾和校验和
    uint16_t recv_data_len;
    uint16_t recv_buf_len;
    uint8_t raw_recvbuf[CAN_COMM_MAX_BUFFSIZE];
    uint8_t unpacked_recv_data[CAN_COMM_MAX_BUFFSIZE];
    uint8_t recv_state;
    uint16_t cur_recv_len;
    uint8_t update_flag;
    uint8_t work_mode;
    uint8_t rx_expected_len;
    uint8_t rx_crc;
    uint16_t tx_data_len;
    uint16_t rx_data_len;
    uint16_t stream_buffer_bytes;
    float rx_timeout_ms;
    float last_rx_tick_ms;
    uint8_t rx_fifo[CAN_COMM_MAX_BUFFSIZE];
    uint16_t rx_fifo_head;
    uint16_t rx_fifo_tail;
    uint16_t rx_fifo_bytes;
    uint16_t rx_frame_len_queue[CAN_COMM_FRAME_QUEUE_DEPTH];
    uint8_t rx_frame_head;
    uint8_t rx_frame_tail;
    uint8_t rx_frame_count;
    uint32_t rx_error_count;
    DaemonInstance *comm_daemon;
} CANCommInstance;

/* CAN comm 初始化结构体 */
typedef struct
{
    CAN_Init_Config_s can_config; // CAN初始化结构体
    uint16_t send_data_len;       // 发送数据长度
    uint16_t recv_data_len;       // 接收数据长度

    uint16_t daemon_count; // 守护进程计数,用于初始化守护进程
    uint8_t work_mode;
    uint16_t stream_buffer_bytes;
    float rx_timeout_ms;
} CANComm_Init_Config_s;

/**
 * @brief 初始化CANComm
 *
 * @param config CANComm初始化结构体
 * @return CANCommInstance*
 */
CANCommInstance *CANCommInit(CANComm_Init_Config_s *comm_config);

/**
 * @brief 通过CANComm发送数据
 *
 * @param instance cancomm实例
 * @param data 注意此地址的有效数据长度需要和初始化时传入的datalen相同
 */
void CANCommSend(CANCommInstance *instance, uint8_t *data);

uint8_t CANCommSendEx(CANCommInstance *instance, const uint8_t *data, uint16_t len);

/**
 * @brief 获取CANComm接收的数据,需要自己使用强制类型转换将返回的void指针转换成指定类型
 *
 * @return void* 返回的数据指针
 * @attention 注意如果希望直接通过转换指针访问数据,如果数据是union或struct,要检查是否使用了pack(n)
 *            CANComm接收到的数据可以看作是pack(1)之后的,是连续存放的.
 *            如果使用了pack(n)可能会导致数据错乱,并且无法使用强制类型转换通过memcpy直接访问,转而需要手动解包.
 *            强烈建议通过CANComm传输的数据使用pack(1)
 */
void *CANCommGet(CANCommInstance *instance);

uint16_t CANCommAvailable(const CANCommInstance *instance);

uint16_t CANCommRead(CANCommInstance *instance, uint8_t *buffer, uint16_t buffer_len);

/**
 * @brief 检查CANComm是否在线
 * 
 * @param instance 
 * @return uint8_t 
 */
uint8_t CANCommIsOnline(CANCommInstance *instance);

#endif // !CAN_COMM_H
