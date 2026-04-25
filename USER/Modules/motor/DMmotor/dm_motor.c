/*******************************************************************************

                      版权所�?(C), 2025-2026, NCU_Roboteam

 *******************************************************************************
  �?�?�? dm_motor.c
  �?�?�?  20260113V1
  �?   �? 肖景�?
  生成日期:  2026�?1�?3�?
  功能描述: DM 电机中间层实现，提供控制帧发送与反馈帧解�?
  �?   �? �?

*******************************************************************************/

/********************************包含头文�?***********************************/
#include "dm_motor.h"
#include "main.h"

#include "bsp_log.h"
#include "cmsis_os2.h"
#include "memory.h"
#include "string.h"

/*******************************全局变量定义***********************************/

/********************************文件内变�?***********************************/

/*已注册电机实例表*/
static DMMotorDevInstance* __dm_motor_dev_instance[DM_MOTOR_DEV_CNT];


/*已注册电机数�*/
static uint8_t __dm_motor_dev_idx;

/********************************自定义函�?***********************************/
/**********************************************************************
  * @ 函数�? �?__DMMotorDevFloatToUint
  * @ 功能说明�?浮点到无符号整型线性映射（用于 MIT 模式打包�?
  * @ 参数    �?x 浮点值；x_min/x_max 映射范围；bits 位宽
  * @ 返回�? �?uint16_t 映射后的无符号�?
  * @ 涉及变量�?�?
  ********************************************************************/
static uint16_t __DMMotorDevFloatToUint(float x, float x_min, float x_max, uint8_t bits)
{
    
    /*将浮点值映射到 [0, 2^bits-1]*/
    float span = x_max - x_min;
    float offset = x_min;
    return (uint16_t)((x - offset) * ((float)((1u << bits) - 1u)) / span);
}

/**********************************************************************
  * @ 函数�? �?__DMMotorDevUintToFloat
  * @ 功能说明�?无符号整型到浮点线性反映射（用于反馈解析）
  * @ 参数    �?x_int 无符号值；x_min/x_max 映射范围；bits 位宽
  * @ 返回�? �?float 反映射后的浮点�?
  * @ 涉及变量�?�?
  ********************************************************************/
static float __DMMotorDevUintToFloat(uint16_t x_int, float x_min, float x_max, uint8_t bits)
{
    
    /*�?[0, 2^bits-1] 反映射为 [x_min, x_max]*/
    float span = x_max - x_min;
    float offset = x_min;
    return ((float)x_int) * span / ((float)((1u << bits) - 1u)) + offset;
}

/**********************************************************************
  * @ 函数�? �?__DMMotorDevModeOffset
  * @ 功能说明�?根据控制模式返回 CAN ID 偏移
  * @ 参数    �?mode 控制模式
  * @ 返回�? �?uint16_t 偏移�?
  * @ 涉及变量�?�?
  ********************************************************************/
static uint16_t __DMMotorDevModeOffset(DM_ControlMode_e mode)
{
    
    /*MIT/位置速度/速度/PSI �?CAN ID 偏移*/
    switch (mode)
    {
    case DM_MODE_MIT:
        return (uint16_t)DM_MIT_ID_OFFSET;
    case DM_MODE_POS:
        return (uint16_t)DM_POS_ID_OFFSET;
    case DM_MODE_SPD:
        return (uint16_t)DM_SPD_ID_OFFSET;
    case DM_MODE_PSI:
        return (uint16_t)DM_PSI_ID_OFFSET;
    default:
        return (uint16_t)DM_MIT_ID_OFFSET;
    }
}

/**********************************************************************
  * @ 函数�? �?__DMMotorDevUpdateTxId
  * @ 功能说明�?更新 CANInstance 的发�?ID（与当前模式匹配�?
  * @ 参数    �?motor 电机实例
  * @ 返回�? �?�?
  * @ 涉及变量�?motor->can_instance
  ********************************************************************/
static void __DMMotorDevUpdateTxId(DMMotorDevInstance* motor)
{
    uint16_t tx_id;
    
    /*发�?ID = motor_id + mode_offset*/
    tx_id = (uint16_t)(motor->motor_can_id + __DMMotorDevModeOffset(motor->command.mode));
    
    /*同步更新 CANInstance 的发送头配置*/
    motor->can_instance->tx_id = tx_id;

#ifdef FDCAN
    motor->can_instance->txconf.Identifier = tx_id;
#else
    motor->can_instance->txconf.StdId = tx_id;
#endif
}

