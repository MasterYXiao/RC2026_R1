#include "dji_motor.h"
#include "general_def.h"
#include "bsp_dwt.h"
#include "bsp_log.h"

static uint8_t idx = 0; // register idx,是该文件的全局电机索引,在注册时使用
/* DJI电机的实例,此处仅保存指针,内存的分配将通过电机实例初始化时通过malloc()进行 */
static DJIMotorInstance *dji_motor_instance[DJI_MOTOR_CNT] = {NULL}; // 会在control任务中遍历该指针数组进行pid计算

/* 控制频率对应的周期（ms），索引与Motor_Control_Freq_e枚举一致 */
static const uint8_t FREQ_PERIOD_MS[4] = {1, 2, 5, 10};


#ifdef FDCAN
static CANInstance sender_assignment[9] = {
    [0] = {.can_handle = &hfdcan1, .txconf.Identifier = 0x1ff, .txconf.IdType = FDCAN_STANDARD_ID, .txconf.TxFrameType = FDCAN_DATA_FRAME, .txconf.DataLength = FDCAN_DLC_BYTES_8, .txconf.FDFormat = FDCAN_CLASSIC_CAN,.txconf.BitRateSwitch = FDCAN_BRS_OFF, .tx_buff = {0}},
    [1] = {.can_handle = &hfdcan1, .txconf.Identifier = 0x200, .txconf.IdType = FDCAN_STANDARD_ID, .txconf.TxFrameType = FDCAN_DATA_FRAME, .txconf.DataLength = FDCAN_DLC_BYTES_8, .txconf.FDFormat = FDCAN_CLASSIC_CAN,.txconf.BitRateSwitch = FDCAN_BRS_OFF, .tx_buff = {0}},
    [2] = {.can_handle = &hfdcan1, .txconf.Identifier = 0x2ff, .txconf.IdType = FDCAN_STANDARD_ID, .txconf.TxFrameType = FDCAN_DATA_FRAME, .txconf.DataLength = FDCAN_DLC_BYTES_8, .txconf.FDFormat = FDCAN_CLASSIC_CAN,.txconf.BitRateSwitch = FDCAN_BRS_OFF, .tx_buff = {0}},
    [3] = {.can_handle = &hfdcan2, .txconf.Identifier = 0x1ff, .txconf.IdType = FDCAN_STANDARD_ID, .txconf.TxFrameType = FDCAN_DATA_FRAME, .txconf.DataLength = FDCAN_DLC_BYTES_8, .txconf.FDFormat = FDCAN_CLASSIC_CAN,.txconf.BitRateSwitch = FDCAN_BRS_OFF, .tx_buff = {0}},
    [4] = {.can_handle = &hfdcan2, .txconf.Identifier = 0x200, .txconf.IdType = FDCAN_STANDARD_ID, .txconf.TxFrameType = FDCAN_DATA_FRAME, .txconf.DataLength = FDCAN_DLC_BYTES_8, .txconf.FDFormat = FDCAN_CLASSIC_CAN,.txconf.BitRateSwitch = FDCAN_BRS_OFF, .tx_buff = {0}},
    [5] = {.can_handle = &hfdcan2, .txconf.Identifier = 0x2ff, .txconf.IdType = FDCAN_STANDARD_ID, .txconf.TxFrameType = FDCAN_DATA_FRAME, .txconf.DataLength = FDCAN_DLC_BYTES_8, .txconf.FDFormat = FDCAN_CLASSIC_CAN,.txconf.BitRateSwitch = FDCAN_BRS_OFF, .tx_buff = {0}},
    [6] = {.can_handle = &hfdcan3, .txconf.Identifier = 0x1ff, .txconf.IdType = FDCAN_STANDARD_ID, .txconf.TxFrameType = FDCAN_DATA_FRAME, .txconf.DataLength = FDCAN_DLC_BYTES_8, .txconf.FDFormat = FDCAN_CLASSIC_CAN,.txconf.BitRateSwitch = FDCAN_BRS_OFF, .tx_buff = {0}},
    [7] = {.can_handle = &hfdcan3, .txconf.Identifier = 0x200, .txconf.IdType = FDCAN_STANDARD_ID, .txconf.TxFrameType = FDCAN_DATA_FRAME, .txconf.DataLength = FDCAN_DLC_BYTES_8, .txconf.FDFormat = FDCAN_CLASSIC_CAN,.txconf.BitRateSwitch = FDCAN_BRS_OFF, .tx_buff = {0}},
    [8] = {.can_handle = &hfdcan3, .txconf.Identifier = 0x2ff, .txconf.IdType = FDCAN_STANDARD_ID, .txconf.TxFrameType = FDCAN_DATA_FRAME, .txconf.DataLength = FDCAN_DLC_BYTES_8, .txconf.FDFormat = FDCAN_CLASSIC_CAN,.txconf.BitRateSwitch = FDCAN_BRS_OFF, .tx_buff = {0}},
};

