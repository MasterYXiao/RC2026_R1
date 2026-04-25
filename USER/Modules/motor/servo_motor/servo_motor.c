#include "servo_motor.h"
#include "stdlib.h"
#include <string.h>  /* for memcpy, memset */
#include "bsp_log.h"

uint8_t servo_angle_read[6]={0x55 ,0x55 ,0x04, 0x15 ,0x01 ,0x01 ,};
uint8_t servo_angle_write[16]={0x55 ,0x55, 0x08, 0x03, 0x01 ,0xF4 ,0x01 ,0x01 ,0x20 ,0x03,0x55 ,0x55 ,0x04, 0x15 ,0x01 ,0x01 ,};
uint8_t servo_unload[6]={0x55,0x55,0x04,0x14,0x01,0x01};

/*第二版*/
static ServoInstance *servo_motor_instance[SERVO_MOTOR_CNT];
static uint8_t servo_idx = 0; // register servo_idx,是该文件的全局舵机索引,在注册时使用
typedef struct
{
    ServoInstance *servo;
    float current_angle;
    float target_angle;
    uint8_t initialized;
} ServoControlContext_t;

static ServoControlContext_t s_servo_control = {0};

static void DecodeServo(void *instance, uint8_t *data, uint16_t len);
static float ServoClamp(float value, float min_value, float max_value);
static float ServoAngleToPulseUs(float angle_deg);
static float ServoPulseUsToDutyRatio(PWMInstance *pwm, float pulse_us);

// 通过此函数注册一个舵机
ServoInstance *ServoInit(Servo_Init_Config_s *Servo_Init_Config)
{
    ServoInstance *servo = (ServoInstance *)malloc(sizeof(ServoInstance));
    memset(servo, 0, sizeof(ServoInstance));
    USART_Init_Config_s config = {0};
    servo->servo_type = Servo_Init_Config->servo_type;
    switch (Servo_Init_Config->servo_type)
    {
    case Bus_Servo:
        config.module_callback = DecodeServo;
        config.recv_buff_size = Servo_MAX_BUFF;
        config.usart_handle = Servo_Init_Config->_handle;
        config.moduleinstance = NULL;
        servo->usart_instance = USARTRegister(&config);
        break;
    case PWM_Servo:
        if (Servo_Init_Config->pwm_init_config.period <= 0.0f)
            Servo_Init_Config->pwm_init_config.period = SERVO_PWM_PERIOD_300HZ_S;

        servo->pwm_instance = PWMRegister(&Servo_Init_Config->pwm_init_config);
        break;
    default:
        LOGERROR("Servo type error");
        break;
    }
    servo->servo_id = Servo_Init_Config->servo_id;
    servo_idx++;
    servo_motor_instance[servo->servo_id] = servo;

    return servo;
}

void ServoSetAngle(ServoInstance *servo, float angle)
{
    if (servo == NULL)
        return;

    switch (servo->servo_type)
    {
    case Bus_Servo:
        servo_angle_write[8] = (uint16_t)angle&0xff;
        servo_angle_write[9] = (uint16_t)angle>>8;
        USARTSend(servo->usart_instance, servo_angle_write, 16, USART_TRANSFER_DMA);
       // USARTSend(servo->usart_instance, servo_angle_read, 6, USART_TRANSFER_DMA);
        break;
    case PWM_Servo:
        servo->angle = ServoClamp(angle, SERVO_PWM_ANGLE_MIN_DEG, SERVO_PWM_ANGLE_MAX_DEG);
        PWMSetDutyRatio(servo->pwm_instance,
                        ServoPulseUsToDutyRatio(servo->pwm_instance,
                                                ServoAngleToPulseUs(servo->angle)));
        break;
    default:
        break;
    }
}

uint8_t ServoControlInit(void)
{
    Servo_Init_Config_s servo_init_config = {0};

    if (s_servo_control.initialized != 0U)
        return 1U;

    servo_init_config.servo_type = PWM_Servo;
    servo_init_config.servo_id = (uint8_t)(SERVO_MOTOR_CNT - 1U);
    servo_init_config.pwm_init_config.htim = &htim4;
    servo_init_config.pwm_init_config.channel = TIM_CHANNEL_1;
    servo_init_config.pwm_init_config.period = SERVO_PWM_PERIOD_300HZ_S;
    servo_init_config.pwm_init_config.dutyratio = 0.0f;
    servo_init_config.pwm_init_config.callback = NULL;
    servo_init_config.pwm_init_config.id = NULL;

    s_servo_control.servo = ServoInit(&servo_init_config);
    if (s_servo_control.servo == NULL)
        return 0U;

    s_servo_control.current_angle = SERVO_PWM_DEFAULT_ANGLE_DEG;
    s_servo_control.target_angle = SERVO_PWM_DEFAULT_ANGLE_DEG;
    s_servo_control.initialized = 1U;
    ServoSetAngle(s_servo_control.servo, s_servo_control.current_angle);
    return 1U;
}

