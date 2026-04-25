#ifndef DMMOTOR_H
#define DMMOTOR_H
#include <stdint.h>
#include "bsp_can.h"
#include "motor_def.h"
#include "daemon.h"

#define DM_MOTOR_CNT 4U

#define DM_MIT_ID_OFFSET          0x000U
#define DM_POS_ID_OFFSET          0x100U
#define DM_SPD_ID_OFFSET          0x200U
#define DM_PSI_ID_OFFSET          0x300U

#define DM_DEFAULT_P_MAX_ABS      12.5f
#define DM_DEFAULT_V_MAX_ABS      45.0f
#define DM_DEFAULT_T_MAX_ABS      18.0f
#define DM_DEFAULT_POS_LIMIT_RADPS 6.0f
#define DM_POS_LIMIT_MAX_RADPS    100.0f

#define DM_RID_CTRL_MODE          10U

typedef struct 
{
    uint8_t id;
    uint8_t state;
    float velocity;
    float last_position;
    float position;
    float torque;
    float T_Mos;
    float T_Rotor;
    int32_t total_round;
}DM_Motor_Measure_s;

typedef enum
{
    DM_CONTROL_MODE_MIT = 1U,
    DM_CONTROL_MODE_POSITION_SPEED = 2U,
    DM_CONTROL_MODE_SPEED = 3U,
    DM_CONTROL_MODE_PSI = 4U,
}DM_Control_Mode_e;

typedef struct 
{
    uint16_t motor_can_id;
    uint16_t master_id;
    float p_max_abs;
    float v_max_abs;
    float t_max_abs;
    float position_speed_limit_radps;
    DM_Control_Mode_e control_mode;
    DM_Motor_Measure_s measure;
    MotorFb_t fb;
    MotorPhyCfg_t phy_cfg;
    Motor_Control_Setting_s motor_settings;
    float *other_angle_feedback_ptr;
    float *other_speed_feedback_ptr;
    float *speed_feedforward_ptr;
    float *current_feedforward_ptr;
    float pid_ref;
    Motor_Working_Type_e stop_flag;
    CANInstance *motor_can_instace;
    DaemonInstance* motor_daemon;
}DMMotorInstance;

typedef enum
{
    DM_CMD_MOTOR_MODE = 0xfc,   // 使能,会响应指令
    DM_CMD_RESET_MODE = 0xfd,   // 停止
    DM_CMD_ZERO_POSITION = 0xfe, // 将当前的位置设置为编码器零位
    DM_CMD_CLEAR_ERROR = 0xfb // 清除电机过热错误
}DMMotor_Mode_e;

DMMotorInstance *DMMotorInit(Motor_Init_Config_s *config);

void DMMotorSetRef(DMMotorInstance *motor, float ref);

void DMMotorOuterLoop(DMMotorInstance *motor,Closeloop_Type_e closeloop_type);

void DMMotorEnable(DMMotorInstance *motor);

void DMMotorStop(DMMotorInstance *motor);
void DMMotorCaliEncoder(DMMotorInstance *motor);
void DMMotorControlInit();
#endif // !DMMOTOR
