/*******************************************************************************

                      版权所有 (C), 2025-2026, NCU_Roboteam

 *******************************************************************************
  文 件 名: dtof_2510.c
  版 本 号: 20260406002
  作    者: Xuan
  生成日期: 2026年04月06日
  功能描述: DTOF-2510 激光测距模块协议层实现
  补    充: 解析 distance,confidence<CR/LF> 协议并保存五帧历史

*******************************************************************************/

#include "dtof_2510.h"

#include <stdlib.h>
#include <string.h>

#include "cmsis_os2.h"
#include "main.h"
#include "usart.h"
#include "bsp_log.h"

/*============================ 宏定义 =============================*/

#define DTOF2510_DISTANCE_MIN_MM 20u
#define DTOF2510_DISTANCE_MAX_MM 10000u
#define DTOF2510_CONFIDENCE_MAX 1000u
#define DTOF2510_DEFAULT_RECV_SIZE 32u
#define DTOF2510_CHANNEL_COUNT 4u

/*========================== 全局/静态变量 ================================*/

static ExtUartMuxInstance_s *s_dtof_mux = NULL;
static DTOF2510Instance_s s_dtof_instance[DTOF2510_CHANNEL_COUNT];
static const char *s_dtof_topic_names[DTOF2510_CHANNEL_COUNT] = {
    DTOF2510_TOPIC_NAME_CH0,
    DTOF2510_TOPIC_NAME_CH1,
    DTOF2510_TOPIC_NAME_CH2,
    DTOF2510_TOPIC_NAME_CH3,
};

/*========================== 内部函数声明 =============================*/

/**********************************************************************
  * @brief   将一帧原始串口数据写入历史缓存
  * @param   instance: DTOF2510 实例指针
  * @param   data: 原始数据缓冲区
  * @param   len: 原始数据长度
  * @retval  无
  ********************************************************************/
static void DTOF2510PushRaw(DTOF2510Instance_s *instance, uint8_t *data, uint16_t len)
{
    DTOF2510RawFrame_s *slot;
    uint16_t copy_len;

    /* 使用当前历史头作为写入槽位 */
    slot = &instance->raw_history[instance->history_head];
    copy_len = len;
    if (copy_len > DTOF2510_RAW_FRAME_MAX_LEN)
    {
        copy_len = DTOF2510_RAW_FRAME_MAX_LEN;
    }

    /* 先清空旧帧，再复制本次原始数据 */
    memset(slot, 0, sizeof(*slot));
    memcpy(slot->data, data, copy_len);
    slot->len = copy_len;
    /* 记录原始帧接收时间戳 */
    slot->tick_ms = HAL_GetTick();
}

/**********************************************************************
  * @brief   将解析结果写入历史缓存并刷新最新帧
  * @param   instance: DTOF2510 实例指针
  * @param   frame: 解析后的帧数据
  * @retval  无
  ********************************************************************/
static void DTOF2510PushParsed(DTOF2510Instance_s *instance, const DTOF2510ParsedFrame_s *frame)
{
    /* 用同一个头索引对齐原始帧和解析帧历史 */
    instance->parsed_history[instance->history_head] = *frame;
    instance->latest = *frame;
    /* 历史索引循环加一 */
    instance->history_head = (uint8_t)((instance->history_head + 1u) % DTOF2510_HISTORY_DEPTH);
    if (instance->history_count < DTOF2510_HISTORY_DEPTH)
    {
        instance->history_count++;
    }
}

/**********************************************************************
  * @brief   解析一帧 DTOF2510 文本协议
  * @param   instance: DTOF2510 实例指针
  * @param   data: 原始数据缓冲区
  * @param   len: 原始数据长度
  * @retval  无
  ********************************************************************/
