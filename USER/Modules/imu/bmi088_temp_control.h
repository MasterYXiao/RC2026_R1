/*******************************************************************************

                      版权所有 (C), 2025-2026, NCU_Roboteam

 *******************************************************************************
  文 件 名: bmi088_temp_control.h
  版 本 号: V1.0.0
  作    者: Codex
  生成日期: 2026年04月14日
  功能描述: BMI088 温度控制接口
  补    充: 基于开发板 C 型 TIM10/PF6 加热电阻实现闭环恒温

*******************************************************************************/

#ifndef BMI088_TEMP_CONTROL_H
#define BMI088_TEMP_CONTROL_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void BMI088TempControlInit(void);
void BMI088TempControlUpdate(float temperature_c);
bool BMI088TempControlIsReady(void);
uint16_t BMI088TempControlGetLastPwmRaw(void);
int32_t BMI088TempControlGetLastTemperatureCdeg(void);

extern volatile uint8_t g_bmi088_temp_ctrl_ready;
extern volatile uint16_t g_bmi088_temp_ctrl_pwm_raw;
extern volatile int32_t g_bmi088_temp_ctrl_temp_cdeg;
extern volatile uint32_t g_bmi088_temp_ctrl_update_count;

#ifdef __cplusplus
}
#endif

#endif

/******************************** 文件结束 ************************************/
