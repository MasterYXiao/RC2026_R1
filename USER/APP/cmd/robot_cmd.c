/*******************************************************************************

                      版权所有 (C), 2025-2026, NCU_Roboteam

*******************************************************************************
  文 件 名: robot_cmd.c
  版 本 号: V20260408.1
  作    者: Xuan
  生成日期: 2026-04-08
  功能描述: 控制面命令/状态业务挂接源文件
  补    充: 仅负责消费生成协议语义，并以最小非阻塞状态机实现当前三个动作

*******************************************************************************/

/********************************包含头文件************************************/
#include "robot_cmd.h"

#include <string.h>
#include "main.h"
#include "bsp_log.h"
#include "bsp_dwt.h"
#include "robot_def.h"
#include "robot_interface.h"
#include "IMU.h"

#if defined(ONE_BOARD) || defined(CHASSIS_BOARD)
#include "chassis.h"
#endif

/********************************文件内宏定义***********************************/
#ifndef ROBOT_CMD_TRACE_ENABLE
#define ROBOT_CMD_TRACE_ENABLE 1
#endif

#if ROBOT_CMD_TRACE_ENABLE
#define ROBOT_CMD_TRACE_INFO(format, ...) LOGINFO("[robot_cmd] " format, ##__VA_ARGS__)
#define ROBOT_CMD_TRACE_WARN(format, ...) LOGWARNING("[robot_cmd] " format, ##__VA_ARGS__)
#else
#define ROBOT_CMD_TRACE_INFO(format, ...)
#define ROBOT_CMD_TRACE_WARN(format, ...)
#endif

#define ROBOT_CMD_ACTION_STAGE_PERIOD_MS    250U
#define ROBOT_CMD_ACTION_CANCEL_DELAY_MS    100U

/********************************文件内类型定义*********************************/
typedef struct
{
    uint8_t inited;
    uint8_t ctrl_mode;
    uint8_t heading_mode;
    uint8_t velocity_frame;
    uint8_t action_active;
    uint8_t action_cancel_requested;
    uint8_t action_id;
    uint8_t action_ticket;
    uint8_t action_param;
    uint8_t action_phase;
    uint8_t step_state;
    uint8_t acquire_state;
    uint8_t place_state;
    uint8_t last_service_id;
    uint8_t last_service_ticket;
    uint8_t last_service_result;
    uint8_t last_service_valid;
    uint8_t last_action_id;
    uint8_t last_action_ticket;
    uint8_t last_action_cmd;
    uint8_t last_action_valid;
    uint32_t action_phase_tick;
} RobotCmdRuntime_s;

/********************************文件内变量************************************/
static RobotCmdRuntime_s s_robot_cmd = {
    .inited = 0U,
    .ctrl_mode = (uint8_t)CONTROL_PLANE_CHASSIS_CTRL_MODE_CMD_VEL,
    .heading_mode = (uint8_t)CONTROL_PLANE_HEADING_MODE_LOCK_ZERO,
    .velocity_frame = (uint8_t)CONTROL_PLANE_VELOCITY_FRAME_WORLD,
    .action_active = 0U,
    .action_cancel_requested = 0U,
    .action_id = (uint8_t)CONTROL_PLANE_ACTION_ID_NONE,
    .action_ticket = 0U,
    .action_param = 0U,
    .action_phase = 0U,
    .step_state = (uint8_t)CONTROL_PLANE_STEP_TRANSITION_TASK_STATE_IDLE,
    .acquire_state = (uint8_t)CONTROL_PLANE_ACQUIRE_KFS_TASK_STATE_IDLE,
    .place_state = (uint8_t)CONTROL_PLANE_PLACE_KFS_TASK_STATE_IDLE,
    .last_service_id = SYSTEM_CMD_SERVICE_ID_NONE,
    .last_service_ticket = 0U,
    .last_service_result = SYSTEM_STATUS_SERVICE_RESULT_NONE,
    .last_service_valid = 0U,
    .last_action_id = SYSTEM_CMD_ACTION_ID_NONE,
    .last_action_ticket = 0U,
    .last_action_cmd = SYSTEM_CMD_ACTION_CMD_START,
    .last_action_valid = 0U,
    .action_phase_tick = 0U,
};
static volatile uint32_t s_system_cmd_callback_count = 0U;
static volatile systemCmd_t s_last_system_cmd_snapshot;

/********************************前向声明**************************************/
static uint8_t RobotCmdGetBits(const uint8_t *bytes, uint16_t bit_offset, uint8_t bit_width);
static void RobotCmdSetBits(uint8_t *bytes, uint16_t bit_offset, uint8_t bit_width, uint8_t value);
static uint32_t RobotCmdGetTickMs(void);
static void RobotCmdEnsureStatusStorage(void);
static void RobotCmdSetStatusField(uint16_t bit_offset, uint8_t bit_width, uint8_t value);
static void RobotCmdSetServiceReply(uint8_t service_id, uint8_t service_result, uint8_t service_ticket);
static void RobotCmdSetActionReply(uint8_t action_id,
                                   uint8_t action_state,
                                   uint8_t action_ticket,
                                   uint8_t action_result,
                                   uint8_t action_progress);
static void RobotCmdResetServiceReply(void);
static void RobotCmdResetActionReply(void);
static void RobotCmdRefreshAllStatus(void);
static void RobotCmdRequestStatusTx(void);
static void RobotCmdRefreshBaseStatus(void);
static void RobotCmdRefreshMotionStatus(void);
static void RobotCmdApplyCtrlMode(uint8_t ctrl_mode);
static void RobotCmdApplyHeadingMode(uint8_t heading_mode);
static void RobotCmdApplyVelocityFrame(uint8_t velocity_frame);
static uint8_t RobotCmdValidateServiceArg(uint8_t service_id, uint8_t service_arg);
static uint8_t RobotCmdValidateActionParam(uint8_t action_id, uint8_t action_param);
static void RobotCmdHandleServiceCommand(const systemCmd_t *cmd);
static void RobotCmdHandleActionCommand(const systemCmd_t *cmd);
static void RobotCmdStartAction(uint8_t action_id, uint8_t action_ticket, uint8_t action_param);
static void RobotCmdCancelAction(uint8_t action_id, uint8_t action_ticket);
static void RobotCmdUpdateActionReply(uint8_t action_state, uint8_t action_result, uint8_t action_progress);
static void RobotCmdFinalizeAction(uint8_t action_state, uint8_t action_result, uint8_t action_progress);
static void RobotCmdRecordServiceReply(uint8_t service_id, uint8_t service_ticket, uint8_t service_result);
static uint8_t RobotCmdIsDuplicateService(uint8_t service_id, uint8_t service_ticket);
static void RobotCmdRecordActionCommand(uint8_t action_id, uint8_t action_ticket, uint8_t action_cmd);
static uint8_t RobotCmdIsDuplicateAction(uint8_t action_id, uint8_t action_ticket, uint8_t action_cmd);
static void RobotCmdStepStepTransition(uint32_t now_tick);
static void RobotCmdStepAcquireKfs(uint32_t now_tick);
static void RobotCmdStepPlaceKfs(uint32_t now_tick);

/********************************自定义函数************************************/
/**********************************************************************
  * @brief   从控制面原始字节中提取指定 bit 字段
  * @param   bytes: 原始字节数组
  * @param   bit_offset: 起始 bit 偏移
  * @param   bit_width: 字段宽度
  * @retval  字段值
  ********************************************************************/
