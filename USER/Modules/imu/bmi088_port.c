/*******************************************************************************

                      版权所有 (C), 2025-2026, NCU_Roboteam

 *******************************************************************************
  文 件 名: bmi088_port.c
  版 本 号: V1.0.0
  作    者: RC2026
  生成日期: 2026年03月02日
  功能描述: BMI088 硬件端口抽象实现
  补    充: 绑定本项目硬件配置（SPI1 + ACC_CS/GYRO_CS）

*******************************************************************************/

#include "bmi088_port.h"

#include "bsp_dwt.h"
#include "main.h"
#include "spi.h"

/* BMI088 固定在 SPI1 总线 */
static SPI_HandleTypeDef *s_bmi088_spi = &hspi1;

/* 调试观测量：用于确认 CS 实际切换行为 */
volatile uint32_t g_bmi088_dbg_acc_cs_low_count = 0U;
volatile uint32_t g_bmi088_dbg_acc_cs_high_count = 0U;
volatile uint32_t g_bmi088_dbg_gyro_cs_low_count = 0U;
volatile uint32_t g_bmi088_dbg_gyro_cs_high_count = 0U;
volatile uint32_t g_bmi088_dbg_gyro_cs_low_odr = 0U;
volatile uint32_t g_bmi088_dbg_gyro_cs_high_odr = 0U;
volatile uint32_t g_bmi088_dbg_gyro_cs_low_idr = 0U;
volatile uint32_t g_bmi088_dbg_gyro_cs_high_idr = 0U;

void BMI088_Port_Init(void) {
  BMI088_Port_AccCsHigh();
  BMI088_Port_GyroCsHigh();
}

bool BMI088_Port_Transfer(const uint8_t *tx, uint8_t *rx, uint16_t len) {
  uint16_t remain = len;
  uint16_t chunk = 0U;
  const uint8_t *tx_ptr = tx;
  uint8_t *rx_ptr = rx;
  uint8_t dummy_rx[16] = {0};

  if ((tx == NULL) || (len == 0U) || (s_bmi088_spi == NULL)) {
    return false;
  }

  while (remain > 0U) {
    chunk = (remain > sizeof(dummy_rx)) ? sizeof(dummy_rx) : remain;

    if (rx_ptr != NULL) {
      if (HAL_SPI_TransmitReceive(s_bmi088_spi, (uint8_t *)tx_ptr, rx_ptr, chunk,
                                  10) != HAL_OK) {
        return false;
      }
      rx_ptr += chunk;
    } else {
      if (HAL_SPI_TransmitReceive(s_bmi088_spi, (uint8_t *)tx_ptr, dummy_rx,
                                  chunk, 10) != HAL_OK) {
        return false;
      }
    }

    tx_ptr += chunk;
    remain -= chunk;
  }

  return true;
}

void BMI088_Port_AccCsLow(void) {
  HAL_GPIO_WritePin(ACC_CS_GPIO_Port, ACC_CS_Pin, GPIO_PIN_RESET);
  g_bmi088_dbg_acc_cs_low_count++;
}

void BMI088_Port_AccCsHigh(void) {
  HAL_GPIO_WritePin(ACC_CS_GPIO_Port, ACC_CS_Pin, GPIO_PIN_SET);
  g_bmi088_dbg_acc_cs_high_count++;
}

void BMI088_Port_GyroCsLow(void) {
  HAL_GPIO_WritePin(GYRO_CS_GPIO_Port, GYRO_CS_Pin, GPIO_PIN_RESET);
  g_bmi088_dbg_gyro_cs_low_count++;
  g_bmi088_dbg_gyro_cs_low_odr = GYRO_CS_GPIO_Port->ODR;
  g_bmi088_dbg_gyro_cs_low_idr = GYRO_CS_GPIO_Port->IDR;
}

void BMI088_Port_GyroCsHigh(void) {
  HAL_GPIO_WritePin(GYRO_CS_GPIO_Port, GYRO_CS_Pin, GPIO_PIN_SET);
  g_bmi088_dbg_gyro_cs_high_count++;
  g_bmi088_dbg_gyro_cs_high_odr = GYRO_CS_GPIO_Port->ODR;
  g_bmi088_dbg_gyro_cs_high_idr = GYRO_CS_GPIO_Port->IDR;
}

void BMI088_Port_DelayUs(uint32_t us) {
  DWT_Delay((float)us / 1000000.0f);
}

void BMI088_Port_DelayMs(uint32_t ms) {
  DWT_Delay((float)ms / 1000.0f);
}

uint64_t BMI088_Port_GetTimeUs(void) { return DWT_GetTimeline_us(); }

/******************************** 文件结束 ************************************/
