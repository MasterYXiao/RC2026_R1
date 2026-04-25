/*******************************************************************************

                      版权所有 (C), 2025-2026, NCU_Roboteam

 *******************************************************************************
  文 件 名: bmi088_port.h
  版 本 号: V1.0.0
  作    者: RC2026
  生成日期: 2026年03月02日
  功能描述: BMI088 硬件端口抽象接口
  补    充: 封装 SPI1 / CS / DWT 时间戳能力

*******************************************************************************/

#ifndef BMI088_PORT_H
#define BMI088_PORT_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 端口初始化 */
void BMI088_Port_Init(void);

/* SPI 收发接口 */
bool BMI088_Port_Transfer(const uint8_t *tx, uint8_t *rx, uint16_t len);

/* 片选控制 */
void BMI088_Port_AccCsLow(void);
void BMI088_Port_AccCsHigh(void);
void BMI088_Port_GyroCsLow(void);
void BMI088_Port_GyroCsHigh(void);

/* 时序与时间戳 */
void BMI088_Port_DelayUs(uint32_t us);
void BMI088_Port_DelayMs(uint32_t ms);
uint64_t BMI088_Port_GetTimeUs(void);

#ifdef __cplusplus
}
#endif

#endif

/******************************** 文件结束 ************************************/
