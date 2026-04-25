/*******************************************************************************

                      版权所有 (C), 2025-2026, NCU_Roboteam

 *******************************************************************************
  文 件 名: ext_uart_mux.c
  版 本 号: 20260406001
  作    者: Xuan
  生成日期: 2026年04月06日
  功能描述: 外部1转4 UART复用器模块实现
  补    充: 绑定一个公共UART，通过A/B引脚进行四路轮询和回调分发

*******************************************************************************/

#include "ext_uart_mux.h"

#include <stdlib.h>
#include <string.h>

/*========================== 内部函数声明 =============================*/

/**********************************************************************
  * @brief   进入复用器关键区
  * @param   无
  * @retval  进入前的 PRIMASK 状态
  ********************************************************************/
static uint32_t ExtUartMuxLock(void)
{
    uint32_t primask = __get_PRIMASK();

    /* 关闭中断，避免通道切换过程中被异步打断 */
    __disable_irq();
    return primask;
}

/**********************************************************************
  * @brief   退出复用器关键区
  * @param   primask: 进入关键区前的 PRIMASK 状态
  * @retval  无
  ********************************************************************/
static void ExtUartMuxUnlock(uint32_t primask)
{
    /* 仅在原本开中断的情况下恢复中断使能 */
    if ((primask & 0x1u) == 0u)
    {
        __enable_irq();
    }
}

/**********************************************************************
  * @brief   把 GPIO 选通信号切换到指定通道
  * @param   mux: 复用器实例指针
  * @param   channel: 目标通道号
  * @retval  无
  ********************************************************************/
static void ExtUartMuxApplyChannel(ExtUartMuxInstance_s *mux, uint8_t channel)
{
    GPIO_PinState a_state = GPIO_PIN_RESET;
    GPIO_PinState b_state = GPIO_PIN_RESET;

    /* 根据通道号编码 A/B 两根选通信号 */
    switch (channel)
    {
    case 0u:
        break;
    case 1u:
        a_state = GPIO_PIN_SET;
        break;
    case 2u:
        b_state = GPIO_PIN_SET;
        break;
    case 3u:
        a_state = GPIO_PIN_SET;
        b_state = GPIO_PIN_SET;
        break;
    default:
        return;
    }

    /* 把 A/B 引脚输出到目标选通状态 */
    HAL_GPIO_WritePin(mux->gpio_a_port, mux->gpio_a_pin, a_state);
    HAL_GPIO_WritePin(mux->gpio_b_port, mux->gpio_b_pin, b_state);
}

/**********************************************************************
  * @brief   查找指定通道在轮询顺序表中的索引
  * @param   mux: 复用器实例指针
  * @param   channel: 目标通道号
  * @retval  轮询索引，未找到时返回 0
  ********************************************************************/
static uint8_t ExtUartMuxFindPollIndex(const ExtUartMuxInstance_s *mux, uint8_t channel)
{
    uint8_t i;

    /* 在线性轮询表中查找目标通道位置 */
    for (i = 0u; i < 4u; ++i)
    {
        if (mux->poll_order[i] == channel)
        {
            return i;
        }
    }

    return 0u;
}

/**********************************************************************
  * @brief   计算下一次轮询应切换到的通道
  * @param   mux: 复用器实例指针
  * @retval  下一通道号
  ********************************************************************/
static uint8_t ExtUartMuxNextChannel(ExtUartMuxInstance_s *mux)
{
    /* 轮询索引按固定四通道循环前进 */
    mux->poll_index = (uint8_t)((mux->poll_index + 1u) % 4u);
    return mux->poll_order[mux->poll_index];
}

/**********************************************************************
  * @brief   立即切换到指定通道并刷新切换时间
  * @param   mux: 复用器实例指针
  * @param   channel: 目标通道号
  * @retval  无
  ********************************************************************/
