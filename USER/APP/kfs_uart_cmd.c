/*******************************************************************************

                      Copyright (C), 2025-2026, NCU_Roboteam

*******************************************************************************
  File Name    : kfs_uart_cmd.c
  Version      : V20260504.1
  Author       : Codex
  Created Date : 2026-05-04
  Description  : USART6 KFS信号解析
  Supplement   : 使用bsp_usart DMA+IDLE接收USART6数据，在任务上下文触发KFS流程

*******************************************************************************/

#include "kfs_uart_cmd.h"

#include <string.h>

#include "FreeRTOS.h"
#include "task.h"
#include "bsp_log.h"
#include "bsp_usart.h"
#include "kfs_place_task.h"
#include "kfs_task.h"
#include "usart.h"

/*============================== 宏定义 ======================================*/

#define KFS_UART_CMD_FRAME_LEN          8U
#define KFS_UART_CMD_DMA_CHUNK_SIZE     32U
#define KFS_UART_CMD_RX_RING_SIZE       64U

/*============================ 全局变量定义 ==================================*/

static USARTInstance *s_kfsUartCmdUsart = NULL;
static uint8_t s_kfsUartCmdRxRing[KFS_UART_CMD_RX_RING_SIZE] = {0U};
static volatile uint16_t s_kfsUartCmdRxHead = 0U;
static volatile uint16_t s_kfsUartCmdRxTail = 0U;
static volatile uint8_t s_kfsUartCmdOverflow = 0U;
static uint8_t s_kfsUartCmdWindow[KFS_UART_CMD_FRAME_LEN] = {0U};
static uint8_t s_kfsUartCmdWindowLen = 0U;
static uint8_t s_kfsUartCmdInited = 0U;

/*========================== 静态函数声明 ====================================*/

static void KfsUartCmdRxCallback(void *instance, uint8_t *data, uint16_t len);
static void KfsUartCmdPushBytesFromISR(const uint8_t *data, uint16_t len);
static uint8_t KfsUartCmdPopByte(uint8_t *data);
static void KfsUartCmdResetParser(void);
static void KfsUartCmdCheckWindow(void);
static void KfsUartCmdReportOverflow(void);

/*========================== 静态函数实现 ====================================*/

/**
 * @brief   USART6接收回调
 * @param   instance: 用户实例指针
 * @param   data: 接收数据
 * @param   len: 接收长度
 * @retval  无
 * @note    该函数在UART中断上下文调用，只缓存数据，不直接触发信号量
 */
static void KfsUartCmdRxCallback(void *instance, uint8_t *data, uint16_t len)
{
    (void)instance;

    KfsUartCmdPushBytesFromISR(data, len);
}

/**
 * @brief   从中断上下文写入接收环形缓冲
 * @param   data: 接收数据
 * @param   len: 接收长度
 * @retval  无
 */
static void KfsUartCmdPushBytesFromISR(const uint8_t *data, uint16_t len)
{
    UBaseType_t irqState;
    uint16_t index;

    if ((data == NULL) || (len == 0U))
    {
        return;
    }

    irqState = taskENTER_CRITICAL_FROM_ISR();
    for (index = 0U; index < len; ++index)
    {
        uint16_t nextHead = (uint16_t)((s_kfsUartCmdRxHead + 1U) % KFS_UART_CMD_RX_RING_SIZE);

        if (nextHead == s_kfsUartCmdRxTail)
        {
            s_kfsUartCmdOverflow = 1U;
            break;
        }

        s_kfsUartCmdRxRing[s_kfsUartCmdRxHead] = data[index];
        s_kfsUartCmdRxHead = nextHead;
    }
    taskEXIT_CRITICAL_FROM_ISR(irqState);
}

/**
 * @brief   从任务上下文读取一个接收字节
 * @param   data: 字节输出地址
 * @retval  1-读取成功 0-无数据
 */
static uint8_t KfsUartCmdPopByte(uint8_t *data)
{
    uint8_t hasData = 0U;

    if (data == NULL)
    {
        return 0U;
    }

    taskENTER_CRITICAL();
    if (s_kfsUartCmdRxTail != s_kfsUartCmdRxHead)
    {
        *data = s_kfsUartCmdRxRing[s_kfsUartCmdRxTail];
        s_kfsUartCmdRxTail = (uint16_t)((s_kfsUartCmdRxTail + 1U) % KFS_UART_CMD_RX_RING_SIZE);
        hasData = 1U;
    }
    taskEXIT_CRITICAL();

    return hasData;
}

/**
 * @brief   复位滑窗解析状态
 * @retval  无
 */
static void KfsUartCmdResetParser(void)
{
    memset(s_kfsUartCmdWindow, 0, sizeof(s_kfsUartCmdWindow));
    s_kfsUartCmdWindowLen = 0U;
}

/**
 * @brief   检查当前8字节滑窗并触发KFS入口
 * @retval  无
 */