#else

/**
 * @brief 由于DJI电机发送以四个一组的形式进行,故对其进行特殊处理,用6个(2can*3group)can_instance专门负责发送
 *        该变量将在 DJIMotorControl() 中使用,分组在 MotorSenderGrouping()中进行
 *
 * @note  因为只用于发送,所以不需要在bsp_can中注册
 *
 * C610(m2006)/C620(m3508):0x1ff,0x200;
 * GM6020:0x1ff,0x2ff
 * 反馈(rx_id): GM6020: 0x204+id ; C610/C620: 0x200+id
 * can1: [0]:0x1FF,[1]:0x200,[2]:0x2FF
 * can2: [3]:0x1FF,[4]:0x200,[5]:0x2FF
 */
static CANInstance sender_assignment[6] = {
    [0] = {.can_handle = &hcan1, .txconf.StdId = 0x1ff, .txconf.IDE = CAN_ID_STD, .txconf.RTR = CAN_RTR_DATA, .txconf.DLC = 0x08, .tx_buff = {0}},
    [1] = {.can_handle = &hcan1, .txconf.StdId = 0x200, .txconf.IDE = CAN_ID_STD, .txconf.RTR = CAN_RTR_DATA, .txconf.DLC = 0x08, .tx_buff = {0}},
    [2] = {.can_handle = &hcan1, .txconf.StdId = 0x2ff, .txconf.IDE = CAN_ID_STD, .txconf.RTR = CAN_RTR_DATA, .txconf.DLC = 0x08, .tx_buff = {0}},
    [3] = {.can_handle = &hcan2, .txconf.StdId = 0x1ff, .txconf.IDE = CAN_ID_STD, .txconf.RTR = CAN_RTR_DATA, .txconf.DLC = 0x08, .tx_buff = {0}},
    [4] = {.can_handle = &hcan2, .txconf.StdId = 0x200, .txconf.IDE = CAN_ID_STD, .txconf.RTR = CAN_RTR_DATA, .txconf.DLC = 0x08, .tx_buff = {0}},
    [5] = {.can_handle = &hcan2, .txconf.StdId = 0x2ff, .txconf.IDE = CAN_ID_STD, .txconf.RTR = CAN_RTR_DATA, .txconf.DLC = 0x08, .tx_buff = {0}},
};

#endif

/**
 * @brief 6个用于确认是否有电机注册到sender_assignment中的标志位,防止发送空帧,此变量将在DJIMotorControl()使用
 *        flag的初始化在 MotorSenderGrouping()中进行
 */
static uint8_t sender_enable_flag[9] = {0};

#define DJI_GM6020_RAW_CURRENT_RATED_LIMIT   (30000.0f)
#define DJI_GM6020_RAW_CURRENT_SAFETY_FACTOR (1.2f)
#define DJI_GM6020_RAW_CURRENT_SAFE_LIMIT    (25000.0f)
#define DJI_M3508_MAX_ROTOR_SPEED_RPM        (9000.0f)
#define DJI_M2006_MAX_ROTOR_SPEED_RPM        (16000.0f)

