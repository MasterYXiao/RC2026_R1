/*******************************************************************************

                      版权所有 (C), 2025-2026, NCU_Roboteam

 *******************************************************************************
  文 件 名: bmi088_driver.c
  版 本 号: V1.0.0
  作    者: RC2026
  生成日期: 2026年03月02日
  功能描述: BMI088 驱动实现
  补    充: 参考 basic_framework_mc02_backup/modules/imu 进行移植

*******************************************************************************/

#include "bmi088_driver.h"

#include <string.h>

#include "bmi088_port.h"
#include "bmi088_reg.h"
#include "bsp_log.h"

#define BMI088_WRITE_ACCEL_REG_NUM 6U
#define BMI088_WRITE_GYRO_REG_NUM 6U
#define BMI088_LONG_DELAY_TIME_MS 80U

/* 默认离线标定参数 */
#define BMI088_DEFAULT_GNORM 9.80665f

typedef struct {
  uint8_t reg;
  uint8_t data;
  uint8_t err;
} BMI088_RegCfg_t;

static const BMI088_RegCfg_t s_accel_init_table[BMI088_WRITE_ACCEL_REG_NUM] = {
    {BMI088_ACC_PWR_CTRL, BMI088_ACC_ENABLE_ACC_ON, BMI088_ACC_PWR_CTRL_ERROR},
    {BMI088_ACC_PWR_CONF, BMI088_ACC_PWR_ACTIVE_MODE, BMI088_ACC_PWR_CONF_ERROR},
    {BMI088_ACC_CONF,
     (uint8_t)(BMI088_ACC_NORMAL | BMI088_ACC_ODR_800_HZ |
               BMI088_ACC_CONF_MUST_SET),
     BMI088_ACC_CONF_ERROR},
    {BMI088_ACC_RANGE, BMI088_ACC_RANGE_6G, BMI088_ACC_RANGE_ERROR},
    {BMI088_INT1_IO_CTRL,
     (uint8_t)(BMI088_ACC_INT1_IO_ENABLE | BMI088_ACC_INT1_GPIO_PP |
               BMI088_ACC_INT1_GPIO_LOW),
     BMI088_INT1_IO_CTRL_ERROR},
    {BMI088_INT_MAP_DATA, BMI088_ACC_INT1_DRDY_INTERRUPT,
     BMI088_INT_MAP_DATA_ERROR},
};

static const BMI088_RegCfg_t s_gyro_init_table[BMI088_WRITE_GYRO_REG_NUM] = {
    {BMI088_GYRO_RANGE, BMI088_GYRO_2000, BMI088_GYRO_RANGE_ERROR},
    {BMI088_GYRO_BANDWIDTH,
     (uint8_t)(BMI088_GYRO_2000_230_HZ | BMI088_GYRO_BANDWIDTH_MUST_SET),
     BMI088_GYRO_BANDWIDTH_ERROR},
    {BMI088_GYRO_LPM1, BMI088_GYRO_NORMAL_MODE, BMI088_GYRO_LPM1_ERROR},
    {BMI088_GYRO_CTRL, BMI088_DRDY_ON, BMI088_GYRO_CTRL_ERROR},
    {BMI088_GYRO_INT3_INT4_IO_CONF,
     (uint8_t)(BMI088_GYRO_INT3_GPIO_PP | BMI088_GYRO_INT3_GPIO_LOW),
     BMI088_GYRO_INT3_INT4_IO_CONF_ERROR},
    {BMI088_GYRO_INT3_INT4_IO_MAP, BMI088_GYRO_DRDY_IO_INT3,
     BMI088_GYRO_INT3_INT4_IO_MAP_ERROR},
};

static uint8_t s_last_error = BMI088_NO_ERROR;
static bool s_fault_injection_enable = false;

