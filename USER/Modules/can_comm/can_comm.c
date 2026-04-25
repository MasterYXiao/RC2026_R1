#include "can_comm.h"
#include <string.h>  /* for memcpy, memset */
#include "stdlib.h"
#include "crc8.h"
#include "bsp_dwt.h"
#include "bsp_log.h"

enum
{
    CAN_COMM_RX_WAIT_HEADER = 0,
    CAN_COMM_RX_WAIT_LENGTH,
    CAN_COMM_RX_WAIT_PAYLOAD,
    CAN_COMM_RX_WAIT_CRC,
    CAN_COMM_RX_WAIT_TAIL,
};

static uint16_t CANCommClampLength(uint16_t length)
{
    if (length > CAN_COMM_MAX_BUFFSIZE)
    {
        return CAN_COMM_MAX_BUFFSIZE;
    }
    return length;
}

static uint16_t CANCommResolveStreamBufferBytes(const CANComm_Init_Config_s *comm_config)
{
    if (comm_config->stream_buffer_bytes != 0U)
    {
        return CANCommClampLength(comm_config->stream_buffer_bytes);
    }
    return CAN_COMM_STREAM_BUFFER_BYTES;
}

static float CANCommResolveRxTimeoutMs(const CANComm_Init_Config_s *comm_config)
{
    if (comm_config->rx_timeout_ms > 0.0f)
    {
        return comm_config->rx_timeout_ms;
    }
    return CAN_COMM_STREAM_RX_TIMEOUT_MS;
}

static uint16_t CANCommGetSendCapacity(const CANCommInstance *ins)
{
    if (ins->work_mode == CAN_COMM_MODE_STREAM)
    {
        return ins->stream_buffer_bytes;
    }
    return ins->send_data_len;
}

static uint16_t CANCommGetRecvCapacity(const CANCommInstance *ins)
{
    if (ins->work_mode == CAN_COMM_MODE_STREAM)
    {
        return ins->stream_buffer_bytes;
    }
    return ins->recv_data_len;
}

/**
 * @brief 重置CAN comm的接收状态和buffer
 *
 * @param ins 需要重置的实例
 */
static void CANCommResetRxSession(CANCommInstance *ins)
{
    ins->recv_state = CAN_COMM_RX_WAIT_HEADER;
    ins->cur_recv_len = 0U;
    ins->rx_expected_len = 0U;
    ins->rx_crc = 0U;
    ins->last_rx_tick_ms = 0.0f;
}

static void CANCommResetRx(CANCommInstance *ins)
{
    CANCommResetRxSession(ins);
}

static void CANCommRestartOnHeader(CANCommInstance *ins, uint8_t byte)
{
    CANCommResetRxSession(ins);
    if (byte == CAN_COMM_HEADER)
    {
        ins->recv_state = CAN_COMM_RX_WAIT_LENGTH;
    }
}

static uint8_t CANCommPushFrame(CANCommInstance *ins, const uint8_t *data, uint16_t len)
{
    uint16_t i = 0U;

    if (len == 0U)
    {
        return 0U;
    }
    if (ins->rx_frame_count >= CAN_COMM_FRAME_QUEUE_DEPTH)
    {
        return 0U;
    }
    if ((uint32_t)ins->rx_fifo_bytes + len > ins->stream_buffer_bytes)
    {
        return 0U;
    }

    for (i = 0U; i < len; ++i)
    {
        ins->rx_fifo[ins->rx_fifo_tail] = data[i];
        ins->rx_fifo_tail++;
        if (ins->rx_fifo_tail >= ins->stream_buffer_bytes)
        {
            ins->rx_fifo_tail = 0U;
        }
    }

    ins->rx_fifo_bytes += len;
    ins->rx_frame_len_queue[ins->rx_frame_tail] = len;
    ins->rx_frame_tail++;
    if (ins->rx_frame_tail >= CAN_COMM_FRAME_QUEUE_DEPTH)
    {
        ins->rx_frame_tail = 0U;
    }
    ins->rx_frame_count++;
    return 1U;
}

static void CANCommAcceptFrame(CANCommInstance *ins)
{
    memcpy(ins->unpacked_recv_data, ins->raw_recvbuf, ins->rx_expected_len);
    ins->rx_data_len = ins->rx_expected_len;
    ins->update_flag = 1U;

    if (ins->work_mode == CAN_COMM_MODE_STREAM)
    {
        if (!CANCommPushFrame(ins, ins->raw_recvbuf, ins->rx_expected_len))
        {
            ins->rx_error_count++;
        }
    }

    if (ins->comm_daemon != NULL)
    {
        DaemonReload(ins->comm_daemon);
    }
}

