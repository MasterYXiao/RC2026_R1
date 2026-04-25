/*******************************************************************************

                      版权所有 (C), 2025-2026, NCU_Roboteam

*******************************************************************************
  文 件 名: chassis_mecanum_o.c
  版 本 号: V20260409.1
  作    者: Xuan
  生成日期: 2026-04-09
  功能描述: O 型麦轮底盘实现
  补    充: 包含 3508 电机初始化、反馈采样、正逆运动学与车体里程计

*******************************************************************************/

/********************************包含头文件************************************/
#include "chassis_mecanum_o.h"
#include "../../Modules/algorithm/unit_convert.h"
#include <limits.h>
#include <math.h>
#include <string.h>

/********************************宏定义**************************************/
#ifndef CHASSIS_DJI_HUB_CTRL_FREQ
#define CHASSIS_DJI_HUB_CTRL_FREQ MOTOR_FREQ_500HZ
#endif

/********************************文件内变量************************************/
static DJIMotorInstance* s_chassis_m3508_motor[CHASSIS_WHEEL_COUNT] = {0};
static uint8_t s_chassis_mecanum_motor_registered = 0U;
static uint8_t s_chassis_mecanum_odom_seeded = 0U;
static float s_last_odom_m[CHASSIS_WHEEL_COUNT] = {0.0f};

static const int8_t s_chassis_mecanum_direction[CHASSIS_WHEEL_COUNT] = {
    CHASSIS_WHEEL_DIR_FL,
    CHASSIS_WHEEL_DIR_FR,
    CHASSIS_WHEEL_DIR_RL,
    CHASSIS_WHEEL_DIR_RR,
};

/********************************内部函数**************************************/
/**********************************************************************
  * @brief   将轮速目标限幅到 int16 可表示范围
  * @param   rpm: 轮速目标，单位为转每分钟
  * @retval  限幅后的整型轮速目标
  ********************************************************************/
static int16_t chassis_mecanum_o_clamp_rpm_to_i16(float rpm)
{
    if (rpm > (float)INT16_MAX)
    {
        return INT16_MAX;
    }

    if (rpm < (float)INT16_MIN)
    {
        return INT16_MIN;
    }

    return (int16_t)rpm;
}

/**********************************************************************
  * @brief   计算 M3508 速度环参数的量纲缩放系数
  * @param   无
  * @retval  速度环增益缩放系数
  ********************************************************************/
static float chassis_m3508_legacy_speed_pid_gain_scale(void)
{
    return DJIMotorGetDefaultCurMaPerRaw(M3508) * DJIMotorGetDefaultRatio(M3508) * RAD_TO_DEG(1.0f);
}

/**********************************************************************
  * @brief   根据轮组方向生成电机正反转配置
  * @param   direction_inv: 轮组方向符号
  * @retval  对应的电机正反转配置
  ********************************************************************/
static Motor_Reverse_Flag_e chassis_mecanum_o_reverse_flag(int direction_inv)
{
    return (direction_inv < 0) ? MOTOR_DIRECTION_REVERSE : MOTOR_DIRECTION_NORMAL;
}

/**********************************************************************
  * @brief   写入 M3508 驱动电机默认 PID 参数
  * @param   cfg: 电机初始化配置指针
  * @retval  无
  ********************************************************************/
