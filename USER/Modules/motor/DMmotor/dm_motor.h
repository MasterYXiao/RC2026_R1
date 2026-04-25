/*******************************************************************************

                      版权所有 (C), 2025-2026, NCU_Roboteam

 *******************************************************************************
  文 件 名: dm_motor.h
  版 本 号:  20260113V1
  作    者: 肖景煊
  生成日期:  2026年01月13日
  功能描述: DM 电机中间层接口定义（对齐工程 CAN/Daemon 框架）
  补    充: 无

*******************************************************************************/

/****************************头文件开头必备内容********************************/
#ifndef DM_MOTOR_H
#define DM_MOTOR_H

/********************************包含头文件************************************/
#include <stdint.h>

#include "bsp_can.h"
#include "daemon.h"
#include "motor_def.h"

/*******************************文件内宏定义***********************************/

/* DM电机速度环PID参数默认值 */
#define DM_SPEED_LOOP_KP 2.0f
#define DM_SPEED_LOOP_KI 0.2f

/*DM 电机最大注册数量*/
#define DM_MOTOR_DEV_CNT 12


/*DM 不同控制模式对应 CAN ID 偏移*/
#define DM_MIT_ID_OFFSET 0x000u
#define DM_POS_ID_OFFSET 0x100u
#define DM_SPD_ID_OFFSET 0x200u
#define DM_PSI_ID_OFFSET 0x300u


/*MIT 模式下 Kp/Kd 合法范围*/
#define DM_KP_MIN 0.0f
#define DM_KP_MAX 500.0f
#define DM_KD_MIN 0.0f
#define DM_KD_MAX 5.0f


/*默认映射范围，若上位机未修改 PMAX/VMAX/TMAX 可使用默认值*/
#define DM_DEFAULT_P_MAX_ABS 12.5f
#define DM_DEFAULT_V_MAX_ABS 45.0f
#define DM_DEFAULT_T_MAX_ABS 18.0f

/*DM 电机寄存器地址 (RID)*/
#define DM_RID_UV_VALUE     0
#define DM_RID_KT_VALUE     1
#define DM_RID_OT_VALUE     2
#define DM_RID_OC_VALUE     3
#define DM_RID_ACC          4
#define DM_RID_DEC          5
#define DM_RID_MAX_SPD      6
#define DM_RID_MST_ID       7
#define DM_RID_ESC_ID       8
#define DM_RID_TIMEOUT      9
#define DM_RID_CMODE        10
#define DM_RID_DAMP         11
#define DM_RID_INERTIA      12
#define DM_RID_HW_VER       13
#define DM_RID_SW_VER       14
#define DM_RID_SN           15
#define DM_RID_NPP          16
#define DM_RID_RS           17
#define DM_RID_LS           18
#define DM_RID_FLUX         19
#define DM_RID_GR           20
#define DM_RID_PMAX         21
#define DM_RID_VMAX         22
#define DM_RID_TMAX         23
#define DM_RID_I_BW         24
#define DM_RID_KP_ASR       25
#define DM_RID_KI_ASR       26
#define DM_RID_KP_APR       27
#define DM_RID_KI_APR       28
#define DM_RID_OV_VALUE     29
#define DM_RID_GREF         30
#define DM_RID_DETA         31
#define DM_RID_V_BW         32
#define DM_RID_IQ_CL        33
#define DM_RID_VL_CL        34
#define DM_RID_CAN_BR       35
#define DM_RID_SUB_VER      36
#define DM_RID_U_OFF        50
#define DM_RID_V_OFF        51
#define DM_RID_K1           52
#define DM_RID_K2           53
#define DM_RID_M_OFF        54
#define DM_RID_DIR          55
#define DM_RID_P_M          80
#define DM_RID_X_OUT        81

/*******************************文件内结构体***********************************/

/*DM 电机控制模式*/
typedef enum
{
    DM_MODE_MIT = 0,
    DM_MODE_POS = 1,
    DM_MODE_SPD = 2,
    DM_MODE_PSI = 3,
} DM_ControlMode_e;

/*DM 电机命令码（最后一字节）*/
typedef enum
{
    DM_CMD_ENABLE = 0xFC,
    DM_CMD_DISABLE = 0xFD,
    DM_CMD_ZERO_POSITION = 0xFE,
    DM_CMD_CLEAR_ERROR = 0xFB,
} DM_Command_e;