/**********************************************************************
  * @ 函数�? �?__DMMotorDevSendCmd
  * @ 功能说明�?发�?DM 命令帧（0xFF... + CMD�?
  * @ 参数    �?motor 电机实例；cmd 命令�?
  * @ 返回�? �?�?
  * @ 涉及变量�?motor->can_instance->tx_buff
  ********************************************************************/
static void __DMMotorDevSendCmd(DMMotorDevInstance* motor, DM_Command_e cmd)
{
    
    /*命令帧固�?8 字节，前 7 字节 0xFF，最�?1 字节为命令码*/
    memset(motor->can_instance->tx_buff, 0xFF, 7);
    motor->can_instance->tx_buff[7] = (uint8_t)cmd;
    
    /*命令帧长度为 8*/
    CANSetDLC(motor->can_instance, 8);
    CANTransmit(motor->can_instance, 5);
}

/**********************************************************************
  * @ 函数�? �?__DMMotorDevDecode
  * @ 功能说明�?DM 反馈帧解析回调（位置/速度/扭矩与温度）
  * @ 参数    �?can_inst CAN 实例指针
  * @ 返回�? �?�?
  * @ 涉及变量�?motor->measure
  ********************************************************************/
static void __DMMotorDevDecode(CANInstance* can_inst)
{
    DMMotorDevInstance* motor;
    DM_MotorMeasure_s* measure;
    uint8_t* rxbuff;
    uint16_t p_int;
    uint16_t v_int;
    uint16_t t_int;
    
    /*取回实例指针并刷新守护进�*/
    motor = (DMMotorDevInstance*)can_inst->id;
    measure = &motor->measure;
    rxbuff = can_inst->rx_buff;
    DaemonReload(motor->daemon);
    
    /*按手册格式解析：D0=ID|ERR<<4，D1-2=POS，D3-4=VEL，D4-5=T，D6-7=温度*/
    measure->id = (uint8_t)(rxbuff[0] & 0x0Fu);
    measure->err = (uint8_t)((rxbuff[0] >> 4) & 0x0Fu);

    p_int = (uint16_t)((rxbuff[1] << 8) | rxbuff[2]);
    v_int = (uint16_t)((rxbuff[3] << 4) | (rxbuff[4] >> 4));
    t_int = (uint16_t)(((rxbuff[4] & 0x0Fu) << 8) | rxbuff[5]);

    measure->position = __DMMotorDevUintToFloat(p_int, -motor->p_max_abs, motor->p_max_abs, 16);
    measure->velocity = __DMMotorDevUintToFloat(v_int, -motor->v_max_abs, motor->v_max_abs, 12);
    measure->torque = __DMMotorDevUintToFloat(t_int, -motor->t_max_abs, motor->t_max_abs, 12);

    measure->t_mos = (float)rxbuff[6];
    measure->t_rotor = (float)rxbuff[7];
    motor->fb.out.pos_rad = measure->position;
    motor->fb.out.vel_radps = measure->velocity;
    motor->fb.out.tor_nm = measure->torque;
    motor->fb.out.tmp_c = measure->t_mos;
    motor->fb.has_out = 1U;
    motor->fb.has_rot = 0U;
}

/**********************************************************************
  * @ 函数�? �?__DMMotorDevLostCallback
  * @ 功能说明�?守护进程丢失回调（电机离线处理）
  * @ 参数    �?motor_ptr 电机实例指针
  * @ 返回�? �?�?
  * @ 涉及变量�?�?
  ********************************************************************/
static void __DMMotorDevLostCallback(void* motor_ptr)
{
    DMMotorDevInstance* motor;
    
    /*离线时仅打印告警，策略交由上层决�*/
    motor = (DMMotorDevInstance*)motor_ptr;
    LOGWARNING("[dm_motor] motor lost, rx_id: %d", (int)motor->master_id);
}

/**********************************************************************
  * @ 函数�? �?DMMotorDevInit
  * @ 功能说明�?注册一�?DM 电机实例，绑�?CAN 回调与守护进�?
  * @ 参数    �?config 初始化参�?
  * @ 返回�? �?DMMotorDevInstance* 实例指针
  * @ 涉及变量�?__dm_motor_dev_instance[]
  ********************************************************************/
