#include "dmmotor.h"

#include <string.h>
#include <stdlib.h>

#include "cmsis_os.h"
#include "bsp_dwt.h"
#include "bsp_log.h"

static uint8_t idx;
static DMMotorInstance* dm_motor_instance[DM_MOTOR_CNT];
static osThreadId dm_task_handle = NULL;

static uint16_t float_to_uint(float x, float x_min, float x_max, uint8_t bits)
{
    float span = x_max - x_min;
    float offset = x_min;

    return (uint16_t)((x - offset) * ((float)((1u << bits) - 1u)) / span);
}

static float uint_to_float(uint16_t x_int, float x_min, float x_max, uint8_t bits)
{
    float span = x_max - x_min;
    float offset = x_min;

    return ((float)x_int) * span / ((float)((1u << bits) - 1u)) + offset;
}

static void DMMotorNormalizePhyCfg(Motor_Type_e motor_type, MotorPhyCfg_t *phy_cfg)
{
    (void)motor_type;

    if (phy_cfg == NULL)
    {
        return;
    }

    if (phy_cfg->ratio <= 0.0f)
    {
        phy_cfg->ratio = 1.0f;
    }
}

static uint16_t DMMotorModeOffset(DM_Control_Mode_e mode)
{
    switch (mode)
    {
    case DM_CONTROL_MODE_POSITION_SPEED:
        return DM_POS_ID_OFFSET;
    case DM_CONTROL_MODE_SPEED:
        return DM_SPD_ID_OFFSET;
    case DM_CONTROL_MODE_PSI:
        return DM_PSI_ID_OFFSET;
    case DM_CONTROL_MODE_MIT:
    default:
        return DM_MIT_ID_OFFSET;
    }
}

static void DMMotorUpdateTxId(DMMotorInstance* motor)
{
    uint16_t tx_id;

    if ((motor == NULL) || (motor->motor_can_instace == NULL))
    {
        return;
    }

    tx_id = (uint16_t)(motor->motor_can_id + DMMotorModeOffset(motor->control_mode));
    motor->motor_can_instace->tx_id = tx_id;
#ifdef FDCAN
    motor->motor_can_instace->txconf.Identifier = tx_id;
#else
    motor->motor_can_instace->txconf.StdId = tx_id;
#endif
}

static void DMMotorSendCommand(DMMotor_Mode_e cmd, DMMotorInstance* motor)
{
    if ((motor == NULL) || (motor->motor_can_instace == NULL))
    {
        return;
    }

    DMMotorUpdateTxId(motor);
    memset(motor->motor_can_instace->tx_buff, 0xFF, 7);
    motor->motor_can_instace->tx_buff[7] = (uint8_t)cmd;
    CANSetDLC(motor->motor_can_instace, 8);
    CANTransmit(motor->motor_can_instace, 1);
}

static void DMMotorWriteUint32Param(DMMotorInstance* motor, uint8_t rid, uint32_t value)
{
    uint8_t frame[8] = {0};
    uint32_t origin_tx_id;

    if ((motor == NULL) || (motor->motor_can_instace == NULL))
    {
        return;
    }

    frame[0] = (uint8_t)(motor->motor_can_id & 0xFFu);
    frame[1] = (uint8_t)((motor->motor_can_id >> 8) & 0xFFu);
    frame[2] = 0x55u;
    frame[3] = rid;
    memcpy(&frame[4], &value, sizeof(value));

#ifdef FDCAN
    origin_tx_id = motor->motor_can_instace->txconf.Identifier;
    motor->motor_can_instace->txconf.Identifier = 0x7FFu;
#else
    origin_tx_id = motor->motor_can_instace->txconf.StdId;
    motor->motor_can_instace->txconf.StdId = 0x7FFu;
#endif
    CANTransmitEx(motor->motor_can_instace, frame, 8);
#ifdef FDCAN
    motor->motor_can_instace->txconf.Identifier = origin_tx_id;
#else
    motor->motor_can_instace->txconf.StdId = origin_tx_id;
#endif
}

static void DMMotorApplyControlMode(DMMotorInstance* motor, DM_Control_Mode_e mode)
{
    if (motor == NULL)
    {
        return;
    }

    if (motor->control_mode == mode)
    {
        return;
    }

    motor->control_mode = mode;
    DMMotorUpdateTxId(motor);
    DMMotorWriteUint32Param(motor, DM_RID_CTRL_MODE, (uint32_t)mode);
    DWT_Delay(0.01f);
    DMMotorSendCommand(DM_CMD_MOTOR_MODE, motor);
}

