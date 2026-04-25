/*******************************************************************************

                      版权所有 (C), 2025-2026, NCU_Roboteam

 *******************************************************************************
  文 件 名: robot_interface.c
  版 本 号: 1.0.0
  作    者: Xuan
  生成日期: 2026-02-19
  功能描述: 机器人应用接口实现
  补    充: 协议版本 2.0.0

*******************************************************************************/

/********************************包含头文件************************************/
#include "robot_interface.h"
#include <string.h>
#include "main.h"
#include "bsp_log.h"
#include "bsp_dwt.h"
#include "robot_def.h"
#include "IMU.h"
#if !defined(RSCF_C_PROJECT)
#include "cmd/robot_cmd.h"
#endif

#if defined(RSCF_C_PROJECT)
#include "dual_dm_motor_ctrl.h"
#include "kfs_task.h"
#include "mechanism_motor.h"
#elif defined(ONE_BOARD) || defined(CHASSIS_BOARD)
#include "chassis.h"
#endif

/********************************文件内宏定义***********************************/

#ifndef MCU_COMM_DEBUG_TRACE
#define MCU_COMM_DEBUG_TRACE 0
#endif

/* 设备ID - 由代码生成器根据MCU配置自动设置 */
#define DEVICE_MID  0x04  /* MCU_ARM */

/********************************文件内变量************************************/

static bool g_is_initialized = false;
static TaskHandle_t s_robot_tx_task_handle = NULL;

#if MCU_COMM_DEBUG_TRACE || MCU_COMM_TEST_MODE
static uint32_t RobotInterfaceGetTickMs(void)
{
  return (uint32_t)DWT_GetTimeline_ms();
}
#endif

/********************************前向声明************************************/

#if defined(RSCF_C_PROJECT)
static uint8_t RobotInterfaceGetBits(const uint8_t *bytes, uint16_t bit_offset, uint8_t bit_width)
{
  uint8_t value = 0U;
  uint8_t index = 0U;

  if ((bytes == NULL) || (bit_width == 0U)) {
    return 0U;
  }

  for (index = 0U; index < bit_width; ++index) {
    uint16_t absolute_bit = (uint16_t)(bit_offset + index);
    uint8_t byte_index = (uint8_t)(absolute_bit / 8U);
    uint8_t inner_bit = (uint8_t)(absolute_bit % 8U);
    uint8_t bit_value = (uint8_t)((bytes[byte_index] >> inner_bit) & 0x01U);
    value = (uint8_t)(value | (uint8_t)(bit_value << index));
  }

  return value;
}
#endif

void ChassisCtrlCallback(void* data);
void MotorDataCallback(void* data);
void RobotSwitchCallback(void* data);
void SystemCmdCallback(void* data);

#if defined(RSCF_C_PROJECT)
static void PublishImuTick(void);
#endif

#if MCU_COMM_DEBUG_TRACE
/**********************************************************************
  * @ 函数名  ： FloatToU32Bits
  * @ 功能说明： 将浮点数按位解释为32位无符号整数，便于RTT十六进制日志输出
  * @ 参数    ： value：输入浮点数
  * @ 返回值  ： uint32_t位模式
  ********************************************************************/
static uint32_t FloatToU32Bits(float value) {
  uint32_t bits = 0;
  memcpy(&bits, &value, sizeof(bits));
  return bits;
}

/**********************************************************************
  * @ 函数名  ： RobotDebugTraceTxTick
  * @ 功能说明： 调试模式下周期发送全量MCU->PC数据包，便于ROS2链路验收
  * @ 参数    ： 无
  * @ 返回值  ： 无
  ********************************************************************/