DMMotorDevInstance* DMMotorDevInit(DM_MotorDev_Init_Config_s* config)
{
    DMMotorDevInstance* motor;
    Daemon_Init_Config_s daemon_config;
    
    /*注册数量检�*/
    if (__dm_motor_dev_idx >= DM_MOTOR_DEV_CNT)
    {
        while (1)
        {
            LOGERROR("[dm_motor] motor dev instance exceeded MAX num");
        }
    }
    
    /*分配并清零实�*/
    motor = (DMMotorDevInstance*)malloc(sizeof(DMMotorDevInstance));
    memset(motor, 0, sizeof(DMMotorDevInstance));
    
    /*基础参数初始�*/
    motor->motor_can_id = config->motor_can_id;
    motor->master_id = config->master_id;
    motor->p_max_abs = (config->p_max_abs > 0.0f) ? config->p_max_abs : DM_DEFAULT_P_MAX_ABS;
    motor->v_max_abs = (config->v_max_abs > 0.0f) ? config->v_max_abs : DM_DEFAULT_V_MAX_ABS;
    motor->t_max_abs = (config->t_max_abs > 0.0f) ? config->t_max_abs : DM_DEFAULT_T_MAX_ABS;
    
    /*默认 速度 模式*/
    motor->command.mode = DM_MODE_POS;
    
    /*绑定 CAN 接收回调与实例指针（rx_id 使用 master_id�*/
    config->can_init_config.can_module_callback = __DMMotorDevDecode;
    config->can_init_config.id = motor;
    config->can_init_config.rx_id = motor->master_id;
    config->can_init_config.tx_id = (uint32_t)(motor->motor_can_id + __DMMotorDevModeOffset(motor->command.mode));
    motor->can_instance = CANRegister(&config->can_init_config);
    
    /*注册守护进程*/
    daemon_config.callback = __DMMotorDevLostCallback;
    daemon_config.owner_id = motor;
    daemon_config.reload_count = 10;
    motor->daemon = DaemonRegister(&daemon_config);
    motor->motor_daemon = motor->daemon;

    DMMotorDevEnable(motor);
    
    /*加入实例�*/
    __dm_motor_dev_instance[__dm_motor_dev_idx++] = motor;
    return motor;
}

/**********************************************************************
  * @ 函数�? �?DMMotorDevSetMode
  * @ 功能说明�?切换模式并清零指令缓存（按手册切换时会清零）
  * @ 参数    �?motor 电机实例；mode 模式
  * @ 返回�? �?�?
  * @ 涉及变量�?motor->command
  ********************************************************************/
void DMMotorDevSetMode(DMMotorDevInstance* motor, DM_ControlMode_e mode)
{
    motor->command.mode = mode;
    motor->command.p_des = 0.0f;
    motor->command.v_des = 0.0f;
    motor->command.t_ff = 0.0f;
    motor->command.kp = 0.0f;
    motor->command.kd = 0.0f;
    motor->command.cur = 0.0f;

    __DMMotorDevUpdateTxId(motor);
    __DMMotorDevSendCmd(motor, DM_CMD_ENABLE);
}

void DMMotorDevEnable(DMMotorDevInstance* motor)
{
    motor->stop_flag = MOTOR_ENALBED;
    __DMMotorDevSendCmd(motor, DM_CMD_ENABLE);
}

/**********************************************************************
  * @ 函数�? �?DMMotorDevDisable
  * @ 功能说明�?发送失能命令并停止响应控制�?
  * @ 参数    �?motor 电机实例
  * @ 返回�? �?�?
  * @ 涉及变量�?motor->stop_flag
  ********************************************************************/
void DMMotorDevDisable(DMMotorDevInstance* motor)
{
    motor->stop_flag = MOTOR_STOP;
    __DMMotorDevSendCmd(motor, DM_CMD_DISABLE);
}

/**********************************************************************
  * @ 函数�? �?DMMotorDevZeroPosition
  * @ 功能说明�?将当前位置设为零�?
  * @ 参数    �?motor 电机实例
  * @ 返回�? �?�?
  * @ 涉及变量�?�?
  ********************************************************************/
void DMMotorDevZeroPosition(DMMotorDevInstance* motor)
{
    __DMMotorDevSendCmd(motor, DM_CMD_ZERO_POSITION);
}

/**********************************************************************
  * @ 函数�? �?DMMotorDevClearError
  * @ 功能说明�?清除电机错误
  * @ 参数    �?motor 电机实例
  * @ 返回�? �?�?
  * @ 涉及变量�?�?
  ********************************************************************/
void DMMotorDevClearError(DMMotorDevInstance* motor)
{
    __DMMotorDevSendCmd(motor, DM_CMD_CLEAR_ERROR);
}

