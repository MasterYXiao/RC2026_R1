/*******************************************************************************

                      版权所有 (C), 2025-2026, NCU_Roboteam

*******************************************************************************
  文 件 名: chassis.c
  版 本 号: V20260409.1
  作    者: Xuan
  生成日期: 2026-04-09
  功能描述: 底盘控制与里程计主入口
  补    充: 仅保留模式切换、坐标系解算、麦轮调用、里程计任务与通信更新

*******************************************************************************/

/********************************包含头文件************************************/
#include "chassis.h"
#include "chassis_mecanum_o.h"
#include "mechanism_motor.h"
#include "can.h"
#include "data_def.h"
#include "robot_interface.h"
#include "bsp_log.h"
#include "FreeRTOS.h"
#include "task.h"
#include <math.h>
#include <string.h>

/********************************全局变量**************************************/
chassis_parameter_struct chassis_parameter = {0};

/********************************文件内变量************************************/
static PID s_chassis_heading_pid = {0};
static uint8_t s_chassis_heading_pid_initialized = 0U;
static uint8_t s_chassis_imu_ready = 0U;
static uint8_t s_chassis_map_yaw_seeded = 0U;
static float s_chassis_map_yaw_origin_deg = 0.0f;
static ChassisBodyOdom_t s_chassis_body_odom = {0};
static ChassisMapOdom_t s_chassis_map_odom = {0};

/********************************内部函数**************************************/
/**********************************************************************
  * @brief   判断当前控制模式是否允许进入运动控制链路
  * @param   ctrl_mode: 当前底盘控制模式
  * @retval  允许返回 1，否则返回 0
  ********************************************************************/
static uint8_t chassis_ctrl_mode_allows_motion(ChassisCtrlMode_e ctrl_mode)
{
    return (ctrl_mode == CHASSIS_CTRL_MODE_MANUAL) || (ctrl_mode == CHASSIS_CTRL_MODE_CMD_VEL);
}

/**********************************************************************
  * @brief   清空当前底盘控制命令与轮组输出
  * @param   无
  * @retval  无
  ********************************************************************/
static void chassis_clear_command_and_output(void)
{
    uint8_t i = 0U;

    chassis_parameter.Target_speed = 0.0f;
    chassis_parameter.Chassis_Set.Linear_velocity = 0.0f;
    chassis_parameter.Chassis_Set.Linear_velocity_X = 0.0f;
    chassis_parameter.Chassis_Set.Linear_velocity_Y = 0.0f;
    chassis_parameter.Chassis_Set.Move_direction_rad = 0.0f;
    chassis_parameter.Chassis_Set.Angular_velocity = 0.0f;
    chassis_parameter.Chassis_Set.linear_x_mps = 0.0f;
    chassis_parameter.Chassis_Set.linear_y_mps = 0.0f;
    chassis_parameter.Chassis_Set.yaw_rate_degps = 0.0f;
    chassis_parameter.Chassis_Output.PID_Linear_velocity_X = 0.0f;
    chassis_parameter.Chassis_Output.PID_Linear_velocity_Y = 0.0f;
    chassis_parameter.Chassis_Output.PID_Angular_velocity = 0.0f;

    for (i = 0U; i < CHASSIS_WHEEL_COUNT; ++i)
    {
        chassis_parameter.Chassis_Output.wheel_rpm[i] = 0.0f;
        chassis_parameter.Wheel_Group[i].motor_output = 0;
    }
}

/**********************************************************************
  * @brief   写入底盘默认参数与默认控制状态
  * @param   无
  * @retval  无
  ********************************************************************/
static void chassis_apply_defaults(void)
{
    memset(&chassis_parameter, 0, sizeof(chassis_parameter));
    memset(&s_chassis_body_odom, 0, sizeof(s_chassis_body_odom));
    memset(&s_chassis_map_odom, 0, sizeof(s_chassis_map_odom));

    s_chassis_imu_ready = 0U;
    s_chassis_map_yaw_seeded = 0U;
    s_chassis_map_yaw_origin_deg = 0.0f;
    s_chassis_heading_pid_initialized = 0U;
    PID_reset(&s_chassis_heading_pid);

    chassis_parameter.ctrl_mode = CHASSIS_CTRL_MODE_CMD_VEL;
    chassis_parameter.Chassis_Set.velocity_frame = (uint8_t)CHASSIS_VELOCITY_FRAME_WORLD;
    chassis_parameter.Chassis_Set.heading_mode = (uint8_t)CONTROL_PLANE_HEADING_MODE_LOCK_ZERO;
    chassis_parameter.Chassis_Set.yaw_lock_enable = 1U;
    chassis_parameter.Chassis_Set.yaw_mode = CHASSIS_YAW_MODE_HOLD;
    chassis_parameter.Chassis_Set.feedback_flag = 1U;
    chassis_parameter.Chassis_Set.feedback_enable = 1U;

    ChassisMecanumOInit();
}

