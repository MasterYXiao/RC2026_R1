/*******************************************************************************

                      版权所有 (C), 2025-2026, NCU_Roboteam

 *******************************************************************************
  文 件 名: bmi088_reg.h
  版 本 号: V1.0.0
  作    者: RC2026
  生成日期: 2026年03月02日
  功能描述: BMI088 寄存器定义
  补    充: 从参考工程提取并按当前项目移植整理

*******************************************************************************/

#ifndef BMI088_REG_H
#define BMI088_REG_H

/* 加速度计寄存器 */
#define BMI088_ACC_CHIP_ID                  0x00
#define BMI088_ACC_CHIP_ID_VALUE            0x1E
#define BMI088_ACCEL_XOUT_L                 0x12
#define BMI088_ACCEL_YOUT_L                 0x14
#define BMI088_ACCEL_ZOUT_L                 0x16
#define BMI088_SENSORTIME_DATA_L            0x18
#define BMI088_TEMP_M                       0x22
#define BMI088_ACC_CONF                     0x40
#define BMI088_ACC_CONF_MUST_SET            0x80
#define BMI088_ACC_ODR_800_HZ               0x0B
#define BMI088_ACC_NORMAL                   (0x2U << 4)
#define BMI088_ACC_RANGE                    0x41
#define BMI088_ACC_RANGE_6G                 0x01
#define BMI088_INT1_IO_CTRL                 0x53
#define BMI088_ACC_INT1_IO_ENABLE           (0x1U << 3)
#define BMI088_ACC_INT1_GPIO_PP             (0x0U << 2)
#define BMI088_ACC_INT1_GPIO_LOW            (0x0U << 1)
#define BMI088_INT_MAP_DATA                 0x58
#define BMI088_ACC_INT1_DRDY_INTERRUPT      (0x1U << 2)
#define BMI088_ACC_PWR_CONF                 0x7C
#define BMI088_ACC_PWR_ACTIVE_MODE          0x00
#define BMI088_ACC_PWR_CTRL                 0x7D
#define BMI088_ACC_ENABLE_ACC_ON            0x04
#define BMI088_ACC_SOFTRESET                0x7E
#define BMI088_ACC_SOFTRESET_VALUE          0xB6

/* 陀螺仪寄存器 */
#define BMI088_GYRO_CHIP_ID                 0x00
#define BMI088_GYRO_CHIP_ID_VALUE           0x0F
#define BMI088_GYRO_X_L                     0x02
#define BMI088_GYRO_Y_L                     0x04
#define BMI088_GYRO_Z_L                     0x06
#define BMI088_GYRO_RANGE                   0x0F
#define BMI088_GYRO_2000                    0x00
#define BMI088_GYRO_BANDWIDTH               0x10
#define BMI088_GYRO_BANDWIDTH_MUST_SET      0x80
#define BMI088_GYRO_2000_230_HZ             0x01
#define BMI088_GYRO_LPM1                    0x11
#define BMI088_GYRO_NORMAL_MODE             0x00
#define BMI088_GYRO_SOFTRESET               0x14
#define BMI088_GYRO_SOFTRESET_VALUE         0xB6
#define BMI088_GYRO_CTRL                    0x15
#define BMI088_DRDY_ON                      0x80
#define BMI088_GYRO_INT3_INT4_IO_CONF       0x16
#define BMI088_GYRO_INT3_GPIO_PP            (0x0U << 1)
#define BMI088_GYRO_INT3_GPIO_LOW           (0x0U << 0)
#define BMI088_GYRO_INT3_INT4_IO_MAP        0x18
#define BMI088_GYRO_DRDY_IO_INT3            0x01

#endif

/******************************** 文件结束 ************************************/