static void DTOF2510ParseFrame(DTOF2510Instance_s *instance, uint8_t *data, uint16_t len)
{
    DTOF2510ParsedFrame_s frame;
    char line[DTOF2510_RAW_FRAME_MAX_LEN] = {0};
    char *comma;
    uint16_t copy_len;

    /* 默认按无效帧初始化，只有通过完整校验才置位 valid */
    memset(&frame, 0, sizeof(frame));
    copy_len = len;
    if (copy_len >= sizeof(line))
    {
        copy_len = (uint16_t)(sizeof(line) - 1u);
    }

    /* 复制一份可修改字符串用于分段解析 */
    memcpy(line, data, copy_len);

    /* 去掉协议尾部的 CR/LF，便于后续字符串解析 */
    while ((copy_len > 0u) && ((line[copy_len - 1u] == '\r') || (line[copy_len - 1u] == '\n')))
    {
        line[copy_len - 1u] = '\0';
        copy_len--;
    }

    /* 以逗号分割 distance 和 confidence 两个字段 */
    comma = strchr(line, ',');
    if (comma != NULL)
    {
        *comma = '\0';
        /* 前半段解析为距离，后半段解析为置信度 */
        frame.distance_raw_mm_f = (float)atof(line);
        frame.distance_mm = (uint16_t)(frame.distance_raw_mm_f + 0.5f);
        frame.confidence = (uint16_t)atoi(comma + 1);

        /* 仅当距离和置信度都落在允许范围内时才判为有效帧 */
        if ((frame.distance_mm >= DTOF2510_DISTANCE_MIN_MM) &&
            (frame.distance_mm <= DTOF2510_DISTANCE_MAX_MM) &&
            (frame.confidence <= DTOF2510_CONFIDENCE_MAX))
        {
            frame.valid = 1u;
        }
    }

    /* 给解析结果打上接收时间戳并压入历史 */
    frame.tick_ms = HAL_GetTick();
    DTOF2510PushParsed(instance, &frame);
}

/**********************************************************************
  * @brief   初始化 DTOF2510 实例结构体
  * @param   instance: DTOF2510 实例指针
  * @retval  无
  ********************************************************************/
void DTOF2510InitInstance(DTOF2510Instance_s *instance)
{
    if (instance == NULL)
    {
        return;
    }

    memset(instance, 0, sizeof(DTOF2510Instance_s));
}

/**********************************************************************
  * @brief   通过独立 UART 初始化 DTOF2510 实例
  * @param   config: UART 注册配置
  * @retval  成功返回 DTOF2510 实例指针，失败返回 NULL
  ********************************************************************/
DTOF2510Instance_s *DTOF2510InitUART(const DTOF2510Config_s *config)
{
    USART_Init_Config_s usart_config = {0};
    DTOF2510Instance_s *instance;
    uint8_t recv_size;

    if ((config == NULL) || (config->uart_handle == NULL))
    {
        return NULL;
    }

    /* 为独立 UART 模式申请独立实例内存 */
    instance = (DTOF2510Instance_s *)malloc(sizeof(DTOF2510Instance_s));
    if (instance == NULL)
    {
        return NULL;
    }

    /* 先清零实例，再按配置注册底层串口 */
    DTOF2510InitInstance(instance);
    recv_size = config->recv_buff_size;
    if (recv_size == 0u)
    {
        recv_size = DTOF2510_DEFAULT_RECV_SIZE;
    }

    /* 填充串口注册参数，并把 DTOF 回调绑定到当前实例 */
    usart_config.usart_handle = config->uart_handle;
    usart_config.recv_buff_size = recv_size;
    usart_config.module_callback = DTOF2510RxCallback;
    usart_config.moduleinstance = instance;
    instance->uart_instance = USARTRegister(&usart_config);
    return instance;
}

/**********************************************************************
  * @brief   处理 DTOF2510 接收到的一帧数据
  * @param   owner: DTOF2510 实例指针
  * @param   data: 接收数据缓冲区
  * @param   len: 数据长度
  * @retval  无
  ********************************************************************/
void DTOF2510RxCallback(void *owner, uint8_t *data, uint16_t len)
{
    DTOF2510Instance_s *instance = (DTOF2510Instance_s *)owner;

    if ((instance == NULL) || (data == NULL) || (len == 0u))
    {
        return;
    }

    /* 保留原始帧，便于离线排查协议异常 */
    DTOF2510PushRaw(instance, data, len);

    /* 解析本帧并刷新 latest 缓存 */
    DTOF2510ParseFrame(instance, data, len);
    if (instance->publisher != NULL)
    {
        /* 有发布者时同步把最新结果推送到消息中心 */
        PubPushMessage(instance->publisher, &instance->latest);
    }
}

/**********************************************************************
  * @brief   初始化四路 DTOF2510 轮询采集组
  * @param   无
  * @retval  无
  ********************************************************************/