static uint8_t RobotCmdGetBits(const uint8_t *bytes, uint16_t bit_offset, uint8_t bit_width)
{
    uint8_t value = 0U;
    uint8_t index = 0U;

    if ((bytes == NULL) || (bit_width == 0U))
    {
        return 0U;
    }

    /* 逐位提取字段值 */
    for (index = 0U; index < bit_width; ++index)
    {
        uint16_t absolute_bit = (uint16_t)(bit_offset + index);
        uint8_t byte_index = (uint8_t)(absolute_bit / 8U);
        uint8_t inner_bit = (uint8_t)(absolute_bit % 8U);
        uint8_t bit_value = (uint8_t)((bytes[byte_index] >> inner_bit) & 0x01U);
        value = (uint8_t)(value | (uint8_t)(bit_value << index));
    }

    return value;
}

/**********************************************************************
  * @brief   获取毫秒级时间戳
  * @param   无
  * @retval  当前时间线毫秒值
  ********************************************************************/
static uint32_t RobotCmdGetTickMs(void)
{
    return (uint32_t)DWT_GetTimeline_ms();
}

/**********************************************************************
  * @brief   向控制面原始字节写入指定 bit 字段
  * @param   bytes: 原始字节数组
  * @param   bit_offset: 起始 bit 偏移
  * @param   bit_width: 字段宽度
  * @param   value: 待写入值
  * @retval  无
  ********************************************************************/
static void RobotCmdSetBits(uint8_t *bytes, uint16_t bit_offset, uint8_t bit_width, uint8_t value)
{
    uint8_t index = 0U;

    if ((bytes == NULL) || (bit_width == 0U))
    {
        return;
    }

    /* 逐位写入字段值 */
    for (index = 0U; index < bit_width; ++index)
    {
        uint16_t absolute_bit = (uint16_t)(bit_offset + index);
        uint8_t byte_index = (uint8_t)(absolute_bit / 8U);
        uint8_t inner_bit = (uint8_t)(absolute_bit % 8U);
        uint8_t bit_mask = (uint8_t)(0x01U << inner_bit);

        if (((value >> index) & 0x01U) != 0U)
        {
            bytes[byte_index] = (uint8_t)(bytes[byte_index] | bit_mask);
        }
        else
        {
            bytes[byte_index] = (uint8_t)(bytes[byte_index] & (uint8_t)(~bit_mask));
        }
    }
}

/**********************************************************************
  * @brief   确保 SYSTEM_STATUS 存储对象已链接
  * @param   无
  * @retval  无
  * @note    当前通过引用全局对象保证链接保留
  ********************************************************************/
static void RobotCmdEnsureStatusStorage(void)
{
    (void)g_system_status;
}

/**********************************************************************
  * @brief   向 SYSTEM_STATUS 指定位域写入值
  * @param   bit_offset: 起始 bit 偏移
  * @param   bit_width: 字段宽度
  * @param   value: 待写入值
  * @retval  无
  ********************************************************************/
static void RobotCmdSetStatusField(uint16_t bit_offset, uint8_t bit_width, uint8_t value)
{
    /* 确保状态对象已就绪后再写入位域 */
    RobotCmdEnsureStatusStorage();
    /* 按协议位偏移写入 SYSTEM_STATUS 对应字段 */
    RobotCmdSetBits(g_system_status.status_bytes, bit_offset, bit_width, value);
}

/**********************************************************************
  * @brief   写入 service 回包三元组
  * @param   service_id: 服务标识
  * @param   service_result: 服务结果
  * @param   service_ticket: 服务票据
  * @retval  无
  * @note    写入后会请求 TX 任务尽快补发状态
  ********************************************************************/
static void RobotCmdSetServiceReply(uint8_t service_id, uint8_t service_result, uint8_t service_ticket)
{
    /* 回填 service_id 位域 */
    RobotCmdSetStatusField(SYSTEM_STATUS_SERVICE_ID_OFFSET, SYSTEM_STATUS_SERVICE_ID_WIDTH, service_id);
    /* 回填 service_result 位域 */
    RobotCmdSetStatusField(SYSTEM_STATUS_SERVICE_RESULT_OFFSET, SYSTEM_STATUS_SERVICE_RESULT_WIDTH, service_result);
    /* 回填 service_ticket 位域 */
    RobotCmdSetStatusField(SYSTEM_STATUS_SERVICE_TICKET_OFFSET, SYSTEM_STATUS_SERVICE_TICKET_WIDTH, service_ticket);
    /* 请求 TX 任务尽快补发状态 */
    RobotCmdRequestStatusTx();
}

/**********************************************************************
  * @brief   写入 action 回包五元组
  * @param   action_id: 动作标识
  * @param   action_state: 动作状态
  * @param   action_ticket: 动作票据
  * @param   action_result: 动作结果
  * @param   action_progress: 动作阶段码
  * @retval  无
  ********************************************************************/
static void RobotCmdSetActionReply(uint8_t action_id,
                                   uint8_t action_state,
                                   uint8_t action_ticket,
                                   uint8_t action_result,
                                   uint8_t action_progress)
{
    /* 回填 action_id 位域 */
    RobotCmdSetStatusField(SYSTEM_STATUS_ACTION_ID_OFFSET, SYSTEM_STATUS_ACTION_ID_WIDTH, action_id);
    /* 回填 action_state 位域 */
    RobotCmdSetStatusField(SYSTEM_STATUS_ACTION_STATE_OFFSET, SYSTEM_STATUS_ACTION_STATE_WIDTH, action_state);
    /* 回填 action_ticket 位域 */
    RobotCmdSetStatusField(SYSTEM_STATUS_ACTION_TICKET_OFFSET, SYSTEM_STATUS_ACTION_TICKET_WIDTH, action_ticket);
    /* 回填 action_result 位域 */
    RobotCmdSetStatusField(SYSTEM_STATUS_ACTION_RESULT_OFFSET, SYSTEM_STATUS_ACTION_RESULT_WIDTH, action_result);
    /* 回填 action_progress 位域 */
    RobotCmdSetStatusField(SYSTEM_STATUS_ACTION_PROGRESS_OFFSET, SYSTEM_STATUS_ACTION_PROGRESS_WIDTH, action_progress);
    /* 请求状态同步以将 action 状态发送给通信层 */
    RobotCmdRequestStatusTx();
}

/**********************************************************************
  * @brief   清空 service 回包字段
  * @param   无
  * @retval  无
  ********************************************************************/
static void RobotCmdResetServiceReply(void)
{
    RobotCmdSetServiceReply(SYSTEM_STATUS_SERVICE_ID_NONE,
                            SYSTEM_STATUS_SERVICE_RESULT_NONE,
                            0U);
}

/**********************************************************************
  * @brief   清空 action 回包字段
  * @param   无
  * @retval  无
  ********************************************************************/
static void RobotCmdResetActionReply(void)
{
    RobotCmdSetActionReply(SYSTEM_STATUS_ACTION_ID_NONE,
                           SYSTEM_STATUS_ACTION_STATE_IDLE,
                           0U,
                           SYSTEM_STATUS_ACTION_RESULT_NONE,
                           0U);
}

/**********************************************************************
  * @brief   刷新全部控制面状态
  * @param   无
  * @retval  无
  * @note    当前会依次刷新基础健康状态与底盘运动语义
  ********************************************************************/
static void RobotCmdRefreshAllStatus(void)
{
    RobotCmdRefreshBaseStatus();
    RobotCmdRefreshMotionStatus();
}

/**********************************************************************
  * @brief   请求 TX 任务尽快补发一次 SYSTEM_STATUS
  * @param   无
  * @retval  无
  ********************************************************************/