/**********************************************************************
  * @brief   将角度归一化到 (-180, 180] 区间
  * @param   angle_deg: 待归一化角度，单位为度
  * @retval  归一化后的角度，单位为度
  ********************************************************************/
static float chassis_normalize_angle_deg(float angle_deg)
{
    while (angle_deg > 180.0f)
    {
        angle_deg -= 360.0f;
    }
    while (angle_deg <= -180.0f)
    {
        angle_deg += 360.0f;
    }

    return angle_deg;
}

/**********************************************************************
  * @brief   选择与当前姿态最接近的等效目标航向角
  * @param   current_yaw_deg: 当前偏航角，单位为度
  * @param   target_yaw_deg: 目标偏航角，单位为度
  * @retval  最接近当前姿态的目标角，单位为度
  ********************************************************************/
static float chassis_select_nearest_heading_deg(float current_yaw_deg, float target_yaw_deg)
{
    float wrapped_target_deg = chassis_normalize_angle_deg(target_yaw_deg);
    float nearest_target_deg = wrapped_target_deg +
                               360.0f * roundf((current_yaw_deg - wrapped_target_deg) / 360.0f);
    float delta_deg = nearest_target_deg - current_yaw_deg;

    if (delta_deg > 180.0f)
    {
        nearest_target_deg -= 360.0f;
    }
    else if (delta_deg < -180.0f)
    {
        nearest_target_deg += 360.0f;
    }

    return nearest_target_deg;
}

/**********************************************************************
  * @brief   确保偏航保持环 PID 只初始化一次
  * @param   无
  * @retval  无
  ********************************************************************/
static void chassis_ensure_heading_pid_initialized(void)
{
    if (s_chassis_heading_pid_initialized != 0U)
    {
        return;
    }

    PID_parameter_setting(&s_chassis_heading_pid, YAW_KP, YAW_KI, YAW_KD, 1.0f, 1, MAX_YAW_RATE_DEG, 1, 0.01f, 1);
    s_chassis_heading_pid_initialized = 1U;
}

/**********************************************************************
  * @brief   按当前参考系把速度与方向指令分解到车体坐标系
  * @param   无
  * @retval  无
  * @note    世界系指令会使用当前航向角转换到车体坐标系
  ********************************************************************/
static void chassis_resolve_velocity_command(void)
{
    float speed_mps = chassis_parameter.Target_speed;
    float move_dir_rad = chassis_parameter.Chassis_Set.Move_direction_rad;
    float body_dir_rad = move_dir_rad;

    if (chassis_parameter.Chassis_Set.velocity_frame == (uint8_t)CHASSIS_VELOCITY_FRAME_WORLD)
    {
        body_dir_rad -= DEG_TO_RAD(chassis_parameter.IMU.yaw - s_chassis_map_yaw_origin_deg);
    }

    chassis_parameter.Chassis_Set.Linear_velocity = speed_mps;
    chassis_parameter.Chassis_Set.Linear_velocity_X = speed_mps * cosf(body_dir_rad);
    chassis_parameter.Chassis_Set.Linear_velocity_Y = speed_mps * sinf(body_dir_rad);
    chassis_parameter.Chassis_Set.linear_x_mps = chassis_parameter.Chassis_Set.Linear_velocity_X;
    chassis_parameter.Chassis_Set.linear_y_mps = chassis_parameter.Chassis_Set.Linear_velocity_Y;
    chassis_parameter.Chassis_Output.PID_Linear_velocity_X = chassis_parameter.Chassis_Set.Linear_velocity_X;
    chassis_parameter.Chassis_Output.PID_Linear_velocity_Y = chassis_parameter.Chassis_Set.Linear_velocity_Y;
}

/**********************************************************************
  * @brief   根据车头模式与偏航指令计算目标角速度
  * @param   无
  * @retval  输出角速度，单位为度每秒
  ********************************************************************/