static void chassis_mecanum_o_apply_m3508_pid(Motor_Init_Config_s* cfg)
{
    const float speed_pid_gain_scale = chassis_m3508_legacy_speed_pid_gain_scale();

    if (cfg == NULL)
    {
        return;
    }

    cfg->controller_param_init_config.speed_PID.Kp = 1.8f * speed_pid_gain_scale;
    cfg->controller_param_init_config.speed_PID.Kd = 0.0f * speed_pid_gain_scale;
    cfg->controller_param_init_config.speed_PID.Ki = 0.003f * speed_pid_gain_scale;
    cfg->controller_param_init_config.speed_PID.IntegralLimit = 1200.0f * DJIMotorGetDefaultCurMaPerRaw(M3508);
    cfg->controller_param_init_config.speed_PID.Improve = PID_Integral_Limit;
    cfg->controller_param_init_config.speed_PID.MaxOut = 16000.0f * DJIMotorGetDefaultCurMaPerRaw(M3508);
    cfg->controller_param_init_config.speed_PID.DeadBand =
        UnitRotorToOutputVelRadps(UnitDegToRad(60.0f), DJIMotorGetDefaultRatio(M3508));

    cfg->controller_param_init_config.angle_PID.Kp = 8.0f;
    cfg->controller_param_init_config.angle_PID.Kd = 0.0f;
    cfg->controller_param_init_config.angle_PID.Ki = 0.02f;
    cfg->controller_param_init_config.angle_PID.IntegralLimit =
        UnitRotorToOutputVelRadps(UnitDegToRad(3000.0f), DJIMotorGetDefaultRatio(M3508));
    cfg->controller_param_init_config.angle_PID.Improve = PID_Integral_Limit;
    cfg->controller_param_init_config.angle_PID.MaxOut =
        UnitRotorToOutputVelRadps(UnitDegToRad(36000.0f), DJIMotorGetDefaultRatio(M3508));
    cfg->controller_param_init_config.angle_PID.DeadBand =
        UnitRotorToOutputPosRad(UnitDegToRad(2.0f), DJIMotorGetDefaultRatio(M3508));
}

/**********************************************************************
  * @brief   清空车体里程计差分缓存
  * @param   无
  * @retval  无
  ********************************************************************/
static void chassis_mecanum_o_reset_body_odom_seed(void)
{
    uint8_t i = 0U;

    s_chassis_mecanum_odom_seeded = 0U;
    for (i = 0U; i < CHASSIS_WHEEL_COUNT; ++i)
    {
        s_last_odom_m[i] = 0.0f;
    }
}

/********************************接口实现**************************************/
/**********************************************************************
  * @brief   初始化 O 型麦轮底盘的几何参数与轮组状态
  * @param   无
  * @retval  无
  ********************************************************************/
void ChassisMecanumOInit(void)
{
    uint8_t i = 0U;

    chassis_parameter.structure.Radius = WHEEL_TO_CORE_DISTANCE;
    chassis_parameter.structure.wheelbase = WHEELBASE;
    chassis_parameter.structure.wheeltrack = WHEELTRACK;
    chassis_parameter.structure.wheel_perimeter = WHEEL_PERIMETER;

    for (i = 0U; i < CHASSIS_WHEEL_COUNT; ++i)
    {
        /* 驱动轮不使用零位标定，只保留方向和运动反馈量。 */
        chassis_parameter.Wheel_Group[i].direction_inv = s_chassis_mecanum_direction[i];
        chassis_parameter.Wheel_Group[i].position_base = 0.0f;
        chassis_parameter.Wheel_Group[i].position = 0.0f;
        chassis_parameter.Wheel_Group[i].speed_rpm = 0.0f;
        chassis_parameter.Wheel_Group[i].speed_mps = 0.0f;
        chassis_parameter.Wheel_Group[i].odometer_m = 0.0f;
        chassis_parameter.Wheel_Group[i].motor_output = 0;
        chassis_parameter.Chassis_Output.wheel_rpm[i] = 0.0f;
    }

    chassis_mecanum_o_reset_body_odom_seed();
}

/**********************************************************************
  * @brief   注册 O 型麦轮使用的四个 3508 驱动电机
  * @param   can_handle: CAN 句柄指针
  * @retval  无
  ********************************************************************/
void ChassisMecanumORegisterMotors(void* can_handle)
{
    uint8_t i = 0U;

    if (s_chassis_mecanum_motor_registered != 0U)
    {
        return;
    }

    for (i = 0U; i < CHASSIS_WHEEL_COUNT; ++i)
    {
        Motor_Init_Config_s cfg = {0};

        cfg.motor_type = M3508;
        cfg.controller_setting_init_config.outer_loop_type = SPEED_LOOP;
        cfg.controller_setting_init_config.close_loop_type = SPEED_LOOP;
        cfg.controller_setting_init_config.motor_reverse_flag =
            chassis_mecanum_o_reverse_flag(chassis_parameter.Wheel_Group[i].direction_inv);
        cfg.controller_setting_init_config.feedback_reverse_flag = FEEDBACK_DIRECTION_NORMAL;
        cfg.controller_setting_init_config.angle_feedback_source = MOTOR_FEED;
        cfg.controller_setting_init_config.speed_feedback_source = MOTOR_FEED;
        cfg.controller_setting_init_config.feedforward_flag = FEEDFORWARD_NONE;
        cfg.can_init_config.can_handle = can_handle;
        cfg.can_init_config.tx_id = (uint32_t)(i + 1U);

        chassis_mecanum_o_apply_m3508_pid(&cfg);

        s_chassis_m3508_motor[i] = DJIMotorInit(&cfg);
        if (s_chassis_m3508_motor[i] != NULL)
        {
            DJIMotorSetFreq(s_chassis_m3508_motor[i], CHASSIS_DJI_HUB_CTRL_FREQ);
            DJIMotorEnable(s_chassis_m3508_motor[i]);
            chassis_parameter.hub_[i] = s_chassis_m3508_motor[i];
        }
    }

    s_chassis_mecanum_motor_registered = 1U;
}

