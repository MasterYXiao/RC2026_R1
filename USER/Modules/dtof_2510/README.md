---
title: DTOF-2510 模块说明
tags:
  - module
  - sensor
  - dtof
  - uart
---

# dtof_2510

<p align='right'>Xuan</p>

## 总览

`dtof_2510` 是 DTOF-2510 激光测距模组的协议层模块，负责：

- 解析串口 ASCII 协议 `distance,confidence<CR/LF>`
- 保存最近连续 `5` 帧原始数据
- 保存最近连续 `5` 帧解析结果
- 提供 DTOF 组初始化入口
- 将 4 路 DTOF 的结构化结果自动发布到 `message_center`

当前工程中的默认接入方式是：

- 公共复用串口：`UART8`
- 复用选择引脚：`PF0 -> A`，`PF1 -> B`
- 外部复用层：`ext_uart_mux`
- 传感器分组初始化入口：`DTOF2510GroupInit()`

## 协议格式

根据参考代码，DTOF-2510 输出的数据帧格式为：

```text
distance,confidence<CR/LF>
```

例如：

```text
1234.5,876\r\n
250,1000\n
```

解析规则如下：

- `distance`
  - ASCII 数字字符串
  - 支持小数
  - 解析后四舍五入成 `distance_mm`
- `confidence`
  - ASCII 十进制整数
- 结束符
  - 支持 `\r`
  - 支持 `\n`
  - 支持 `\r\n`

有效性判定：

- 距离范围：`20 ~ 10000 mm`
- 置信度范围：`0 ~ 1000`

超出范围时，解析结果中的 `valid` 将为 `0`。

## 数据结构

模块对外的核心结果结构体为：

```c
typedef struct
{
    float distance_raw_mm_f;
    uint16_t distance_mm;
    uint16_t confidence;
    uint8_t valid;
    uint32_t tick_ms;
} DTOF2510ParsedFrame_s;
```

含义：

- `distance_raw_mm_f`：原始浮点距离值
- `distance_mm`：四舍五入后的毫米值
- `confidence`：置信度
- `valid`：有效标志，`1` 表示有效，`0` 表示无效
- `tick_ms`：解析时间戳（`HAL_GetTick()`）

原始帧历史结构体：

```c
typedef struct
{
    uint8_t data[DTOF2510_RAW_FRAME_MAX_LEN];
    uint16_t len;
    uint32_t tick_ms;
} DTOF2510RawFrame_s;
```

## 外部接口

头文件：`USER/Modules/dtof_2510/dtof_2510.h`

当前主要接口如下：

```c
void DTOF2510InitInstance(DTOF2510Instance_s *instance);
DTOF2510Instance_s *DTOF2510InitUART(const DTOF2510Config_s *config);
void DTOF2510RxCallback(void *owner, uint8_t *data, uint16_t len);
void DTOF2510GroupInit(void);
const DTOF2510ParsedFrame_s *DTOF2510GetLatest(const DTOF2510Instance_s *instance);
const DTOF2510ParsedFrame_s *DTOF2510GroupGetLatest(uint8_t channel);
const char *DTOF2510GroupGetTopicName(uint8_t channel);
uint8_t DTOF2510GetHistory(const DTOF2510Instance_s *instance,
                           const DTOF2510RawFrame_s **raw_history,
                           const DTOF2510ParsedFrame_s **parsed_history);
```

## 如何使用

### 方式一：使用当前工程默认分组初始化

当前工程推荐直接使用 DTOF 分组初始化入口：

```c
DTOF2510GroupInit();
```

这个接口会完成以下事情：

- 初始化 `ExtUartMux`
- 绑定 `UART8`
- 使用 `PF0/PF1` 作为 `A/B`
- 创建 4 路 DTOF 实例
- 将 4 路 DTOF 回调注册到 `ext_uart_mux`
- 启动轮询任务
- 为每路 DTOF 注册 `message_center` 发布者

当前工程中，该入口已经在 `RobotInit()` 的传感器初始化阶段调用，因此通常不需要重复手动调用。

### 方式二：直接绑定普通 UART

如果后续不经过 `ExtUartMux`，而是单独接 1 路 DTOF 到某个 UART，可以直接用：

```c
DTOF2510Config_s config = {
    .uart_handle = &huart8,
    .recv_buff_size = 32,
};

DTOF2510Instance_s *dtof = DTOF2510InitUART(&config);
```

这种方式下：

- DTOF 模块直接向 `bsp_usart` 注册该 UART
- 收到完整一帧后自动调用 `DTOF2510RxCallback()`
- 解析结果保存在该实例内

## 如何读取最新结果

### 读取分组中的某一路最新结果