/*DM 电机反馈量（单位与手册一致：rad、rad/s、Nm、℃）*/
typedef struct
{
    uint8_t id;
    uint8_t err;
    float position;
    float velocity;
    float torque;
    float t_mos;
    float t_rotor;
} DM_MotorMeasure_s;

/*DM 电机控制指令缓存（由上层填充，Control 函数统一发送）*/
typedef struct
{
    DM_ControlMode_e mode;
    float p_des;
    float v_des;
    float t_ff;
    float kp;
    float kd;
    float cur;
} DM_MotorCommand_s;

/*DM 电机初始化配置（CAN 句柄与滤波由 can_init_config 提供）*/
typedef struct
{
    CAN_Init_Config_s can_init_config;
    uint16_t motor_can_id;
    uint16_t master_id;
    float p_max_abs;
    float v_max_abs;
    float t_max_abs;
} DM_MotorDev_Init_Config_s;


/*DM 电机实例（与工程 CANInstance/DaemonInstance 对齐）*/
typedef struct
{
    uint16_t motor_can_id;
    uint16_t master_id;
    float p_max_abs;
    float v_max_abs;
    float t_max_abs;
    DM_MotorMeasure_s measure;
    DM_MotorCommand_s command;
    MotorFb_t fb;
    Motor_Control_Setting_s motor_settings;
    float pid_ref;
    float position_speed_limit_radps;
    Motor_Working_Type_e stop_flag;
    CANInstance* can_instance;
    DaemonInstance* daemon;
    DaemonInstance* motor_daemon;
} DMMotorDevInstance;


/*******************************全局变量声明***********************************/

/********************************自定义函数************************************/

/*注册一个 DM 电机实例并绑定 CAN 回调*/
DMMotorDevInstance* DMMotorDevInit(DM_MotorDev_Init_Config_s* config);

/*切换控制模式（切换时清零命令并更新发送 CAN ID）*/
void DMMotorDevSetMode(DMMotorDevInstance* motor, DM_ControlMode_e mode);

/*进入使能模式并允许响应指令*/
void DMMotorDevEnable(DMMotorDevInstance* motor);

/*退出使能模式并停止响应指令*/
void DMMotorDevDisable(DMMotorDevInstance* motor);

/*将当前输出轴位置置为零位*/
void DMMotorDevZeroPosition(DMMotorDevInstance* motor);

/*清除电机过热等错误*/
void DMMotorDevClearError(DMMotorDevInstance* motor);

/*MIT 模式设置：p_des/v_des/kp/kd/t_ff*/
void DMMotorDevSetMIT(DMMotorDevInstance* motor, float p_des, float v_des, float kp, float kd, float t_ff);

/*位置速度模式设置：p_des/v_des*/
void DMMotorDevSetPosSpeed(DMMotorDevInstance* motor, float p_des, float v_des);

/*速度模式设置：v_des*/
void DMMotorDevSetSpeed(DMMotorDevInstance* motor, float v_des);

/*PSI 模式设置：p_des/v_des/cur（参考备份驱动实现）*/
void DMMotorDevSetPSI(DMMotorDevInstance* motor, float p_des, float v_des, float cur);

/*停止输出（仍保留使能状态，输出由 Control 置零）*/
void DMMotorDevStop(DMMotorDevInstance* motor);

/*恢复输出*/
void DMMotorDevResume(DMMotorDevInstance* motor);

/*遍历已注册电机并发送控制帧（建议放入周期任务中调用）*/
void DMMotorDevControl(void);

/*写入参数到电机 RAM（掉电丢失）*/
void DMMotorDevWriteParam(DMMotorDevInstance* motor, uint8_t rid, float value);

void DMMotorDevWriteParam_Uint32_t(DMMotorDevInstance* motor, uint8_t rid, uint32_t value);

void DMMotorDevReadParam(DMMotorDevInstance* motor, uint8_t rid);

void DMMotorDevSaveParam(DMMotorDevInstance* motor);

void DMMotorDevSetSpeedPID(DMMotorDevInstance* motor, float kp, float ki);

void DMMotorDevSetPosPID(DMMotorDevInstance* motor, float kp, float ki);


/******************************** 文件结束 ************************************/
#endif
