/*******************************************************************************

                      版权所有 (C), 2025-2026, NCU_Roboteam

 *******************************************************************************
  文 件 名: robot_interface.h
  版 本 号: 1.0.0
  作    者: Xuan
  生成日期: 2026-02-19
  功能描述: 机器人应用接口头文件
  补    充: 协议版本 2.0.0

*******************************************************************************/

#ifndef ROBOT_INTERFACE_H_
#define ROBOT_INTERFACE_H_

#include <stdint.h>
#include <stdbool.h>
#include "FreeRTOS.h"
#include "task.h"
#include "data_def.h"
#include "../Modules/comm_manager/core/comm_manager.h"

#ifdef __cplusplus
extern "C" {
#endif

/********************************测试模式配置************************************/
/* MCU通信测试模式：0-关闭，1-开启 */
#ifndef MCU_COMM_TEST_MODE
#define MCU_COMM_TEST_MODE 0
#endif

/* 测试报文发送间隔（毫秒） */
#ifndef MCU_COMM_TEST_INTERVAL_MS
#define MCU_COMM_TEST_INTERVAL_MS 100
#endif

/* 机器人通信发送任务周期（毫秒） */
#ifndef ROBOT_COMM_TX_TASK_PERIOD_MS
#define ROBOT_COMM_TX_TASK_PERIOD_MS 10
#endif

/* MCU 通信离线判定超时（毫秒） */
#ifndef RSCF_MCU_LINK_RX_TIMEOUT_MS
#define RSCF_MCU_LINK_RX_TIMEOUT_MS 300U
#endif

/********************************初始化函数************************************/

bool RobotInterfaceInit(void);

void RobotInterfaceDeinit(void);

/********************************主循环处理************************************/

void RobotInterfaceProcess(void);
void RobotInterfaceProcessRx(void);
void RobotInterfaceProcessTxPeriodic(void);
void RobotInterfaceProcessTxEvent(uint32_t tx_events);
void RobotInterfaceBindTxTask(TaskHandle_t task_handle);
void RobotInterfaceRequestTxEvent(uint32_t tx_events);

bool RobotIsConnected(void);

bool RobotRxOverflowed(void);

/**
 * @brief 查询 MCU 链路是否在线
 * @return true 最近超时窗口内收到过对端数据
 */
bool RobotPeerCommIsOnline(void);

/********************************事件定义************************************/

#define ROBOT_INTERFACE_TX_EVENT_SYSTEM_STATUS    (1UL << 0)

/********************************测试接口************************************/

void RobotInterfaceTestTick(void);

/********************************发送函数************************************/
bool RobotSendChassisFeedback(float vx_mps, float vy_mps, float odom_x_mm, float odom_y_mm);
bool RobotSendMotorData(float speed_radps, float position_rad, float torque_nm, uint8_t motor_num);
bool RobotSendImuEuler(float roll, float pitch, float yaw);
bool RobotSendImuQuaternion(float q0, float q1, float q2, float q3);
bool RobotSendSystemStatus(const uint8_t *control_plane_bytes);

/********************************回调函数************************************/
void ChassisCtrlCallback(void* data);
void MotorDataCallback(void* data);
void RobotSwitchCallback(void* data);
void SystemCmdCallback(void* data);

#ifdef __cplusplus
}
#endif

#endif  /* ROBOT_INTERFACE_H_ */