static void RobotCmdRequestStatusTx(void)
{
    RobotInterfaceRequestTxEvent(ROBOT_INTERFACE_TX_EVENT_SYSTEM_STATUS);
}

/**********************************************************************
  * @brief   刷新基础健康状态位
  * @param   无
  * @retval  无
  ********************************************************************/
static void RobotCmdRefreshBaseStatus(void)
{
    uint8_t odom_ok = 1U;
    uint8_t imu_state = (uint8_t)SYSTEM_STATUS_IMU_STATE_DISABLED;

    /* 同步初始化完成标志位 */
    RobotCmdSetStatusField(SYSTEM_STATUS_INIT_DONE_OFFSET,
                           SYSTEM_STATUS_INIT_DONE_WIDTH,
                           (s_robot_cmd.inited != 0U) ? 1U : 0U);

#if defined(ONE_BOARD) || defined(CHASSIS_BOARD)
    odom_ok = (ChassisAnyMotorOnline() != 0U) ? 1U : 0U;
#endif
    RobotCmdSetStatusField(SYSTEM_STATUS_ODOM_OK_OFFSET,
                           SYSTEM_STATUS_ODOM_OK_WIDTH,
                           odom_ok);
    RobotCmdSetStatusField(SYSTEM_STATUS_TASK_ALL_OK_OFFSET,
                           SYSTEM_STATUS_TASK_ALL_OK_WIDTH,
                           1U);
    RobotCmdSetStatusField(SYSTEM_STATUS_PEER_MCU_COMM_OK_OFFSET,
                           SYSTEM_STATUS_PEER_MCU_COMM_OK_WIDTH,
                           RobotPeerCommIsOnline() ? 1U : 0U);

    if (g_saber_instance != NULL)
    {
        imu_state = (uint8_t)SYSTEM_STATUS_IMU_STATE_OK;
    }

    RobotCmdSetStatusField(SYSTEM_STATUS_IMU_STATE_OFFSET,
                           SYSTEM_STATUS_IMU_STATE_WIDTH,
                           imu_state);
}

/**********************************************************************
  * @brief   刷新底盘运动语义状态位
  * @param   无
  * @retval  无
  ********************************************************************/
static void RobotCmdRefreshMotionStatus(void)
{
    uint8_t ctrl_mode = s_robot_cmd.ctrl_mode;
    uint8_t heading_mode = s_robot_cmd.heading_mode;
    uint8_t velocity_frame = s_robot_cmd.velocity_frame;

#if defined(ONE_BOARD) || defined(CHASSIS_BOARD)
    ctrl_mode = (uint8_t)chassis_parameter.ctrl_mode;
    heading_mode = chassis_parameter.Chassis_Set.heading_mode;
    velocity_frame = chassis_parameter.Chassis_Set.velocity_frame;
#endif

    /* 同步控制模式到状态回包 */
    RobotCmdSetStatusField(SYSTEM_STATUS_CTRL_MODE_OFFSET,
                           SYSTEM_STATUS_CTRL_MODE_WIDTH,
                           ctrl_mode);
    /* 同步车头模式到状态回包 */
    RobotCmdSetStatusField(SYSTEM_STATUS_HEADING_MODE_OFFSET,
                           SYSTEM_STATUS_HEADING_MODE_WIDTH,
                           heading_mode);
    /* 同步速度参考系到状态回包 */
    RobotCmdSetStatusField(SYSTEM_STATUS_VELOCITY_FRAME_OFFSET,
                           SYSTEM_STATUS_VELOCITY_FRAME_WIDTH,
                           velocity_frame);
}

/**********************************************************************
  * @brief   应用底盘控制模式
  * @param   ctrl_mode: 目标控制模式
  * @retval  无
  ********************************************************************/
static void RobotCmdApplyCtrlMode(uint8_t ctrl_mode)
{
    /* 更新本地控制模式镜像 */
    s_robot_cmd.ctrl_mode = ctrl_mode;
#if defined(ONE_BOARD) || defined(CHASSIS_BOARD)
    /* 下发到底盘参数，完成模式切换 */
    chassis_parameter.ctrl_mode = (ChassisCtrlMode_e)ctrl_mode;
#endif
    /* 同步模式切换结果到状态位域 */
    RobotCmdSetStatusField(SYSTEM_STATUS_CTRL_MODE_OFFSET, SYSTEM_STATUS_CTRL_MODE_WIDTH, ctrl_mode);
}

/**********************************************************************
  * @brief   应用车头控制模式
  * @param   heading_mode: 目标车头模式
  * @retval  无
  ********************************************************************/
static void RobotCmdApplyHeadingMode(uint8_t heading_mode)
{
    /* 更新本地车头模式镜像 */
    s_robot_cmd.heading_mode = heading_mode;

#if defined(ONE_BOARD) || defined(CHASSIS_BOARD)
    chassis_parameter.Chassis_Set.heading_mode = heading_mode;
    /* 根据模式开关 yaw 锁定 */
    if (heading_mode == (uint8_t)CONTROL_PLANE_HEADING_MODE_DISABLED)
    {
        chassis_parameter.Chassis_Set.yaw_lock_enable = 0U;
    }
    else
    {
        chassis_parameter.Chassis_Set.yaw_lock_enable = 1U;
    }

    /* 针对不同车头模式执行附加切换动作 */
    if (heading_mode == (uint8_t)CONTROL_PLANE_HEADING_MODE_LOCK_ZERO)
    {
        chassis_parameter.Chassis_Set.yaw_target = 0.0f;
        chassis_parameter.Chassis_Set.angle = 0.0f;
    }
    else if (heading_mode == (uint8_t)CONTROL_PLANE_HEADING_MODE_FOLLOW_TARGET)
    {
        /* 跟随目标时强制切到车体坐标速度参考系 */
        RobotCmdApplyVelocityFrame((uint8_t)CONTROL_PLANE_VELOCITY_FRAME_BODY);
    }
#endif

    /* 同步车头模式位域 */
    RobotCmdSetStatusField(SYSTEM_STATUS_HEADING_MODE_OFFSET,
                           SYSTEM_STATUS_HEADING_MODE_WIDTH,
                           heading_mode);
    /* 车头模式可能联动速度参考系，需一并回填 */
    RobotCmdSetStatusField(SYSTEM_STATUS_VELOCITY_FRAME_OFFSET,
                           SYSTEM_STATUS_VELOCITY_FRAME_WIDTH,
                           s_robot_cmd.velocity_frame);
}

/**********************************************************************
  * @brief   应用速度参考系
  * @param   velocity_frame: 目标速度参考系
  * @retval  无
  ********************************************************************/
static void RobotCmdApplyVelocityFrame(uint8_t velocity_frame)
{
    /* 更新本地速度参考系镜像 */
    s_robot_cmd.velocity_frame = velocity_frame;
#if defined(ONE_BOARD) || defined(CHASSIS_BOARD)
    /* 下发到底盘参数，完成参考系切换 */
    chassis_parameter.Chassis_Set.velocity_frame = velocity_frame;
#endif
    /* 同步速度参考系位域 */
    RobotCmdSetStatusField(SYSTEM_STATUS_VELOCITY_FRAME_OFFSET,
                           SYSTEM_STATUS_VELOCITY_FRAME_WIDTH,
                           velocity_frame);
}

/**********************************************************************
  * @brief   校验 service 参数是否合法
  * @param   service_id: 服务标识
  * @param   service_arg: 服务参数
  * @retval  1-合法，0-非法
  ********************************************************************/
