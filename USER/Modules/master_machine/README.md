# Master Machine 模块使用说明

## 1. 模块概述

Master Machine 模块是机器人系统中负责与视觉上位机通信的核心组件，实现了机器人与视觉系统之间的双向数据交互。该模块支持多种工作模式（自瞄、小符、大符），采用可靠的通信协议和离线检测机制，确保视觉数据的稳定传输。

## 2. 功能特性

### 2.1 核心功能

- **双向通信**：接收视觉目标数据，发送机器人状态信息
- **多模式支持**：自瞄模式、小符模式、大符模式
- **协议可靠**：采用seasky协议，包含双重CRC校验
- **离线检测**：集成daemon监控，自动重启离线通信
- **双通信方式**：支持UART串口和VCP虚拟串口

### 2.2 数据类型支持

- **目标信息**：开火模式、目标状态、目标类型、角度数据
- **机器人状态**：姿态角度、敌方颜色、工作模式、弹丸速度
- **错误处理**：通信异常检测与自动恢复

## 3. 文件结构

```
modules/master_machine/
├── master_process.h      # 头文件，定义接口和数据结构
├── master_process.c      # 源文件，实现通信逻辑
├── seasky_protocol.h   # 协议头文件，定义协议格式
├── seasky_protocol.c   # 协议源文件，实现打包解包
└── README.md          # 本说明文档
```

## 4. 核心数据结构

### 4.1 视觉接收数据（Vision_Recv_s）

```c
typedef struct {
    Fire_Mode_e fire_mode;       // 开火模式
    Target_State_e target_state;   // 目标状态
    Target_Type_e target_type;   // 目标类型
    float pitch;                 // 俯仰角（度）
    float yaw;                   // 偏航角（度）
} Vision_Recv_s;
```

### 4.2 视觉发送数据（Vision_Send_s）

```c
typedef struct {
    Enemy_Color_e enemy_color;   // 敌方颜色
    Work_Mode_e work_mode;       // 工作模式
    Bullet_Speed_e bullet_speed; // 弹丸速度
    float yaw;                   // 偏航角（度）
    float pitch;                 // 俯仰角（度）
    float roll;                  // 横滚角（度）
} Vision_Send_s;
```

### 4.3 枚举类型定义

#### 开火模式（Fire_Mode_e）

```c
typedef enum {
    NO_FIRE = 0,      // 不开火
    AUTO_FIRE = 1,    // 自动开火
    AUTO_AIM = 2      // 自动瞄准
} Fire_Mode_e;
```

#### 目标状态（Target_State_e）

```c
typedef enum {
    NO_TARGET = 0,         // 无目标
    TARGET_CONVERGING = 1, // 目标收敛中
    READY_TO_FIRE = 2      // 准备开火
} Target_State_e;
```

#### 目标类型（Target_Type_e）

```c
typedef enum {
    NO_TARGET_NUM = 0, // 无目标编号
    HERO1 = 1,         // 英雄1号
    ENGINEER2 = 2,     // 工程2号
    INFANTRY3 = 3,     // 步兵3号
    INFANTRY4 = 4,     // 步兵4号
    INFANTRY5 = 5,     // 步兵5号
    OUTPOST = 6,       // 前哨站
    SENTRY = 7,        // 哨兵
    BASE = 8           // 基地
} Target_Type_e;
```

#### 敌方颜色（Enemy_Color_e）

```c
typedef enum {
    COLOR_NONE = 0, // 无颜色
    COLOR_BLUE = 1, // 蓝色
    COLOR_RED = 2   // 红色
} Enemy_Color_e;
```

#### 工作模式（Work_Mode_e）

```c
typedef enum {
    VISION_MODE_AIM = 0,        // 自瞄模式
    VISION_MODE_SMALL_BUFF = 1, // 小符模式
    VISION_MODE_BIG_BUFF = 2    // 大符模式
} Work_Mode_e;
```

#### 弹丸速度（Bullet_Speed_e）

```c
typedef enum {
    BULLET_SPEED_NONE = 0, // 无弹速
    BIG_AMU_10 = 10,       // 大弹丸10m/s
    SMALL_AMU_15 = 15,     // 小弹丸15m/s
    BIG_AMU_16 = 16,       // 大弹丸16m/s
    SMALL_AMU_18 = 18,     // 小弹丸18m/s
    SMALL_AMU_30 = 30      // 小弹丸30m/s
} Bullet_Speed_e;
```

