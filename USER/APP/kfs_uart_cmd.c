/*******************************************************************************

                      Copyright (C), 2025-2026, NCU_Roboteam

*******************************************************************************
  File Name    : kfs_uart_cmd.c
  Version      : V20260527.1
  Author       : Codex
  Created Date : 2026-05-27
  Description  : USART1 KFS 命令解析
  Supplement   : KFS_CTL 模式下使用 DMA+IDLE 接收串口命令并释放对应信号量

*******************************************************************************/

#include "kfs_uart_cmd.h"

#include "kfs_cfg.h"

float s_kfsManualOffsetCmdRad = 0.0f;

#if KFS_CTL

#include <string.h>

#include "FreeRTOS.h"
#include "task.h"
#include "bsp_log.h"
#include "bsp_usart.h"
#include "kfs_place_task.h"
#include "kfs_task.h"
#include "usart.h"

static USARTInstance *s_kfsUartCmdUsart = NULL;
static uint8_t s_kfsUartCmdRxRing[KFS_UART_CMD_RX_RING_SIZE] = {0U};
static volatile uint16_t s_kfsUartCmdRxHead = 0U;
static volatile uint16_t s_kfsUartCmdRxTail = 0U;
static volatile uint8_t s_kfsUartCmdOverflow = 0U;
static uint8_t s_kfsUartCmdWindow[KFS_UART_CMD_FRAME_LEN] = {0U};
static uint8_t s_kfsUartCmdWindowLen = 0U;
static uint8_t s_kfsUartCmdInited = 0U;

static void KfsUartCmdRxCallback(void *instance, uint8_t *data, uint16_t len);
static void KfsUartCmdPushBytesFromISR(const uint8_t *data, uint16_t len);
static uint8_t KfsUartCmdPopByte(uint8_t *data);
static void KfsUartCmdResetParser(void);
static void KfsUartCmdCheckWindow(void);
static void KfsUartCmdReportOverflow(void);

static void KfsUartCmdRxCallback(void *instance, uint8_t *data, uint16_t len)
{
    (void)instance;
    KfsUartCmdPushBytesFromISR(data, len);
}

static void KfsUartCmdPushBytesFromISR(const uint8_t *data, uint16_t len)
{
    UBaseType_t irq_state;
    uint16_t index;

    if ((data == NULL) || (len == 0U))
    {
        return;
    }

    irq_state = taskENTER_CRITICAL_FROM_ISR();
    for (index = 0U; index < len; ++index)
    {
        uint16_t next_head = (uint16_t)((s_kfsUartCmdRxHead + 1U) % KFS_UART_CMD_RX_RING_SIZE);

        if (next_head == s_kfsUartCmdRxTail)
        {
            s_kfsUartCmdOverflow = 1U;
            break;
        }

        s_kfsUartCmdRxRing[s_kfsUartCmdRxHead] = data[index];
        s_kfsUartCmdRxHead = next_head;
    }
    taskEXIT_CRITICAL_FROM_ISR(irq_state);
}

static uint8_t KfsUartCmdPopByte(uint8_t *data)
{
    uint8_t has_data = 0U;

    if (data == NULL)
    {
        return 0U;
    }

    taskENTER_CRITICAL();
    if (s_kfsUartCmdRxTail != s_kfsUartCmdRxHead)
    {
        *data = s_kfsUartCmdRxRing[s_kfsUartCmdRxTail];
        s_kfsUartCmdRxTail = (uint16_t)((s_kfsUartCmdRxTail + 1U) % KFS_UART_CMD_RX_RING_SIZE);
        has_data = 1U;
    }
    taskEXIT_CRITICAL();

    return has_data;
}

static void KfsUartCmdResetParser(void)
{
    memset(s_kfsUartCmdWindow, 0, sizeof(s_kfsUartCmdWindow));
    s_kfsUartCmdWindowLen = 0U;
}