/**********************************************************************
  * @brief   统一设置 O 型麦轮驱动电机使能状态
  * @param   enable: 使能标志，非零表示使能
  * @retval  无
  ********************************************************************/
void ChassisMecanumOSetEnable(uint8_t enable)
{
    uint8_t i = 0U;

    for (i = 0U; i < CHASSIS_WHEEL_COUNT; ++i)
    {
        if (s_chassis_m3508_motor[i] == NULL)
        {
            continue;
        }

        if (enable != 0U)
        {
            DJIMotorEnable(s_chassis_m3508_motor[i]);
        }
        else
        {
            DJIMotorStop(s_chassis_m3508_motor[i]);
        }
    }
}

/**********************************************************************
  * @brief   下发零速度并停止当前 O 型麦轮驱动输出
  * @param   无
  * @retval  无
  ********************************************************************/
void ChassisMecanumOStop(void)
{
    uint8_t i = 0U;

    for (i = 0U; i < CHASSIS_WHEEL_COUNT; ++i)
    {
        chassis_parameter.Chassis_Output.wheel_rpm[i] = 0.0f;
        chassis_parameter.Wheel_Group[i].motor_output = 0;

        if (s_chassis_m3508_motor[i] != NULL)
        {
            DJIMotorSetRef(s_chassis_m3508_motor[i], 0.0f);
        }
    }
}

/**********************************************************************
  * @brief   更新 O 型麦轮电机反馈到轮组状态
  * @param   无
  * @retval  无
  ********************************************************************/
void ChassisMecanumOUpdateFeedback(void)
{
    const float wheel_radius_m = WHEEL_RADIUS * 0.001f;
    uint8_t i = 0U;

    for (i = 0U; i < CHASSIS_WHEEL_COUNT; ++i)
    {
        Wheel_Group_t* wheel = &chassis_parameter.Wheel_Group[i];

        wheel->direction_inv = s_chassis_mecanum_direction[i];
        wheel->position_base = 0.0f;

        if (s_chassis_m3508_motor[i] == NULL)
        {
            wheel->speed_rpm = 0.0f;
            wheel->speed_mps = 0.0f;
            continue;
        }

        /* 统一读取输出轴反馈，并换算为轮组线速度和累计里程。 */
        wheel->encoder_pos_last = wheel->encoder_pos;
        wheel->encoder_pos = (int32_t)s_chassis_m3508_motor[i]->measure.ecd;
        wheel->number_of_turns = s_chassis_m3508_motor[i]->total_round;
        wheel->speed_rpm = UnitRadpsToRpm(s_chassis_m3508_motor[i]->fb.out.vel_radps);
        wheel->speed_mps = UnitOutputToWheelMps(s_chassis_m3508_motor[i]->fb.out.vel_radps, wheel_radius_m);
        wheel->odometer_m = s_chassis_m3508_motor[i]->fb.out.pos_rad * wheel_radius_m;

        wheel->speed_rpm *= (float)wheel->direction_inv;
        wheel->speed_mps *= (float)wheel->direction_inv;
        wheel->odometer_m *= (float)wheel->direction_inv;
        wheel->position = 0.0f;
    }
}

/**********************************************************************
  * @brief   使用麦轮正解更新车体坐标系里程计
  * @param   body_odom: 车体里程计输出指针
  * @retval  无
  ********************************************************************/