## 5. 通信协议

### 5.1 seasky协议格式

协议采用帧头+数据+帧尾的结构，包含双重CRC校验：

**数据帧结构**:

```
[SOF(1字节)] [数据长度(2字节)] [CRC8(1字节)] [CMD_ID(2字节)] [数据段(N字节)] [CRC16(2字节)]
```

### 5.2 校验机制

- **帧头CRC8校验**：确保帧头数据完整性
- **整包CRC16校验**：确保整个数据包的正确性

### 5.3 数据包大小

```c
#define VISION_RECV_SIZE 18u  // 接收数据包大小
#define VISION_SEND_SIZE 36u  // 发送数据包大小
```

## 6. API接口

### 6.1 初始化函数

```c
/**********************************************************************
 * @函数名  ： VisionInit
 * @功能说明： 视觉通信初始化函数
 * @参数    ： UART_HandleTypeDef *_handle：串口句柄
 * @返回值  ： Vision_Recv_s*：视觉接收数据结构体指针
 ********************************************************************/
Vision_Recv_s *VisionInit(UART_HandleTypeDef *_handle);
```

### 6.2 数据发送函数

```c
/**********************************************************************
 * @函数名  ： VisionSend
 * @功能说明： 视觉数据发送函数
 * @参数    ： 无
 * @返回值  ： 无
 ********************************************************************/
void VisionSend();
```

### 6.3 状态设置函数

```c
/**********************************************************************
 * @函数名  ： VisionSetFlag
 * @功能说明： 设置视觉系统工作标志
 * @参数    ： Enemy_Color_e enemy_color：敌方颜色
 *              Work_Mode_e work_mode：工作模式
 *              Bullet_Speed_e bullet_speed：弹丸速度
 * @返回值  ： 无
 ********************************************************************/
void VisionSetFlag(Enemy_Color_e enemy_color, Work_Mode_e work_mode, Bullet_Speed_e bullet_speed);
```

### 6.4 姿态设置函数

```c
/**********************************************************************
 * @函数名  ： VisionSetAltitude
 * @功能说明： 设置视觉系统姿态角度
 * @参数    ： float yaw：偏航角
 *              float pitch：俯仰角
 *              float roll：横滚角
 * @返回值  ： 无
 ********************************************************************/
void VisionSetAltitude(float yaw, float pitch, float roll);
```

## 7. 使用教程

### 7.1 环境配置

#### 7.1.1 硬件连接

- **UART模式**：连接串口TX/RX到视觉系统对应引脚
- **VCP模式**：通过USB连接视觉系统
- **电源**：确保共地，避免信号干扰

#### 7.1.2 软件配置

在`master_process.c`中选择通信方式：

```c
// 选择UART通信
#define VISION_USE_UART

// 或者选择VCP通信
#define VISION_USE_VCP
```

### 7.2 基本使用流程

#### 步骤1：包含头文件

```c
#include "master_process.h"
```

#### 步骤2：定义串口句柄（UART模式）

```c
extern UART_HandleTypeDef huart1;  // 根据实际串口修改
```

#### 步骤3：初始化视觉通信

```c
// 初始化并获取接收数据指针
Vision_Recv_s *vision_data = VisionInit(&huart1);

// 设置初始工作参数
VisionSetFlag(COLOR_RED, VISION_MODE_AIM, SMALL_AMU_18);
```

#### 步骤4：在主循环中使用