float DJIMotorGetDefaultRatio(Motor_Type_e motor_type)
{
    switch (motor_type)
    {
        case M3508:
            return 19.21f;
        case M2006:
            return 36.0f;
        case GM6020:
        default:
            return 1.0f;
    }
}

float DJIMotorGetDefaultCurMaPerRaw(Motor_Type_e motor_type)
{
    switch (motor_type)
    {
        case M3508:
            return 20000.0f / 16384.0f;
        case M2006:
            return 10000.0f / 10000.0f;
        case GM6020:
            return 0.0f;
        default:
            return 0.0f;
    }
}

float DJIMotorGetDefaultTorNmPerMa(Motor_Type_e motor_type)
{
    switch (motor_type)
    {
        case M3508:
            return 0.3f / 1000.0f;
        case M2006:
            return 0.18f / 1000.0f;
        case GM6020:
            return 0.000741f;
        default:
            return 0.0f;
    }
}

void DJIMotorNormalizePhyCfg(Motor_Type_e motor_type, MotorPhyCfg_t *phy_cfg)
{
    if (phy_cfg == NULL)
    {
        return;
    }

    if (phy_cfg->ratio <= 0.0f)
    {
        phy_cfg->ratio = DJIMotorGetDefaultRatio(motor_type);
    }
    if (phy_cfg->cur_ma_per_raw <= 0.0f)
    {
        phy_cfg->cur_ma_per_raw = DJIMotorGetDefaultCurMaPerRaw(motor_type);
    }
    if (phy_cfg->tor_nm_per_ma <= 0.0f)
    {
        phy_cfg->tor_nm_per_ma = DJIMotorGetDefaultTorNmPerMa(motor_type);
    }
}

static int16_t DJIMotorCurrentMaToRaw(const DJIMotorInstance *motor, float current_ma)
{
    if ((motor == NULL) || (motor->phy_cfg.cur_ma_per_raw <= 0.0f))
    {
        return (int16_t)current_ma;
    }
    return (int16_t)(current_ma / motor->phy_cfg.cur_ma_per_raw);
}

static int16_t DJIMotorFloorToInt16WithLimit(float value, float limit_abs)
{
    if (value > limit_abs)
    {
        value = limit_abs;
    }
    else if (value < (-limit_abs))
    {
        value = -limit_abs;
    }

    return (int16_t)floorf(value);
}

static float DJIMotorGetRotorSpeedLimitRadps(Motor_Type_e motor_type)
{
    switch (motor_type)
    {
        case M3508:
            return UnitRpmToRadps(DJI_M3508_MAX_ROTOR_SPEED_RPM);
        case M2006:
            return UnitRpmToRadps(DJI_M2006_MAX_ROTOR_SPEED_RPM);
        default:
            return 0.0f;
    }
}

static float DJIMotorGetOutputSpeedLimitRadps(const DJIMotorInstance *motor)
{
    float rotor_limit_radps;

    if (motor == NULL)
    {
        return 0.0f;
    }

    rotor_limit_radps = DJIMotorGetRotorSpeedLimitRadps(motor->motor_type);
    if (rotor_limit_radps <= 0.0f)
    {
        return 0.0f;
    }

    return UnitRotorToOutputVelRadps(rotor_limit_radps, motor->phy_cfg.ratio);
}

static float DJIMotorClampSpeedRef(const DJIMotorInstance *motor, float speed_ref_radps)
{
    float output_limit_radps;

    output_limit_radps = DJIMotorGetOutputSpeedLimitRadps(motor);
    if (output_limit_radps <= 0.0f)
    {
        return speed_ref_radps;
    }

    LIMIT_MIN_MAX(speed_ref_radps, -output_limit_radps, output_limit_radps);
    return speed_ref_radps;
}

static uint8_t DJIMotorUsesRawTorqueCurrent(const DJIMotorInstance *motor)
{
    if (motor == NULL)
    {
        return 0U;
    }

    return (motor->motor_type == GM6020) ? 1U : 0U;
}