/**********************************************************************
  * @ 函数�? �?DMMotorDevSetMIT
  * @ 功能说明�?设置 MIT 模式命令
  * @ 参数    �?motor 电机实例；p_des/v_des/kp/kd/t_ff 目标�?
  * @ 返回�? �?�?
  * @ 涉及变量�?motor->command
  ********************************************************************/
void DMMotorDevSetMIT(DMMotorDevInstance* motor, float p_des, float v_des, float kp, float kd, float t_ff)
{
    motor->command.mode = DM_MODE_MIT;
    motor->command.p_des = p_des;
    motor->command.v_des = v_des;
    motor->command.kp = kp;
    motor->command.kd = kd;
    motor->command.t_ff = t_ff;
    __DMMotorDevUpdateTxId(motor);
}

/**********************************************************************
  * @ 函数�? �?DMMotorDevSetPosSpeed
  * @ 功能说明�?设置位置速度模式命令
  * @ 参数    �?motor 电机实例；p_des 位置；v_des 速度上限
  * @ 返回�? �?�?
  * @ 涉及变量�?motor->command
  ********************************************************************/
void DMMotorDevSetPosSpeed(DMMotorDevInstance* motor, float p_des, float v_des)
{
    motor->command.mode = DM_MODE_POS;
    motor->command.p_des = p_des;
    motor->command.v_des = v_des;
    __DMMotorDevUpdateTxId(motor);
}

/**********************************************************************
  * @ 函数�? �?DMMotorDevSetSpeed
  * @ 功能说明�?设置速度模式命令
  * @ 参数    �?motor 电机实例；v_des 速度
  * @ 返回�? �?�?
  * @ 涉及变量�?motor->command
  ********************************************************************/
void DMMotorDevSetSpeed(DMMotorDevInstance* motor, float v_des)
{
    motor->command.v_des = v_des;
}

/**********************************************************************
  * @ 函数�? �?DMMotorDevSetPSI
  * @ 功能说明�?设置 PSI 模式命令（pos float + vel*100 u16 + cur*10000 u16�?
  * @ 参数    �?motor 电机实例；p_des 位置；v_des 速度；cur 电流
  * @ 返回�? �?�?
  * @ 涉及变量�?motor->command
  ********************************************************************/
void DMMotorDevSetPSI(DMMotorDevInstance* motor, float p_des, float v_des, float cur)
{
    motor->command.mode = DM_MODE_PSI;
    motor->command.p_des = p_des;
    motor->command.v_des = v_des;
    motor->command.cur = cur;
    __DMMotorDevUpdateTxId(motor);
}

/**********************************************************************
  * @ 函数�? �?DMMotorDevStop
  * @ 功能说明�?停止输出（Control 将发送零输出�?
  * @ 参数    �?motor 电机实例
  * @ 返回�? �?�?
  * @ 涉及变量�?motor->stop_flag
  ********************************************************************/
void DMMotorDevStop(DMMotorDevInstance* motor)
{
    motor->stop_flag = MOTOR_STOP;
}

/**********************************************************************
  * @ 函数�? �?DMMotorDevResume
  * @ 功能说明�?恢复输出
  * @ 参数    �?motor 电机实例
  * @ 返回�? �?�?
  * @ 涉及变量�?motor->stop_flag
  ********************************************************************/
void DMMotorDevResume(DMMotorDevInstance* motor)
{
    motor->stop_flag = MOTOR_ENALBED;
}

/**********************************************************************
  * @ 函数�? �?DMMotorDevWriteParam
  * @ 功能说明�?写入参数到电�?RAM（掉电丢失）
  * @ 参数    �?motor 电机实例；rid 寄存器ID；value 参数�?
  * @ 返回�? �?�?
  * @ 涉及变量�?�?
  ********************************************************************/
void DMMotorDevWriteParam(DMMotorDevInstance* motor, uint8_t rid, float value)
{
    uint8_t data[8];
    uint32_t origin_std_id;

    /* 构造数据帧：CANID_L, CANID_H, 0x55, RID, Value(4B) */
    data[0] = (uint8_t)(motor->motor_can_id & 0xFF);
    data[1] = (uint8_t)((motor->motor_can_id >> 8) & 0xFF);
    data[2] = 0x55;
    data[3] = rid;
    memcpy(&data[4], &value, 4);

    /* 临时修改发�?ID �?0x7FF 并发�?*/
    origin_std_id = motor->can_instance->txconf.StdId;
    motor->can_instance->txconf.StdId = 0x7FF;
    
    CANTransmitEx(motor->can_instance, data, 8);
    
    /* 恢复发�?ID */
    motor->can_instance->txconf.StdId = origin_std_id;
}