```c
const DTOF2510ParsedFrame_s *frame = DTOF2510GroupGetLatest(0);

if ((frame != NULL) && (frame->valid != 0u))
{
    uint16_t distance_mm = frame->distance_mm;
    uint16_t confidence = frame->confidence;
}
```

其中：

- `0` 表示 CH0
- `1` 表示 CH1
- `2` 表示 CH2
- `3` 表示 CH3

### 读取某个实例的历史数据

```c
const DTOF2510RawFrame_s *raw_history = NULL;
const DTOF2510ParsedFrame_s *parsed_history = NULL;
uint8_t count = DTOF2510GetHistory(dtof, &raw_history, &parsed_history);
```

返回值 `count` 表示当前已保存的历史帧数量，最大为 `5`。

## 如何发布消息

### 发布机制说明

DTOF 结果的发布是**自动完成的**，不需要应用层手动调用 `PubPushMessage()`。

每次 `DTOF2510RxCallback()` 成功完成解析后，模块都会执行：

```c
PubPushMessage(instance->publisher, &instance->latest);
```

因此：

- 只要 DTOF 收到有效一帧
- 并且解析完成
- 该路对应的话题就会推送一条最新的 `DTOF2510ParsedFrame_s`

### 话题名称

4 路 DTOF 当前固定话题名称如下：

- `dtof_2510_ch0`
- `dtof_2510_ch1`
- `dtof_2510_ch2`
- `dtof_2510_ch3`

也可以通过接口获取：

```c
const char *topic = DTOF2510GroupGetTopicName(0);
```

## 如何订阅

应用层如果需要通过 `message_center` 获取 DTOF 结果，可以按对应话题订阅。

### 订阅 CH0 示例

```c
Subscriber_t *dtof_ch0_sub = SubRegister(DTOF2510_TOPIC_NAME_CH0,
                                         sizeof(DTOF2510ParsedFrame_s));
```

### 取出一帧消息示例

```c
DTOF2510ParsedFrame_s frame;

if (SubGetMessage(dtof_ch0_sub, &frame))
{
    if (frame.valid != 0u)
    {
        uint16_t distance_mm = frame.distance_mm;
        uint16_t confidence = frame.confidence;
    }
}
```

### 同时订阅四路示例

```c
Subscriber_t *dtof_sub[4];
DTOF2510ParsedFrame_s frame[4];

void AppDTOFSubscriberInit(void)
{
    dtof_sub[0] = SubRegister(DTOF2510_TOPIC_NAME_CH0, sizeof(DTOF2510ParsedFrame_s));
    dtof_sub[1] = SubRegister(DTOF2510_TOPIC_NAME_CH1, sizeof(DTOF2510ParsedFrame_s));
    dtof_sub[2] = SubRegister(DTOF2510_TOPIC_NAME_CH2, sizeof(DTOF2510ParsedFrame_s));
    dtof_sub[3] = SubRegister(DTOF2510_TOPIC_NAME_CH3, sizeof(DTOF2510ParsedFrame_s));
}

void AppDTOFTask(void)
{
    uint8_t idx;

    for (idx = 0u; idx < 4u; ++idx)
    {
        if (SubGetMessage(dtof_sub[idx], &frame[idx]))
        {
            if (frame[idx].valid != 0u)
            {
                /* 使用 frame[idx].distance_mm / frame[idx].confidence */
            }
        }
    }
}
```

## 推荐使用方式

当前工程里，推荐优先使用 **message_center 订阅方式**，而不是跨模块直接访问内部静态对象。

推荐顺序：

1. `RobotInit()` 中完成 `DTOF2510GroupInit()`
2. 应用层通过 `SubRegister()` 订阅对应 DTOF 话题
3. 周期任务中通过 `SubGetMessage()` 读取最新结构化结果

这样可以：

- 降低应用层和传感器驱动层耦合
- 方便后续替换底层接入方式
- 与当前工程的 pub-sub 设计保持一致

## 注意事项

- `PF0/PF1` 当前已作为 `ExtUartMux` 的 `A/B` 使用，因此本方案下 `I2C2` 已关闭
- DTOF 当前默认通过 `UART8` 接入，波特率 `921600`
- `ExtUartMux` 采用“收到一帧立即切下一路，超时也切下一路”的策略
- 由于是 1 路 UART 轮询 4 路设备，无法无损保留每路传感器的全部原始输出频率
- 当前参考源码中未发现 DTOF 配置波特率/帧率/模式的指令实现

## 相关文件

- `USER/Modules/dtof_2510/dtof_2510.h`
- `USER/Modules/dtof_2510/dtof_2510.c`
- `USER/Modules/ext_uart_mux/ext_uart_mux.h`
- `USER/Modules/ext_uart_mux/ext_uart_mux.c`
- `USER/Modules/message_center/message_center.h`
- `USER/Modules/message_center/message_center.c`