static void RobotDebugTraceTxTick(void) {
  static uint32_t s_last_tick = 0;
  static uint16_t s_counter = 0;
  uint32_t now = RobotInterfaceGetTickMs();

  if ((uint32_t)(now - s_last_tick) < 200u) {
    return;
  }
  s_last_tick = now;
  s_counter++;

  {
    float base = ((float)(s_counter % 100u)) * 0.01f;
    RobotSendChassisFeedback(0.2f + base,
                             -0.1f + 0.5f * base,
                             (float)((int32_t)s_counter * 15),
                             (float)(-(int32_t)s_counter * 9));
  }
  {
    float base = ((float)(s_counter % 100u)) * 0.01f;
    RobotSendMotorData(1.0f + base,
                       0.5f + 0.2f * base,
                       0.1f + 0.05f * base,
                       (uint8_t)(s_counter % 8u));
  }
  RobotSendImuEuler(0.001f * (float)(s_counter % 1000u), 0.2f, -0.15f);
  {
    float q1 = 0.01f * (float)(s_counter % 10u);
    float q2 = 0.02f * (float)(s_counter % 10u);
    float q3 = 0.03f * (float)(s_counter % 10u);
    RobotSendImuQuaternion(1.0f, q1, q2, q3);
    LOGINFO("[ri] TX debug #%lu q=[0x%08lX,0x%08lX,0x%08lX,0x%08lX]",
            (unsigned long)s_counter,
            (unsigned long)FloatToU32Bits(1.0f),
            (unsigned long)FloatToU32Bits(q1),
            (unsigned long)FloatToU32Bits(q2),
            (unsigned long)FloatToU32Bits(q3));
  }
  {
    uint8_t status_bytes[SYSTEM_STATUS_NUM_BYTES] = {0};
    status_bytes[0] = (uint8_t)(s_counter & 0x03u);
    RobotSendSystemStatus(status_bytes);
  }
}
#endif

/********************************自定义函数************************************/

/**********************************************************************
  * @ 函数名  ： RobotInterfaceInit
  * @ 功能说明： 初始化机器人接口
  * @ 参数    ： 无
  * @ 返回值  ： true表示成功
  ********************************************************************/
bool RobotInterfaceInit(void) {
  if (g_is_initialized) {
    return true;
  }

  /* 初始化PID注册表 */
  PID_Registry_Init();

  /* 初始化通信管理器（默认transport由生成宏决定） */
  Comm_Init(NULL);

  /* 注册PID对应的回调函数 */
  PID_RegisterCallback(PID_MOTOR_DATA, MotorDataCallback);
  PID_RegisterCallback(PID_ROBOT_SWITCH, RobotSwitchCallback);
  PID_RegisterCallback(PID_SYSTEM_CMD, SystemCmdCallback);
#if !defined(RSCF_C_PROJECT)
  PID_RegisterCallback(PID_CHASSIS_CTRL, ChassisCtrlCallback);
#endif

  g_is_initialized = true;
  return true;
}

/**********************************************************************
  * @ 函数名  ： RobotInterfaceDeinit
  * @ 功能说明： 反初始化机器人接口
  * @ 参数    ： 无
  * @ 返回值  ： 无
  ********************************************************************/
void RobotInterfaceDeinit(void) {
  g_is_initialized = false;
}

/**********************************************************************
  * @ 函数名  ： RobotInterfaceBindTxTask
  * @ 功能说明： 绑定通信 TX 任务句柄，供事件补发使用
  * @ 参数    ： task_handle: TX 任务句柄
  * @ 返回值  ： 无
  ********************************************************************/
void RobotInterfaceBindTxTask(TaskHandle_t task_handle) {
  s_robot_tx_task_handle = task_handle;
}

/**********************************************************************
  * @ 函数名  ： RobotInterfaceRequestTxEvent
  * @ 功能说明： 请求 TX 任务尽快发送事件型报文
  * @ 参数    ： tx_events: 事件位掩码
  * @ 返回值  ： 无
  ********************************************************************/
void RobotInterfaceRequestTxEvent(uint32_t tx_events) {
  if (s_robot_tx_task_handle == NULL) {
    return;
  }

  (void)xTaskNotify(s_robot_tx_task_handle, tx_events, eSetBits);
}

/**********************************************************************
  * @ 函数名  ： RobotSendChassisFeedback
  * @ 功能说明： 发送底盘运动状态反馈
  * @ 参数    ： vx_mps: X方向速度，单位: m/s, vy_mps: Y方向速度，单位: m/s, odom_x_mm: 里程计X坐标，单位: mm, odom_y_mm: 里程计Y坐标，单位: mm  * @ 返回值  ： true表示成功
  ********************************************************************/