static void CANCommProcessByte(CANCommInstance *ins, uint8_t byte)
{
    uint8_t calc_crc = 0U;

    switch (ins->recv_state)
    {
    case CAN_COMM_RX_WAIT_HEADER:
        if (byte == CAN_COMM_HEADER)
        {
            ins->recv_state = CAN_COMM_RX_WAIT_LENGTH;
        }
        break;

    case CAN_COMM_RX_WAIT_LENGTH:
        if ((byte == 0U) || (byte > CANCommGetRecvCapacity(ins)))
        {
            ins->rx_error_count++;
            CANCommRestartOnHeader(ins, byte);
            break;
        }
        if ((ins->work_mode == CAN_COMM_MODE_LEGACY) && (byte != ins->recv_data_len))
        {
            ins->rx_error_count++;
            CANCommRestartOnHeader(ins, byte);
            break;
        }
        ins->rx_expected_len = byte;
        ins->cur_recv_len = 0U;
        ins->recv_state = CAN_COMM_RX_WAIT_PAYLOAD;
        break;

    case CAN_COMM_RX_WAIT_PAYLOAD:
        ins->raw_recvbuf[ins->cur_recv_len] = byte;
        ins->cur_recv_len++;
        if (ins->cur_recv_len >= ins->rx_expected_len)
        {
            ins->recv_state = CAN_COMM_RX_WAIT_CRC;
        }
        break;

    case CAN_COMM_RX_WAIT_CRC:
        ins->rx_crc = byte;
        ins->recv_state = CAN_COMM_RX_WAIT_TAIL;
        break;

    case CAN_COMM_RX_WAIT_TAIL:
        calc_crc = crc_8(ins->raw_recvbuf, ins->rx_expected_len);
        if ((byte == CAN_COMM_TAIL) && (ins->rx_crc == calc_crc))
        {
            CANCommAcceptFrame(ins);
        }
        else
        {
            ins->rx_error_count++;
        }
        CANCommRestartOnHeader(ins, byte);
        break;

    default:
        ins->rx_error_count++;
        CANCommRestartOnHeader(ins, byte);
        break;
    }
}

/**
 * @brief cancomm的接收回调函数
 *
 * @param _instance
 */
static void CANCommRxCallback(CANInstance *_instance)
{
    CANCommInstance *comm = (CANCommInstance *)_instance->id; // 注意写法,将can instance的id强制转换为CANCommInstance*类型
    uint8_t idx = 0U;
    float now_ms = DWT_GetTimeline_ms();

    if ((comm->recv_state != CAN_COMM_RX_WAIT_HEADER) && (comm->rx_timeout_ms > 0.0f) &&
        ((now_ms - comm->last_rx_tick_ms) > comm->rx_timeout_ms))
    {
        comm->rx_error_count++;
        CANCommResetRxSession(comm);
    }

    for (idx = 0U; idx < _instance->rx_len; ++idx)
    {
        CANCommProcessByte(comm, _instance->rx_buff[idx]);
        comm->last_rx_tick_ms = now_ms;
    }
}

static void CANCommLostCallback(void *cancomm, DaemonEvent_e event)
{
    CANCommInstance *comm = (CANCommInstance *)cancomm;
    if (event != DAEMON_EVENT_OFFLINE_ENTER)
    {
        return;
    }
    CANCommResetRx(comm);
    LOGWARNING("[can_comm] can comm rx[0x%lX] lost, reset rx state.",
               (unsigned long)comm->can_ins->rx_id);
}

CANCommInstance *CANCommInit(CANComm_Init_Config_s *comm_config)
{
    CANCommInstance *ins = (CANCommInstance *)malloc(sizeof(CANCommInstance));
    Daemon_Init_Config_s daemon_config;

    if (ins == NULL)
    {
        return NULL;
    }

    memset(ins, 0, sizeof(CANCommInstance));

    ins->work_mode = comm_config->work_mode;
    if (ins->work_mode > CAN_COMM_MODE_STREAM)
    {
        ins->work_mode = CAN_COMM_DEFAULT_WORK_MODE;
    }

    ins->stream_buffer_bytes = CANCommResolveStreamBufferBytes(comm_config);
    ins->rx_timeout_ms = CANCommResolveRxTimeoutMs(comm_config);
    ins->send_data_len = CANCommClampLength(comm_config->send_data_len);
    ins->recv_data_len = CANCommClampLength(comm_config->recv_data_len);

    if (ins->work_mode == CAN_COMM_MODE_STREAM)
    {
        if ((ins->send_data_len == 0U) || (ins->send_data_len > ins->stream_buffer_bytes))
        {
            ins->send_data_len = ins->stream_buffer_bytes;
        }
        if ((ins->recv_data_len == 0U) || (ins->recv_data_len > ins->stream_buffer_bytes))
        {
            ins->recv_data_len = ins->stream_buffer_bytes;
        }
        ins->send_buf_len = ins->stream_buffer_bytes + CAN_COMM_OFFSET_BYTES;
        ins->recv_buf_len = ins->stream_buffer_bytes + CAN_COMM_OFFSET_BYTES;
    }
    else
    {
        ins->send_buf_len = ins->send_data_len + CAN_COMM_OFFSET_BYTES;
        ins->recv_buf_len = ins->recv_data_len + CAN_COMM_OFFSET_BYTES;
    }

    CANCommResetRxSession(ins);
    comm_config->can_config.id = ins; // CANComm的实例指针作为CANInstance的id,回调函数中会用到
    comm_config->can_config.can_module_callback = CANCommRxCallback;
    ins->can_ins = CANRegister(&comm_config->can_config);
    if (ins->can_ins == NULL)
    {
        free(ins);
        return NULL;
    }

    daemon_config = (Daemon_Init_Config_s){
        .callback = CANCommLostCallback,
        .owner_id = (void *)ins,
        .reload_count = comm_config->daemon_count,
    };
    ins->comm_daemon = DaemonRegister(&daemon_config);
    return ins;
}