static float chassis_resolve_yaw_output_degps(void)
{
    float yaw_rate_degps = CLAMP(chassis_parameter.Chassis_Set.Angular_velocity, -MAX_YAW_RATE_DEG, MAX_YAW_RATE_DEG);
    float current_yaw_deg = chassis_parameter.IMU.yaw;
    float target_yaw_deg = current_yaw_deg;
    uint8_t heading_mode = chassis_parameter.Chassis_Set.heading_mode;

    if ((yaw_rate_degps >= CHASSIS_YAW_RATE_EPS_DEG) || (yaw_rate_degps <= -CHASSIS_YAW_RATE_EPS_DEG))
    {
        chassis_parameter.Chassis_Set.yaw_mode = CHASSIS_YAW_MODE_SPIN;
        chassis_parameter.Chassis_Set.yaw_target = current_yaw_deg;
        chassis_parameter.Chassis_Set.angle = current_yaw_deg;
        chassis_parameter.Chassis_Set.operator_flag = CHASSIS_YAW_MODE_SPIN;
        chassis_parameter.Chassis_Set.yaw_rate_degps = yaw_rate_degps;
        chassis_parameter.Chassis_Output.PID_Angular_velocity = yaw_rate_degps;
        return yaw_rate_degps;
    }

    if ((chassis_parameter.Chassis_Set.yaw_lock_enable == 0U) ||
        (heading_mode == (uint8_t)CONTROL_PLANE_HEADING_MODE_DISABLED))
    {
        chassis_parameter.Chassis_Set.yaw_mode = CHASSIS_YAW_MODE_FREE;
        chassis_parameter.Chassis_Set.yaw_target = current_yaw_deg;
        chassis_parameter.Chassis_Set.angle = current_yaw_deg;
        chassis_parameter.Chassis_Set.operator_flag = CHASSIS_YAW_MODE_FREE;
        chassis_parameter.Chassis_Set.yaw_rate_degps = 0.0f;
        chassis_parameter.Chassis_Output.PID_Angular_velocity = 0.0f;
        return 0.0f;
    }

    /* 零点锁定和目标朝向模式都先求最近等效角，再进入偏航保持环。 */
    if (heading_mode == (uint8_t)CONTROL_PLANE_HEADING_MODE_LOCK_ZERO)
    {
        target_yaw_deg = chassis_select_nearest_heading_deg(current_yaw_deg, s_chassis_map_yaw_origin_deg);
    }
    else if ((heading_mode == (uint8_t)CONTROL_PLANE_HEADING_MODE_TARGET_HEADING) ||
             (heading_mode == (uint8_t)CONTROL_PLANE_HEADING_MODE_FOLLOW_TARGET))
    {
        target_yaw_deg = chassis_select_nearest_heading_deg(current_yaw_deg, chassis_parameter.Chassis_Set.Heading_angle);
    }

    chassis_ensure_heading_pid_initialized();
    chassis_parameter.Chassis_Set.yaw_mode = CHASSIS_YAW_MODE_HOLD;
    chassis_parameter.Chassis_Set.yaw_target = target_yaw_deg;
    chassis_parameter.Chassis_Set.angle = target_yaw_deg;
    chassis_parameter.Chassis_Set.operator_flag = CHASSIS_YAW_MODE_HOLD;
    chassis_parameter.Chassis_Set.yaw_rate_degps = PID_count(&s_chassis_heading_pid, current_yaw_deg, target_yaw_deg);
    chassis_parameter.Chassis_Output.PID_Angular_velocity = chassis_parameter.Chassis_Set.yaw_rate_degps;

    return chassis_parameter.Chassis_Set.yaw_rate_degps;
}

/**********************************************************************
  * @brief   使用车体里程计增量更新世界坐标系里程计
  * @param   body_odom: 车体坐标系里程计数据
  * @retval  无
  ********************************************************************/
