/*******************************************************************************

                      版权所有 (C), 2023-2026, NCU_Roboteam

 *******************************************************************************
  文 件 名: led.c
  版 本 号: V20260413.1
  作    者: Codex
  生成日期: 2026年4月13日
  功能描述: C板 RGB LED 状态灯映射实现
  补    充: 保留原有 LedStatus 接口，将 8 路状态压缩到 1 颗共阳 RGB LED

*******************************************************************************/

/********************************包含头文件************************************/
#include "led.h"

#include <string.h>

/********************************文件内类型定义********************************/
typedef struct
{
    uint16_t beat_timeout_ms;
    uint8_t beat_enabled;
    uint8_t activity_flash_enabled;
} LedChannelConfig_t;

typedef struct
{
    volatile uint32_t last_beat_tick;
    volatile uint32_t activity_until_tick;
    volatile uint8_t healthy;
} LedChannelState_t;

typedef struct
{
    uint8_t red_on;
    uint8_t green_on;
    uint8_t blue_on;
} LedRgbState_t;

/*******************************文件内宏定义***********************************/
#define LED_STATUS_TASK_TIMEOUT_MS     200U
#define LED_STATUS_IMU_TIMEOUT_MS      200U
#define LED_STATUS_ACTIVITY_HALF_MS    250U

/********************************文件内变量************************************/
static const LedChannelConfig_t s_led_channel_config[LED_STATUS_CHANNEL_COUNT] = {
    [LED_STATUS_BOOT] = {
        .beat_timeout_ms = 0U,
        .beat_enabled = 0U,
        .activity_flash_enabled = 0U,
    },
    [LED_STATUS_MOTOR] = {
        .beat_timeout_ms = LED_STATUS_TASK_TIMEOUT_MS,
        .beat_enabled = 1U,
        .activity_flash_enabled = 0U,
    },
    [LED_STATUS_DAEMON] = {
        .beat_timeout_ms = LED_STATUS_TASK_TIMEOUT_MS,
        .beat_enabled = 1U,
        .activity_flash_enabled = 0U,
    },
    [LED_STATUS_ROBOT] = {
        .beat_timeout_ms = LED_STATUS_TASK_TIMEOUT_MS,
        .beat_enabled = 1U,
        .activity_flash_enabled = 0U,
    },
    [LED_STATUS_CHASSIS] = {
        .beat_timeout_ms = LED_STATUS_TASK_TIMEOUT_MS,
        .beat_enabled = 1U,
        .activity_flash_enabled = 0U,
    },
    [LED_STATUS_COMM] = {
        .beat_timeout_ms = 0U,
        .beat_enabled = 0U,
        .activity_flash_enabled = 1U,
    },
    [LED_STATUS_IMU] = {
        .beat_timeout_ms = LED_STATUS_IMU_TIMEOUT_MS,
        .beat_enabled = 1U,
        .activity_flash_enabled = 1U,
    },
    [LED_STATUS_FAULT] = {
        .beat_timeout_ms = 0U,
        .beat_enabled = 0U,
        .activity_flash_enabled = 0U,
    },
};

static LedChannelState_t s_led_channel_state[LED_STATUS_CHANNEL_COUNT];
static uint8_t s_led_status_initialized = 0U;
static uint8_t s_led_fatal_latched = 0U;

/********************************文件内函数声明********************************/
static uint8_t LedStatusChannelIsValid(LedStatusChannel_e channel);
static uint8_t LedStatusActivityIsActive(uint32_t now_tick, uint32_t until_tick);
static uint8_t LedStatusBlinkWindowIsOn(uint32_t now_tick);
static uint8_t LedStatusResolveChannelOn(LedStatusChannel_e channel, uint32_t now_tick);
static void LedStatusWriteRgb(const LedRgbState_t *rgb_state);
static LedRgbState_t LedStatusResolveRgb(uint32_t now_tick);

