# RDS5160 PWM 频率配置备忘

本文档记录 `TIM4_CH1(PD12)` 驱动 RDS5160 位置舵机时的推荐 PWM 参数，以及当前工程的任务式控制方式。

## 适用条件

- MCU: `STM32F407`
- 定时器: `TIM4`
- 通道: `CH1`
- 引脚: `PD12`
- APB1 定时器时钟: `84MHz`
- 舵机脉宽范围: `500~2500us`
- 舵机工作频率范围: `50~330Hz`

## 主配置与备用配置

| Profile | PSC | ARR | Freq | Tick | 500us | 1500us | 2500us |
|---------|-----|-----|------|------|-------|--------|--------|
| 300Hz   | 27  | 9999  | 300Hz | 0.333us | 1500 | 4500 | 7500 |
| 200Hz   | 27  | 14999 | 200Hz | 0.333us | 1500 | 4500 | 7500 |

说明：

- 两个 profile 都保持 `PSC = 27`，因此 tick 分辨率相同。
- 仅通过修改 `ARR` 就能在 `300Hz` 与 `200Hz` 之间切换。
- 因 tick 分辨率不变，`500us/1500us/2500us` 对应的 `CCR` 不变。

## 当前工程主配置

- `TIM4.Prescaler=27`
- `TIM4.Period=9999`
- `TIM4.Pulse-PWM Generation1 CH1=4500`
- 默认角度：`10°`
- 控制任务：`ServoTask`
- 任务周期：`10ms`
- 角度步长：`1°`

该组合对应 `300Hz`，默认上电目标角度与当前角度均为 `10°`。

## 切换到 200Hz 的方法

如果需要切换到 `200Hz`：

1. 保持 `TIM4.Prescaler=27`
2. 将 `TIM4.Period` 从 `9999` 改为 `14999`
3. 保持 `CCR`/Pulse 对应关系不变

也就是：

- `500us -> CCR 1500`
- `1500us -> CCR 4500`
- `2500us -> CCR 7500`

## 角度映射

推荐统一使用线性映射：

```text
pulse_us = 500 + angle_deg / 180 * 2000
```

示例：

- `0° -> 500us -> CCR 1500`
- `10° -> 611.11us -> CCR 1833.33`
- `90° -> 1500us -> CCR 4500`
- `180° -> 2500us -> CCR 7500`

## 任务式控制说明

当前工程不再在初始化阶段执行扫角测试，而是改为独立任务控制：

- `ServoControlInit()` 初始化单路 PWM 舵机
- `ServoTask` 每 `10ms` 运行一次 `ServoControlTask()`
- 每次最多调整 `1°`
- 因此 `0° -> 180°` 理论需要 `180` 次循环，约 `1.8s`

## 对外接口

- `ServoControlSetTargetAngle(float angle)`
- `ServoControlGetTargetAngle(void)`
- `ServoControlGetCurrentAngle(void)`
- `ServoControlIsReady(void)`

## 上板建议

- 首次联调时先把目标设为 `10°`、`30°`、`60°` 等小角度，确认运动方向正确。
- 再测试大范围步进，观察是否按 `10ms / 1°` 的节拍平滑移动。
- 若 `300Hz` 下出现抖动、噪音或发热明显增大，可退回 `200Hz` 继续验证。