static void chassis_update_map_odom(const ChassisBodyOdom_t* body_odom)
{
    float yaw_rad = 0.0f;
    float cos_yaw = 1.0f;
    float sin_yaw = 0.0f;

    if (body_odom == NULL)
    {
        return;
    }

    /* 首次获得有效 IMU 后，将当前朝向作为世界坐标系零点。 */
    if ((s_chassis_imu_ready != 0U) && (s_chassis_map_yaw_seeded == 0U))
    {
        s_chassis_map_yaw_origin_deg = chassis_parameter.IMU.yaw;
        s_chassis_map_yaw_seeded = 1U;
    }

    if (s_chassis_map_yaw_seeded != 0U)
    {
        yaw_rad = DEG_TO_RAD(chassis_parameter.IMU.yaw - s_chassis_map_yaw_origin_deg);
    }
    else
    {
        yaw_rad = s_chassis_map_odom.yaw_rad;
    }

    cos_yaw = arm_cos_f32(yaw_rad);
    sin_yaw = arm_sin_f32(yaw_rad);

    s_chassis_map_odom.x_m += body_odom->delta_x_m * cos_yaw - body_odom->delta_y_m * sin_yaw;
    s_chassis_map_odom.y_m += body_odom->delta_x_m * sin_yaw + body_odom->delta_y_m * cos_yaw;
    s_chassis_map_odom.yaw_rad = yaw_rad;
    s_chassis_map_odom.vx_mps = body_odom->vx_mps * cos_yaw - body_odom->vy_mps * sin_yaw;
    s_chassis_map_odom.vy_mps = body_odom->vx_mps * sin_yaw + body_odom->vy_mps * cos_yaw;
    s_chassis_map_odom.wz_radps = DEG_TO_RAD(chassis_parameter.IMU.GYRO_Z);
}

/**********************************************************************
  * @brief   将里程计结果回写到底盘公共参数结构体
  * @param   body_odom: 车体坐标系里程计数据
  * @retval  无
  ********************************************************************/
static void chassis_sync_odom_to_parameter(const ChassisBodyOdom_t* body_odom)
{
    if (body_odom == NULL)
    {
        return;
    }

    chassis_parameter.Chassis_Feedback.Linear_velocity_X = body_odom->vx_mps;
    chassis_parameter.Chassis_Feedback.Linear_velocity_Y = body_odom->vy_mps;
    chassis_parameter.Chassis_Feedback.Linear_velocity =
        sqrtf(body_odom->vx_mps * body_odom->vx_mps + body_odom->vy_mps * body_odom->vy_mps);
    chassis_parameter.Chassis_Feedback.Linear_position_X = body_odom->delta_x_m;
    chassis_parameter.Chassis_Feedback.Linear_position_Y = body_odom->delta_y_m;
    chassis_parameter.Chassis_Feedback.Linear_position =
        sqrtf(body_odom->delta_x_m * body_odom->delta_x_m + body_odom->delta_y_m * body_odom->delta_y_m);

    chassis_parameter.FK.Linear_velocity_X = s_chassis_map_odom.vx_mps;
    chassis_parameter.FK.Linear_velocity_Y = s_chassis_map_odom.vy_mps;
    chassis_parameter.FK.Linear_velocity =
        sqrtf(s_chassis_map_odom.vx_mps * s_chassis_map_odom.vx_mps + s_chassis_map_odom.vy_mps * s_chassis_map_odom.vy_mps);
    chassis_parameter.FK.Linear_position_X = s_chassis_map_odom.x_m;
    chassis_parameter.FK.Linear_position_Y = s_chassis_map_odom.y_m;
}

/********************************接口实现**************************************/
/**********************************************************************
  * @brief   更新底盘使用的 IMU 状态镜像
  * @param   无
  * @retval  无
  * @note    首帧保留原始偏航角，后续仅做跨 ±180 度展开
  ********************************************************************/