void ChassisMecanumOUpdateBodyOdom(ChassisBodyOdom_t* body_odom)
{
    float delta_m[CHASSIS_WHEEL_COUNT] = {0.0f};
    float wheel_speed_mps[CHASSIS_WHEEL_COUNT] = {0.0f};
    float body_dx = 0.0f;
    float body_dy = 0.0f;
    float body_vx = 0.0f;
    float body_vy = 0.0f;
    uint8_t i = 0U;

    if (body_odom == NULL)
    {
        return;
    }

    /* 先缓存四个轮组的实时线速度，供正解得到车体速度。 */
    for (i = 0U; i < CHASSIS_WHEEL_COUNT; ++i)
    {
        wheel_speed_mps[i] = chassis_parameter.Wheel_Group[i].speed_mps;
    }

    /* 首帧仅建立累计里程基准，避免第一拍差分跳变。 */
    if (s_chassis_mecanum_odom_seeded == 0U)
    {
        for (i = 0U; i < CHASSIS_WHEEL_COUNT; ++i)
        {
            s_last_odom_m[i] = chassis_parameter.Wheel_Group[i].odometer_m;
        }
        s_chassis_mecanum_odom_seeded = 1U;
    }

    for (i = 0U; i < CHASSIS_WHEEL_COUNT; ++i)
    {
        delta_m[i] = chassis_parameter.Wheel_Group[i].odometer_m - s_last_odom_m[i];
        s_last_odom_m[i] = chassis_parameter.Wheel_Group[i].odometer_m;
    }

    /* 分别对位移增量和轮速做一次麦轮正解。 */
    ChassisModelMecanumOForwardKinematics(delta_m[IDX_FL],
                                          delta_m[IDX_FR],
                                          delta_m[IDX_RL],
                                          delta_m[IDX_RR],
                                          &body_dx,
                                          &body_dy);
    ChassisModelMecanumOForwardKinematics(wheel_speed_mps[IDX_FL],
                                          wheel_speed_mps[IDX_FR],
                                          wheel_speed_mps[IDX_RL],
                                          wheel_speed_mps[IDX_RR],
                                          &body_vx,
                                          &body_vy);

    body_odom->vx_mps = body_vx;
    body_odom->vy_mps = body_vy;
    body_odom->wz_radps = DEG_TO_RAD(chassis_parameter.IMU.GYRO_Z);
    body_odom->delta_x_m = body_dx;
    body_odom->delta_y_m = body_dy;
    body_odom->delta_yaw_rad = 0.0f;
}

/**********************************************************************
  * @brief   使用麦轮逆解计算并下发四个驱动轮目标
  * @param   vx_mps: 车体坐标系 x 向速度指令
  * @param   vy_mps: 车体坐标系 y 向速度指令
  * @param   yaw_rate_degps: 偏航角速度指令，单位为度每秒
  * @retval  无
  ********************************************************************/
void ChassisMecanumOSetTarget(float vx_mps, float vy_mps, float yaw_rate_degps)
{
    ChassisModelMecanumOWheels_t wheel_linear = {0};
    float wheel_linear_mps[CHASSIS_WHEEL_COUNT] = {0.0f};
    uint8_t i = 0U;

    ChassisModelMecanumOInverseKinematics(vx_mps, vy_mps, yaw_rate_degps, &wheel_linear);

    wheel_linear_mps[IDX_FL] = wheel_linear.left_front_wheel;
    wheel_linear_mps[IDX_FR] = wheel_linear.right_front_wheel;
    wheel_linear_mps[IDX_RL] = wheel_linear.left_rear_wheel;
    wheel_linear_mps[IDX_RR] = wheel_linear.right_rear_wheel;

    for (i = 0U; i < CHASSIS_WHEEL_COUNT; ++i)
    {
        /* 逆解得到轮线速度后，再统一换算为电机转速目标。 */
        float target_rpm = ChassisModelMecanumOWheelLinearSpeedToMotorRpm(wheel_linear_mps[i]);

        chassis_parameter.Chassis_Output.wheel_rpm[i] = target_rpm;
        chassis_parameter.Wheel_Group[i].motor_output = chassis_mecanum_o_clamp_rpm_to_i16(target_rpm);

        if (s_chassis_m3508_motor[i] != NULL)
        {
            DJIMotorSetRef(s_chassis_m3508_motor[i], UnitRpmToRadps(target_rpm));
        }
    }
}