bool RobotSendChassisFeedback(float vx_mps, float vy_mps, float odom_x_mm, float odom_y_mm) {
  if (!g_is_initialized) {
    return false;
  }

  chassisFeedback_t data;
  data.vx_mps = vx_mps;
  data.vy_mps = vy_mps;
  data.odom_x_mm = odom_x_mm;
  data.odom_y_mm = odom_y_mm;

  Comm_Send(DEVICE_MID, PID_CHASSIS_FEEDBACK, (uint8_t*)&data, sizeof(data));
  return true;
}

/**********************************************************************
  * @ 函数名  ： RobotSendMotorData
  * @ 功能说明： 发送电机控制指令/反馈
  * @ 参数    ： speed_radps: 电机速度，单位: rad/s, position_rad: 电机位置，单位: rad, torque_nm: 电机力矩，单位: Nm, motor_num: 电机编号  * @ 返回值  ： true表示成功
  ********************************************************************/
bool RobotSendMotorData(float speed_radps, float position_rad, float torque_nm, uint8_t motor_num) {
  if (!g_is_initialized) {
    return false;
  }

  motorData_t data;
  data.speed_radps = speed_radps;
  data.position_rad = position_rad;
  data.torque_nm = torque_nm;
  data.motor_num = motor_num;

  Comm_Send(DEVICE_MID, PID_MOTOR_DATA, (uint8_t*)&data, sizeof(data));
  return true;
}

/**********************************************************************
  * @ 函数名  ： RobotSendImuEuler
  * @ 功能说明： 发送IMU欧拉角原始数据（deg）
  * @ 参数    ： roll: 翻滚角，单位: deg, pitch: 俯仰角，单位: deg, yaw: 偏航角，单位: deg  * @ 返回值  ： true表示成功
  ********************************************************************/
bool RobotSendImuEuler(float roll, float pitch, float yaw) {
  if (!g_is_initialized) {
    return false;
  }

  imuEuler_t data;
  data.roll = roll;
  data.pitch = pitch;
  data.yaw = yaw;

  Comm_Send(DEVICE_MID, PID_IMU_EULER, (uint8_t*)&data, sizeof(data));
  return true;
}

/**********************************************************************
  * @ 函数名  ： RobotSendImuQuaternion
  * @ 功能说明： 发送IMU四元数数据
  * @ 参数    ： q0: 四元数w, q1: 四元数x, q2: 四元数y, q3: 四元数z  * @ 返回值  ： true表示成功
  ********************************************************************/
bool RobotSendImuQuaternion(float q0, float q1, float q2, float q3) {
  if (!g_is_initialized) {
    return false;
  }

  imuQuaternion_t data;
  data.q0 = q0;
  data.q1 = q1;
  data.q2 = q2;
  data.q3 = q3;

  Comm_Send(DEVICE_MID, PID_IMU_QUATERNION, (uint8_t*)&data, sizeof(data));
  return true;
}

/**********************************************************************
  * @ 函数名  ： RobotSendSystemStatus
  * @ 功能说明： 发送系统状态反馈/同步
  * @ 参数    ： control_plane_bytes: 固定长度控制面原始字节数组  * @ 返回值  ： true表示成功
  ********************************************************************/
bool RobotSendSystemStatus(const uint8_t *control_plane_bytes) {
  systemStatus_t data;

  if (!g_is_initialized) {
    return false;
  }
  memset(data.status_bytes, 0, sizeof(data.status_bytes));

  if (control_plane_bytes != NULL) {
    memcpy(data.status_bytes,
           control_plane_bytes,
           sizeof(data.status_bytes));
  }

  Comm_Send(DEVICE_MID, PID_SYSTEM_STATUS, (uint8_t*)&data, sizeof(data));
  return true;
}

/**********************************************************************
  * @ 函数名  ： RobotInterfaceTestTick
  * @ 功能说明： 测试模式下周期发送固定测试报文
  * @ 参数    ： 无
  * @ 返回值  ： 无
  ********************************************************************/