static void DMMotorDecode(CANInstance* motor_can)
{
    uint16_t tmp;
    uint8_t* rxbuff = motor_can->rx_buff;
    DMMotorInstance* motor = (DMMotorInstance*)motor_can->id;
    DM_Motor_Measure_s* measure;

    if (motor == NULL)
    {
        return;
    }

    measure = &motor->measure;
    DaemonReload(motor->motor_daemon);

    measure->id = rxbuff[0] & 0x0FU;
    measure->state = (rxbuff[0] >> 4) & 0x0FU;
    measure->last_position = measure->position;

    tmp = (uint16_t)((rxbuff[1] << 8) | rxbuff[2]);
    measure->position = uint_to_float(tmp, -motor->p_max_abs, motor->p_max_abs, 16);

    tmp = (uint16_t)((rxbuff[3] << 4) | (rxbuff[4] >> 4));
    measure->velocity = uint_to_float(tmp, -motor->v_max_abs, motor->v_max_abs, 12);

    tmp = (uint16_t)(((rxbuff[4] & 0x0FU) << 8) | rxbuff[5]);
    measure->torque = uint_to_float(tmp, -motor->t_max_abs, motor->t_max_abs, 12);

    measure->T_Mos = (float)rxbuff[6];
    measure->T_Rotor = (float)rxbuff[7];

    motor->fb.out.pos_rad = measure->position;
    motor->fb.out.vel_radps = measure->velocity;
    motor->fb.out.tor_nm = measure->torque;
    motor->fb.out.tmp_c = measure->T_Mos;
    if (motor->phy_cfg.tor_nm_per_ma > 0.0f)
    {
        motor->fb.out.cur_ma = measure->torque / motor->phy_cfg.tor_nm_per_ma;
    }
    else
    {
        motor->fb.out.cur_ma = 0.0f;
    }
    motor->fb.has_out = 1U;
    motor->fb.has_rot = 0U;
}

static void DMMotorDaemonCallback(void *motor_ptr, DaemonEvent_e event)
{
    DMMotorInstance *motor = (DMMotorInstance *)motor_ptr;

    if (motor == NULL)
    {
        return;
    }

    if (event == DAEMON_EVENT_OFFLINE_ENTER)
    {
        LOGWARNING("[dm_motor] motor %d lost", motor->motor_can_id);
    }
    else if (event == DAEMON_EVENT_OFFLINE_REMIND)
    {
        LOGWARNING("[dm_motor] motor %d still lost", motor->motor_can_id);
    }
    else if (event == DAEMON_EVENT_ONLINE_RECOVER)
    {
        LOGINFO("[dm_motor] motor %d recovered", motor->motor_can_id);
    }
}

void DMMotorCaliEncoder(DMMotorInstance* motor)
{
    DMMotorSendCommand(DM_CMD_ZERO_POSITION, motor);
    DWT_Delay(0.01f);
}

DMMotorInstance* DMMotorInit(Motor_Init_Config_s* config)
{
    DMMotorInstance* motor;
    Daemon_Init_Config_s conf;

    if ((config == NULL) || (idx >= DM_MOTOR_CNT))
    {
        return NULL;
    }

    motor = (DMMotorInstance*)malloc(sizeof(DMMotorInstance));
    if (motor == NULL)
    {
        return NULL;
    }
    memset(motor, 0, sizeof(DMMotorInstance));

    motor->motor_settings = config->controller_setting_init_config;
    motor->phy_cfg = config->phy_cfg;
    motor->phy_cfg.raw_is_out = 1U;
    DMMotorNormalizePhyCfg(config->motor_type, &motor->phy_cfg);
    motor->other_angle_feedback_ptr = config->controller_param_init_config.other_angle_feedback_ptr;
    motor->other_speed_feedback_ptr = config->controller_param_init_config.other_speed_feedback_ptr;
    motor->speed_feedforward_ptr = config->controller_param_init_config.speed_feedforward_ptr;
    motor->current_feedforward_ptr = config->controller_param_init_config.current_feedforward_ptr;
    motor->motor_can_id = (uint16_t)config->can_init_config.tx_id;
    motor->master_id = (uint16_t)config->can_init_config.rx_id;
    motor->p_max_abs = DM_DEFAULT_P_MAX_ABS;
    motor->v_max_abs = DM_DEFAULT_V_MAX_ABS;
    motor->t_max_abs = DM_DEFAULT_T_MAX_ABS;
    motor->position_speed_limit_radps = config->controller_param_init_config.speed_PID.MaxOut;
    if (motor->position_speed_limit_radps <= 0.0f)
    {
        motor->position_speed_limit_radps = DM_DEFAULT_POS_LIMIT_RADPS;
    }
    LIMIT_MIN_MAX(motor->position_speed_limit_radps, 0.0f, DM_POS_LIMIT_MAX_RADPS);
    motor->control_mode = DM_CONTROL_MODE_POSITION_SPEED;

    config->can_init_config.can_module_callback = DMMotorDecode;
    config->can_init_config.id = motor;
    config->can_init_config.tx_id = (uint32_t)(motor->motor_can_id + DMMotorModeOffset(motor->control_mode));
    config->can_init_config.rx_id = motor->master_id;
    motor->motor_can_instace = CANRegister(&config->can_init_config);

    conf.callback = DMMotorDaemonCallback;
    conf.owner_id = motor;
    conf.reload_count = 10;
    conf.remind_count = DAEMON_REMIND_15S;
    motor->motor_daemon = DaemonRegister(&conf);

    DMMotorUpdateTxId(motor);
    DMMotorWriteUint32Param(motor, DM_RID_CTRL_MODE, (uint32_t)DM_CONTROL_MODE_POSITION_SPEED);
    DWT_Delay(0.01f);
    DMMotorEnable(motor);
    DWT_Delay(0.01f);
    /* 保留真实编码器反馈值，初始化时不再自动清零位置 */

    dm_motor_instance[idx++] = motor;
    return motor;
}