/**********************************************************************
  * @brief   查询是否存在任意在线的 O 型麦轮驱动电机
  * @param   无
  * @retval  存在在线电机返回 1，否则返回 0
  ********************************************************************/
uint8_t ChassisMecanumOAnyMotorOnline(void)
{
    uint8_t i = 0U;

    for (i = 0U; i < CHASSIS_WHEEL_COUNT; ++i)
    {
        if ((s_chassis_m3508_motor[i] != NULL) && (s_chassis_m3508_motor[i]->daemon != NULL) &&
            (DaemonIsOnline(s_chassis_m3508_motor[i]->daemon) != 0U))
        {
            return 1U;
        }
    }

    return 0U;
}

/**********************************************************************
  * @brief   查询当前已注册的 O 型麦轮驱动电机是否全部在线
  * @param   无
  * @retval  全部在线返回 1，否则返回 0
  ********************************************************************/
uint8_t ChassisMecanumOAllMotorsOnline(void)
{
    uint8_t i = 0U;
    uint8_t configured_count = 0U;
    uint8_t online_count = 0U;

    for (i = 0U; i < CHASSIS_WHEEL_COUNT; ++i)
    {
        if (s_chassis_m3508_motor[i] != NULL)
        {
            configured_count++;
            if ((s_chassis_m3508_motor[i]->daemon != NULL) &&
                (DaemonIsOnline(s_chassis_m3508_motor[i]->daemon) != 0U))
            {
                online_count++;
            }
        }
    }

    if (configured_count == 0U)
    {
        return 0U;
    }

    return (configured_count == online_count) ? 1U : 0U;
}

/**********************************************************************
  * @brief   将轮组线速度换算为轮组目标转速
  * @param   wheel_linear_mps: 轮组线速度，单位为米每秒
  * @retval  对应轮组目标转速，单位为转每分钟
  ********************************************************************/
float ChassisModelMecanumOWheelLinearSpeedToMotorRpm(float wheel_linear_mps)
{
    const float wheel_radius_m = WHEEL_RADIUS * 0.001f;
    const float wheel_circumference_m = 2.0f * PI * wheel_radius_m;

    if (wheel_circumference_m <= 0.0f)
    {
        return 0.0f;
    }

    return wheel_linear_mps / wheel_circumference_m * 60.0f;
}

/**********************************************************************
  * @brief   O 型麦轮正运动学解算
  * @param   v_fl: 左前轮线速度或位移增量
  * @param   v_fr: 右前轮线速度或位移增量
  * @param   v_rl: 左后轮线速度或位移增量
  * @param   v_rr: 右后轮线速度或位移增量
  * @param   out_vx: 车体坐标系 x 向输出指针
  * @param   out_vy: 车体坐标系 y 向输出指针
  * @retval  无
  ********************************************************************/
void ChassisModelMecanumOForwardKinematics(float v_fl, float v_fr, float v_rl, float v_rr,
                                           float* out_vx, float* out_vy)
{
    if (out_vx != NULL)
    {
        *out_vx = (v_fl + v_fr + v_rl + v_rr) * 0.25f;
    }

    if (out_vy != NULL)
    {
        *out_vy = (-v_fl + v_fr + v_rl - v_rr) * 0.25f;
    }
}

/**********************************************************************
  * @brief   O 型麦轮逆运动学解算
  * @param   vx: 车体坐标系 x 向速度指令
  * @param   vy: 车体坐标系 y 向速度指令
  * @param   yaw_rate_degps: 偏航角速度指令，单位为度每秒
  * @param   out_wheel: 四轮解算结果输出指针
  * @retval  无
  ********************************************************************/
void ChassisModelMecanumOInverseKinematics(float vx, float vy, float yaw_rate_degps,
                                           ChassisModelMecanumOWheels_t* out_wheel)
{
    float w_term = 0.0f;

    if (out_wheel == NULL)
    {
        return;
    }

    w_term = DEG_TO_RAD(yaw_rate_degps) * (Rx + Ry);
    out_wheel->left_front_wheel = vx - vy - w_term;
    out_wheel->right_front_wheel = vx + vy + w_term;
    out_wheel->left_rear_wheel = vx + vy - w_term;
    out_wheel->right_rear_wheel = vx - vy + w_term;
}