static int16_t DJIMotorEncodeControlOutput(const DJIMotorInstance *motor, float control_output)
{
    if (DJIMotorUsesRawTorqueCurrent(motor) != 0U)
    {
        return DJIMotorFloorToInt16WithLimit(control_output, DJI_GM6020_RAW_CURRENT_SAFE_LIMIT);
    }

    return DJIMotorCurrentMaToRaw(motor, control_output);
}

static uint8_t DJIMotorDecodeTemperature(const DJIMotorInstance *motor, const uint8_t *rx_buff)
{
    if ((motor == NULL) || (rx_buff == NULL))
    {
        return 0U;
    }

    switch (motor->motor_type)
    {
        case M3508:
            return rx_buff[6];
        case GM6020:
            return rx_buff[7];
        case M2006:
        default:
            return 0U;
    }
}

static void DJIMotorUpdateFeedback(DJIMotorInstance *motor)
{
    DJI_Motor_Measure_s *measure;
    int32_t delta_ecd;
    float rot_pos_single_rad;
    float rot_vel_radps;
    float cur_ma;
    float out_tor_nm;

    if (motor == NULL)
    {
        return;
    }

    measure = &motor->measure;
    delta_ecd = (int32_t)measure->ecd - (int32_t)measure->last_ecd;
    if (delta_ecd > 4096)
    {
        motor->total_round--;
    }
    else if (delta_ecd < -4096)
    {
        motor->total_round++;
    }

    rot_pos_single_rad = ((float)measure->ecd / 8192.0f) * TWO_PI;
    rot_vel_radps = UnitRpmToRadps((float)measure->speed_rpm);
    if (DJIMotorUsesRawTorqueCurrent(motor) != 0U)
    {
        cur_ma = 0.0f;
    }
    else
    {
        cur_ma = UnitRawCurrentToMa((float)measure->real_current, motor->phy_cfg.cur_ma_per_raw);
    }

    motor->fb.rot.pos_rad = (float)motor->total_round * TWO_PI + rot_pos_single_rad;
    motor->fb.rot.vel_radps = UnitLpf1Update(&motor->vel_lpf, rot_vel_radps);
    motor->fb.rot.cur_ma = UnitLpf1Update(&motor->cur_lpf, cur_ma);
    motor->fb.rot.tmp_c = (float)measure->temperature;

    motor->fb.out.pos_rad = UnitRotorToOutputPosRad(motor->fb.rot.pos_rad, motor->phy_cfg.ratio);
    motor->fb.out.vel_radps = UnitRotorToOutputVelRadps(motor->fb.rot.vel_radps, motor->phy_cfg.ratio);
    motor->fb.out.cur_ma = motor->fb.rot.cur_ma;
    motor->fb.out.tmp_c = motor->fb.rot.tmp_c;

    if (DJIMotorUsesRawTorqueCurrent(motor) != 0U)
    {
        motor->fb.out.tor_nm = 0.0f;
        motor->fb.rot.tor_nm = 0.0f;
    }
    else
    {
        out_tor_nm = UnitCurrentMaToTorqueNm(motor->fb.out.cur_ma, motor->phy_cfg.tor_nm_per_ma);
        motor->fb.out.tor_nm = UnitLpf1Update(&motor->tor_lpf, out_tor_nm);
        if (motor->phy_cfg.ratio > 0.0f)
        {
            motor->fb.rot.tor_nm = motor->fb.out.tor_nm / motor->phy_cfg.ratio;
        }
        else
        {
            motor->fb.rot.tor_nm = motor->fb.out.tor_nm;
        }
    }

    motor->fb.has_rot = 1U;
    motor->fb.has_out = 1U;
}

/**
 * @brief 根据电调/拨码开关上的ID,根据说明书的默认id分配方式计算发送ID和接收ID,
 *        并对电机进行分组以便处理多电机控制命令
 */