/********************************自定义函数************************************/
/**********************************************************************
  * @ 函数名  ： LedStatusChannelIsValid
  * @ 功能说明： 检查状态灯通道枚举是否有效
  * @ 参数    ： channel: 状态灯通道枚举
  * @ 返回值  ： 1表示有效, 0表示无效
  ********************************************************************/
static uint8_t LedStatusChannelIsValid(LedStatusChannel_e channel)
{
    return (channel < LED_STATUS_CHANNEL_COUNT) ? 1U : 0U;
}

/**********************************************************************
  * @ 函数名  ： LedStatusActivityIsActive
  * @ 功能说明： 判断活跃保持窗口是否仍然有效
  * @ 参数    ： now_tick: 当前系统节拍, until_tick: 活跃保持截止节拍
  * @ 返回值  ： 1表示活跃窗口有效, 0表示无效
  ********************************************************************/
static uint8_t LedStatusActivityIsActive(uint32_t now_tick, uint32_t until_tick)
{
    return (((int32_t)(until_tick - now_tick)) > 0) ? 1U : 0U;
}

/**********************************************************************
  * @ 函数名  ： LedStatusBlinkWindowIsOn
  * @ 功能说明： 计算当前闪烁窗口是否处于点亮相位
  * @ 参数    ： now_tick: 当前系统节拍
  * @ 返回值  ： 1表示点亮, 0表示熄灭
  ********************************************************************/
static uint8_t LedStatusBlinkWindowIsOn(uint32_t now_tick)
{
    return (((now_tick / LED_STATUS_ACTIVITY_HALF_MS) & 0x01U) == 0U) ? 1U : 0U;
}

/**********************************************************************
  * @ 函数名  ： LedStatusResolveChannelOn
  * @ 功能说明： 计算某一路逻辑状态灯当前是否应视为点亮
  * @ 参数    ： channel: 状态灯通道, now_tick: 当前系统节拍
  * @ 返回值  ： 1表示逻辑点亮, 0表示逻辑熄灭
  ********************************************************************/
static uint8_t LedStatusResolveChannelOn(LedStatusChannel_e channel, uint32_t now_tick)
{
    uint8_t led_on = 0U;
    uint8_t activity_active = 0U;

    if (LedStatusChannelIsValid(channel) == 0U)
    {
        return 0U;
    }

    if ((s_led_channel_config[channel].beat_enabled != 0U) &&
        (s_led_channel_state[channel].healthy != 0U) &&
        ((uint32_t)(now_tick - s_led_channel_state[channel].last_beat_tick) > s_led_channel_config[channel].beat_timeout_ms))
    {
        s_led_channel_state[channel].healthy = 0U;
    }

    led_on = s_led_channel_state[channel].healthy;
    activity_active = LedStatusActivityIsActive(now_tick, s_led_channel_state[channel].activity_until_tick);

    if ((led_on != 0U) &&
        (s_led_channel_config[channel].activity_flash_enabled != 0U) &&
        (activity_active != 0U))
    {
        led_on = LedStatusBlinkWindowIsOn(now_tick);
    }

    return led_on;
}

/**********************************************************************
  * @ 函数名  ： LedStatusWriteRgb
  * @ 功能说明： 写入 RGB LED 实际电平
  * @ 参数    ： rgb_state: 颜色状态
  * @ 返回值  ： 无
  * @ 注意事项： C板 RGB 为共阳结构，高电平点亮
  ********************************************************************/
static void LedStatusWriteRgb(const LedRgbState_t *rgb_state)
{
    GPIO_PinState red_state = GPIO_PIN_RESET;
    GPIO_PinState green_state = GPIO_PIN_RESET;
    GPIO_PinState blue_state = GPIO_PIN_RESET;

    if (rgb_state == NULL)
    {
        return;
    }

    red_state = (rgb_state->red_on != 0U) ? GPIO_PIN_SET : GPIO_PIN_RESET;
    green_state = (rgb_state->green_on != 0U) ? GPIO_PIN_SET : GPIO_PIN_RESET;
    blue_state = (rgb_state->blue_on != 0U) ? GPIO_PIN_SET : GPIO_PIN_RESET;

    HAL_GPIO_WritePin(LED_R_GPIO_Port, LED_R_Pin, red_state);
    HAL_GPIO_WritePin(LED_G_GPIO_Port, LED_G_Pin, green_state);
    HAL_GPIO_WritePin(LED_B_GPIO_Port, LED_B_Pin, blue_state);
}

