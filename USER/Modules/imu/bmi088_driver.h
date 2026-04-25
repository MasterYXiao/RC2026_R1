/*******************************************************************************

                      版权所有 (C), 2025-2026, NCU_Roboteam

 *******************************************************************************
  文 件 名: bmi088_driver.h
  版 本 号: V1.0.0
  作    者: RC2026
  生成日期: 2026年03月02日
  功能描述: BMI088 驱动接口定义
  补    充: 对照 legacy 接口并适配本项目中间层

*******************************************************************************/

#ifndef BMI088_DRIVER_H
#define BMI088_DRIVER_H

#include <stdbool.h>
#include <stdint.h>

#include "spi.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 温度换算参数 */
#define BMI088_TEMP_FACTOR 0.125f
#define BMI088_TEMP_OFFSET 23.0f

/* 量程灵敏度，单位换算后直接得到 m/s^2 和 rad/s */
#define BMI088_ACCEL_6G_SEN 0.00179443359375f
#define BMI088_GYRO_2000_SEN 0.0010652644360316953f

/* BMI088 原始数据结构 */
typedef struct {
  float Accel[3];
  float Gyro[3];
  float Temperature;
  float AccelScale;
  float GyroOffset[3];
  float gNorm;
} IMU_Data_t;

/* BMI088 错误码 */
typedef enum {
  BMI088_NO_ERROR = 0x00,
  BMI088_ACC_PWR_CTRL_ERROR = 0x01,
  BMI088_ACC_PWR_CONF_ERROR = 0x02,
  BMI088_ACC_CONF_ERROR = 0x03,
  BMI088_ACC_RANGE_ERROR = 0x05,
  BMI088_INT1_IO_CTRL_ERROR = 0x06,
  BMI088_INT_MAP_DATA_ERROR = 0x07,
  BMI088_GYRO_RANGE_ERROR = 0x08,
  BMI088_GYRO_BANDWIDTH_ERROR = 0x09,
  BMI088_GYRO_LPM1_ERROR = 0x0A,
  BMI088_GYRO_CTRL_ERROR = 0x0B,
  BMI088_GYRO_INT3_INT4_IO_CONF_ERROR = 0x0C,
  BMI088_GYRO_INT3_INT4_IO_MAP_ERROR = 0x0D,
  BMI088_NO_SENSOR = 0xFF
} BMI088_Error_e;

extern IMU_Data_t BMI088;
extern volatile uint32_t g_bmi088_debug_stage;
extern volatile uint8_t g_bmi088_last_acc_chip_id;
extern volatile uint8_t g_bmi088_last_gyro_chip_id;

/* 兼容 legacy 接口，SPI 参数保留但在当前实现中不使用 */
uint8_t BMI088Init(SPI_HandleTypeDef *bmi088_spi, uint8_t calibrate);

/* 读取并换算一帧数据，成功返回 true */
bool BMI088_Read(IMU_Data_t *bmi088);

/* 获取最近一次错误码 */
uint8_t BMI088_GetLastError(void);

/* 故障注入开关，用于调试恢复状态机 */
void BMI088_EnableFaultInjection(bool enable);

#ifdef __cplusplus
}
#endif

#endif

/******************************** 文件结束 ************************************/