static void MotorSenderGrouping(DJIMotorInstance *motor, CAN_Init_Config_s *config)
{
    uint8_t motor_id = config->tx_id - 1; // 下标从零开始,先减一方便赋值
    uint8_t motor_send_num;
    uint8_t motor_grouping;

    uint8_t grouping_offset;
    //通过CAN计算分组偏移量
    if(config->can_handle == &hcan1)
    {
        grouping_offset=0;
    }
    else if(config->can_handle == &hcan2)
    {
        grouping_offset=3;
    }
    else
    {
        grouping_offset=6;
    }

    switch (motor->motor_type)
    {
    case M2006:
    case M3508:
        if (motor_id < 4) // 根据ID分组
        {
            motor_send_num = motor_id;
            motor_grouping = grouping_offset + 1;
            
        }
        else
        {
            motor_send_num = motor_id - 4;
            motor_grouping = grouping_offset + 0;
        }

        // 计算接收id并设置分组发送id
        config->rx_id = 0x200 + motor_id + 1;   // 把ID+1,进行分组设置
        sender_enable_flag[motor_grouping] = 1; // 设置发送标志位,防止发送空帧
        motor->message_num = motor_send_num;
        motor->sender_group = motor_grouping;

        // 检查是否发生id冲突
        for (size_t i = 0; i < idx; ++i)
        {
            if (dji_motor_instance[i]->motor_can_instance->can_handle == config->can_handle && dji_motor_instance[i]->motor_can_instance->rx_id == config->rx_id)
            {
                LOGERROR("[dji_motor] ID crash. Check in debug mode, add dji_motor_instance to watch to get more information.");
                uint16_t can_bus = config->can_handle == &hcan1 ? 1 : 2;
                while (1) // 6020的id 1-4和2006/3508的id 5-8会发生冲突(若有注册,即1!5,2!6,3!7,4!8) (1!5!,LTC! (((不是)
                    LOGERROR("[dji_motor] id [%d], can_bus [%d]", config->rx_id, can_bus);
            }
        }
        break;

    case GM6020:
        if (motor_id < 4)
        {
            motor_send_num = motor_id;
            motor_grouping = grouping_offset + 0;
        }
        else
        {
            motor_send_num = motor_id - 4;
            motor_grouping = grouping_offset + 2;
        }

        config->rx_id = 0x204 + motor_id + 1;   // 把ID+1,进行分组设置
        sender_enable_flag[motor_grouping] = 1; // 只要有电机注册到这个分组,置为1;在发送函数中会通过此标志判断是否有电机注册
        motor->message_num = motor_send_num;
        motor->sender_group = motor_grouping;

        for (size_t i = 0; i < idx; ++i)
        {
            if (dji_motor_instance[i]->motor_can_instance->can_handle == config->can_handle && dji_motor_instance[i]->motor_can_instance->rx_id == config->rx_id)
            {
                LOGERROR("[dji_motor] ID crash. Check in debug mode, add dji_motor_instance to watch to get more information.");
                uint16_t can_bus = config->can_handle == &hcan1 ? 1 : 2;
                while (1) // 6020的id 1-4和2006/3508的id 5-8会发生冲突(若有注册,即1!5,2!6,3!7,4!8) (1!5!,LTC! (((不是)
                    LOGERROR("[dji_motor] id [%d], can_bus [%d]", config->rx_id, can_bus);
            }
        }
        break;

    default: // other motors should not be registered here
        while (1)
            LOGERROR("[dji_motor]You must not register other motors using the API of DJI motor."); // 其他电机不应该在这里注册
    }
}

/**
 * @todo  是否可以简化多圈角度的计算？
 * @brief 根据返回的can_instance对反馈报文进行解析
 *
 * @param _instance 收到数据的instance,通过遍历与所有电机进行对比以选择正确的实例
 */
static void DecodeDJIMotor(CANInstance *_instance)
{
    uint8_t *rxbuff = _instance->rx_buff;
    DJIMotorInstance *motor = (DJIMotorInstance *)_instance->id;
    DJI_Motor_Measure_s *measure = &motor->measure;

    DaemonReload(motor->daemon);
    motor->dt = DWT_GetDeltaT(&motor->feed_cnt);
    DJIMotorEnable(motor);

    measure->last_ecd = measure->ecd;
    measure->ecd = ((uint16_t)rxbuff[0] << 8) | rxbuff[1];
    measure->speed_rpm = (int16_t)(rxbuff[2] << 8 | rxbuff[3]);
    measure->real_current = (int16_t)(rxbuff[4] << 8 | rxbuff[5]);
    measure->temperature = DJIMotorDecodeTemperature(motor, rxbuff);

    DJIMotorUpdateFeedback(motor);
}