static uint8_t RobotCmdValidateServiceArg(uint8_t service_id, uint8_t service_arg)
{
    /* 根据 service 类型执行处理 */
    switch (service_id)
    {
    case SYSTEM_CMD_SERVICE_ID_SET_CTRL_MODE:
        return (service_arg <= (uint8_t)CONTROL_PLANE_CHASSIS_CTRL_MODE_BRAKE_STOP) ? 1U : 0U;

    case SYSTEM_CMD_SERVICE_ID_SET_HEADING_MODE:
        return (service_arg <= (uint8_t)CONTROL_PLANE_HEADING_MODE_FOLLOW_TARGET) ? 1U : 0U;

    case SYSTEM_CMD_SERVICE_ID_SET_VELOCITY_FRAME:
        return (service_arg <= (uint8_t)CONTROL_PLANE_VELOCITY_FRAME_BODY) ? 1U : 0U;

    default:
        return 0U;
    }
}

/**********************************************************************
  * @brief   校验 action 参数是否合法
  * @param   action_id: 动作标识
  * @param   action_param: 动作参数
  * @retval  1-合法，0-非法
  ********************************************************************/
static uint8_t RobotCmdValidateActionParam(uint8_t action_id, uint8_t action_param)
{
    switch (action_id)
    {
    case SYSTEM_CMD_ACTION_ID_STEP_TRANSITION:
        return (action_param <= (uint8_t)CONTROL_PLANE_STEP_TRANSITION_GOAL_DOWN_STEP) ? 1U : 0U;

    case SYSTEM_CMD_ACTION_ID_ACQUIRE_KFS:
        return (action_param <= (uint8_t)CONTROL_PLANE_ACQUIRE_KFS_GOAL_PLUS_40CM) ? 1U : 0U;

    case SYSTEM_CMD_ACTION_ID_PLACE_KFS:
        return (action_param <= (uint8_t)CONTROL_PLANE_PLACE_KFS_GOAL_LIFT_KFS) ? 1U : 0U;

    default:
        return 0U;
    }
}

/**********************************************************************
  * @brief   处理一帧 service 命令
  * @param   cmd: 控制面命令结构体指针
  * @retval  无
  * @note    内部负责去重、参数校验、执行与回包
  ********************************************************************/
static void RobotCmdHandleServiceCommand(const systemCmd_t *cmd)
{
    uint8_t service_id = 0U;
    uint8_t service_arg = 0U;
    uint8_t service_ticket = 0U;
    uint8_t service_result = SYSTEM_STATUS_SERVICE_RESULT_NONE;

    if (cmd == NULL)
    {
        return;
    }

    /* 从命令位域中解包 service 事务三元组 */
    service_id = RobotCmdGetBits(cmd->cmd_bytes, SYSTEM_CMD_SERVICE_ID_OFFSET, SYSTEM_CMD_SERVICE_ID_WIDTH);
    service_arg = RobotCmdGetBits(cmd->cmd_bytes, SYSTEM_CMD_SERVICE_ARG_OFFSET, SYSTEM_CMD_SERVICE_ARG_WIDTH);
    service_ticket = RobotCmdGetBits(cmd->cmd_bytes, SYSTEM_CMD_SERVICE_TICKET_OFFSET, SYSTEM_CMD_SERVICE_TICKET_WIDTH);

    /* service_id 为空表示本帧无 service 事务 */
    if (service_id == SYSTEM_CMD_SERVICE_ID_NONE)
    {
        return;
    }

    /* 检测 service 是否重复请求 */
    if (RobotCmdIsDuplicateService(service_id, service_ticket) != 0U)
    {
        RobotCmdSetServiceReply(service_id, s_robot_cmd.last_service_result, service_ticket);
        ROBOT_CMD_TRACE_INFO("service 重发命中 id=%u ticket=%u", service_id, service_ticket);
        return;
    }

    /* 校验服务参数是否合法 */
    if (RobotCmdValidateServiceArg(service_id, service_arg) == 0U)
    {
        RobotCmdSetServiceReply(service_id, SYSTEM_STATUS_SERVICE_RESULT_REJECT, service_ticket);
        RobotCmdRecordServiceReply(service_id, service_ticket, SYSTEM_STATUS_SERVICE_RESULT_REJECT);
        ROBOT_CMD_TRACE_WARN("service 参数非法 id=%u arg=%u", service_id, service_arg);
        return;
    }

    switch (service_id)
    {
    case SYSTEM_CMD_SERVICE_ID_SET_CTRL_MODE:
        /* 模式切换：更新底盘控制模式 */
        RobotCmdApplyCtrlMode(service_arg);
        service_result = SYSTEM_STATUS_SERVICE_RESULT_OK;
        ROBOT_CMD_TRACE_INFO("处理 SET_CTRL_MODE=%u", service_arg);
        break;

    case SYSTEM_CMD_SERVICE_ID_SET_HEADING_MODE:
        /* 模式切换：更新车头控制模式 */
        RobotCmdApplyHeadingMode(service_arg);
        service_result = SYSTEM_STATUS_SERVICE_RESULT_OK;
        ROBOT_CMD_TRACE_INFO("处理 SET_HEADING_MODE=%u", service_arg);
        break;

    case SYSTEM_CMD_SERVICE_ID_SET_VELOCITY_FRAME:
        /* 模式切换：更新速度参考系 */
        RobotCmdApplyVelocityFrame(service_arg);
        service_result = SYSTEM_STATUS_SERVICE_RESULT_OK;
        ROBOT_CMD_TRACE_INFO("处理 SET_VELOCITY_FRAME=%u", service_arg);
        break;

    default:
        service_result = SYSTEM_STATUS_SERVICE_RESULT_ERROR;
        ROBOT_CMD_TRACE_WARN("收到未知 service_id=%u", service_id);
        break;
    }

    /* 刷新 service 回包并记录本次结果，用于后续去重回放 */
    RobotCmdSetServiceReply(service_id, service_result, service_ticket);
    RobotCmdRecordServiceReply(service_id, service_ticket, service_result);
}

/**********************************************************************
  * @brief   更新当前活跃 action 的状态回包
  * @param   action_state: 动作状态
  * @param   action_result: 动作结果
  * @param   action_progress: 动作阶段码
  * @retval  无
  ********************************************************************/
static void RobotCmdUpdateActionReply(uint8_t action_state, uint8_t action_result, uint8_t action_progress)
{
    /* 使用当前活跃 action 的 id/ticket 刷新回包 */
    RobotCmdSetActionReply(s_robot_cmd.action_id,
                           action_state,
                           s_robot_cmd.action_ticket,
                           action_result,
                           action_progress);
}

/**********************************************************************
  * @brief   结束当前 action 并清理运行时状态
  * @param   action_state: 终态状态值
  * @param   action_result: 终态结果值
  * @param   action_progress: 终态阶段码
  * @retval  无
  ********************************************************************/
static void RobotCmdFinalizeAction(uint8_t action_state, uint8_t action_result, uint8_t action_progress)
{
    /* 先发布终态回包，再清理本地运行时 */
    RobotCmdUpdateActionReply(action_state, action_result, action_progress);
    s_robot_cmd.action_active = 0U;
    s_robot_cmd.action_cancel_requested = 0U;
    s_robot_cmd.action_id = (uint8_t)CONTROL_PLANE_ACTION_ID_NONE;
    s_robot_cmd.action_ticket = 0U;
    s_robot_cmd.action_param = 0U;
    s_robot_cmd.action_phase = 0U;
}

