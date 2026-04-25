# MHall 霍尔磁敏 AB 正交计数模块

## 功能概述

`mhall` 是放在 `USER/Modules/encoder/` 下的霍尔磁敏 AB 正交计数中间层模块。

该模块：

- 只调用 `bsp_tim`
- 不调用 HAL
- 不做任何硬件注册
- 支持多实例注册
- 输出 `count` 与 `direction`
- 支持接入 `message_center`

## 设计边界

使用该模块前，底层必须已经完成：

- TIM 时钟配置
- GPIO 复用配置
- 编码器模式配置
- 计数器可读状态确认

本模块只负责读取计数器、计算增量、推导方向并发布消息。

当前项目中，`TIM2 + PA0/PA1` 已被切换为 `Encoder Interface`，并在 `BSPInit()` 中通过 `TIMEncoderStart(&htim2)` 启动。

## 注册配置

`MHall_Init_Config_s` 推荐包含：

- `htim`
- `channels_mask`
- `topic_name`
- `reverse`
- `ppr`
- `cpr`
- `max_rps`
- `counter_period`

其中：

- `counter_period` 用于计数器回绕处理
- `ppr/cpr/max_rps` 当前主要用于参数记录与后续扩展

## 输出数据

模块当前发布和缓存的数据结构为 `MHall_Data_s`：

- `count`
- `delta_count`
- `direction`

方向定义：

- `1`：正向
- `-1`：反向
- `0`：本周期无变化

## 任务模型

模块提供 `MHallTask()` 用于周期更新所有已注册实例。

当前建议周期为：

- `10ms`

如果没有注册实例，`MHallTask()` 不执行任何操作。

## 外部接口

- `MHallRegister()`
- `MHallReset()`
- `MHallUpdate()`
- `MHallTask()`
- `MHallGetCount()`
- `MHallGetDirection()`

## 使用建议

1. 在应用初始化阶段准备好对应 `TIM_HandleTypeDef`。
2. 调用 `MHallRegister()` 注册实例。
3. 确认 `BSPInit()` 已调用 `TIMEncoderStart(&htim2)` 启动底层编码器计数。
4. 在应用任务中周期调用 `MHallTask()`。
5. 应用层通过 `message_center` 订阅或直接读取接口使用数据。