void CANCommSend(CANCommInstance *instance, uint8_t *data)
{
    (void)CANCommSendEx(instance, data, instance->send_data_len);
}

uint8_t CANCommSendEx(CANCommInstance *instance, const uint8_t *data, uint16_t len)
{
    uint8_t crc8 = 0U;
    uint8_t send_len = 0U;
    uint16_t total_len = 0U;
    uint16_t offset = 0U;
    uint16_t remaining = 0U;

    if ((instance == NULL) || (data == NULL))
    {
        return 0U;
    }
    if ((len == 0U) || (len > CANCommGetSendCapacity(instance)) || (len > 0xFFU))
    {
        return 0U;
    }
    if ((instance->work_mode == CAN_COMM_MODE_LEGACY) && (len != instance->send_data_len))
    {
        return 0U;
    }

    instance->raw_sendbuf[0] = CAN_COMM_HEADER;
    instance->raw_sendbuf[1] = (uint8_t)len;
    memcpy(instance->raw_sendbuf + 2, data, len);
    crc8 = crc_8(data, len);
    instance->raw_sendbuf[2 + len] = crc8;
    instance->raw_sendbuf[3 + len] = CAN_COMM_TAIL;
    instance->tx_data_len = len;
    total_len = len + CAN_COMM_OFFSET_BYTES;

    for (offset = 0U; offset < total_len; offset += 8U)
    {
        remaining = (uint16_t)(total_len - offset);
        send_len = (uint8_t)((remaining >= 8U) ? 8U : remaining);
        CANSetDLC(instance->can_ins, send_len);
        memcpy(instance->can_ins->tx_buff, instance->raw_sendbuf + offset, send_len);
        if (!CANTransmit(instance->can_ins, 1))
        {
            return 0U;
        }
    }
    return 1U;
}

void *CANCommGet(CANCommInstance *instance)
{
    if (instance == NULL)
    {
        return NULL;
    }
    instance->update_flag = 0;
    return instance->unpacked_recv_data;
}

uint16_t CANCommAvailable(const CANCommInstance *instance)
{
    if (instance == NULL)
    {
        return 0U;
    }

    if (instance->work_mode == CAN_COMM_MODE_STREAM)
    {
        if (instance->rx_frame_count == 0U)
        {
            return 0U;
        }
        return instance->rx_frame_len_queue[instance->rx_frame_head];
    }

    if (instance->update_flag == 0U)
    {
        return 0U;
    }
    return instance->rx_data_len;
}

uint16_t CANCommRead(CANCommInstance *instance, uint8_t *buffer, uint16_t buffer_len)
{
    uint16_t next_len = 0U;
    uint16_t idx = 0U;

    if ((instance == NULL) || (buffer == NULL))
    {
        return 0U;
    }

    if (instance->work_mode == CAN_COMM_MODE_STREAM)
    {
        if (instance->rx_frame_count == 0U)
        {
            return 0U;
        }

        next_len = instance->rx_frame_len_queue[instance->rx_frame_head];
        if (buffer_len < next_len)
        {
            return 0U;
        }

        for (idx = 0U; idx < next_len; ++idx)
        {
            buffer[idx] = instance->rx_fifo[instance->rx_fifo_head];
            instance->rx_fifo_head++;
            if (instance->rx_fifo_head >= instance->stream_buffer_bytes)
            {
                instance->rx_fifo_head = 0U;
            }
        }

        instance->rx_fifo_bytes -= next_len;
        instance->rx_frame_head++;
        if (instance->rx_frame_head >= CAN_COMM_FRAME_QUEUE_DEPTH)
        {
            instance->rx_frame_head = 0U;
        }
        instance->rx_frame_count--;
        return next_len;
    }

    next_len = CANCommAvailable(instance);
    if ((next_len == 0U) || (buffer_len < next_len))
    {
        return 0U;
    }

    memcpy(buffer, instance->unpacked_recv_data, next_len);
    instance->update_flag = 0U;
    return next_len;
}

uint8_t CANCommIsOnline(CANCommInstance *instance)
{
    return DaemonIsOnline(instance->comm_daemon);
}