/**********************************************************************
  * @brief   记录最近一次 service 回包
  * @param   service_id: 服务标识
  * @param   service_ticket: 服务票据
  * @param   service_result: 服务结果
  * @retval  无
  ********************************************************************/
static void RobotCmdRecordServiceReply(uint8_t service_id, uint8_t service_ticket, uint8_t service_result)
{
    s_robot_cmd.last_service_id = service_id;
    s_robot_cmd.last_service_ticket = service_ticket;
    s_robot_cmd.last_service_result = service_result;
    s_robot_cmd.last_service_valid = 1U;
}

/**********************************************************************
  * @brief   判断 service 是否为重复请求
  * @param   service_id: 服务标识
  * @param   service_ticket: 服务票据
  * @retval  1-重复，0-非重复
  ********************************************************************/
static uint8_t RobotCmdIsDuplicateService(uint8_t service_id, uint8_t service_ticket)
{
    if (s_robot_cmd.last_service_valid == 0U)
    {
        return 0U;
    }

    /* 通过 service_id + ticket 判定是否重发 */
    return ((s_robot_cmd.last_service_id == service_id) &&
            (s_robot_cmd.last_service_ticket == service_ticket)) ? 1U : 0U;
}

/**********************************************************************
  * @brief   记录最近一次 action 命令
  * @param   action_id: 动作标识
  * @param   action_ticket: 动作票据
  * @param   action_cmd: 动作命令
  * @retval  无
  ********************************************************************/
static void RobotCmdRecordActionCommand(uint8_t action_id, uint8_t action_ticket, uint8_t action_cmd)
{
    s_robot_cmd.last_action_id = action_id;
    s_robot_cmd.last_action_ticket = action_ticket;
    s_robot_cmd.last_action_cmd = action_cmd;
    s_robot_cmd.last_action_valid = 1U;
}

/**********************************************************************
  * @brief   判断 action 是否为重复命令
  * @param   action_id: 动作标识
  * @param   action_ticket: 动作票据
  * @param   action_cmd: 动作命令
  * @retval  1-重复，0-非重复
  ********************************************************************/
static uint8_t RobotCmdIsDuplicateAction(uint8_t action_id, uint8_t action_ticket, uint8_t action_cmd)
{
    if (s_robot_cmd.last_action_valid == 0U)
    {
        return 0U;
    }

    /* 通过 action_id + ticket + cmd 三元组判定是否重发 */
    return ((s_robot_cmd.last_action_id == action_id) &&
            (s_robot_cmd.last_action_ticket == action_ticket) &&
            (s_robot_cmd.last_action_cmd == action_cmd)) ? 1U : 0U;
}

/**********************************************************************
  * @brief   启动一个新的 action 事务
  * @param   action_id: 动作标识
  * @param   action_ticket: 动作票据
  * @param   action_param: 动作参数
  * @retval  无
  ********************************************************************/
static void RobotCmdStartAction(uint8_t action_id, uint8_t action_ticket, uint8_t action_param)
{
    /* 启动前先校验 action 参数范围 */
    if (RobotCmdValidateActionParam(action_id, action_param) == 0U)
    {
        RobotCmdSetActionReply(action_id,
                               SYSTEM_STATUS_ACTION_STATE_REJECTED,
                               action_ticket,
                               SYSTEM_STATUS_ACTION_RESULT_FAIL,
                               0U);
        ROBOT_CMD_TRACE_WARN("action 参数非法 id=%u param=%u", action_id, action_param);
        return;
    }

    /* 建立新的 action 上下文并重置阶段状态 */
    s_robot_cmd.action_active = 1U;
    s_robot_cmd.action_cancel_requested = 0U;
    s_robot_cmd.action_id = action_id;
    s_robot_cmd.action_ticket = action_ticket;
    s_robot_cmd.action_param = action_param;
    s_robot_cmd.action_phase = 0U;
    s_robot_cmd.action_phase_tick = RobotCmdGetTickMs();
    s_robot_cmd.step_state = (uint8_t)CONTROL_PLANE_STEP_TRANSITION_TASK_STATE_IDLE;
    s_robot_cmd.acquire_state = (uint8_t)CONTROL_PLANE_ACQUIRE_KFS_TASK_STATE_IDLE;
    s_robot_cmd.place_state = (uint8_t)CONTROL_PLANE_PLACE_KFS_TASK_STATE_IDLE;

    /* 回包置为已受理，等待状态机后续推进 */
    RobotCmdUpdateActionReply(SYSTEM_STATUS_ACTION_STATE_ACCEPTED,
                              SYSTEM_STATUS_ACTION_RESULT_NONE,
                              0U);
    ROBOT_CMD_TRACE_INFO("启动 action id=%u ticket=%u param=%u", action_id, action_ticket, action_param);
}

/**********************************************************************
  * @brief   请求取消当前 action
  * @param   action_id: 动作标识
  * @param   action_ticket: 动作票据
  * @retval  无
  ********************************************************************/
static void RobotCmdCancelAction(uint8_t action_id, uint8_t action_ticket)
{
    /* 仅允许取消当前活跃且 ticket 匹配的 action */
    if ((s_robot_cmd.action_active == 0U) ||
        (s_robot_cmd.action_id != action_id) ||
        (s_robot_cmd.action_ticket != action_ticket))
    {
        RobotCmdSetActionReply(action_id,
                               SYSTEM_STATUS_ACTION_STATE_REJECTED,
                               action_ticket,
                               SYSTEM_STATUS_ACTION_RESULT_FAIL,
                               0U);
        ROBOT_CMD_TRACE_WARN("取消 action 被拒绝 id=%u ticket=%u", action_id, action_ticket);
        return;
    }

    /* 标记取消请求并保留当前进度用于 CANCELING 回包 */
    s_robot_cmd.action_cancel_requested = 1U;
    s_robot_cmd.action_phase_tick = RobotCmdGetTickMs();
    RobotCmdUpdateActionReply(SYSTEM_STATUS_ACTION_STATE_CANCELING,
                              SYSTEM_STATUS_ACTION_RESULT_NONE,
                              RobotCmdGetBits(g_system_status.status_bytes,
                                              SYSTEM_STATUS_ACTION_PROGRESS_OFFSET,
                                              SYSTEM_STATUS_ACTION_PROGRESS_WIDTH));
}

/**********************************************************************
  * @brief   处理一帧 action 命令
  * @param   cmd: 控制面命令结构体指针
  * @retval  无
  * @note    内部负责 start/cancel/query 三类命令分发
  ********************************************************************/