void ServoControlTask(void)
{
    float next_angle;

    if ((s_servo_control.initialized == 0U) || (s_servo_control.servo == NULL))
        return;

    next_angle = s_servo_control.current_angle;

    if (s_servo_control.target_angle > (s_servo_control.current_angle + SERVO_PWM_CONTROL_STEP_DEG))
        next_angle += SERVO_PWM_CONTROL_STEP_DEG;
    else if (s_servo_control.target_angle < (s_servo_control.current_angle - SERVO_PWM_CONTROL_STEP_DEG))
        next_angle -= SERVO_PWM_CONTROL_STEP_DEG;
    else
        next_angle = s_servo_control.target_angle;

    next_angle = ServoClamp(next_angle, SERVO_PWM_ANGLE_MIN_DEG, SERVO_PWM_ANGLE_MAX_DEG);
    if (next_angle == s_servo_control.current_angle)
        return;

    s_servo_control.current_angle = next_angle;
    ServoSetAngle(s_servo_control.servo, s_servo_control.current_angle);
}

void ServoControlSetTargetAngle(float angle)
{
    s_servo_control.target_angle = ServoClamp(angle, SERVO_PWM_ANGLE_MIN_DEG, SERVO_PWM_ANGLE_MAX_DEG);
}

float ServoControlGetTargetAngle(void)
{
    return s_servo_control.target_angle;
}

float ServoControlGetCurrentAngle(void)
{
    return s_servo_control.current_angle;
}

uint8_t ServoControlIsReady(void)
{
    return s_servo_control.initialized;
}

static float ServoClamp(float value, float min_value, float max_value)
{
    if (value < min_value)
        return min_value;
    if (value > max_value)
        return max_value;
    return value;
}

static float ServoAngleToPulseUs(float angle_deg)
{
    float clamped_angle;

    clamped_angle = ServoClamp(angle_deg, SERVO_PWM_ANGLE_MIN_DEG, SERVO_PWM_ANGLE_MAX_DEG);
    return SERVO_PWM_PULSE_MIN_US +
           (clamped_angle - SERVO_PWM_ANGLE_MIN_DEG) *
           (SERVO_PWM_PULSE_MAX_US - SERVO_PWM_PULSE_MIN_US) /
           (SERVO_PWM_ANGLE_MAX_DEG - SERVO_PWM_ANGLE_MIN_DEG);
}

static float ServoPulseUsToDutyRatio(PWMInstance *pwm, float pulse_us)
{
    float counter_clock_hz;
    float compare_value;
    float autoreload;

    if (pwm == NULL)
        return 0.0f;

    pulse_us = ServoClamp(pulse_us, SERVO_PWM_PULSE_MIN_US, SERVO_PWM_PULSE_MAX_US);
    counter_clock_hz = (float)pwm->tclk / (float)(pwm->htim->Init.Prescaler + 1U);
    compare_value = pulse_us * (counter_clock_hz / 1000000.0f);
    autoreload = (float)__HAL_TIM_GET_AUTORELOAD(pwm->htim);

    if (autoreload <= 0.0f)
        return 0.0f;

    return ServoClamp(compare_value / autoreload, 0.0f, 1.0f);
}

//@todo 只读取了角度 还有电压，动作是否完成等 且只支持一个串口
static void DecodeServo(void *instance, uint8_t *data, uint16_t len)
{
    (void)instance;
    (void)data;
    (void)len;
    for (uint8_t i = 0; i < servo_idx; i++)
    {
        if (servo_motor_instance[i]->servo_type == Bus_Servo)
        {
            if (servo_motor_instance[i]->usart_instance->recv_buff[0] == Servo_Frame_First && servo_motor_instance[i]->usart_instance->recv_buff[1] == Servo_Frame_Second)
            {
                if (servo_motor_instance[i]->usart_instance->recv_buff[3] == 21)
                {
                    servo_motor_instance[i]->recv_angle = (servo_motor_instance[i]->usart_instance->recv_buff[7] << 8 | servo_motor_instance[i]->usart_instance->recv_buff[6]);
                }
            }
        }
    }
}