IMU_Data_t BMI088;
volatile uint32_t g_bmi088_debug_stage = 0U;
volatile uint8_t g_bmi088_last_acc_chip_id = 0U;
volatile uint8_t g_bmi088_last_gyro_chip_id = 0U;
volatile uint8_t g_bmi088_dbg_acc_rx0 = 0U;
volatile uint8_t g_bmi088_dbg_acc_rx1 = 0U;
volatile uint8_t g_bmi088_dbg_acc_rx2 = 0U;
volatile uint8_t g_bmi088_dbg_gyro_rx0 = 0U;
volatile uint8_t g_bmi088_dbg_gyro_rx1 = 0U;
volatile uint8_t g_bmi088_dbg_gyro_fallback_rx0 = 0U;
volatile uint8_t g_bmi088_dbg_gyro_fallback_rx1 = 0U;
volatile uint8_t g_bmi088_dbg_gyro_fallback_rx2 = 0U;
volatile uint8_t g_bmi088_dbg_gyro_try_acc_cs = 0U;

static bool BMI088_AccWriteReg(uint8_t reg, uint8_t data);
static bool BMI088_GyroWriteReg(uint8_t reg, uint8_t data);
static bool BMI088_AccReadReg(uint8_t reg, uint8_t *data);
static bool BMI088_GyroReadReg(uint8_t reg, uint8_t *data);
static bool BMI088_AccReadRegs(uint8_t reg, uint8_t *data, uint16_t len);
static bool BMI088_GyroReadRegs(uint8_t reg, uint8_t *data, uint16_t len);
static uint8_t BMI088_AccelInit(void);
static uint8_t BMI088_GyroInit(void);

uint8_t BMI088Init(SPI_HandleTypeDef *bmi088_spi, uint8_t calibrate) {
  uint8_t error = BMI088_NO_ERROR;

  (void)bmi088_spi;
  (void)calibrate;

  BMI088_Port_Init();
  g_bmi088_debug_stage = 1U;

  memset(&BMI088, 0, sizeof(BMI088));
  BMI088.gNorm = BMI088_DEFAULT_GNORM;
  BMI088.AccelScale = 1.0f;

  g_bmi088_debug_stage = 2U;
  error |= BMI088_AccelInit();
  g_bmi088_debug_stage = 3U;
  error |= BMI088_GyroInit();
  g_bmi088_debug_stage = 4U;

  if (error == BMI088_NO_ERROR) {
    LOGINFO("[BMI088] Init success");
  } else {
    LOGERROR("[BMI088] Init failed, error=0x%02x", error);
  }

  s_last_error = error;
  return error;
}

bool BMI088_Read(IMU_Data_t *bmi088) {
  uint8_t accel_buf[6] = {0};
  uint8_t gyro_buf[8] = {0};
  uint8_t temp_buf[2] = {0};
  int16_t raw = 0;

  if (bmi088 == NULL) {
    s_last_error = BMI088_NO_SENSOR;
    return false;
  }

  if (s_fault_injection_enable) {
    s_last_error = BMI088_NO_SENSOR;
    return false;
  }

  if (!BMI088_AccReadRegs(BMI088_ACCEL_XOUT_L, accel_buf, sizeof(accel_buf))) {
    s_last_error = BMI088_NO_SENSOR;
    return false;
  }

  raw = (int16_t)(((uint16_t)accel_buf[1] << 8) | accel_buf[0]);
  bmi088->Accel[0] = raw * BMI088_ACCEL_6G_SEN * bmi088->AccelScale;
  raw = (int16_t)(((uint16_t)accel_buf[3] << 8) | accel_buf[2]);
  bmi088->Accel[1] = raw * BMI088_ACCEL_6G_SEN * bmi088->AccelScale;
  raw = (int16_t)(((uint16_t)accel_buf[5] << 8) | accel_buf[4]);
  bmi088->Accel[2] = raw * BMI088_ACCEL_6G_SEN * bmi088->AccelScale;

  if (!BMI088_GyroReadRegs(BMI088_GYRO_CHIP_ID, gyro_buf, sizeof(gyro_buf))) {
    s_last_error = BMI088_NO_SENSOR;
    return false;
  }

  if (gyro_buf[0] != BMI088_GYRO_CHIP_ID_VALUE) {
    s_last_error = BMI088_NO_SENSOR;
    return false;
  }

  raw = (int16_t)(((uint16_t)gyro_buf[3] << 8) | gyro_buf[2]);
  bmi088->Gyro[0] = raw * BMI088_GYRO_2000_SEN - bmi088->GyroOffset[0];
  raw = (int16_t)(((uint16_t)gyro_buf[5] << 8) | gyro_buf[4]);
  bmi088->Gyro[1] = raw * BMI088_GYRO_2000_SEN - bmi088->GyroOffset[1];
  raw = (int16_t)(((uint16_t)gyro_buf[7] << 8) | gyro_buf[6]);
  bmi088->Gyro[2] = raw * BMI088_GYRO_2000_SEN - bmi088->GyroOffset[2];

  if (!BMI088_AccReadRegs(BMI088_TEMP_M, temp_buf, sizeof(temp_buf))) {
    s_last_error = BMI088_NO_SENSOR;
    return false;
  }

  raw = (int16_t)((temp_buf[0] << 3) | (temp_buf[1] >> 5));
  if (raw > 1023) {
    raw -= 2048;
  }
  bmi088->Temperature = raw * BMI088_TEMP_FACTOR + BMI088_TEMP_OFFSET;

  s_last_error = BMI088_NO_ERROR;
  return true;
}