static void RobotCmdHandleActionCommand(const systemCmd_t *cmd)
{
    uint8_t action_id = 0U;
    uint8_t action_cmd = 0U;
    uint8_t action_ticket = 0U;
    uint8_t action_param = 0U;

    if (cmd == NULL)
    {
        return;
    }

    /* 从命令位域中解包 action 四元组 */
    action_id = RobotCmdGetBits(cmd->cmd_bytes, SYSTEM_CMD_ACTION_ID_OFFSET, SYSTEM_CMD_ACTION_ID_WIDTH);
    action_cmd = RobotCmdGetBits(cmd->cmd_bytes, SYSTEM_CMD_ACTION_CMD_OFFSET, SYSTEM_CMD_ACTION_CMD_WIDTH);
    action_ticket = RobotCmdGetBits(cmd->cmd_bytes, SYSTEM_CMD_ACTION_TICKET_OFFSET, SYSTEM_CMD_ACTION_TICKET_WIDTH);
    action_param = RobotCmdGetBits(cmd->cmd_bytes, SYSTEM_CMD_ACTION_PARAM_OFFSET, SYSTEM_CMD_ACTION_PARAM_WIDTH);

    /* action_id 为空表示本帧无 action 事务 */
    if (action_id == SYSTEM_CMD_ACTION_ID_NONE)
    {
        return;
    }

    /* 去重命中后直接返回，避免重复推进状态机 */
    if (RobotCmdIsDuplicateAction(action_id, action_ticket, action_cmd) != 0U)
    {
        ROBOT_CMD_TRACE_INFO("action 重发命中 id=%u ticket=%u cmd=%u", action_id, action_ticket, action_cmd);
        return;
    }

    /* 按 action_cmd 分发到 start/cancel/query 流程 */
    switch (action_cmd)
    {
    case SYSTEM_CMD_ACTION_CMD_START:
        if (s_robot_cmd.action_active != 0U)
        {
            /* 已存在活跃事务时拒绝新启动请求 */
            RobotCmdSetActionReply(action_id,
                                   SYSTEM_STATUS_ACTION_STATE_REJECTED,
                                   action_ticket,
                                   SYSTEM_STATUS_ACTION_RESULT_FAIL,
                                   0U);
            RobotCmdRecordActionCommand(action_id, action_ticket, action_cmd);
            ROBOT_CMD_TRACE_WARN("action start 被拒绝，当前已有活跃 action");
            return;
        }
        /* 启动 action 并记录去重键 */
        RobotCmdStartAction(action_id, action_ticket, action_param);
        RobotCmdRecordActionCommand(action_id, action_ticket, action_cmd);
        break;

    case SYSTEM_CMD_ACTION_CMD_CANCEL:
        /* 执行取消流程并记录去重键 */
        RobotCmdCancelAction(action_id, action_ticket);
        RobotCmdRecordActionCommand(action_id, action_ticket, action_cmd);
        break;

    case SYSTEM_CMD_ACTION_CMD_QUERY:
        /* 查询需命中当前活跃事务，否则返回拒绝 */
        if ((s_robot_cmd.action_active == 0U) ||
            (s_robot_cmd.action_id != action_id) ||
            (s_robot_cmd.action_ticket != action_ticket))
        {
            RobotCmdSetActionReply(action_id,
                                   SYSTEM_STATUS_ACTION_STATE_REJECTED,
                                   action_ticket,
                                   SYSTEM_STATUS_ACTION_RESULT_FAIL,
                                   0U);
            ROBOT_CMD_TRACE_WARN("action query 无匹配事务 id=%u ticket=%u", action_id, action_ticket);
        }
        RobotCmdRecordActionCommand(action_id, action_ticket, action_cmd);
        break;

    default:
        /* 未知动作命令统一按拒绝处理 */
        RobotCmdSetActionReply(action_id,
                               SYSTEM_STATUS_ACTION_STATE_REJECTED,
                               action_ticket,
                               SYSTEM_STATUS_ACTION_RESULT_FAIL,
                               0U);
        RobotCmdRecordActionCommand(action_id, action_ticket, action_cmd);
        ROBOT_CMD_TRACE_WARN("未知 action_cmd=%u", action_cmd);
        break;
    }
}

/**********************************************************************
  * @brief   推进一步台阶动作状态机
  * @param   now_tick: 当前毫秒时间
  * @retval  无
  ********************************************************************/
static void RobotCmdStepStepTransition(uint32_t now_tick)
{
    /* 取消请求：等待延迟后终止行动 */
    if (s_robot_cmd.action_cancel_requested != 0U)
    {
        if ((uint32_t)(now_tick - s_robot_cmd.action_phase_tick) >= ROBOT_CMD_ACTION_CANCEL_DELAY_MS)
        {
            RobotCmdFinalizeAction(SYSTEM_STATUS_ACTION_STATE_CANCELED,
                                   SYSTEM_STATUS_ACTION_RESULT_OK,
                                   s_robot_cmd.step_state);
        }
        return;
    }

    /* 限制阶段推进频率 */
    if ((uint32_t)(now_tick - s_robot_cmd.action_phase_tick) < ROBOT_CMD_ACTION_STAGE_PERIOD_MS)
    {
        return;
    }

    s_robot_cmd.action_phase_tick = now_tick;

    /* 根据当前阶段更新 step 状态 */
    switch (s_robot_cmd.action_phase)
    {
    case 0U:
        /* 第一阶段：按目标更新上/下台阶进行态并上报 RUNNING */
        s_robot_cmd.step_state = (s_robot_cmd.action_param == (uint8_t)CONTROL_PLANE_STEP_TRANSITION_GOAL_UP_STEP) ?
                                 (uint8_t)CONTROL_PLANE_STEP_TRANSITION_TASK_STATE_UP_STEP :
                                 (uint8_t)CONTROL_PLANE_STEP_TRANSITION_TASK_STATE_DOWN_STEP;
        RobotCmdUpdateActionReply(SYSTEM_STATUS_ACTION_STATE_RUNNING,
                                  SYSTEM_STATUS_ACTION_RESULT_NONE,
                                  s_robot_cmd.step_state);
        s_robot_cmd.action_phase = 1U;
        break;

    case 1U:
        /* 第二阶段：进入完成态并结束事务 */
        s_robot_cmd.step_state = (s_robot_cmd.action_param == (uint8_t)CONTROL_PLANE_STEP_TRANSITION_GOAL_UP_STEP) ?
                                 (uint8_t)CONTROL_PLANE_STEP_TRANSITION_TASK_STATE_UP_STEP_DONE :
                                 (uint8_t)CONTROL_PLANE_STEP_TRANSITION_TASK_STATE_DOWN_STEP_DONE;
        RobotCmdFinalizeAction(SYSTEM_STATUS_ACTION_STATE_SUCCEEDED,
                               SYSTEM_STATUS_ACTION_RESULT_OK,
                               s_robot_cmd.step_state);
        break;

    default:
        RobotCmdFinalizeAction(SYSTEM_STATUS_ACTION_STATE_ABORTED,
                               SYSTEM_STATUS_ACTION_RESULT_FAIL,
                               0U);
        break;
    }
}

/**********************************************************************
  * @brief   推进一步取 KFS 动作状态机
  * @param   now_tick: 当前毫秒时间
  * @retval  无
  ********************************************************************/