/**********************************************************************
  * @ 函数名  ： LedStatusResolveRgb
  * @ 功能说明： 将多路逻辑状态压缩映射到 RGB LED
  * @ 参数    ： now_tick: 当前系统节拍
  * @ 返回值  ： RGB 状态
  ********************************************************************/
static LedRgbState_t LedStatusResolveRgb(uint32_t now_tick)
{
    LedRgbState_t rgb_state = {0U, 0U, 0U};
    uint8_t boot_on = LedStatusResolveChannelOn(LED_STATUS_BOOT, now_tick);
    uint8_t motor_on = LedStatusResolveChannelOn(LED_STATUS_MOTOR, now_tick);
    uint8_t daemon_on = LedStatusResolveChannelOn(LED_STATUS_DAEMON, now_tick);
    uint8_t robot_on = LedStatusResolveChannelOn(LED_STATUS_ROBOT, now_tick);
    uint8_t chassis_on = LedStatusResolveChannelOn(LED_STATUS_CHASSIS, now_tick);
    uint8_t comm_on = LedStatusResolveChannelOn(LED_STATUS_COMM, now_tick);
    uint8_t imu_on = LedStatusResolveChannelOn(LED_STATUS_IMU, now_tick);
    uint8_t fault_on = LedStatusResolveChannelOn(LED_STATUS_FAULT, now_tick);

    if ((s_led_fatal_latched != 0U) || (fault_on == 0U))
    {
        rgb_state.red_on = 1U;
        return rgb_state;
    }

    if (boot_on == 0U)
    {
        rgb_state.blue_on = LedStatusBlinkWindowIsOn(now_tick);
        return rgb_state;
    }

    if (imu_on == 0U)
    {
        rgb_state.red_on = LedStatusBlinkWindowIsOn(now_tick);
        rgb_state.green_on = LedStatusBlinkWindowIsOn(now_tick);
        return rgb_state;
    }

    if ((motor_on == 0U) || (chassis_on == 0U))
    {
        rgb_state.red_on = 1U;
        rgb_state.blue_on = 1U;
        return rgb_state;
    }

    if ((comm_on != 0U) && (imu_on != 0U))
    {
        rgb_state.green_on = LedStatusBlinkWindowIsOn(now_tick);
        rgb_state.blue_on = LedStatusBlinkWindowIsOn(now_tick);
        return rgb_state;
    }

    if (comm_on != 0U)
    {
        rgb_state.blue_on = LedStatusBlinkWindowIsOn(now_tick);
        return rgb_state;
    }

    if ((daemon_on != 0U) && (robot_on != 0U))
    {
        rgb_state.green_on = 1U;
        return rgb_state;
    }

    rgb_state.red_on = 1U;
    rgb_state.green_on = 1U;
    rgb_state.blue_on = 1U;
    return rgb_state;
}

/**********************************************************************
  * @ 函数名  ： LED_CLOSE_ALL
  * @ 功能说明： LED控制函数，关闭所有LED灯
  * @ 参数    ： 无
  * @ 返回值  ： 无
  ********************************************************************/
void LED_CLOSE_ALL(void)
{
    uint32_t index = 0U;
    LedRgbState_t rgb_off = {0U, 0U, 0U};

    for (index = 0U; index < LED_STATUS_CHANNEL_COUNT; ++index)
    {
        s_led_channel_state[index].healthy = 0U;
        s_led_channel_state[index].last_beat_tick = 0U;
        s_led_channel_state[index].activity_until_tick = 0U;
    }

    LedStatusWriteRgb(&rgb_off);
}

/**********************************************************************
  * @ 函数名  ： LedStatusInit
  * @ 功能说明： 初始化板载状态灯状态机与默认灯态
  * @ 参数    ： 无
  * @ 返回值  ： 无
  ********************************************************************/
