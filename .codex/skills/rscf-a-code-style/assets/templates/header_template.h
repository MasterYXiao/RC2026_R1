/*******************************************************************************

                      Copyright (C), 2025-2026, NCU_Roboteam

 *******************************************************************************
  File Name    : template.h
  Version      : V20250101.1
  Author       : 肖景煊
  Created Date : 2025-01-01
  Description  : 模板模块头文件，提供基础功能接口
  Supplement   : 无

*******************************************************************************/

#ifndef __TEMPLATE_H
#define __TEMPLATE_H

/*============================== 包含头文件 ===============================*/

#include <stdint.h>
#include <stdbool.h>

/*============================ 宏定义 =============================*/

#define TEMPLATE_VERSION_MAJOR    1
#define TEMPLATE_VERSION_MINOR    0

/*=========================== 类型定义 ===============================*/

/**
 * @brief 模板配置结构体
 */
typedef struct {
    uint32_t param1;    /*!< 参数1描述 */
    uint32_t param2;    /*!< 参数2描述 */
} Template_Config_t;

/**
 * @brief 模板状态枚举
 */
typedef enum {
    TEMPLATE_STATUS_OK = 0,      /*!< 操作成功 */
    TEMPLATE_STATUS_ERROR,       /*!< 通用错误 */
    TEMPLATE_STATUS_BUSY,        /*!< 设备忙 */
    TEMPLATE_STATUS_TIMEOUT      /*!< 操作超时 */
} Template_Status_t;

/*========================== 全局变量 ================================*/

extern Template_Config_t g_templateConfig;

/*========================== 函数声明 =============================*/

/**
 * @brief   初始化模板模块
 * @param   config: 配置结构体指针
 * @retval  TEMPLATE_STATUS_OK 成功，否则返回错误码
 * @note    必须在调用其他函数前初始化
 * @todo    添加配置字段参数验证
 * @todo    实现初始化失败错误日志
 */
Template_Status_t Template_Init(Template_Config_t *config);

/**
 * @brief   反初始化模板模块
 * @param   无
 * @retval  无
 * @todo    添加已分配资源清理
 */
void Template_DeInit(void);

/**
 * @brief   处理模板数据
 * @param   data: 输入数据指针
 * @param   len: 数据长度（字节）
 * @retval  TEMPLATE_STATUS_OK 成功，否则返回错误码
 * @todo    优化大数据集处理循环
 * @todo    添加异步处理模式支持
 */
Template_Status_t Template_Process(uint8_t *data, uint32_t len);

#endif /* __TEMPLATE_H */