static void DJIMotorDaemonCallback(void *motor_ptr, DaemonEvent_e event)
{
    DJIMotorInstance *motor = (DJIMotorInstance *)motor_ptr;
    uint16_t can_bus = motor->motor_can_instance->can_handle == &hcan1 ? 1 : 2;

    if (event == DAEMON_EVENT_OFFLINE_ENTER)
    {
        DJIMotorStop(motor);
        LOGWARNING("[dji_motor] motor lost, can bus [%d], id [%d]", can_bus, motor->motor_can_instance->tx_id);
    }
    else if (event == DAEMON_EVENT_OFFLINE_REMIND)
    {
        LOGWARNING("[dji_motor] motor still lost, can bus [%d], id [%d]", can_bus, motor->motor_can_instance->tx_id);
    }
    else if (event == DAEMON_EVENT_ONLINE_RECOVER)
    {
        LOGINFO("[dji_motor] motor recovered, can bus [%d], id [%d]", can_bus, motor->motor_can_instance->tx_id);
    }
}

// 电机初始化,返回一个电机实例
DJIMotorInstance *DJIMotorInit(Motor_Init_Config_s *config)
{
    DJIMotorInstance *instance = (DJIMotorInstance *)malloc(sizeof(DJIMotorInstance));
    memset(instance, 0, sizeof(DJIMotorInstance));

    // motor basic setting 电机基本设置
    instance->motor_type = config->motor_type;                         // 6020 or 2006 or 3508
    instance->motor_settings = config->controller_setting_init_config; // 正反转,闭环类型等
    instance->phy_cfg = config->phy_cfg;
    DJIMotorNormalizePhyCfg(instance->motor_type, &instance->phy_cfg);
    UnitLpf1Init(&instance->vel_lpf, SPEED_SMOOTH_COEF);
    UnitLpf1Init(&instance->cur_lpf, CURRENT_SMOOTH_COEF);
    UnitLpf1Init(&instance->tor_lpf, CURRENT_SMOOTH_COEF);

    /* 电机控制器初始化入口，配置三环 PID 与前馈指针 */
    // motor controller init 电机控制器初始化
    /* 初始化电流环 PID，使用配置中的 current_PID 参数 */
    PIDInit(&instance->motor_controller.current_PID, &config->controller_param_init_config.current_PID);
    /* 初始化速度环 PID，使用配置中的 speed_PID 参数 */
    PIDInit(&instance->motor_controller.speed_PID, &config->controller_param_init_config.speed_PID);
    /* 初始化角度环 PID，使用配置中的 angle_PID 参数 */
    PIDInit(&instance->motor_controller.angle_PID, &config->controller_param_init_config.angle_PID);
    /* 设置外部角度反馈指针，用于切换到 OTHER_FEED 来源 */
    instance->motor_controller.other_angle_feedback_ptr = config->controller_param_init_config.other_angle_feedback_ptr;
    /* 设置外部速度反馈指针，用于切换到 OTHER_FEED 来源 */
    instance->motor_controller.other_speed_feedback_ptr = config->controller_param_init_config.other_speed_feedback_ptr;
    /* 设置电流前馈指针，在计算电流环前加入前馈项 */
    instance->motor_controller.current_feedforward_ptr = config->controller_param_init_config.current_feedforward_ptr;
    /* 设置速度前馈指针，在计算速度环前加入前馈项 */
    instance->motor_controller.speed_feedforward_ptr = config->controller_param_init_config.speed_feedforward_ptr;
    /* 默认控制频率为1kHz，控制缓存初始化为0 */
    instance->motor_controller.control_freq = MOTOR_FREQ_1000HZ;
    instance->motor_controller.control_cache = 0;
    /* 预留扩展：后续添加速度、电流前馈控制器的更完善实现 */
    // 后续增加电机前馈控制器(速度和电流)

    // 电机分组,因为至多4个电机可以共用一帧CAN控制报文
    MotorSenderGrouping(instance, &config->can_init_config);

    // 注册电机到CAN总线
    config->can_init_config.can_module_callback = DecodeDJIMotor; // set callback
    config->can_init_config.id = instance;                        // set id,eq to address(it is identity)
    instance->motor_can_instance = CANRegister(&config->can_init_config);

    // 注册守护线程
    Daemon_Init_Config_s daemon_config = {
        .callback = DJIMotorDaemonCallback,
        .owner_id = instance,
        .reload_count = 2, // 20ms未收到数据则丢失
        .remind_count = DAEMON_REMIND_15S,
    };
    instance->daemon = DaemonRegister(&daemon_config);

    DJIMotorEnable(instance);
    dji_motor_instance[idx++] = instance;
    return instance;
}