void DTOF2510GroupInit(void)
{
    static const osThreadAttr_t dtof_mux_task_attr = {
        .name = "dtofmux",
        .priority = osPriorityNormal,
        .stack_size = 256 * 4,
    };
    ExtUartMuxConfig_s mux_config = {
        .uart_handle = &huart8,
        .uart_rx_size = DTOF2510_RAW_FRAME_MAX_LEN,
        .gpio_a_port = EXT_UART_MUX_A_GPIO_Port,
        .gpio_a_pin = EXT_UART_MUX_A_Pin,
        .gpio_b_port = EXT_UART_MUX_B_GPIO_Port,
        .gpio_b_pin = EXT_UART_MUX_B_Pin,
        .poll_order = {0u, 1u, 2u, 3u},
        .switch_settle_ms = 1u,
    };
    uint8_t idx;

    if (s_dtof_mux != NULL)
    {
        return;
    }

    /* 先初始化外部 UART 复用器 */
    s_dtof_mux = ExtUartMuxInit(&mux_config);
    if (s_dtof_mux == NULL)
    {
        LOGBOOTERROR("[FATAL] ExtUartMuxInit failed!");
        Error_Handler();
    }

    /* 为每个通道绑定独立实例、发布器和接收回调 */
    for (idx = 0u; idx < DTOF2510_CHANNEL_COUNT; ++idx)
    {
        DTOF2510InitInstance(&s_dtof_instance[idx]);
        s_dtof_instance[idx].publisher = PubRegister((char *)s_dtof_topic_names[idx], sizeof(DTOF2510ParsedFrame_s));
        ExtUartMuxRegisterChannel(s_dtof_mux, idx, DTOF2510RxCallback, &s_dtof_instance[idx], 10u);
    }

    /* 启动轮询任务后，由复用器自动轮流切换四路通道 */
    if (ExtUartMuxStartPollingTask(s_dtof_mux, &dtof_mux_task_attr) == NULL)
    {
        LOGBOOTERROR("[FATAL] ExtUartMux polling task create failed!");
        Error_Handler();
    }

    LOGINFO("DTOF ExtUartMux Init Completed");
}

/**********************************************************************
  * @brief   获取实例最新解析结果
  * @param   instance: DTOF2510 实例指针
  * @retval  成功返回最新帧指针，失败返回 NULL
  ********************************************************************/
const DTOF2510ParsedFrame_s *DTOF2510GetLatest(const DTOF2510Instance_s *instance)
{
    if (instance == NULL)
    {
        return NULL;
    }

    return &instance->latest;
}

/**********************************************************************
  * @brief   获取轮询组指定通道的最新解析结果
  * @param   channel: 目标通道号
  * @retval  成功返回最新帧指针，失败返回 NULL
  ********************************************************************/
const DTOF2510ParsedFrame_s *DTOF2510GroupGetLatest(uint8_t channel)
{
    if (channel >= DTOF2510_CHANNEL_COUNT)
    {
        return NULL;
    }

    return DTOF2510GetLatest(&s_dtof_instance[channel]);
}

/**********************************************************************
  * @brief   获取轮询组指定通道的话题名
  * @param   channel: 目标通道号
  * @retval  成功返回话题名，失败返回 NULL
  ********************************************************************/
const char *DTOF2510GroupGetTopicName(uint8_t channel)
{
    if (channel >= DTOF2510_CHANNEL_COUNT)
    {
        return NULL;
    }

    return s_dtof_topic_names[channel];
}

/**********************************************************************
  * @brief   导出实例保存的历史帧缓存
  * @param   instance: DTOF2510 实例指针
  * @param   raw_history: 输出原始帧历史数组指针
  * @param   parsed_history: 输出解析帧历史数组指针
  * @retval  当前有效历史帧数量
  ********************************************************************/
uint8_t DTOF2510GetHistory(const DTOF2510Instance_s *instance,
                           const DTOF2510RawFrame_s **raw_history,
                           const DTOF2510ParsedFrame_s **parsed_history)
{
    if ((instance == NULL) || (raw_history == NULL) || (parsed_history == NULL))
    {
        return 0u;
    }

    /* 直接返回内部环形历史缓冲区的起始地址 */
    *raw_history = instance->raw_history;
    *parsed_history = instance->parsed_history;
    return instance->history_count;
}