void RobotInterfaceTestTick(void) {
#if MCU_COMM_TEST_MODE
  static uint32_t s_last_tick = 0;
  static uint16_t s_counter = 0;
  uint32_t now = RobotInterfaceGetTickMs();

  if (!g_is_initialized) {
    return;
  }

  if ((uint32_t)(now - s_last_tick) < MCU_COMM_TEST_INTERVAL_MS) {
    return;
  }
  s_last_tick = now;
  s_counter++;

  RobotSendChassisFeedback(0.5f + 0.01f * (float)(s_counter % 20),
                           -0.2f,
                           (float)(s_counter * 10),
                           -(float)(s_counter * 5));
  RobotSendImuEuler(0.1f, 0.2f, 0.01f * (float)(s_counter % 314));
  {
    uint8_t status_bytes[SYSTEM_STATUS_NUM_BYTES] = {0};
    status_bytes[0] = (uint8_t)(s_counter & 0x03u);
    RobotSendSystemStatus(status_bytes);
  }
#endif
}

/* ============================================================================ */
/*                              回调函数默认实现（弱符号）                        */
/* ============================================================================ */

__attribute__((weak)) void ChassisCtrlCallback(void* data) {
  /* 默认实现为空，用户可覆盖此函数 */
  /* 数据已存储在 g_chassis_ctrl 中 */
  (void)data;

  /* USER CODE BEGIN ChassisCtrlCallback */

  /* USER CODE END ChassisCtrlCallback */
}

__attribute__((weak)) void MotorDataCallback(void* data) {
  /* 默认实现为空，用户可覆盖此函数 */
  /* 数据已存储在 g_motor_data 中 */
  const motorData_t* motor_data = (const motorData_t*)data;

  if (motor_data == NULL) {
    motor_data = &g_motor_data;
  }

  /* USER CODE BEGIN MotorDataCallback */

  /* USER CODE END MotorDataCallback */
}

__attribute__((weak)) void RobotSwitchCallback(void* data) {
  /* 默认实现为空，用户可覆盖此函数 */
  /* 数据已存储在 g_robot_switch 中 */
  const robotSwitch_t* robot_switch = (const robotSwitch_t*)data;

  if (robot_switch == NULL) {
    robot_switch = &g_robot_switch;
  }

  /* USER CODE BEGIN RobotSwitchCallback */

  /* USER CODE END RobotSwitchCallback */
}

__attribute__((weak)) void SystemCmdCallback(void* data) {
  /* 默认实现为空，用户可覆盖此函数 */
  /* 数据已存储在 g_system_cmd 中 */
  const systemCmd_t* cmd = (const systemCmd_t*)data;

  /* USER CODE BEGIN SystemCmdCallback */
#if defined(RSCF_C_PROJECT)
  uint8_t action_id = 0U;
  uint8_t action_cmd = 0U;
  uint8_t action_param = 0U;

  if (cmd == NULL) {
    cmd = &g_system_cmd;
  }

  if (cmd == NULL) {
    return;
  }

  action_id = RobotInterfaceGetBits(cmd->cmd_bytes, SYSTEM_CMD_ACTION_ID_OFFSET, SYSTEM_CMD_ACTION_ID_WIDTH);
  action_cmd = RobotInterfaceGetBits(cmd->cmd_bytes, SYSTEM_CMD_ACTION_CMD_OFFSET, SYSTEM_CMD_ACTION_CMD_WIDTH);
  action_param = RobotInterfaceGetBits(cmd->cmd_bytes, SYSTEM_CMD_ACTION_PARAM_OFFSET, SYSTEM_CMD_ACTION_PARAM_WIDTH);

  if (action_cmd != (uint8_t)SYSTEM_CMD_ACTION_CMD_START) {
    return;
  }

  if (action_id == (uint8_t)SYSTEM_CMD_ACTION_ID_ACQUIRE_KFS) {
    if (g_kfsTaskFlowState == (uint8_t)KFS_TASK_FLOW_STATE_IDLE) {
      if (KfsTaskTriggerStart() != 0U) {
        LOGINFO("[ri] kfs first start accepted");
      }
    } else if (g_kfsTaskFlowState == (uint8_t)KFS_TASK_FLOW_STATE_PICK_FIRST_KFS_DONE) {
      if (KfsTaskTriggerSecondStart() != 0U) {
        LOGINFO("[ri] kfs second start accepted");
      }
    }
    return;
  }

  if ((action_id == (uint8_t)SYSTEM_CMD_ACTION_ID_PLACE_KFS) &&
      (action_param == (uint8_t)CONTROL_PLANE_PLACE_KFS_GOAL_OPEN_SUCTION)) {
    if (KfsTaskTriggerVacuumPermit() != 0U) {
      LOGINFO("[ri] kfs vacuum permit accepted");
    }
    return;
  }
#else
  (void)cmd;
#endif

  /* USER CODE END SystemCmdCallback */
}