/* 电流只能通过电机自带传感器监测,后续考虑加入力矩传感器应变片等 */
void DJIMotorChangeFeed(DJIMotorInstance *motor, Closeloop_Type_e loop, Feedback_Source_e type)
{
    if (loop == ANGLE_LOOP)
        motor->motor_settings.angle_feedback_source = type;
    else if (loop == SPEED_LOOP)
        motor->motor_settings.speed_feedback_source = type;
    else
        LOGERROR("[dji_motor] loop type error, check memory access and func param"); // 检查是否传入了正确的LOOP类型,或发生了指针越界
}

void DJIMotorStop(DJIMotorInstance *motor)
{
    motor->measure.speed_rpm = 0;
    motor->measure.real_current = 0;
    motor->fb.rot.vel_radps = 0.0f;
    motor->fb.rot.cur_ma = 0.0f;
    motor->fb.rot.tor_nm = 0.0f;
    motor->fb.out.vel_radps = 0.0f;
    motor->fb.out.cur_ma = 0.0f;
    motor->fb.out.tor_nm = 0.0f;
    motor->stop_flag = MOTOR_STOP;
}

void DJIMotorEnable(DJIMotorInstance *motor)
{
    motor->stop_flag = MOTOR_ENALBED;
}

/* 修改电机的实际闭环对象 */
void DJIMotorOuterLoop(DJIMotorInstance *motor, Closeloop_Type_e outer_loop)
{
    motor->motor_settings.outer_loop_type = outer_loop;
}

/* 设置电机控制频率 */
void DJIMotorSetFreq(DJIMotorInstance *motor, Motor_Control_Freq_e freq)
{
    if (motor != NULL)
    {
        motor->motor_controller.control_freq = freq;
    }
}

// 设置参考值
void DJIMotorSetRef(DJIMotorInstance *motor, float ref)
{
    motor->motor_controller.pid_ref = ref;
}