static void RobotCmdStepAcquireKfs(uint32_t now_tick)
{
    /* 取消请求：取消抓取任务并退出 */
    if (s_robot_cmd.action_cancel_requested != 0U)
    {
        if ((uint32_t)(now_tick - s_robot_cmd.action_phase_tick) >= ROBOT_CMD_ACTION_CANCEL_DELAY_MS)
        {
            s_robot_cmd.acquire_state = (uint8_t)CONTROL_PLANE_ACQUIRE_KFS_TASK_STATE_TASK_FAIL;
            RobotCmdFinalizeAction(SYSTEM_STATUS_ACTION_STATE_CANCELED,
                                   SYSTEM_STATUS_ACTION_RESULT_OK,
                                   s_robot_cmd.acquire_state);
        }
        return;
    }

    /* 控制状态推进节奏 */
    if ((uint32_t)(now_tick - s_robot_cmd.action_phase_tick) < ROBOT_CMD_ACTION_STAGE_PERIOD_MS)
    {
        return;
    }

    s_robot_cmd.action_phase_tick = now_tick;

    /* 推进抓取状态机阶段 */
    switch (s_robot_cmd.action_phase)
    {
    case 0U:
        /* 阶段0：任务已启动 */
        s_robot_cmd.acquire_state = (uint8_t)CONTROL_PLANE_ACQUIRE_KFS_TASK_STATE_STARTED;
        RobotCmdUpdateActionReply(SYSTEM_STATUS_ACTION_STATE_RUNNING, SYSTEM_STATUS_ACTION_RESULT_NONE, s_robot_cmd.acquire_state);
        s_robot_cmd.action_phase = 1U;
        break;

    case 1U:
        /* 阶段1：靠近目标 */
        s_robot_cmd.acquire_state = (uint8_t)CONTROL_PLANE_ACQUIRE_KFS_TASK_STATE_APPROACHING;
        RobotCmdUpdateActionReply(SYSTEM_STATUS_ACTION_STATE_RUNNING, SYSTEM_STATUS_ACTION_RESULT_NONE, s_robot_cmd.acquire_state);
        s_robot_cmd.action_phase = 2U;
        break;

    case 2U:
        /* 阶段2：执行抓取 */
        s_robot_cmd.acquire_state = (uint8_t)CONTROL_PLANE_ACQUIRE_KFS_TASK_STATE_ACQUIRING;
        RobotCmdUpdateActionReply(SYSTEM_STATUS_ACTION_STATE_RUNNING, SYSTEM_STATUS_ACTION_RESULT_NONE, s_robot_cmd.acquire_state);
        s_robot_cmd.action_phase = 3U;
        break;

    case 3U:
        /* 阶段3：抓取成功 */
        s_robot_cmd.acquire_state = (uint8_t)CONTROL_PLANE_ACQUIRE_KFS_TASK_STATE_ACQUIRE_SUCCESS;
        RobotCmdUpdateActionReply(SYSTEM_STATUS_ACTION_STATE_RUNNING, SYSTEM_STATUS_ACTION_RESULT_NONE, s_robot_cmd.acquire_state);
        s_robot_cmd.action_phase = 4U;
        break;

    case 4U:
        /* 阶段4：进入放置流程 */
        s_robot_cmd.acquire_state = (uint8_t)CONTROL_PLANE_ACQUIRE_KFS_TASK_STATE_PLACING;
        RobotCmdUpdateActionReply(SYSTEM_STATUS_ACTION_STATE_RUNNING, SYSTEM_STATUS_ACTION_RESULT_NONE, s_robot_cmd.acquire_state);
        s_robot_cmd.action_phase = 5U;
        break;

    case 5U:
        /* 阶段5：放置完成 */
        s_robot_cmd.acquire_state = (uint8_t)CONTROL_PLANE_ACQUIRE_KFS_TASK_STATE_PLACE_SUCCESS;
        RobotCmdUpdateActionReply(SYSTEM_STATUS_ACTION_STATE_RUNNING, SYSTEM_STATUS_ACTION_RESULT_NONE, s_robot_cmd.acquire_state);
        s_robot_cmd.action_phase = 6U;
        break;

    case 6U:
        /* 阶段6：任务整体完成，置成功终态 */
        s_robot_cmd.acquire_state = (uint8_t)CONTROL_PLANE_ACQUIRE_KFS_TASK_STATE_TASK_DONE;
        RobotCmdFinalizeAction(SYSTEM_STATUS_ACTION_STATE_SUCCEEDED,
                               SYSTEM_STATUS_ACTION_RESULT_OK,
                               s_robot_cmd.acquire_state);
        break;

    default:
        s_robot_cmd.acquire_state = (uint8_t)CONTROL_PLANE_ACQUIRE_KFS_TASK_STATE_TASK_FAIL;
        RobotCmdFinalizeAction(SYSTEM_STATUS_ACTION_STATE_ABORTED,
                               SYSTEM_STATUS_ACTION_RESULT_FAIL,
                               0U);
        break;
    }
}

/**********************************************************************
  * @brief   推进一步放置 KFS 动作状态机
  * @param   now_tick: 当前毫秒时间
  * @retval  无
  ********************************************************************/
static void RobotCmdStepPlaceKfs(uint32_t now_tick)
{
    /* 取消请求：先终止放置动作 */
    if (s_robot_cmd.action_cancel_requested != 0U)
    {
        if ((uint32_t)(now_tick - s_robot_cmd.action_phase_tick) >= ROBOT_CMD_ACTION_CANCEL_DELAY_MS)
        {
            RobotCmdFinalizeAction(SYSTEM_STATUS_ACTION_STATE_CANCELED,
                                   SYSTEM_STATUS_ACTION_RESULT_OK,
                                   s_robot_cmd.place_state);
        }
        return;
    }

    /* 控制放置阶段周期 */
    if ((uint32_t)(now_tick - s_robot_cmd.action_phase_tick) < ROBOT_CMD_ACTION_STAGE_PERIOD_MS)
    {
        return;
    }

    s_robot_cmd.action_phase_tick = now_tick;

    /* 根据放置目标推进阶段 */
    switch (s_robot_cmd.action_param)
    {
    case CONTROL_PLANE_PLACE_KFS_GOAL_PICK_KFS:
        /* PICK_KFS 目标需两阶段推进：抓取中 -> 抓取成功 */
        if (s_robot_cmd.action_phase == 0U)
        {
            s_robot_cmd.place_state = (uint8_t)CONTROL_PLANE_PLACE_KFS_TASK_STATE_PICKING_KFS;
            RobotCmdUpdateActionReply(SYSTEM_STATUS_ACTION_STATE_RUNNING, SYSTEM_STATUS_ACTION_RESULT_NONE, s_robot_cmd.place_state);
            s_robot_cmd.action_phase = 1U;
        }
        else
        {
            s_robot_cmd.place_state = (uint8_t)CONTROL_PLANE_PLACE_KFS_TASK_STATE_ACQUIRE_SUCCESS;
            RobotCmdFinalizeAction(SYSTEM_STATUS_ACTION_STATE_SUCCEEDED,
                                   SYSTEM_STATUS_ACTION_RESULT_OK,
                                   s_robot_cmd.place_state);
        }
        break;

    case CONTROL_PLANE_PLACE_KFS_GOAL_OPEN_SUCTION:
        /* OPEN_SUCTION 目标为单阶段即时完成 */
        s_robot_cmd.place_state = (uint8_t)CONTROL_PLANE_PLACE_KFS_TASK_STATE_OPEN_SUCTION;
        RobotCmdFinalizeAction(SYSTEM_STATUS_ACTION_STATE_SUCCEEDED,
                               SYSTEM_STATUS_ACTION_RESULT_OK,
                               s_robot_cmd.place_state);
        break;

    case CONTROL_PLANE_PLACE_KFS_GOAL_CLOSE_SUCTION:
        /* CLOSE_SUCTION 目标为单阶段即时完成 */
        s_robot_cmd.place_state = (uint8_t)CONTROL_PLANE_PLACE_KFS_TASK_STATE_CLOSE_SUCTION;
        RobotCmdFinalizeAction(SYSTEM_STATUS_ACTION_STATE_SUCCEEDED,
                               SYSTEM_STATUS_ACTION_RESULT_OK,
                               s_robot_cmd.place_state);
        break;

    case CONTROL_PLANE_PLACE_KFS_GOAL_LIFT_KFS:
        /* LIFT_KFS 目标需两阶段推进：放置中 -> 放置成功 */
        if (s_robot_cmd.action_phase == 0U)
        {
            s_robot_cmd.place_state = (uint8_t)CONTROL_PLANE_PLACE_KFS_TASK_STATE_PLACING;
            RobotCmdUpdateActionReply(SYSTEM_STATUS_ACTION_STATE_RUNNING, SYSTEM_STATUS_ACTION_RESULT_NONE, s_robot_cmd.place_state);
            s_robot_cmd.action_phase = 1U;
        }
        else
        {
            s_robot_cmd.place_state = (uint8_t)CONTROL_PLANE_PLACE_KFS_TASK_STATE_PLACE_SUCCESS;
            RobotCmdFinalizeAction(SYSTEM_STATUS_ACTION_STATE_SUCCEEDED,
                                   SYSTEM_STATUS_ACTION_RESULT_OK,
                                   s_robot_cmd.place_state);
        }
        break;

    default:
        s_robot_cmd.place_state = (uint8_t)CONTROL_PLANE_PLACE_KFS_TASK_STATE_PLACE_FAIL;
        RobotCmdFinalizeAction(SYSTEM_STATUS_ACTION_STATE_ABORTED,
                               SYSTEM_STATUS_ACTION_RESULT_FAIL,
                               0U);
        break;
    }
}

