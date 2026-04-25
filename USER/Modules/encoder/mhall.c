/*******************************************************************************

                      版权所有 (C), 2025-2026, NCU_Roboteam

 *******************************************************************************
  文 件 名: mhall.c
  版 本 号: V20260407.1
  作    者: Xuan
  生成日期: 2026-04-07
  功能描述: 霍尔磁敏 AB 正交计数中间层，实现注册、计数处理、方向推导与消息发布
  补    充: 依赖底层已完成 TIM 编码器硬件配置，本层仅做读数与封装

*******************************************************************************/

/*============================== 包含头文件 ===============================*/

#include "mhall.h"
#include "bsp_log.h"
#include <stdlib.h>
#include <string.h>

/*========================== 全局/静态变量 ================================*/

static MHallInstance *s_mhall_instances[MHALL_DEVICE_CNT] = {0};
static uint8_t s_mhall_idx = 0U;

/*========================== 内部函数声明 =============================*/

/**********************************************************************
  * @brief   对计数器跳变差值做回卷归一化
  * @param   raw_delta: 原始差值
  * @param   counter_period: 计数器周期
  * @retval  归一化后的差值
  ********************************************************************/
static int32_t MHallNormalizeDelta(int32_t raw_delta, uint32_t counter_period);

/**********************************************************************
  * @brief   发布当前霍尔实例的数据快照
  * @param   instance: 霍尔实例指针
  * @retval  无
  ********************************************************************/
static void MHallPublish(MHallInstance *instance);

/*=========================== 函数实现 =======================*/

/**********************************************************************
  * @brief   注册一个霍尔编码器实例
  * @param   config: 霍尔编码器初始化配置
  * @retval  成功返回实例指针，失败返回 NULL
  ********************************************************************/
MHallInstance *MHallRegister(MHall_Init_Config_s *config)
{
    MHallInstance *instance;
    TIM_Init_Config_s tim_config = {0};

    /* 配置为空或关键参数缺失时拒绝注册 */
    if ((config == NULL) || (config->htim == NULL) || (config->topic_name == NULL) ||
        (config->counter_period == 0U))
        return NULL;

    /* 超出实例上限时不再继续分配 */
    if (s_mhall_idx >= MHALL_DEVICE_CNT)
        return NULL;

    /* 为霍尔实例申请内存并先清零运行态 */
    instance = (MHallInstance *)malloc(sizeof(MHallInstance));
    if (instance == NULL)
        return NULL;
    memset(instance, 0, sizeof(MHallInstance));

    /* 复用 TIM 中间层完成底层计数器注册 */
    tim_config.htim = config->htim;
    tim_config.mode = TIM_MODE_INPUT_CAPTURE;
    tim_config.channels_mask = config->channels_mask;
    tim_config.period_callback = NULL;
    tim_config.ic_callback = NULL;
    tim_config.oc_callback = NULL;
    tim_config.id = instance;

    instance->tim_instance = TIMRegister(&tim_config);
    if (instance->tim_instance == NULL)
    {
        /* 底层 TIM 注册失败时释放已申请内存 */
        free(instance);
        return NULL;
    }

    /* 绑定消息发布器，并保存本实例的静态配置 */
    instance->publisher = PubRegister(config->topic_name, sizeof(MHall_Data_s));
    instance->counter_period = config->counter_period;
    instance->ppr = config->ppr;
    instance->cpr = config->cpr;
    instance->max_rps = config->max_rps;
    instance->reverse = config->reverse;
    instance->last_counter = (int32_t)TIMGetCounter(instance->tim_instance);
    instance->data.count = 0;
    instance->data.delta_count = 0;
    instance->data.direction = MHALL_DIRECTION_STOP;

    /* 把实例放入全局表，供周期任务统一更新 */
    s_mhall_instances[s_mhall_idx++] = instance;
    return instance;
}

/**********************************************************************
  * @brief   清零指定霍尔实例的计数状态
  * @param   instance: 霍尔实例指针
  * @retval  无
  ********************************************************************/