uint8_t BMI088_GetLastError(void) { return s_last_error; }

void BMI088_EnableFaultInjection(bool enable) {
  s_fault_injection_enable = enable;
}

static uint8_t BMI088_AccelInit(void) {
  uint8_t readback = 0;
  uint8_t error = BMI088_NO_ERROR;
  uint32_t i = 0;
  uint32_t retry = 0;

  for (retry = 0; retry < 5U; ++retry) {
    if (BMI088_AccReadReg(BMI088_ACC_CHIP_ID, &readback)) {
      g_bmi088_last_acc_chip_id = readback;
      if (readback == BMI088_ACC_CHIP_ID_VALUE) {
        break;
      }
    }
    BMI088_Port_DelayMs(1U);
  }
  if (readback != BMI088_ACC_CHIP_ID_VALUE) {
    return BMI088_NO_SENSOR;
  }

  BMI088_Port_DelayMs(1U);
  if (!BMI088_AccWriteReg(BMI088_ACC_SOFTRESET, BMI088_ACC_SOFTRESET_VALUE)) {
    return BMI088_NO_SENSOR;
  }

  BMI088_Port_DelayMs(BMI088_LONG_DELAY_TIME_MS);

  readback = 0;
  for (retry = 0; retry < 10U; ++retry) {
    if (BMI088_AccReadReg(BMI088_ACC_CHIP_ID, &readback)) {
      g_bmi088_last_acc_chip_id = readback;
      if (readback == BMI088_ACC_CHIP_ID_VALUE) {
        break;
      }
    }
    BMI088_Port_DelayMs(2U);
  }
  if (readback != BMI088_ACC_CHIP_ID_VALUE) {
    return BMI088_NO_SENSOR;
  }

  for (i = 0; i < BMI088_WRITE_ACCEL_REG_NUM; ++i) {
    if (!BMI088_AccWriteReg(s_accel_init_table[i].reg, s_accel_init_table[i].data)) {
      error |= s_accel_init_table[i].err;
      continue;
    }

    BMI088_Port_DelayMs(1U);
    if (!BMI088_AccReadReg(s_accel_init_table[i].reg, &readback) ||
        (readback != s_accel_init_table[i].data)) {
      error |= s_accel_init_table[i].err;
    }
  }

  return error;
}