void ChassisUpdateImuStateLegacy(void)
{
    static uint8_t yaw_initialized = 0U;
    static float last_raw_yaw_deg = 0.0f;
    static float continuous_yaw_deg = 0.0f;
    SaberImuTopicData_t latest_frame = {0};

    if (SaberTryGetLatestTopicData(&latest_frame) == 0U)
    {
        if (g_saber_instance == NULL)
        {
            s_chassis_imu_ready = 0U;
            memset(&chassis_parameter.IMU, 0, sizeof(chassis_parameter.IMU));
        }
        return;
    }

    {
        float raw_yaw_deg = latest_frame.euler_data.yaw;
        float delta_yaw_deg = 0.0f;

        /* 同步惯导原始观测，供底盘控制与里程计使用。 */
        chassis_parameter.IMU.acc_x = latest_frame.kalman_acc_data.Xaxis_Data;
        chassis_parameter.IMU.acc_y = latest_frame.kalman_acc_data.Yaxis_Data;
        chassis_parameter.IMU.acc_z = latest_frame.kalman_acc_data.Zaxis_Data;
        chassis_parameter.IMU.GYRO_Z = latest_frame.kalman_gyro_data.Zaxis_Data;
        chassis_parameter.IMU.roll = latest_frame.euler_data.roll;
        chassis_parameter.IMU.pitch = latest_frame.euler_data.pitch;

        if (yaw_initialized == 0U)
        {
            /* 首帧直接采用原始姿态，避免上电后把世界系强行归零。 */
            last_raw_yaw_deg = raw_yaw_deg;
            continuous_yaw_deg = raw_yaw_deg;
            yaw_initialized = 1U;
        }
        else
        {
            /* 后续只处理跨越 ±180 度时的圈数展开。 */
            delta_yaw_deg = raw_yaw_deg - last_raw_yaw_deg;
            if (delta_yaw_deg > 180.0f)
            {
                delta_yaw_deg -= 360.0f;
            }
            else if (delta_yaw_deg < -180.0f)
            {
                delta_yaw_deg += 360.0f;
            }
            continuous_yaw_deg += delta_yaw_deg;
            last_raw_yaw_deg = raw_yaw_deg;
        }

        chassis_parameter.IMU.yaw = continuous_yaw_deg;
        s_chassis_imu_ready = 1U;
    }
}

/**********************************************************************
  * @brief   接收并解析底盘速度控制指令
  * @param   data: 底盘控制报文指针，可为空
  * @retval  无
  ********************************************************************/
void ChassisCtrlCallback(void* data)
{
    const chassisCtrl_t* ctrl = (const chassisCtrl_t*)data;
    float target_speed = 0.0f;
    float move_dir_rad = 0.0f;
    float yaw_rate_degps = 0.0f;
    float heading_deg = 0.0f;

    if (ctrl == NULL)
    {
        ctrl = &g_chassis_ctrl;
    }

    /* 协议层速度与角速度使用缩放整数，这里统一换算回物理量。 */
    target_speed = ((float)ctrl->speed_mps) * 0.001f;
    move_dir_rad = DEG_TO_RAD(((float)ctrl->direction_cdeg) * 0.01f);
    yaw_rate_degps = RAD_TO_DEG(((float)ctrl->yaw_rate_radps) * 0.001f);
    heading_deg = ((float)ctrl->heading_cdeg) * 0.01f;

    chassis_parameter.Target_speed = CLAMP(target_speed, 0.0f, MAX_LINEAR_VEL);
    chassis_parameter.Chassis_Set.Move_direction_rad = move_dir_rad;
    chassis_parameter.Chassis_Set.Angular_velocity = CLAMP(yaw_rate_degps, -MAX_YAW_RATE_DEG, MAX_YAW_RATE_DEG);
    chassis_parameter.Chassis_Set.Heading_angle = heading_deg;
    chassis_parameter.Chassis_Set.yaw_target = heading_deg;
    chassis_parameter.Chassis_Set.angle = heading_deg;
    chassis_parameter.Chassis_Set.feedback_flag = 1U;
    chassis_parameter.Chassis_Set.feedback_enable = 1U;
}

/**********************************************************************
  * @brief   处理机器人开关量并切换底盘参考系
  * @param   data: 机器人开关量报文指针，可为空
  * @retval  无
  ********************************************************************/
void RobotSwitchCallback(void* data)
{
    const robotSwitch_t* robot_switch = (const robotSwitch_t*)data;
    uint16_t switch_mask = 0U;

    if (robot_switch == NULL)
    {
        robot_switch = &g_robot_switch;
    }

    switch_mask = robot_switch->switch_mask;

    /* 开关量直接覆盖底盘当前速度参考系镜像。 */
    if ((switch_mask & CHASSIS_SWITCH_FRAME_BODY_MASK) != 0U)
    {
        chassis_parameter.Chassis_Set.velocity_frame = (uint8_t)CHASSIS_VELOCITY_FRAME_BODY;
    }
    else
    {
        chassis_parameter.Chassis_Set.velocity_frame = (uint8_t)CHASSIS_VELOCITY_FRAME_WORLD;
    }

    /* 状态切换后请求尽快补发一次状态回包。 */
    RobotInterfaceRequestTxEvent(ROBOT_INTERFACE_TX_EVENT_SYSTEM_STATUS);

    if ((switch_mask & CHASSIS_SWITCH_RESET_MASK) != 0U)
    {
        NVIC_SystemReset();
    }
}