static void KfsUartCmdCheckWindow(void)
{
    static const uint8_t kPickFirstKfsCmd[KFS_UART_CMD_FRAME_LEN] = "RC0001R1";
    static const uint8_t kVacuumAttachedCmd[KFS_UART_CMD_FRAME_LEN] = "RC0002R1";
    static const uint8_t kPlaceFirstKfsCmd[KFS_UART_CMD_FRAME_LEN] = "RC0011R1";
    static const uint8_t kPlaceSecondKfsCmd[KFS_UART_CMD_FRAME_LEN] = "RC0012R1";
    static const uint8_t kPlaceReleaseKfsCmd[KFS_UART_CMD_FRAME_LEN] = "RC0013R1";

    if (s_kfsUartCmdWindowLen < KFS_UART_CMD_FRAME_LEN)
    {
        return;
    }

    if (memcmp(s_kfsUartCmdWindow, kPickFirstKfsCmd, KFS_UART_CMD_FRAME_LEN) == 0)
    {
        if (KfsTaskTriggerStart() != 0U)
        {
            LOGINFO("[kfs_uart] first kfs start signal accepted");
        }
        else
        {
            LOGWARNING("[kfs_uart] first kfs start signal ignored");
        }
        KfsUartCmdResetParser();
        return;
    }

    if (memcmp(s_kfsUartCmdWindow, kVacuumAttachedCmd, KFS_UART_CMD_FRAME_LEN) == 0)
    {
        if (KfsTaskTriggerVacuumPermit() != 0U)
        {
            LOGINFO("[kfs_uart] vacuum attached signal accepted");
        }
        else
        {
            LOGWARNING("[kfs_uart] vacuum attached signal ignored");
        }
        KfsUartCmdResetParser();
        return;
    }

    if (memcmp(s_kfsUartCmdWindow, kPlaceFirstKfsCmd, KFS_UART_CMD_FRAME_LEN) == 0)
    {
        if (KfsPlaceTaskTriggerFirstStart() != 0U)
        {
            LOGINFO("[kfs_uart] first kfs place signal accepted");
        }
        else
        {
            LOGWARNING("[kfs_uart] first kfs place signal ignored");
        }
        KfsUartCmdResetParser();
        return;
    }

    if (memcmp(s_kfsUartCmdWindow, kPlaceSecondKfsCmd, KFS_UART_CMD_FRAME_LEN) == 0)
    {
        if (KfsPlaceTaskTriggerSecondStart() != 0U)
        {
            LOGINFO("[kfs_uart] second kfs place signal accepted");
        }
        else
        {
            LOGWARNING("[kfs_uart] second kfs place signal ignored");
        }
        KfsUartCmdResetParser();
        return;
    }

    if (memcmp(s_kfsUartCmdWindow, kPlaceReleaseKfsCmd, KFS_UART_CMD_FRAME_LEN) == 0)
    {
        if (KfsPlaceTaskTriggerRelease() != 0U)
        {
            LOGINFO("[kfs_uart] kfs place release signal accepted");
        }
        else
        {
            LOGWARNING("[kfs_uart] kfs place release signal ignored");
        }
        KfsUartCmdResetParser();
    }
}

/**
 * @brief   上报并清除接收溢出标志
 * @retval  无
 */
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

/*========================== 对外函数实现 ====================================*/

/**
 * @brief   初始化USART6 KFS信号接收
 * @retval  无
 * @note    USART6必须已经由CubeMX配置RX DMA，否则不会注册接收回调
 */
void KfsUartCmdInit(void)
{
    USART_Init_Config_s config = {0};

    if (s_kfsUartCmdInited != 0U)
    {
        return;
    }

    if (huart6.hdmarx == NULL)
    {
        LOGWARNING("[kfs_uart] usart6 rx dma is not configured");
        return;
    }

    s_kfsUartCmdRxHead = 0U;
    s_kfsUartCmdRxTail = 0U;
    s_kfsUartCmdOverflow = 0U;
    KfsUartCmdResetParser();

    config.recv_buff_size = KFS_UART_CMD_DMA_CHUNK_SIZE;
    config.usart_handle = &huart6;
    config.module_callback = KfsUartCmdRxCallback;
    config.moduleinstance = NULL;

    s_kfsUartCmdUsart = USARTRegister(&config);
    if (s_kfsUartCmdUsart == NULL)
    {
        LOGERROR("[kfs_uart] usart6 register failed");
        return;
    }

    s_kfsUartCmdInited = 1U;
    LOGINFO("[kfs_uart] usart6 signal receiver ready");
}

/**
 * @brief   处理USART6 KFS信号
 * @retval  无
 * @note    在任务上下文周期调用，保证KFS信号量使用普通FreeRTOS API
 */
void KfsUartCmdProcess(void)
{
    uint8_t data;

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

/**
 * @brief   解算USART6接收数据
 * @param   data: 待解算数据
 * @param   len: 数据长度
 * @retval  无
 * @note    使用8字节滑窗匹配RC0001R1和RC0002R1，允许分包、粘包和CRLF尾随字节
 */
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

/******************************** END OF FILE *********************************/
