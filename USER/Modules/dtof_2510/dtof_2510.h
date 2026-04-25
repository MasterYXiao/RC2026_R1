/*******************************************************************************

                      版权所有 (C), 2025-2026, NCU_Roboteam

 *******************************************************************************
  文 件 名: dtof_2510.h
  版 本 号: 20260406001
  作    者: Xuan
  生成日期: 2026年04月06日
  功能描述: DTOF-2510 激光测距模块协议层头文件
  补    充: 支持直接UART注册与作为ExtUartMux通道回调使用

*******************************************************************************/

#ifndef DTOF_2510_H
#define DTOF_2510_H

/*============================== 包含头文件 ===============================*/

#include <stdint.h>
#include "bsp_usart.h"
#include "ext_uart_mux/ext_uart_mux.h"
#include "message_center.h"

/*============================ 宏定义 =============================*/

#define DTOF2510_RAW_FRAME_MAX_LEN 32u
#define DTOF2510_HISTORY_DEPTH 5u
#define DTOF2510_TOPIC_NAME_CH0 "dtof_2510_ch0"
#define DTOF2510_TOPIC_NAME_CH1 "dtof_2510_ch1"
#define DTOF2510_TOPIC_NAME_CH2 "dtof_2510_ch2"
#define DTOF2510_TOPIC_NAME_CH3 "dtof_2510_ch3"

/*=========================== 类型定义 ===============================*/

typedef struct
{
    uint8_t data[DTOF2510_RAW_FRAME_MAX_LEN];
    uint16_t len;
    uint32_t tick_ms;
} DTOF2510RawFrame_s;

typedef struct
{
    float distance_raw_mm_f;
    uint16_t distance_mm;
    uint16_t confidence;
    uint8_t valid;
    uint32_t tick_ms;
} DTOF2510ParsedFrame_s;

typedef struct
{
    UART_HandleTypeDef *uart_handle;
    uint8_t recv_buff_size;
} DTOF2510Config_s;

typedef struct
{
    USARTInstance *uart_instance;
    DTOF2510RawFrame_s raw_history[DTOF2510_HISTORY_DEPTH];
    DTOF2510ParsedFrame_s parsed_history[DTOF2510_HISTORY_DEPTH];
    DTOF2510ParsedFrame_s latest;
    Publisher_t *publisher;
    uint8_t history_head;
    uint8_t history_count;
} DTOF2510Instance_s;

/*========================== 函数声明 =============================*/

/**
 * @brief   清零 DTOF2510 实例运行态
 * @param   instance: DTOF2510 实例指针
 * @retval  无
 * @todo    如后续需要保留统计信息，可拆分软复位与硬复位接口
 */
void DTOF2510InitInstance(DTOF2510Instance_s *instance);

/**
 * @brief   通过独立 UART 注册一个 DTOF2510 实例
 * @param   config: UART 初始化配置
 * @retval  成功返回 DTOF2510 实例指针，失败返回 NULL
 * @todo    如后续需要释放实例，可补充反初始化接口
 */
DTOF2510Instance_s *DTOF2510InitUART(const DTOF2510Config_s *config);

/**
 * @brief   DTOF2510 串口接收回调
 * @param   owner: DTOF2510 实例指针
 * @param   data: 接收数据缓冲区
 * @param   len: 数据长度
 * @retval  无
 * @todo    如后续支持多帧拼包，可增加缓存状态机
 */
void DTOF2510RxCallback(void *owner, uint8_t *data, uint16_t len);

/**
 * @brief   初始化四路 DTOF2510 轮询采集组
 * @param   无
 * @retval  无
 * @todo    如后续支持可配置通道数，可改为配置驱动式初始化
 */
void DTOF2510GroupInit(void);

/**
 * @brief   获取指定实例的最新解析结果
 * @param   instance: DTOF2510 实例指针
 * @retval  成功返回最新解析帧指针，失败返回 NULL
 * @todo    如后续需要线程安全快照，可增加只读复制接口
 */
const DTOF2510ParsedFrame_s *DTOF2510GetLatest(const DTOF2510Instance_s *instance);

/**
 * @brief   获取轮询组指定通道的最新解析结果
 * @param   channel: 通道编号
 * @retval  成功返回最新解析帧指针，失败返回 NULL
 * @todo    如后续通道映射可配置，可补充逻辑通道到物理通道映射
 */
const DTOF2510ParsedFrame_s *DTOF2510GroupGetLatest(uint8_t channel);

/**
 * @brief   获取轮询组指定通道的话题名
 * @param   channel: 通道编号
 * @retval  成功返回话题名字串，失败返回 NULL
 * @todo    如后续话题名支持外部配置，可改为读取注册表
 */
const char *DTOF2510GroupGetTopicName(uint8_t channel);

/**
 * @brief   获取实例保存的原始帧与解析帧历史
 * @param   instance: DTOF2510 实例指针
 * @param   raw_history: 输出原始帧历史数组指针
 * @param   parsed_history: 输出解析帧历史数组指针
 * @retval  当前有效历史帧数量
 * @todo    如后续需要顺序化输出，可补充按时间排序访问接口
 */
uint8_t DTOF2510GetHistory(const DTOF2510Instance_s *instance,
                           const DTOF2510RawFrame_s **raw_history,
                           const DTOF2510ParsedFrame_s **parsed_history);

#endif