void MHallReset(MHallInstance *instance)
{
    if ((instance == NULL) || (instance->tim_instance == NULL))
        return;

    /* 硬件计数器与软件累计值同步清零 */
    TIMSetCounter(instance->tim_instance, 0U);
    instance->last_counter = 0;
    instance->data.count = 0;
    instance->data.delta_count = 0;
    instance->data.direction = MHALL_DIRECTION_STOP;
    /* 清零后立即发布一次最新状态 */
    MHallPublish(instance);
}

/**********************************************************************
  * @brief   更新一次霍尔实例数据
  * @param   instance: 霍尔实例指针
  * @retval  无
  ********************************************************************/
void MHallUpdate(MHallInstance *instance)
{
    int32_t current_counter;
    int32_t raw_delta;
    int32_t normalized_delta;

    if ((instance == NULL) || (instance->tim_instance == NULL))
        return;

    /* 读取当前计数值并计算相对上次的差分 */
    current_counter = (int32_t)TIMGetCounter(instance->tim_instance);
    raw_delta = current_counter - instance->last_counter;

    /* 对回卷差值做归一化，避免计数器翻转造成的大跳变 */
    normalized_delta = MHallNormalizeDelta(raw_delta, instance->counter_period);
    if (instance->reverse != 0U)
        normalized_delta = -normalized_delta;

    /* 更新本周期增量与累计计数 */
    instance->data.delta_count = normalized_delta;
    instance->data.count += normalized_delta;

    /* 根据增量符号推导当前方向 */
    if (normalized_delta > 0)
        instance->data.direction = MHALL_DIRECTION_FORWARD;
    else if (normalized_delta < 0)
        instance->data.direction = MHALL_DIRECTION_REVERSE;
    else
        instance->data.direction = MHALL_DIRECTION_STOP;

    /* 刷新上次计数并发布最新数据 */
    instance->last_counter = current_counter;
    MHallPublish(instance);
}

/**********************************************************************
  * @brief   周期更新全部霍尔实例
  * @param   无
  * @retval  无
  ********************************************************************/
void MHallTask(void)
{
    uint8_t i;

    /* 遍历全部已注册实例并逐个执行更新 */
    for (i = 0U; i < s_mhall_idx; i++)
    {
        MHallUpdate(s_mhall_instances[i]);
    }
}

/**********************************************************************
  * @brief   获取实例累计计数
  * @param   instance: 霍尔实例指针
  * @retval  累计计数值
  ********************************************************************/
int32_t MHallGetCount(MHallInstance *instance)
{
    if (instance == NULL)
        return 0;

    return instance->data.count;
}

/**********************************************************************
  * @brief   获取实例当前方向
  * @param   instance: 霍尔实例指针
  * @retval  当前方向枚举值
  ********************************************************************/
MHallDirection_e MHallGetDirection(MHallInstance *instance)
{
    if (instance == NULL)
        return MHALL_DIRECTION_STOP;

    return (MHallDirection_e)instance->data.direction;
}

/**********************************************************************
  * @brief   对原始差值做回卷归一化
  * @param   raw_delta: 原始计数差值
  * @param   counter_period: 计数器周期
  * @retval  归一化后的差值
  ********************************************************************/
static int32_t MHallNormalizeDelta(int32_t raw_delta, uint32_t counter_period)
{
    int32_t counter_range;
    int32_t half_range;

    /* 用周期构造完整计数范围和半范围阈值 */
    counter_range = (int32_t)(counter_period + 1U);
    half_range = counter_range / 2;

    /* 超过半范围说明发生回卷，需要折算回真实增量 */
    if (raw_delta > half_range)
        raw_delta -= counter_range;
    else if (raw_delta < (-half_range))
        raw_delta += counter_range;

    return raw_delta;
}

/**********************************************************************
  * @brief   发布实例当前数据
  * @param   instance: 霍尔实例指针
  * @retval  无
  ********************************************************************/
static void MHallPublish(MHallInstance *instance)
{
    if ((instance == NULL) || (instance->publisher == NULL))
        return;

    /* 通过消息中心发布最新计数与方向信息 */
    PubPushMessage(instance->publisher, &instance->data);
}