static void ExtUartMuxSwitchChannel(ExtUartMuxInstance_s *mux, uint8_t channel)
{
    /* 保证 poll_index 与 current_channel 同步到同一物理通道 */
    mux->poll_index = ExtUartMuxFindPollIndex(mux, channel);
    mux->current_channel = channel;
    ExtUartMuxApplyChannel(mux, channel);
    /* 记录本次切换时间，用于轮询超时判断 */
    mux->last_switch_tick_ms = HAL_GetTick();
}

/**********************************************************************
  * @brief   推进到轮询表中的下一个通道
  * @param   mux: 复用器实例指针
  * @retval  无
  ********************************************************************/
static void ExtUartMuxAdvanceChannel(ExtUartMuxInstance_s *mux)
{
    uint8_t next_channel = ExtUartMuxNextChannel(mux);

    /* 切换 current_channel 后同步下发到 GPIO 选通信号 */
    mux->current_channel = next_channel;
    ExtUartMuxApplyChannel(mux, next_channel);
    mux->last_switch_tick_ms = HAL_GetTick();
}

/**********************************************************************
  * @brief   公共 UART 接收回调
  * @param   owner: 复用器实例指针
  * @param   data: 接收数据缓冲区
  * @param   len: 数据长度
  * @retval  无
  ********************************************************************/
static void ExtUartMuxUartRxCallback(void *owner, uint8_t *data, uint16_t len)
{
    ExtUartMuxInstance_s *mux = (ExtUartMuxInstance_s *)owner;
    ExtUartMuxChannel_s *channel;

    if ((mux == NULL) || (len == 0u))
    {
        return;
    }

    /* 把收到的数据分发给当前通道注册的业务回调 */
    channel = &mux->channels[mux->current_channel];
    if (channel->rx_callback != NULL)
    {
        channel->rx_callback(channel->rx_owner, data, len);
    }

    /* 当前通道收到数据后立即推进到下一通道继续轮询 */
    ExtUartMuxAdvanceChannel(mux);
}

/**********************************************************************
  * @brief   初始化外部 UART 复用器实例
  * @param   config: 复用器配置结构体
  * @retval  成功返回复用器实例指针，失败返回 NULL
  ********************************************************************/
ExtUartMuxInstance_s *ExtUartMuxInit(const ExtUartMuxConfig_s *config)
{
    USART_Init_Config_s usart_config = {0};
    ExtUartMuxInstance_s *mux;

    if ((config == NULL) || (config->uart_handle == NULL))
    {
        return NULL;
    }

    /* 为复用器实例申请独立运行态内存 */
    mux = (ExtUartMuxInstance_s *)malloc(sizeof(ExtUartMuxInstance_s));
    if (mux == NULL)
    {
        return NULL;
    }

    /* 初始化实例基础字段，并拷贝 GPIO 与轮询顺序配置 */
    memset(mux, 0, sizeof(ExtUartMuxInstance_s));
    mux->gpio_a_port = config->gpio_a_port;
    mux->gpio_a_pin = config->gpio_a_pin;
    mux->gpio_b_port = config->gpio_b_port;
    mux->gpio_b_pin = config->gpio_b_pin;
    memcpy((void *)mux->poll_order, config->poll_order, sizeof(mux->poll_order));
    mux->switch_settle_ms = config->switch_settle_ms;

    /* 注册底层公共 UART，把接收回调统一接到复用器 */
    usart_config.usart_handle = config->uart_handle;
    usart_config.recv_buff_size = config->uart_rx_size;
    usart_config.module_callback = ExtUartMuxUartRxCallback;
    usart_config.moduleinstance = mux;
    mux->usart_instance = USARTRegister(&usart_config);

    /* 上电后先切到轮询顺序中的首通道 */
    ExtUartMuxSwitchChannel(mux, mux->poll_order[0]);
    return mux;
}

/**********************************************************************
  * @brief   注册指定通道的回调与超时时间
  * @param   mux: 复用器实例指针
  * @param   channel: 通道号
  * @param   callback: 接收回调
  * @param   owner: 回调私有上下文
  * @param   timeout_ms: 通道轮询超时
  * @retval  无
  ********************************************************************/