/* 计算单个电机的PID输出 */
static int16_t DJIMotorCompute(DJIMotorInstance *motor)
{
    Motor_Control_Setting_s *motor_setting = &motor->motor_settings;
    Motor_Controller_s *motor_controller = &motor->motor_controller;
    float pid_measure, pid_ref;

    /* 保存设定值,防止motor_controller->pid_ref在计算过程中被修改 */
    pid_ref = motor_controller->pid_ref;
    if (motor_setting->motor_reverse_flag == MOTOR_DIRECTION_REVERSE)
        pid_ref *= -1;

    // pid_ref会顺次通过被启用的闭环充当数据的载体
    // 计算位置环,只有启用位置环且外层闭环为位置时会计算速度环输出
    if ((motor_setting->close_loop_type & ANGLE_LOOP) && motor_setting->outer_loop_type == ANGLE_LOOP)
    {
        if (motor_setting->angle_feedback_source == OTHER_FEED)
            pid_measure = *motor_controller->other_angle_feedback_ptr;
        else
            pid_measure = motor->fb.out.pos_rad;
        // 更新pid_ref进入下一个环
        pid_ref = PIDCalculate(&motor_controller->angle_PID, pid_measure, pid_ref);
    }

    // 计算速度环,(外层闭环为速度或位置)且(启用速度环)时会计算速度环
    if ((motor_setting->close_loop_type & SPEED_LOOP) && (motor_setting->outer_loop_type & (ANGLE_LOOP | SPEED_LOOP)))
    {
        if (motor_setting->feedforward_flag & SPEED_FEEDFORWARD)
        {
            pid_ref += *motor_controller->speed_feedforward_ptr;
        }

        /* 速度环输入统一按输出轴角速度限幅 */
        pid_ref = DJIMotorClampSpeedRef(motor, pid_ref);

        if (motor_setting->speed_feedback_source == OTHER_FEED)
        {
            pid_measure = *motor_controller->other_speed_feedback_ptr;
        }
        else // MOTOR_FEED
        {
            pid_measure = motor->fb.out.vel_radps;
        }
        // 更新pid_ref进入下一个环
        pid_ref = PIDCalculate(&motor_controller->speed_PID, pid_measure, pid_ref);
    }

    // 计算电流环,目前只要启用了电流环就计算,不管外层闭环是什么,并且电流只有电机自身传感器的反馈
    if (motor_setting->feedforward_flag & CURRENT_FEEDFORWARD)
        pid_ref += *motor_controller->current_feedforward_ptr;
    if ((motor_setting->close_loop_type & CURRENT_LOOP) && (DJIMotorUsesRawTorqueCurrent(motor) == 0U))
    {
        pid_ref = PIDCalculate(&motor_controller->current_PID, motor->fb.out.cur_ma, pid_ref);
    }

    if (motor_setting->feedback_reverse_flag == FEEDBACK_DIRECTION_REVERSE)
        pid_ref *= -1;

    if (motor->stop_flag == MOTOR_STOP)
        return 0;

    return DJIMotorEncodeControlOutput(motor, pid_ref);
}

// 为所有电机实例计算三环PID,发送控制报文
void DJIMotorControl()
{
    static uint8_t tick_counter[DJI_MOTOR_CNT] = {0};

    uint8_t group, num;
    int16_t value;
    DJIMotorInstance *motor;
    Motor_Controller_s *motor_controller;

    // 遍历所有电机实例,进行串级PID的计算并设置发送报文的值
    for (size_t i = 0; i < idx; ++i)
    {
        uint8_t freq_idx;
        uint8_t period;
        motor = dji_motor_instance[i];
        motor_controller = &motor->motor_controller;

        tick_counter[i]++;

        /* 容错: 防止freq_idx越界导致访问FREQ_PERIOD_MS溢出 */
        freq_idx = (uint8_t)motor_controller->control_freq;
        if (freq_idx >= (uint8_t)(sizeof(FREQ_PERIOD_MS) / sizeof(FREQ_PERIOD_MS[0])))
            freq_idx = (uint8_t)MOTOR_FREQ_1000HZ;
        period = FREQ_PERIOD_MS[freq_idx];

        // 到达更新周期才执行PID，其他周期复用上次输出
        if (tick_counter[i] >= period)
        {
            tick_counter[i] = 0;
            motor_controller->control_cache = DJIMotorCompute(motor);
        }

        value = motor_controller->control_cache;
        if (motor->stop_flag == MOTOR_STOP)
            value = 0;

        group = motor->sender_group;
        num = motor->message_num;
        sender_assignment[group].tx_buff[2 * num] = (uint8_t)(value >> 8);
        sender_assignment[group].tx_buff[2 * num + 1] = (uint8_t)(value & 0x00ff);
    }

    // 遍历flag,检查是否要发送这一帧报文
#ifdef FDCAN
    for (size_t i = 0; i < 9; ++i)
#else
    for (size_t i = 0; i < 6; ++i)
#endif
    {
        if (sender_enable_flag[i])
        {
            CANTransmitTry(&sender_assignment[i]);
        }
    }
}
