/*******************************************************************************

                      版权所有 (C), 2025-2026, NCU_Roboteam

 *******************************************************************************
  文 件 名: bmi088_temp_control.c
  版 本 号: V1.0.0
  作    者: Codex
  生成日期: 2026年04月14日
  功能描述: BMI088 温度控制实现
  补    充: 参考 DJI 开发板 C 型官方温控参数实现

*******************************************************************************/

#include "bmi088_temp_control.h"

#include "bsp_pwm.h"
#include "controller.h"
#include "tim.h"

#define BMI088_TEMP_CTRL_TARGET_C             (40.0f)
#define BMI088_TEMP_CTRL_PID_KP               (1600.0f)
#define BMI088_TEMP_CTRL_PID_KI               (0.2f)
#define BMI088_TEMP_CTRL_PID_KD               (0.0f)
#define BMI088_TEMP_CTRL_PID_MAX_OUT          (4500.0f)
#define BMI088_TEMP_CTRL_PID_MAX_IOUT         (4400.0f)
#define BMI088_TEMP_CTRL_PWM_PERIOD_S         (5000.0f / 168000000.0f)
#define BMI088_TEMP_CTRL_PWM_RAW_MAX          (4999.0f)

static PWMInstance *s_bmi088_heater_pwm = NULL;
static PIDInstance s_bmi088_temp_pid = {0};
static uint8_t s_bmi088_temp_pid_inited = 0U;

volatile uint8_t g_bmi088_temp_ctrl_ready = 0U;
volatile uint16_t g_bmi088_temp_ctrl_pwm_raw = 0U;
volatile int32_t g_bmi088_temp_ctrl_temp_cdeg = 0;
volatile uint32_t g_bmi088_temp_ctrl_update_count = 0U;

void BMI088TempControlInit(void)
{
    PWM_Init_Config_s pwm_config = {0};
    PID_Init_Config_s pid_config = {0};

    if (g_bmi088_temp_ctrl_ready != 0U)
    {
        return;
    }

    pwm_config.htim = &htim10;
    pwm_config.channel = TIM_CHANNEL_1;
    pwm_config.period = BMI088_TEMP_CTRL_PWM_PERIOD_S;
    pwm_config.dutyratio = 0.0f;
    s_bmi088_heater_pwm = PWMRegister(&pwm_config);

    pid_config.Kp = BMI088_TEMP_CTRL_PID_KP;
    pid_config.Ki = BMI088_TEMP_CTRL_PID_KI;
    pid_config.Kd = BMI088_TEMP_CTRL_PID_KD;
    pid_config.MaxOut = BMI088_TEMP_CTRL_PID_MAX_OUT;
    pid_config.IntegralLimit = BMI088_TEMP_CTRL_PID_MAX_IOUT;
    pid_config.Improve = PID_Integral_Limit;
    PIDInit(&s_bmi088_temp_pid, &pid_config);

    s_bmi088_temp_pid_inited = 1U;
    g_bmi088_temp_ctrl_ready = (s_bmi088_heater_pwm != NULL) ? 1U : 0U;
}

void BMI088TempControlUpdate(float temperature_c)
{
    float pwm_raw = 0.0f;

    if ((g_bmi088_temp_ctrl_ready == 0U) || (s_bmi088_heater_pwm == NULL) || (s_bmi088_temp_pid_inited == 0U))
    {
        return;
    }

    g_bmi088_temp_ctrl_temp_cdeg = (int32_t)(temperature_c * 100.0f);
    g_bmi088_temp_ctrl_update_count++;

    pwm_raw = PIDCalculate(&s_bmi088_temp_pid, temperature_c, BMI088_TEMP_CTRL_TARGET_C);
    if (pwm_raw < 0.0f)
    {
        pwm_raw = 0.0f;
    }
    else if (pwm_raw > BMI088_TEMP_CTRL_PWM_RAW_MAX)
    {
        pwm_raw = BMI088_TEMP_CTRL_PWM_RAW_MAX;
    }

    g_bmi088_temp_ctrl_pwm_raw = (uint16_t)pwm_raw;
    PWMSetDutyRatio(s_bmi088_heater_pwm, pwm_raw / BMI088_TEMP_CTRL_PWM_RAW_MAX);
}

bool BMI088TempControlIsReady(void)
{
    return (g_bmi088_temp_ctrl_ready != 0U);
}

uint16_t BMI088TempControlGetLastPwmRaw(void)
{
    return g_bmi088_temp_ctrl_pwm_raw;
}

int32_t BMI088TempControlGetLastTemperatureCdeg(void)
{
    return g_bmi088_temp_ctrl_temp_cdeg;
}

/******************************** 文件结束 ************************************/