/**********************************************************************
  * @ 函数�? �?DMMotorDevWriteParam_Uint32_t(temp)
  * @ 功能说明�?写入参数到电�?RAM（掉电丢失）
  * @ 参数    �?motor 电机实例；rid 寄存器ID；value 参数�?
  * @ 返回�? �?�?
  * @ 涉及变量�?�?
  ********************************************************************/
void DMMotorDevWriteParam_Uint32_t(DMMotorDevInstance* motor, uint8_t rid, uint32_t value)
{
    uint8_t data[8];
    uint32_t origin_std_id;

    /* 构造数据帧：CANID_L, CANID_H, 0x55, RID, Value(4B) */
    data[0] = (uint8_t)(motor->motor_can_id & 0xFF);
    data[1] = (uint8_t)((motor->motor_can_id >> 8) & 0xFF);
    data[2] = 0x55;
    data[3] = rid;
    memcpy(&data[4], &value, 4);

    /* 临时修改发�?ID �?0x7FF 并发�?*/
    origin_std_id = motor->can_instance->txconf.StdId;
    motor->can_instance->txconf.StdId = 0x7FF;
    
    CANTransmitEx(motor->can_instance, data, 8);
    
    /* 恢复发�?ID */
    motor->can_instance->txconf.StdId = origin_std_id;
}

void DMMotorDevReadParam(DMMotorDevInstance* motor, uint8_t rid)
{
    uint8_t data[8] = {0}; // 只需要发4字节，但CANTransmitEx通常处理8字节，多余的�?即可
    uint32_t origin_std_id;
    
    data[0] = (uint8_t)(motor->motor_can_id & 0xFF);
    data[1] = (uint8_t)((motor->motor_can_id >> 8) & 0xFF);
    data[2] = 0x33;
    data[3] = rid;
    
    origin_std_id = motor->can_instance->txconf.StdId;
    motor->can_instance->txconf.StdId = 0x7FF;
    CANTransmitEx(motor->can_instance, data, 4); // 发�?字节
    motor->can_instance->txconf.StdId = origin_std_id;
}

void DMMotorDevSaveParam(DMMotorDevInstance* motor)
{
    uint8_t data[8] = {0};
    uint32_t origin_std_id;
    
    data[0] = (uint8_t)(motor->motor_can_id & 0xFF);
    data[1] = (uint8_t)((motor->motor_can_id >> 8) & 0x07);
    data[2] = 0xAA;
    data[3] = 0x01; // 固定�?0x01
    
    origin_std_id = motor->can_instance->txconf.StdId;
    motor->can_instance->txconf.StdId = 0x7FF;
    CANTransmitEx(motor->can_instance, data, 4);
    motor->can_instance->txconf.StdId = origin_std_id;
}

void DMMotorDevSetSpeedPID(DMMotorDevInstance* motor, float kp, float ki)
{
    DMMotorDevWriteParam(motor, DM_RID_KP_ASR, kp);
    /* 延时，避免连续写入过�?*/
    //osDelay(10);
    DMMotorDevWriteParam(motor, DM_RID_KI_ASR, ki);
}

void DMMotorDevSetPosPID(DMMotorDevInstance* motor, float kp, float ki)
{
    DMMotorDevWriteParam(motor, DM_RID_KP_APR, kp);
    /* 延时，避免连续写入过�?*/
    //osDelay(10);
    DMMotorDevWriteParam(motor, DM_RID_KI_APR, ki);
}


/**********************************************************************
  * @ 函数�? �?DMMotorDevControl
  * @ 功能说明�?统一发送已注册电机的控制帧
  * @ 参数    �?�?
  * @ 返回�? �?�?
  * @ 涉及变量�?__dm_motor_dev_instance[]
  ********************************************************************/