/**********************************************************************
  * @brief   初始化控制面业务运行时
  * @param   无
  * @retval  无
  ********************************************************************/
void RobotCmdInit(void)
{
    /* 清零运行时并重建默认镜像值 */
    memset(&s_robot_cmd, 0, sizeof(s_robot_cmd));
    s_robot_cmd.inited = 1U;
    s_robot_cmd.ctrl_mode = (uint8_t)CONTROL_PLANE_CHASSIS_CTRL_MODE_CMD_VEL;
    s_robot_cmd.heading_mode = (uint8_t)CONTROL_PLANE_HEADING_MODE_LOCK_ZERO;
    s_robot_cmd.velocity_frame = (uint8_t)CONTROL_PLANE_VELOCITY_FRAME_WORLD;
    s_robot_cmd.step_state = (uint8_t)CONTROL_PLANE_STEP_TRANSITION_TASK_STATE_IDLE;
    s_robot_cmd.acquire_state = (uint8_t)CONTROL_PLANE_ACQUIRE_KFS_TASK_STATE_IDLE;
    s_robot_cmd.place_state = (uint8_t)CONTROL_PLANE_PLACE_KFS_TASK_STATE_IDLE;
    s_robot_cmd.last_service_id = SYSTEM_CMD_SERVICE_ID_NONE;
    s_robot_cmd.last_service_ticket = 0U;
    s_robot_cmd.last_service_result = SYSTEM_STATUS_SERVICE_RESULT_NONE;
    s_robot_cmd.last_service_valid = 0U;
    s_robot_cmd.last_action_id = SYSTEM_CMD_ACTION_ID_NONE;
    s_robot_cmd.last_action_ticket = 0U;
    s_robot_cmd.last_action_cmd = SYSTEM_CMD_ACTION_CMD_START;
    s_robot_cmd.last_action_valid = 0U;

    /* 清零公共状态字节，避免旧回包残留 */
    memset(&g_system_status, 0, sizeof(g_system_status));

    /* 初始化回包字段与基础状态位 */
    RobotCmdResetServiceReply();
    RobotCmdResetActionReply();
    RobotCmdRefreshAllStatus();
    /* 应用默认模式，确保底盘参数与状态位一致 */
    RobotCmdApplyCtrlMode((uint8_t)CONTROL_PLANE_CHASSIS_CTRL_MODE_CMD_VEL);
    RobotCmdApplyVelocityFrame((uint8_t)CONTROL_PLANE_VELOCITY_FRAME_WORLD);
    RobotCmdApplyHeadingMode((uint8_t)CONTROL_PLANE_HEADING_MODE_LOCK_ZERO);

    ROBOT_CMD_TRACE_INFO("控制面业务挂接初始化完成");
}

/**********************************************************************
  * @brief   在机器人核心任务中推进控制面状态机
  * @param   无
  * @retval  无
  * @note    本函数为非阻塞执行，每次调用最多推进一个阶段
  ********************************************************************/
void RobotCmdTask(void)
{
    uint32_t now_tick = 0U;

    if (s_robot_cmd.inited == 0U)
    {
        return;
    }

    /* 每轮先刷新健康/运动状态，保证周期发布数据新鲜 */
    RobotCmdRefreshAllStatus();

    /* 无活跃 action 时不推进动作状态机 */
    if (s_robot_cmd.action_active == 0U)
    {
        return;
    }

    now_tick = RobotCmdGetTickMs();

    /* 按当前 action_id 分发状态机推进函数 */
    switch (s_robot_cmd.action_id)
    {
    case SYSTEM_CMD_ACTION_ID_STEP_TRANSITION:
        RobotCmdStepStepTransition(now_tick);
        break;

    case SYSTEM_CMD_ACTION_ID_ACQUIRE_KFS:
        RobotCmdStepAcquireKfs(now_tick);
        break;

    case SYSTEM_CMD_ACTION_ID_PLACE_KFS:
        RobotCmdStepPlaceKfs(now_tick);
        break;

    default:
        RobotCmdFinalizeAction(SYSTEM_STATUS_ACTION_STATE_ABORTED,
                               SYSTEM_STATUS_ACTION_RESULT_FAIL,
                               0U);
        ROBOT_CMD_TRACE_WARN("未知 action_id=%u，已终止", s_robot_cmd.action_id);
        break;
    }
}

/**********************************************************************
  * @brief   由 TX 任务周期发送当前 SYSTEM_STATUS
  * @param   无
  * @retval  无
  ********************************************************************/
void RobotCmdCommPublishTick(void)
{
    if (s_robot_cmd.inited == 0U)
    {
        return;
    }

    /* 发送前刷新状态镜像，确保周期回包反映最新状态 */
    RobotCmdRefreshAllStatus();
    /* 直接发布当前 SYSTEM_STATUS 原始字节 */
    RobotSendSystemStatus(g_system_status.status_bytes);
}

/**********************************************************************
  * @brief   由 TX 任务事件补发当前 SYSTEM_STATUS
  * @param   无
  * @retval  无
  ********************************************************************/
void RobotCmdCommPublishNow(void)
{
    if (s_robot_cmd.inited == 0U)
    {
        return;
    }

    /* 事件补发前同样刷新状态镜像 */
    RobotCmdRefreshAllStatus();
    /* 立即发布当前 SYSTEM_STATUS 原始字节 */
    RobotSendSystemStatus(g_system_status.status_bytes);
}

/**********************************************************************
  * @brief   SYSTEM_CMD 强符号回调实现
  * @param   data: 命令结构体指针
  * @retval  无
  * @note    仅改状态并请求 TX 补发，不直接发包
  ********************************************************************/
void SystemCmdCallback(void *data)
{
    const systemCmd_t *cmd = (const systemCmd_t *)data;

    /* 外部未传入数据时回退到全局命令镜像 */
    if (cmd == NULL)
    {
        cmd = &g_system_cmd;
    }

    if (cmd == NULL)
    {
        return;
    }

    /* 记录回调触发次数与最近命令快照，便于联调追踪 */
    s_system_cmd_callback_count++;
    memcpy((void *)&s_last_system_cmd_snapshot, cmd, sizeof(systemCmd_t));

    /* 支持懒初始化，防止先收命令后初始化 */
    if (s_robot_cmd.inited == 0U)
    {
        RobotCmdInit();
    }

    /* 先处理 service，再处理 action，最后请求一次统一补发 */
    RobotCmdHandleServiceCommand(cmd);
    RobotCmdHandleActionCommand(cmd);
    RobotCmdRequestStatusTx();
}