void ExtUartMuxRegisterChannel(ExtUartMuxInstance_s *mux,
                               uint8_t channel,
                               ExtUartMuxRxCallback callback,
                               void *owner,
                               uint32_t timeout_ms)
{
    if ((mux == NULL) || (channel >= 4u))
    {
        return;
    }

    /* 保存当前通道的回调、上下文与超时配置 */
    mux->channels[channel].rx_callback = callback;
    mux->channels[channel].rx_owner = owner;
    mux->channels[channel].timeout_ms = timeout_ms;
}

/**********************************************************************
  * @brief   主动切换到指定通道
  * @param   mux: 复用器实例指针
  * @param   channel: 目标通道号
  * @retval  无
  ********************************************************************/
void ExtUartMuxSelectChannel(ExtUartMuxInstance_s *mux, uint8_t channel)
{
    uint32_t primask;

    if ((mux == NULL) || (channel >= 4u))
    {
        return;
    }

    /* 在关键区内完成通道切换，避免并发访问破坏状态 */
    primask = ExtUartMuxLock();
    ExtUartMuxSwitchChannel(mux, channel);
    ExtUartMuxUnlock(primask);
}

/**********************************************************************
  * @brief   通过指定通道发送一帧串口数据
  * @param   mux: 复用器实例指针
  * @param   channel: 目标通道号
  * @param   data: 发送数据缓冲区
  * @param   len: 数据长度
  * @param   mode: 底层串口发送模式
  * @retval  HAL_OK 表示发送流程启动成功，否则返回 HAL_ERROR
  ********************************************************************/
HAL_StatusTypeDef ExtUartMuxSend(ExtUartMuxInstance_s *mux,
                                 uint8_t channel,
                                 uint8_t *data,
                                 uint16_t len,
                                 USART_TRANSFER_MODE mode)
{
    if ((mux == NULL) || (channel >= 4u) || (data == NULL) || (len == 0u))
    {
        return HAL_ERROR;
    }

    /* 发送前先切换到目标通道 */
    ExtUartMuxSelectChannel(mux, channel);
    if (mux->switch_settle_ms > 0u)
    {
        /* 若配置了稳定等待时间，则切换后先延时再发送 */
        osDelay(mux->switch_settle_ms);
    }

    /* 复用到公共 UART 发出本帧数据 */
    USARTSend(mux->usart_instance, data, len, mode);
    return HAL_OK;
}

/**********************************************************************
  * @brief   复用器轮询任务主体
  * @param   argument: 复用器实例指针
  * @retval  无
  ********************************************************************/
void ExtUartMuxTask(void *argument)
{
    ExtUartMuxInstance_s *mux = (ExtUartMuxInstance_s *)argument;

    for (;;)
    {
        uint32_t now;
        uint32_t timeout_ms;
        uint32_t primask;

        if (mux == NULL)
        {
            osDelay(10);
            continue;
        }

        /* 读取当前通道的超时阈值，用于决定是否需要切到下一个通道 */
        now = HAL_GetTick();
        timeout_ms = mux->channels[mux->current_channel].timeout_ms;
        if ((timeout_ms > 0u) && ((now - mux->last_switch_tick_ms) >= timeout_ms))
        {
            /* 当前通道在规定时间内未收到数据，轮询推进到下一通道 */
            primask = ExtUartMuxLock();
            ExtUartMuxAdvanceChannel(mux);
            ExtUartMuxUnlock(primask);
        }

        /* 以 1ms 周期检查轮询超时 */
        osDelay(1);
    }
}

/**********************************************************************
  * @brief   启动复用器轮询任务
  * @param   mux: 复用器实例指针
  * @param   task_attr: 任务属性配置
  * @retval  成功返回线程句柄，失败返回 NULL
  ********************************************************************/
osThreadId_t ExtUartMuxStartPollingTask(ExtUartMuxInstance_s *mux, const osThreadAttr_t *task_attr)
{
    if (mux == NULL)
    {
        return NULL;
    }

    /* 保存线程句柄，便于外部追踪任务创建结果 */
    mux->polling_task_handle = osThreadNew(ExtUartMuxTask, mux, task_attr);
    return mux->polling_task_handle;
}
