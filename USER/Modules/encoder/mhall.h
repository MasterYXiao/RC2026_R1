/*******************************************************************************

                      版权所有 (C), 2025-2026, NCU_Roboteam

 *******************************************************************************
  文 件 名: mhall.h
  版 本 号: V20260407.1
  作    者: Xuan
  生成日期: 2026-04-07
  功能描述: 霍尔磁敏 AB 正交计数中间层头文件，提供注册、更新、发布与查询接口
  补    充: 中间层仅调用 bsp_tim/message_center，不调用 HAL，不进行硬件注册

*******************************************************************************/

#ifndef MHALL_H
#define MHALL_H

/*============================== 包含头文件 ===============================*/

#include "bsp_tim.h"
#include "message_center.h"
#include <stdint.h>

/*============================ 宏定义 =============================*/

#define MHALL_DEVICE_CNT 8U
#define MHALL_TASK_PERIOD_MS 10U

/*=========================== 类型定义 ===============================*/

typedef enum
{
    MHALL_DIRECTION_STOP = 0,
    MHALL_DIRECTION_FORWARD = 1,
    MHALL_DIRECTION_REVERSE = -1,
} MHallDirection_e;

typedef struct
{
    int32_t count;
    int32_t delta_count;
    int8_t direction;
} MHall_Data_s;

typedef struct
{
    TIM_HandleTypeDef *htim;
    uint32_t channels_mask;
    char *topic_name;
    uint8_t reverse;
    uint32_t ppr;
    uint32_t cpr;
    float max_rps;
    uint32_t counter_period;
} MHall_Init_Config_s;

typedef struct mhall_ins
{
    TIMInstance *tim_instance;
    Publisher_t *publisher;
    MHall_Data_s data;
    int32_t last_counter;
    uint32_t counter_period;
    uint32_t ppr;
    uint32_t cpr;
    float max_rps;
    uint8_t reverse;
} MHallInstance;

/*========================== 函数声明 =============================*/

/**
 * @brief   注册一个霍尔编码器实例
 * @param   config: 霍尔编码器初始化配置
 * @retval  成功返回实例指针，失败返回 NULL
 * @todo    如后续需要释放实例，可补充反初始化接口
 */
MHallInstance *MHallRegister(MHall_Init_Config_s *config);

/**
 * @brief   清零指定霍尔实例的计数状态
 * @param   instance: 霍尔实例指针
 * @retval  无
 * @todo    如后续需要保留累计总里程，可拆分软清零与硬清零
 */
void MHallReset(MHallInstance *instance);

/**
 * @brief   更新一次霍尔实例计数与方向
 * @param   instance: 霍尔实例指针
 * @retval  无
 * @todo    如后续需要速度估计，可在此处扩展时间基准计算
 */
void MHallUpdate(MHallInstance *instance);

/**
 * @brief   周期更新所有已注册霍尔实例
 * @param   无
 * @retval  无
 * @todo    如后续实例数量增大，可改为事件触发或任务拆分
 */
void MHallTask(void);

/**
 * @brief   获取霍尔实例的累计计数
 * @param   instance: 霍尔实例指针
 * @retval  当前累计计数
 * @todo    如后续需要线程安全快照，可补充拷贝接口
 */
int32_t MHallGetCount(MHallInstance *instance);

/**
 * @brief   获取霍尔实例的当前方向
 * @param   instance: 霍尔实例指针
 * @retval  当前方向枚举值
 * @todo    如后续需要更细粒度状态，可增加故障或抖动状态
 */
MHallDirection_e MHallGetDirection(MHallInstance *instance);

#endif /* MHALL_H */