static uint8_t BMI088_GyroInit(void) {
  uint8_t readback = 0;
  uint8_t error = BMI088_NO_ERROR;
  uint32_t i = 0;
  uint32_t retry = 0;

  /* 上电初态下陀螺仪 ID 可能不稳定，先软复位再做 who-am-i 校验 */
  if (!BMI088_GyroWriteReg(BMI088_GYRO_SOFTRESET, BMI088_GYRO_SOFTRESET_VALUE)) {
    return BMI088_NO_SENSOR;
  }

  BMI088_Port_DelayMs(BMI088_LONG_DELAY_TIME_MS);

  readback = 0;
  for (retry = 0; retry < 10U; ++retry) {
    if (BMI088_GyroReadReg(BMI088_GYRO_CHIP_ID, &readback)) {
      g_bmi088_last_gyro_chip_id = readback;
      if (readback == BMI088_GYRO_CHIP_ID_VALUE) {
        break;
      }
    }
    BMI088_Port_DelayMs(2U);
  }
  if (readback != BMI088_GYRO_CHIP_ID_VALUE) {
    return BMI088_NO_SENSOR;
  }

  for (i = 0; i < BMI088_WRITE_GYRO_REG_NUM; ++i) {
    if (!BMI088_GyroWriteReg(s_gyro_init_table[i].reg, s_gyro_init_table[i].data)) {
      error |= s_gyro_init_table[i].err;
      continue;
    }

    BMI088_Port_DelayMs(1U);
    if (!BMI088_GyroReadReg(s_gyro_init_table[i].reg, &readback) ||
        (readback != s_gyro_init_table[i].data)) {
      error |= s_gyro_init_table[i].err;
    }
  }

  return error;
}

static bool BMI088_AccWriteReg(uint8_t reg, uint8_t data) {
  uint8_t tx[2] = {reg, data};

  BMI088_Port_AccCsLow();
  if (!BMI088_Port_Transfer(tx, NULL, sizeof(tx))) {
    BMI088_Port_AccCsHigh();
    return false;
  }
  BMI088_Port_AccCsHigh();
  return true;
}

static bool BMI088_GyroWriteReg(uint8_t reg, uint8_t data) {
  uint8_t tx[2] = {reg, data};

  BMI088_Port_GyroCsLow();
  if (!BMI088_Port_Transfer(tx, NULL, sizeof(tx))) {
    BMI088_Port_GyroCsHigh();
    return false;
  }
  BMI088_Port_GyroCsHigh();
  return true;
}

static bool BMI088_AccReadReg(uint8_t reg, uint8_t *data) {
  uint8_t tx[3] = {(uint8_t)(reg | 0x80U), 0x55U, 0x55U};
  uint8_t rx[3] = {0};

  if (data == NULL) {
    return false;
  }

  BMI088_Port_AccCsLow();
  if (!BMI088_Port_Transfer(tx, rx, sizeof(tx))) {
    BMI088_Port_AccCsHigh();
    return false;
  }
  BMI088_Port_AccCsHigh();

  g_bmi088_dbg_acc_rx0 = rx[0];
  g_bmi088_dbg_acc_rx1 = rx[1];
  g_bmi088_dbg_acc_rx2 = rx[2];
  *data = rx[2];
  return true;
}