```c
void main_loop() {
    while (1) {
        // 1. 检查是否有目标数据
        if (vision_data->target_state != NO_TARGET) {
            // 2. 获取目标角度
            float target_pitch = vision_data->pitch;
            float target_yaw = vision_data->yaw;
            
            // 3. 根据目标类型选择策略
            switch (vision_data->target_type) {
                case HERO1:
                    // 英雄机器人处理逻辑
                    handle_hero_target(target_pitch, target_yaw);
                    break;
                case INFANTRY3:
                case INFANTRY4:
                case INFANTRY5:
                    // 步兵机器人处理逻辑
                    handle_infantry_target(target_pitch, target_yaw);
                    break;
                case SENTRY:
                    // 哨兵处理逻辑
                    handle_sentry_target(target_pitch, target_yaw);
                    break;
                default:
                    break;
            }
            
            // 4. 检查开火条件
            if (vision_data->fire_mode == AUTO_FIRE && 
                vision_data->target_state == READY_TO_FIRE) {
                // 执行开火
                execute_fire();
            }
        }
        
        // 5. 更新机器人姿态到视觉系统
        float current_yaw = get_current_yaw();
        float current_pitch = get_current_pitch();
        float current_roll = get_current_roll();
        
        VisionSetAltitude(current_yaw, current_pitch, current_roll);
        
        // 6. 发送数据到视觉系统
        VisionSend();
        
        // 7. 延时，控制循环频率
        delay_ms(10);  // 100Hz更新频率
    }
}
```

### 7.3 高级功能使用

#### 7.3.1 工作模式切换

```c
// 切换到小符模式
VisionSetFlag(COLOR_BLUE, VISION_MODE_SMALL_BUFF, SMALL_AMU_15);

// 切换到大符模式
VisionSetFlag(COLOR_RED, VISION_MODE_BIG_BUFF, SMALL_AMU_30);

// 切换回自瞄模式
VisionSetFlag(COLOR_RED, VISION_MODE_AIM, SMALL_AMU_18);
```

#### 7.3.2 弹丸速度调整

```c
// 根据距离调整弹丸速度
float distance = calculate_target_distance();
if (distance < 3.0f) {
    VisionSetFlag(enemy_color, work_mode, SMALL_AMU_15);
} else if (distance < 6.0f) {
    VisionSetFlag(enemy_color, work_mode, SMALL_AMU_18);
} else {
    VisionSetFlag(enemy_color, work_mode, SMALL_AMU_30);
}
```

#### 7.3.3 错误处理和状态监控

```c
// 检查通信状态
if (!RemoteControlIsOnline()) {
    // 通信异常处理
    handle_vision_offline();
}

// 数据有效性检查
if (is_valid_vision_data(vision_data)) {
    // 使用视觉数据
    use_vision_data(vision_data);
} else {
    // 使用备用策略
    use_backup_strategy();
}
```

## 8. 通信配置

### 8.1 UART配置参数

```c
// 推荐配置
huart1.Instance = USART1;
huart1.Init.BaudRate = 115200;        // 波特率
huart1.Init.WordLength = UART_WORDLENGTH_8B;  // 数据位
huart1.Init.StopBits = UART_STOPBITS_1;      // 停止位
huart1.Init.Parity = UART_PARITY_NONE;       // 校验位
huart1.Init.Mode = UART_MODE_TX_RX;         // 收发模式
```

### 8.2 数据流控制

- **硬件流控制**：不推荐，可能影响实时性
- **软件流控制**：不推荐，增加处理复杂度
- **无流控制**：推荐，确保实时性

### 8.3 缓冲区管理

```c
#define VISION_RECV_SIZE 18u  // 接收缓冲区大小
#define VISION_SEND_SIZE 36u  // 发送缓冲区大小
```

## 9. 性能优化

### 9.1 通信频率

- **推荐频率**：100Hz（10ms周期）
- **最高频率**：200Hz（5ms周期）
- **最低频率**：50Hz（20ms周期）

### 9.2 数据处理优化

```c
// 使用DMA减少CPU占用
USARTSend(vision_usart_instance, send_buff, tx_len, USART_TRANSFER_DMA);

// 使用静态缓冲区避免动态分配
static uint8_t send_buff[VISION_SEND_SIZE];
static uint16_t tx_len;
```

### 9.3 错误恢复

```c
// 离线回调函数中实现快速恢复
static void VisionOfflineCallback(void *id) {
    USARTServiceInit(vision_usart_instance);  // 重启串口
    LOGWARNING("[vision] vision offline, restart communication.");
}
```

## 10. 调试与故障排除

### 10.1 常见问题

#### 10.1.1 通信无响应

**症状**：视觉数据不更新
**原因**：

- 串口参数不匹配
- 硬件连接错误
- 视觉系统未启动

**解决**：

