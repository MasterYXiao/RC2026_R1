/*******************************************************************************

                      版权所有 (C), 2025-2026, NCU_Roboteam

*******************************************************************************
  文 件 名: mechanism_actuator.h
  版 本 号: V1.0.0
  作    者: Codex
  生成日期: 2026-04-14
  功能描述: 机构执行器接口
  补    充: 当前提供真空泵外部继电器控制接口

*******************************************************************************/

#ifndef MECHANISM_ACTUATOR_H
#define MECHANISM_ACTUATOR_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 初始化机构执行器
 */
void ActuatorInit(void);

/**
 * @brief 控制真空泵继电器开关
 * @param enable 0 关闭，非 0 打开
 */
void VacuumPumpSet(uint8_t enable);

void VacuumPumpSetSpeedRpm(float target_rpm);

/**
 * @brief 打开真空泵
 */
void VacuumPumpOn(void);

/**
 * @brief 关闭真空泵
 */
void VacuumPumpOff(void);

/**
 * @brief 获取真空泵当前开关状态
 * @return 0 关闭，1 打开
 */
uint8_t VacuumPumpGetState(void);

#ifdef __cplusplus
}
#endif

#endif

/******************************** 文件结束 ************************************/