static bool BMI088_GyroReadReg(uint8_t reg, uint8_t *data) {
  uint8_t tx = 0U;
  uint8_t rx = 0U;
  uint8_t tx_fallback[3] = {(uint8_t)(reg | 0x80U), 0x55U, 0x55U};
  uint8_t rx_fallback[3] = {0};

  if (data == NULL) {
    return false;
  }

  /* 参考工程采用逐字节收发，降低部分板卡上的陀螺仪读时序敏感性 */
  tx = (uint8_t)(reg | 0x80U);
  BMI088_Port_GyroCsLow();
  BMI088_Port_DelayUs(1U);
  if (!BMI088_Port_Transfer(&tx, &rx, 1U)) {
    BMI088_Port_GyroCsHigh();
    return false;
  }
  g_bmi088_dbg_gyro_rx0 = rx;
  tx = 0x55U;
  if (!BMI088_Port_Transfer(&tx, &rx, 1U)) {
    BMI088_Port_GyroCsHigh();
    return false;
  }
  g_bmi088_dbg_gyro_rx1 = rx;
  BMI088_Port_DelayUs(1U);
  BMI088_Port_GyroCsHigh();

  *data = rx;

  /*
   * 某些板卡上仅在读 WHO_AM_I 时会出现首帧异常，做一次兼容回退。
   * 注意：很多配置寄存器合法值本身就是 0x00，不能对所有寄存器在 0x00 时触发回退。
   */
  if ((reg == BMI088_GYRO_CHIP_ID) &&
      ((*data == 0xFFU) || (*data == 0x00U))) {
    uint8_t tx_acc[2] = {(uint8_t)(reg | 0x80U), 0x55U};
    uint8_t rx_acc[2] = {0};

    BMI088_Port_GyroCsLow();
    BMI088_Port_DelayUs(1U);
    if (!BMI088_Port_Transfer(tx_fallback, rx_fallback, sizeof(tx_fallback))) {
      BMI088_Port_GyroCsHigh();
      return false;
    }
    g_bmi088_dbg_gyro_fallback_rx0 = rx_fallback[0];
    g_bmi088_dbg_gyro_fallback_rx1 = rx_fallback[1];
    g_bmi088_dbg_gyro_fallback_rx2 = rx_fallback[2];
    BMI088_Port_DelayUs(1U);
    BMI088_Port_GyroCsHigh();
    *data = rx_fallback[2];

    /* 调试辅助：验证同一读序列在 ACC 片选下是否有响应 */
    BMI088_Port_AccCsLow();
    BMI088_Port_DelayUs(1U);
    if (BMI088_Port_Transfer(tx_acc, rx_acc, sizeof(tx_acc))) {
      g_bmi088_dbg_gyro_try_acc_cs = rx_acc[1];
    }
    BMI088_Port_DelayUs(1U);
    BMI088_Port_AccCsHigh();
  }

  return true;
}

static bool BMI088_AccReadRegs(uint8_t reg, uint8_t *data, uint16_t len) {
  uint8_t tx[18] = {0};
  uint8_t rx[18] = {0};

  if ((data == NULL) || (len == 0U) || (len > 16U)) {
    return false;
  }

  memset(tx, 0x55, sizeof(tx));
  tx[0] = (uint8_t)(reg | 0x80U);

  BMI088_Port_AccCsLow();
  if (!BMI088_Port_Transfer(tx, rx, (uint16_t)(len + 2U))) {
    BMI088_Port_AccCsHigh();
    return false;
  }
  BMI088_Port_AccCsHigh();

  memcpy(data, &rx[2], len);
  return true;
}

static bool BMI088_GyroReadRegs(uint8_t reg, uint8_t *data, uint16_t len) {
  uint8_t tx[17] = {0};
  uint8_t rx[17] = {0};
  uint8_t tx_fallback[18] = {0};
  uint8_t rx_fallback[18] = {0};

  if ((data == NULL) || (len == 0U) || (len > 16U)) {
    return false;
  }

  memset(tx, 0x55, sizeof(tx));
  tx[0] = (uint8_t)(reg | 0x80U);

  BMI088_Port_GyroCsLow();
  if (!BMI088_Port_Transfer(tx, rx, (uint16_t)(len + 1U))) {
    BMI088_Port_GyroCsHigh();
    return false;
  }
  BMI088_Port_GyroCsHigh();

  memcpy(data, &rx[1], len);

  if ((data[0] == 0xFFU) || (data[0] == 0x00U)) {
    memset(tx_fallback, 0x55, sizeof(tx_fallback));
    tx_fallback[0] = (uint8_t)(reg | 0x80U);

    BMI088_Port_GyroCsLow();
    if (!BMI088_Port_Transfer(tx_fallback, rx_fallback, (uint16_t)(len + 2U))) {
      BMI088_Port_GyroCsHigh();
      return false;
    }
    BMI088_Port_GyroCsHigh();

    memcpy(data, &rx_fallback[2], len);
  }

  return true;
}

/******************************** 文件结束 ************************************/