```c
// 检查串口配置
printf("BaudRate: %d\n", huart1.Init.BaudRate);
printf("Parity: %d\n", huart1.Init.Parity);

// 检查连接状态
if (HAL_UART_GetState(&huart1) != HAL_UART_STATE_READY) {
    printf("UART not ready\n");
}
```

#### 10.1.2 数据异常

**症状**：接收到错误的角度数据
**原因**：

- 协议格式不匹配
- 数据字节序问题
- CRC校验失败

**解决**：

```c
// 检查协议版本
uint16_t cmd_id = get_protocol_info(rx_buf, &flags, rx_data);
if (cmd_id != expected_cmd_id) {
    printf("CMD ID mismatch: %d\n", cmd_id);
}

// 检查CRC校验
if (!CRC16_Check_Sum(rx_buf, data_length)) {
    printf("CRC check failed\n");
}
```

#### 10.1.3 离线频繁

**症状**：daemon频繁触发离线回调
**原因**：

- 通信延迟过高
- 数据更新频率过低
- daemon重载计数设置不合理

**解决**：

```c
// 调整daemon参数
Daemon_Init_Config_s daemon_conf = {
    .callback = VisionOfflineCallback,
    .owner_id = vision_usart_instance,
    .reload_count = 20,  // 增加到200ms
};
```

### 10.2 调试工具

#### 10.2.1 日志输出

```c
// 启用日志功能
#define ENABLE_VISION_LOG

#ifdef ENABLE_VISION_LOG
#define VISION_LOG(fmt, ...) printf("[VISION] " fmt "\n", ##__VA_ARGS__)
#else
#define VISION_LOG(fmt, ...)
#endif

// 使用日志
VISION_LOG("Received target: pitch=%.2f, yaw=%.2f", vision_data->pitch, vision_data->yaw);
```

#### 10.2.2 数据监控

```c
// 监控数据变化
static Vision_Recv_s last_vision_data;

void monitor_vision_data(Vision_Recv_s *current_data) {
    if (memcmp(&last_vision_data, current_data, sizeof(Vision_Recv_s)) != 0) {
        VISION_LOG("Data updated: state=%d, type=%d", 
                   current_data->target_state, current_data->target_type);
        memcpy(&last_vision_data, current_data, sizeof(Vision_Recv_s));
    }
}
```

### 10.3 性能监控

#### 10.3.1 通信延迟测试

```c
// 测量通信延迟
uint32_t start_time = HAL_GetTick();
VisionSend();
// 等待响应
while (vision_data_update_flag == 0) {
    if (HAL_GetTick() - start_time > 100) {  // 100ms超时
        printf("Communication timeout\n");
        break;
    }
}
uint32_t delay = HAL_GetTick() - start_time;
printf("Communication delay: %d ms\n", delay);
```

#### 10.3.2 数据丢包率统计

```c
// 统计丢包率
static uint32_t total_packets = 0;
static uint32_t lost_packets = 0;

void update_packet_stats(bool packet_received) {
    total_packets++;
    if (!packet_received) {
        lost_packets++;
    }
    
    float loss_rate = (float)lost_packets / total_packets * 100;
    printf("Packet loss rate: %.2f%%\n", loss_rate);
}
```

## 11. 安全注意事项

### 11.1 数据安全

- **输入验证**：验证所有接收到的数据
- **边界检查**：确保角度数据在合理范围内
- **异常处理**：处理通信异常和数据错误

### 11.2 系统安全

- **看门狗机制**：确保系统异常时能自动恢复
- **备份策略**：准备视觉失效时的备用控制方案
- **紧急停止**：实现紧急情况下的安全停止机制

### 11.3 通信安全

- **数据加密**：考虑对敏感数据进行加密
- **身份验证**：验证通信对方的身份
- **防重放攻击**：添加时间戳和序列号

## 12. 版本历史

| 版本   | 日期         | 修改内容   | 作者   |
|------|------------|--------|------|
| v1.0 | 2025-01-01 | 初始版本   |      |
| v1.1 | 2025-01-15 | 完善使用教程 | AI助手 |

## 13. 联系方式

如有问题，请联系：

- 技术支持：NCU_Roboteam
- 邮箱：support@ncu-robomaster.com
- 项目地址：https://github.com/NCU-Roboteam/basic_framework_mc02

---

**注意**：本模块为机器人竞赛专用，使用时请遵守相关比赛规则和安全规范。