/**********************************************************************
  * @brief   周期更新并发送底盘反馈数据
  * @param   无
  * @retval  无
  ********************************************************************/
void ChassisCommPublishTick(void)
{
    /* 上位机底盘反馈统一发送世界坐标系速度与位置。 */
    RobotSendChassisFeedback(chassis_parameter.FK.Linear_velocity_X,
                             chassis_parameter.FK.Linear_velocity_Y,
                             chassis_parameter.FK.Linear_position_X * 1000.0f,
                             chassis_parameter.FK.Linear_position_Y * 1000.0f);

    if (s_chassis_imu_ready != 0U)
    {
        RobotSendImuEuler(chassis_parameter.IMU.roll,
                          chassis_parameter.IMU.pitch,
                          chassis_parameter.IMU.yaw - s_chassis_map_yaw_origin_deg);
    }
}

/**********************************************************************
  * @brief   底盘里程计任务入口
  * @param   无
  * @retval  无
  * @note    固定周期采样电机与 IMU，并更新车体坐标系和世界坐标系里程计
  ********************************************************************/
void ChassisOdomTask(void)
{
    TickType_t lastWakeTime = xTaskGetTickCount();

    for (;;)
    {
        if (chassis_parameter.init_flag == 1U)
        {
            ChassisUpdateImuStateLegacy();
            ChassisMecanumOUpdateFeedback();
            ChassisMecanumOUpdateBodyOdom(&s_chassis_body_odom);
            chassis_update_map_odom(&s_chassis_body_odom);
            chassis_sync_odom_to_parameter(&s_chassis_body_odom);
        }

        vTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(CHASSIS_ODOM_TASK_PERIOD_MS));
    }
}

/**********************************************************************
  * @brief   查询是否存在任意在线底盘驱动电机
  * @param   无
  * @retval  存在在线电机返回 1，否则返回 0
  ********************************************************************/
uint8_t ChassisAnyMotorOnline(void)
{
#if defined(RSCF_C_PROJECT)
    return MechanismMotorAnyOnline();
#else
    return ChassisMecanumOAnyMotorOnline();
#endif
}

/**********************************************************************
  * @brief   查询当前底盘驱动电机是否全部在线
  * @param   无
  * @retval  全部在线返回 1，否则返回 0
  ********************************************************************/
uint8_t ChassisAllMotorsOnline(void)
{
#if defined(RSCF_C_PROJECT)
    return MechanismMotorAllOnline();
#else
    return ChassisMecanumOAllMotorsOnline();
#endif
}

/**********************************************************************
  * @brief   底盘主控制入口
  * @param   无
  * @retval  无
  * @note    固定周期完成初始化检查、模式切换、速度解算、偏航解算与轮速下发
  ********************************************************************/
void Chassis(void)
{
    float yaw_output_degps = 0.0f;

    if (chassis_parameter.init_flag == 0U)
    {
        chassis_apply_defaults();
#if defined(RSCF_C_PROJECT)
        MechanismMotorInit();
#else
        ChassisMecanumORegisterMotors(&hcan1);
#endif
        chassis_parameter.init_flag = 1U;
        LOGBOOTINFO("[CHASSIS]: init done");
        return;
    }

    ChassisUpdateImuStateLegacy();

    if (chassis_ctrl_mode_allows_motion(chassis_parameter.ctrl_mode) == 0U)
    {
        /* 非运动模式统一先清空输出，按模式决定是否彻底失能。 */
        chassis_clear_command_and_output();

        if (chassis_parameter.ctrl_mode == CHASSIS_CTRL_MODE_RELAX)
        {
            ChassisMecanumOStop();
            ChassisMecanumOSetEnable(0U);
            return;
        }

        ChassisMecanumOSetEnable(1U);
        ChassisMecanumOStop();
        return;
    }

    /* 运动模式下依次完成速度解算、偏航解算和轮速下发。 */
    ChassisMecanumOSetEnable(1U);
    chassis_resolve_velocity_command();
    yaw_output_degps = chassis_resolve_yaw_output_degps();
    ChassisMecanumOSetTarget(chassis_parameter.Chassis_Set.Linear_velocity_X,
                             chassis_parameter.Chassis_Set.Linear_velocity_Y,
                             yaw_output_degps);
}
