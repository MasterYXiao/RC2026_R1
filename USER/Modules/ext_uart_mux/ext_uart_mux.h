/*******************************************************************************

                      版权所有 (C), 2025-2026, NCU_Roboteam

 *******************************************************************************
  文 件 名: ext_uart_mux.h
  版 本 号: 20260406001
  作    者: Xuan
  生成日期: 2026年04月06日
  功能描述: 外部1转4 UART复用器模块头文件
  补    充: 基于公共UART与A/B选通信号实现四路分时复用

*******************************************************************************/

#ifndef EXT_UART_MUX_H
#define EXT_UART_MUX_H

/*============================== 包含头文件 ===============================*/

#include <stdint.h>
#include "main.h"
#include "cmsis_os2.h"
#include "bsp_usart.h"

/*=========================== 类型定义 ===============================*/

typedef void (*ExtUartMuxRxCallback)(void *owner, uint8_t *data, uint16_t len);

typedef struct
{
    ExtUartMuxRxCallback rx_callback;
    void *rx_owner;
    uint32_t timeout_ms;
} ExtUartMuxChannel_s;

typedef struct
{
    UART_HandleTypeDef *uart_handle;
    uint8_t uart_rx_size;
    GPIO_TypeDef *gpio_a_port;
    uint16_t gpio_a_pin;
    GPIO_TypeDef *gpio_b_port;
    uint16_t gpio_b_pin;
    uint8_t poll_order[4];
    uint32_t switch_settle_ms;
} ExtUartMuxConfig_s;

typedef struct
{
    USARTInstance *usart_instance;
    GPIO_TypeDef *gpio_a_port;
    uint16_t gpio_a_pin;
    GPIO_TypeDef *gpio_b_port;
    uint16_t gpio_b_pin;
    ExtUartMuxChannel_s channels[4];
    volatile uint8_t poll_order[4];
    volatile uint8_t current_channel;
    volatile uint8_t poll_index;
    uint32_t switch_settle_ms;
    volatile uint32_t last_switch_tick_ms;
    osThreadId_t polling_task_handle;
} ExtUartMuxInstance_s;

/*========================== 函数声明 =============================*/

/**
 * @brief   初始化外部 UART 复用器实例
 * @param   config: 复用器配置结构体
 * @retval  成功返回复用器实例指针，失败返回 NULL
 * @todo    如后续需要释放资源，可补充反初始化接口
 */
ExtUartMuxInstance_s *ExtUartMuxInit(const ExtUartMuxConfig_s *config);

/**
 * @brief   为指定通道注册接收回调与超时参数
 * @param   mux: 复用器实例指针
 * @param   channel: 通道编号
 * @param   callback: 通道接收回调
 * @param   owner: 回调私有上下文
 * @param   timeout_ms: 通道轮询超时
 * @retval  无
 * @todo    如后续支持动态通道数，可把通道数量改为配置项
 */
void ExtUartMuxRegisterChannel(ExtUartMuxInstance_s *mux,
                               uint8_t channel,
                               ExtUartMuxRxCallback callback,
                               void *owner,
                               uint32_t timeout_ms);

/**
 * @brief   主动切换复用器到指定通道
 * @param   mux: 复用器实例指针
 * @param   channel: 目标通道号
 * @retval  无
 * @todo    如后续需要阻塞等待稳定，可补充带超时版本接口
 */
void ExtUartMuxSelectChannel(ExtUartMuxInstance_s *mux, uint8_t channel);

/**
 * @brief   通过指定通道发送一帧串口数据
 * @param   mux: 复用器实例指针
 * @param   channel: 目标通道号
 * @param   data: 发送数据缓冲区
 * @param   len: 数据长度
 * @param   mode: 串口发送模式
 * @retval  HAL_OK 表示成功，HAL_ERROR 表示失败
 * @todo    如后续需要更强错误诊断，可区分参数错误与底层发送失败
 */
HAL_StatusTypeDef ExtUartMuxSend(ExtUartMuxInstance_s *mux,
                                 uint8_t channel,
                                 uint8_t *data,
                                 uint16_t len,
                                 USART_TRANSFER_MODE mode);

/**
 * @brief   复用器轮询任务主体
 * @param   argument: 复用器实例指针
 * @retval  无
 * @todo    如后续轮询策略更复杂，可拆分为独立调度器
 */
void ExtUartMuxTask(void *argument);

/**
 * @brief   创建并启动复用器轮询任务
 * @param   mux: 复用器实例指针
 * @param   task_attr: 任务属性配置
 * @retval  成功返回线程句柄，失败返回 NULL
 * @todo    如后续需要任务重启能力，可补充状态管理接口
 */
osThreadId_t ExtUartMuxStartPollingTask(ExtUartMuxInstance_s *mux, const osThreadAttr_t *task_attr);

#endif