void DMMotorSetRef(DMMotorInstance* motor, float ref)
{
    if (motor == NULL)
    {
        return;
    }

    motor->pid_ref = ref;
}

void DMMotorEnable(DMMotorInstance* motor)
{
    if (motor == NULL)
    {
        return;
    }

    motor->stop_flag = MOTOR_ENALBED;
    DMMotorSendCommand(DM_CMD_MOTOR_MODE, motor);
}

void DMMotorStop(DMMotorInstance* motor)
{
    if (motor == NULL)
    {
        return;
    }

    motor->stop_flag = MOTOR_STOP;
}

void DMMotorOuterLoop(DMMotorInstance* motor, Closeloop_Type_e type)
{
    if (motor == NULL)
    {
        return;
    }

    motor->motor_settings.outer_loop_type = type;
    if (type == SPEED_LOOP)
    {
        DMMotorApplyControlMode(motor, DM_CONTROL_MODE_SPEED);
    }
    else
    {
        DMMotorApplyControlMode(motor, DM_CONTROL_MODE_POSITION_SPEED);
    }
}

static void DMMotorPackPositionSpeedFrame(DMMotorInstance* motor)
{
    float position_des;
    float velocity_limit;

    position_des = motor->pid_ref;
    if (motor->motor_settings.motor_reverse_flag == MOTOR_DIRECTION_REVERSE)
    {
        position_des *= -1.0f;
    }

    if (motor->stop_flag == MOTOR_STOP)
    {
        position_des = motor->fb.out.pos_rad;
    }

    velocity_limit = motor->position_speed_limit_radps;
    LIMIT_MIN_MAX(position_des, -motor->p_max_abs, motor->p_max_abs);
    LIMIT_MIN_MAX(velocity_limit, 0.0f, DM_POS_LIMIT_MAX_RADPS);

    memcpy(&motor->motor_can_instace->tx_buff[0], &position_des, sizeof(position_des));
    memcpy(&motor->motor_can_instace->tx_buff[4], &velocity_limit, sizeof(velocity_limit));
    CANSetDLC(motor->motor_can_instace, 8);
}

static void DMMotorPackSpeedFrame(DMMotorInstance* motor)
{
    float velocity_des;

    velocity_des = motor->pid_ref;
    if (motor->motor_settings.motor_reverse_flag == MOTOR_DIRECTION_REVERSE)
    {
        velocity_des *= -1.0f;
    }

    if (motor->stop_flag == MOTOR_STOP)
    {
        velocity_des = 0.0f;
    }

    LIMIT_MIN_MAX(velocity_des, -motor->v_max_abs, motor->v_max_abs);
    memcpy(&motor->motor_can_instace->tx_buff[0], &velocity_des, sizeof(velocity_des));
    CANSetDLC(motor->motor_can_instace, 4);
}

static void DMMotorControlOnce(void)
{
    uint8_t i;

    for (i = 0U; i < idx; ++i)
    {
        DMMotorInstance* motor = dm_motor_instance[i];

        if ((motor == NULL) || (motor->motor_can_instace == NULL))
        {
            continue;
        }

        DMMotorUpdateTxId(motor);
        if (motor->control_mode == DM_CONTROL_MODE_SPEED)
        {
            DMMotorPackSpeedFrame(motor);
        }
        else
        {
            DMMotorPackPositionSpeedFrame(motor);
        }
        CANTransmit(motor->motor_can_instace, 1);
    }
}

static void DMMotorTask(void* argument)
{
    TickType_t lastWakeTime = xTaskGetTickCount();

    UNUSED(argument);
    for (;;)
    {
        DMMotorControlOnce();
        vTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(2));
    }
}

void DMMotorControlInit(void)
{
    if ((idx == 0U) || (dm_task_handle != NULL))
    {
        return;
    }

    /* DM 电机统一走驱动器内置位置速度模式，单任务轮询即可。 */
    dm_task_handle = osThreadNew(
        DMMotorTask,
        NULL,
        &(osThreadAttr_t){
            .name = "dmctrl",
            .priority = osPriorityNormal,
            .stack_size = 384U * 4U,
        });
}