static void KfsUartCmdCheckWindow(void)
{
    static const uint8_t kPickStartKfsCmd[KFS_UART_CMD_FRAME_LEN] =
        KFS_UART_CMD_PICK_START_STR;
    static const uint8_t kVacuumPermitCmd[KFS_UART_CMD_FRAME_LEN] =
        KFS_UART_CMD_VACUUM_PERMIT_STR;
    static const uint8_t kPlaceStartKfsCmd[KFS_UART_CMD_FRAME_LEN] =
        KFS_UART_CMD_PLACE_SECOND_STR;
    static const uint8_t kPlaceReleaseKfsCmd[KFS_UART_CMD_FRAME_LEN] =
        KFS_UART_CMD_PLACE_RELEASE_STR;
    static const uint8_t kManualOffsetPlusCmd[KFS_UART_CMD_FRAME_LEN] =
        KFS_UART_CMD_MANUAL_OFFSET_PLUS_STR;
    static const uint8_t kManualOffsetMinusCmd[KFS_UART_CMD_FRAME_LEN] =
        KFS_UART_CMD_MANUAL_OFFSET_MINUS_STR;

    if (s_kfsUartCmdWindowLen < KFS_UART_CMD_FRAME_LEN)
    {
        return;
    }

    if (memcmp(s_kfsUartCmdWindow, kPickStartKfsCmd, KFS_UART_CMD_FRAME_LEN) == 0)
    {
        if (KfsTaskTriggerStart() != 0U)
        {
            LOGINFO("[kfs_uart] pick start signal accepted");
        }
        else
        {
            LOGWARNING("[kfs_uart] pick start signal ignored");
        }
        KfsUartCmdResetParser();
        return;
    }

    if (memcmp(s_kfsUartCmdWindow, kVacuumPermitCmd, KFS_UART_CMD_FRAME_LEN) == 0)
    {
        if (KfsTaskTriggerVacuumPermit() != 0U)
        {
            LOGINFO("[kfs_uart] vacuum permit signal accepted");
        }
        else
        {
            LOGWARNING("[kfs_uart] vacuum permit signal ignored");
        }
        KfsUartCmdResetParser();
        return;
    }

    if (memcmp(s_kfsUartCmdWindow, kPlaceStartKfsCmd, KFS_UART_CMD_FRAME_LEN) == 0)
    {
        if ((KfsPlaceTaskTriggerFirstStart() != 0U) ||
            (KfsPlaceTaskTriggerSecondStart() != 0U))
        {
            LOGINFO("[kfs_uart] place start signal accepted");
        }
        else
        {
            LOGWARNING("[kfs_uart] place start signal ignored");
        }
        KfsUartCmdResetParser();
        return;
    }

    if (memcmp(s_kfsUartCmdWindow, kPlaceReleaseKfsCmd, KFS_UART_CMD_FRAME_LEN) == 0)
    {
        if (KfsPlaceTaskTriggerRelease() != 0U)
        {
            LOGINFO("[kfs_uart] place release signal accepted");
        }
        else
        {
            LOGWARNING("[kfs_uart] place release signal ignored");
        }
        KfsUartCmdResetParser();
        return;
    }

    if (memcmp(s_kfsUartCmdWindow, kManualOffsetPlusCmd, KFS_UART_CMD_FRAME_LEN) == 0)
    {
        s_kfsManualOffsetCmdRad += KFS_MANUAL_OFFSET_STEP_RAD;
        LOGINFO("[kfs_uart] manual offset plus accepted");
        KfsUartCmdResetParser();
        return;
    }

    if (memcmp(s_kfsUartCmdWindow, kManualOffsetMinusCmd, KFS_UART_CMD_FRAME_LEN) == 0)
    {
        s_kfsManualOffsetCmdRad -= KFS_MANUAL_OFFSET_STEP_RAD;
        LOGINFO("[kfs_uart] manual offset minus accepted");
        KfsUartCmdResetParser();
    }
}

static void KfsUartCmdReportOverflow(void)
{
    uint8_t overflow = 0U;

    taskENTER_CRITICAL();
    overflow = s_kfsUartCmdOverflow;
    s_kfsUartCmdOverflow = 0U;
    taskEXIT_CRITICAL();

    if (overflow != 0U)
    {
        LOGWARNING("[kfs_uart] rx ring overflow");
    }
}

void KfsUartCmdInit(void)
{
    USART_Init_Config_s config = {0};

    if (s_kfsUartCmdInited != 0U)
    {
        return;
    }

    if (huart1.hdmarx == NULL)
    {
        LOGWARNING("[kfs_uart] usart1 rx dma is not configured");
        return;
    }

    s_kfsUartCmdRxHead = 0U;
    s_kfsUartCmdRxTail = 0U;
    s_kfsUartCmdOverflow = 0U;
    s_kfsManualOffsetCmdRad = 0.0f;
    KfsUartCmdResetParser();

    config.recv_buff_size = KFS_UART_CMD_DMA_CHUNK_SIZE;
    config.usart_handle = &huart1;
    config.module_callback = KfsUartCmdRxCallback;
    config.moduleinstance = NULL;

    s_kfsUartCmdUsart = USARTRegister(&config);
    if (s_kfsUartCmdUsart == NULL)
    {
        LOGERROR("[kfs_uart] usart1 register failed");
        return;
    }

    s_kfsUartCmdInited = 1U;
    LOGINFO("[kfs_uart] usart1 signal receiver ready");
}

void KfsUartCmdProcess(void)
{
    uint8_t data = 0U;

    if (s_kfsUartCmdInited == 0U)
    {
        return;
    }

    while (KfsUartCmdPopByte(&data) != 0U)
    {
        KfsUartCmdDecode(&data, 1U);
    }

    KfsUartCmdReportOverflow();
}

void KfsUartCmdDecode(const uint8_t *data, uint16_t len)
{
    uint16_t index;

    if ((data == NULL) || (len == 0U))
    {
        return;
    }

    for (index = 0U; index < len; ++index)
    {
        if (s_kfsUartCmdWindowLen < KFS_UART_CMD_FRAME_LEN)
        {
            s_kfsUartCmdWindow[s_kfsUartCmdWindowLen] = data[index];
            s_kfsUartCmdWindowLen++;
        }
        else
        {
            memmove(&s_kfsUartCmdWindow[0],
                    &s_kfsUartCmdWindow[1],
                    KFS_UART_CMD_FRAME_LEN - 1U);
            s_kfsUartCmdWindow[KFS_UART_CMD_FRAME_LEN - 1U] = data[index];
        }

        KfsUartCmdCheckWindow();
    }
}

#else

void KfsUartCmdInit(void)
{
}

void KfsUartCmdProcess(void)
{
}

void KfsUartCmdDecode(const uint8_t *data, uint16_t len)
{
    (void)data;
    (void)len;
}

#endif

/******************************** END OF FILE *********************************/