void DMMotorDevControl(void)
{
    DMMotorDevInstance* motor;
    DM_MotorCommand_s* cmd;
    uint16_t p_uint;
    uint16_t v_uint;
    uint16_t t_uint;
    uint16_t kp_uint;
    uint16_t kd_uint;
    uint16_t u16_vel;
    uint16_t u16_cur;

    for (uint8_t i = 0; i < __dm_motor_dev_idx; i++)
    {
        motor = __dm_motor_dev_instance[i];
        cmd = &motor->command;
        
        /*根据模式设置 DLC*/
        if (cmd->mode == DM_MODE_SPD)
            CANSetDLC(motor->can_instance, 4);
        else
            CANSetDLC(motor->can_instance, 8);

        if (cmd->mode == DM_MODE_MIT)
        {
            /*Stop 时输出扭矩置�*/
            if (motor->stop_flag == MOTOR_STOP)
                cmd->t_ff = 0.0f;

            /*限幅并映射（Kp/Kd 使用固定范围�*/
            if (cmd->kp < DM_KP_MIN) cmd->kp = DM_KP_MIN;
            if (cmd->kp > DM_KP_MAX) cmd->kp = DM_KP_MAX;
            if (cmd->kd < DM_KD_MIN) cmd->kd = DM_KD_MIN;
            if (cmd->kd > DM_KD_MAX) cmd->kd = DM_KD_MAX;

            if (cmd->p_des < -motor->p_max_abs) cmd->p_des = -motor->p_max_abs;
            if (cmd->p_des > motor->p_max_abs) cmd->p_des = motor->p_max_abs;
            if (cmd->v_des < -motor->v_max_abs) cmd->v_des = -motor->v_max_abs;
            if (cmd->v_des > motor->v_max_abs) cmd->v_des = motor->v_max_abs;
            if (cmd->t_ff < -motor->t_max_abs) cmd->t_ff = -motor->t_max_abs;
            if (cmd->t_ff > motor->t_max_abs) cmd->t_ff = motor->t_max_abs;

            p_uint = __DMMotorDevFloatToUint(cmd->p_des, -motor->p_max_abs, motor->p_max_abs, 16);
            v_uint = __DMMotorDevFloatToUint(cmd->v_des, -motor->v_max_abs, motor->v_max_abs, 12);
            t_uint = __DMMotorDevFloatToUint(cmd->t_ff, -motor->t_max_abs, motor->t_max_abs, 12);
            kp_uint = __DMMotorDevFloatToUint(cmd->kp, DM_KP_MIN, DM_KP_MAX, 12);
            kd_uint = __DMMotorDevFloatToUint(cmd->kd, DM_KD_MIN, DM_KD_MAX, 12);

            motor->can_instance->tx_buff[0] = (uint8_t)(p_uint >> 8);
            motor->can_instance->tx_buff[1] = (uint8_t)(p_uint);
            motor->can_instance->tx_buff[2] = (uint8_t)(v_uint >> 4);
            motor->can_instance->tx_buff[3] = (uint8_t)(((v_uint & 0x0Fu) << 4) | (kp_uint >> 8));
            motor->can_instance->tx_buff[4] = (uint8_t)(kp_uint);
            motor->can_instance->tx_buff[5] = (uint8_t)(kd_uint >> 4);
            motor->can_instance->tx_buff[6] = (uint8_t)(((kd_uint & 0x0Fu) << 4) | (t_uint >> 8));
            motor->can_instance->tx_buff[7] = (uint8_t)(t_uint);
        }
        else if (cmd->mode == DM_MODE_POS)
        {
            /*位置速度模式：p_des float + v_des float，小�*/
            memcpy(&motor->can_instance->tx_buff[0], &cmd->p_des, 4);
            memcpy(&motor->can_instance->tx_buff[4], &cmd->v_des, 4);
        }
        else if (cmd->mode == DM_MODE_SPD)
        {
            
            /*速度模式：v_des float，小�*/
            if (motor->stop_flag == MOTOR_STOP)
                cmd->v_des = 0.0f;
            memcpy(&motor->can_instance->tx_buff[0], &cmd->v_des, 4);
        }
        else
        {
            /*PSI 模式：pos float + vel*100 u16 + cur*10000 u16*/
            if (motor->stop_flag == MOTOR_STOP)
                cmd->cur = 0.0f;
            u16_vel = (uint16_t)(cmd->v_des * 100.0f);
            u16_cur = (uint16_t)(cmd->cur * 10000.0f);
            memcpy(&motor->can_instance->tx_buff[0], &cmd->p_des, 4);
            memcpy(&motor->can_instance->tx_buff[4], &u16_vel, 2);
            memcpy(&motor->can_instance->tx_buff[6], &u16_cur, 2);
        }

        CANTransmit(motor->can_instance, 1);
    }
}

/******************************** 文件结束 ************************************/