void LedStatusInit(void)
{
    uint32_t now_tick = HAL_GetTick();

    memset(s_led_channel_state, 0, sizeof(s_led_channel_state));
    s_led_status_initialized = 1U;
    s_led_fatal_latched = 0U;

    LED_CLOSE_ALL();
    s_led_channel_state[LED_STATUS_FAULT].healthy = 1U;
    s_led_channel_state[LED_STATUS_FAULT].last_beat_tick = now_tick;
    LedStatusRefresh10ms();
}

/**********************************************************************
  * @ 函数名  ： LedStatusBeat
  * @ 功能说明： 上报心跳并刷新最近心跳时间
  * @ 参数    ： channel: 状态灯通道枚举
  * @ 返回值  ： 无
  ********************************************************************/
void LedStatusBeat(LedStatusChannel_e channel)
{
    if ((s_led_status_initialized == 0U) || (LedStatusChannelIsValid(channel) == 0U))
    {
        return;
    }

    s_led_channel_state[channel].healthy = 1U;
    s_led_channel_state[channel].last_beat_tick = HAL_GetTick();
}

/**********************************************************************
  * @ 函数名  ： LedStatusSetHealthy
  * @ 功能说明： 设置通道健康状态并在健康时刷新最近时间基准
  * @ 参数    ： channel: 状态灯通道枚举, healthy: 1为健康，0为异常
  * @ 返回值  ： 无
  ********************************************************************/
void LedStatusSetHealthy(LedStatusChannel_e channel, uint8_t healthy)
{
    if ((s_led_status_initialized == 0U) || (LedStatusChannelIsValid(channel) == 0U))
    {
        return;
    }

    s_led_channel_state[channel].healthy = (healthy != 0U) ? 1U : 0U;
    if (healthy != 0U)
    {
        s_led_channel_state[channel].last_beat_tick = HAL_GetTick();
    }
}

/**********************************************************************
  * @ 函数名  ： LedStatusMarkActivity
  * @ 功能说明： 标记指定通道在一段时间内需要按闪烁模式显示
  * @ 参数    ： channel: 状态灯通道枚举, hold_ms: 活跃保持时间
  * @ 返回值  ： 无
  ********************************************************************/
void LedStatusMarkActivity(LedStatusChannel_e channel, uint16_t hold_ms)
{
    uint32_t now_tick = 0U;

    if ((s_led_status_initialized == 0U) || (LedStatusChannelIsValid(channel) == 0U) || (hold_ms == 0U))
    {
        return;
    }

    now_tick = HAL_GetTick();
    s_led_channel_state[channel].activity_until_tick = now_tick + (uint32_t)hold_ms;
}

/**********************************************************************
  * @ 函数名  ： LedStatusRefresh10ms
  * @ 功能说明： 按通道健康与活跃状态刷新 RGB 灯态
  * @ 参数    ： 无
  * @ 返回值  ： 无
  ********************************************************************/
void LedStatusRefresh10ms(void)
{
    uint32_t now_tick = 0U;
    LedRgbState_t rgb_state = {0U, 0U, 0U};

    if (s_led_status_initialized == 0U)
    {
        return;
    }

    now_tick = HAL_GetTick();
    rgb_state = LedStatusResolveRgb(now_tick);
    LedStatusWriteRgb(&rgb_state);
}

/**********************************************************************
  * @ 函数名  ： LedStatusLatchFatal
  * @ 功能说明： 锁存致命故障并立即切为红灯
  * @ 参数    ： 无
  * @ 返回值  ： 无
  ********************************************************************/
void LedStatusLatchFatal(void)
{
    LedRgbState_t fatal_rgb = {1U, 0U, 0U};

    s_led_fatal_latched = 1U;
    if (LedStatusChannelIsValid(LED_STATUS_FAULT) != 0U)
    {
        s_led_channel_state[LED_STATUS_FAULT].healthy = 0U;
    }

    LedStatusWriteRgb(&fatal_rgb);
}

/******************************** 文件结束 ************************************/