#if defined(RSCF_C_PROJECT)
static void PublishImuTick(void)
{
  static uint32_t s_last_imu_seq = 0U;
  BMI088Frame_t latest_frame = {0};

  if (BMI088TryGetLatestFrame(&latest_frame) == 0U) {
    return;
  }

  if (latest_frame.sample_seq == s_last_imu_seq) {
    return;
  }

  RobotSendImuEuler(latest_frame.euler_data.roll,
                    latest_frame.euler_data.pitch,
                    latest_frame.euler_data.yaw);
  s_last_imu_seq = latest_frame.sample_seq;
}
#endif

/**********************************************************************
  * @ 函数名  ： RobotInterfaceProcess
  * @ 功能说明： 主循环处理函数
  * @ 参数    ： 无
  * @ 返回值  ： 无
  ********************************************************************/
void RobotInterfaceProcess(void) {
  if (!g_is_initialized) {
    return;
  }

  RobotInterfaceProcessRx();
  RobotInterfaceProcessTxPeriodic();
}

/**********************************************************************
  * @ 函数名  ： RobotInterfaceProcessRx
  * @ 功能说明： 仅处理通信接收方向的数据解析与回调
  * @ 参数    ： 无
  * @ 返回值  ： 无
  ********************************************************************/
void RobotInterfaceProcessRx(void) {
  if (!g_is_initialized) {
    return;
  }

  Comm_ProcessRx();
}

/**********************************************************************
  * @ 函数名  ： RobotInterfaceProcessTxPeriodic
  * @ 功能说明： 周期发送底盘/状态等上行报文
  * @ 参数    ： 无
  * @ 返回值  ： 无
  ********************************************************************/
void RobotInterfaceProcessTxPeriodic(void) {
  if (!g_is_initialized) {
    return;
  }

  Comm_Batch_Begin();

#if defined(RSCF_C_PROJECT)
  PublishImuTick();
  MechanismMotorPublishTick();
  DualDMMotorCtrlPublishTick();
#elif defined(ONE_BOARD) || defined(CHASSIS_BOARD)
  ChassisCommPublishTick();
#endif

#if !defined(RSCF_C_PROJECT) && (defined(ONE_BOARD) || defined(GIMBAL_BOARD) || defined(CHASSIS_BOARD))
  RobotCmdCommPublishTick();
#endif

  Comm_Batch_End();

#if MCU_COMM_DEBUG_TRACE
  /* 调试验收阶段，周期发送全量MCU->PC包用于ROS2解析验证 */
  RobotDebugTraceTxTick();
#endif
}

/**********************************************************************
  * @ 函数名  ： RobotInterfaceProcessTxEvent
  * @ 功能说明： 处理事件型补发报文
  * @ 参数    ： tx_events: 事件位掩码
  * @ 返回值  ： 无
  ********************************************************************/
void RobotInterfaceProcessTxEvent(uint32_t tx_events) {
  if (!g_is_initialized) {
    return;
  }

  if ((tx_events & ROBOT_INTERFACE_TX_EVENT_SYSTEM_STATUS) != 0U) {
#if !defined(RSCF_C_PROJECT) && (defined(ONE_BOARD) || defined(GIMBAL_BOARD) || defined(CHASSIS_BOARD))
    RobotCmdCommPublishNow();
#endif
  }
}

/**********************************************************************
  * @ 函数名  ： RobotIsConnected
  * @ 功能说明： 获取通信连接状态
  * @ 参数    ： 无
  * @ 返回值  ： true表示已连接
  ********************************************************************/
bool RobotIsConnected(void) {
  if (!g_is_initialized) {
    return false;
  }
  return Comm_IsConnected();
}

bool RobotPeerCommIsOnline(void) {
  if (!g_is_initialized) {
    return false;
  }

  return (Comm_IsConnected() && Comm_HasRecentRx(RSCF_MCU_LINK_RX_TIMEOUT_MS));
}

bool RobotRxOverflowed(void) {
  if (!g_is_initialized) {
    return false;
  }
  return Comm_HasRxOverflow();
}

/******************************** 文件结束 ************************************/
