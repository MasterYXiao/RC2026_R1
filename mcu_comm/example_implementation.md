# MCU_COMM 数据解析实现示例

## 核心设计思路

```
JSON协议定义 → 代码生成器 → 结构体定义 + 虚函数接口 → 运行时memcpy解析 → 虚函数回调
```

## 1. 根据JSON生成的结构体定义

### JSON定义示例
```json
{
  "pid": "0x01",
  "name": "CHASSIS_CTRL",
  "description": "底盘控制指令",
  "direction": "pc_to_mcu",
  "target_mid": ["0x03"],
  "data_fields": [
    {"name": "v_mps", "type": "int16", "description": "速度大小，单位: m/s * 1000"},
    {"name": "d_rad", "type": "int16", "description": "速度方向，单位: rad * 1000"},
    {"name": "w", "type": "int16", "description": "旋转速度，单位: rad/s * 1000"},
    {"name": "heading_angle", "type": "int16", "description": "车体方位角，单位: rad * 1000"}
  ]
}
```

### 自动生成的结构体（C++版本）
```cpp
// include/mcu_comm/generated/data_types.hpp
#pragma once
#include <cstdint>

namespace mcu_comm {
namespace generated {

// PID: 0x01, LEN: 8 (4 * int16_t)
struct CHASSIS_CTRL_t {
    int16_t v_mps;           // 偏移: 0-1
    int16_t d_rad;           // 偏移: 2-3
    int16_t w;               // 偏移: 4-5
    int16_t heading_angle;   // 偏移: 6-7
};

// PID: 0x02, LEN: 16 (4 * float)
struct CHASSIS_FEEDBACK_t {
    float vx_mps;      // 偏移: 0-3
    float vy_mps;      // 偏移: 4-7
    float odom_x_mm;   // 偏移: 8-11
    float odom_y_mm;   // 偏移: 12-15
};

// PID: 0x09 测试数据包
struct TEST_PACKET_t {
    int16_t test_int16;   // 偏移: 0-1
    float test_float;     // 偏移: 2-5
    uint8_t test_uint8;   // 偏移: 6
    // 注意: 这里可能需要填充1字节来对齐
};

} // namespace generated
} // namespace mcu_comm
```

## 2. 虚函数回调接口定义

```cpp
// include/mcu_comm/processor/packet_handlers.hpp
#pragma once
#include "mcu_comm/generated/data_types.hpp"

namespace mcu_comm {
namespace processor {

class IPacketHandler {
public:
    virtual ~IPacketHandler() = default;
    
    // PID: 0x01
    virtual void onChassisCtrl(const generated::CHASSIS_CTRL_t& data) = 0;
    
    // PID: 0x02
    virtual void onChassisFeedback(const generated::CHASSIS_FEEDBACK_t& data) = 0;
    
    // PID: 0x09 测试包
    virtual void onTestPacket(const generated::TEST_PACKET_t& data) = 0;
    
    // 可以添加更多PID对应的虚函数...
};

} // namespace processor
} // namespace mcu_comm
```

## 3. 数据解析核心实现

```cpp
// src/processor/packet_processor.cpp
#include "mcu_comm/processor/packet_processor.hpp"
#include <cstring>  // for memcpy

namespace mcu_comm {
namespace processor {

// 数据包头部结构（PID + LEN）
struct PacketHeader {
    uint8_t pid;
    uint8_t len;
};

void PacketProcessor::processFrame(const Frame& frame) {
    size_t offset = 0;
    
    // 遍历帧中的所有数据包
    while (offset < frame.data.size()) {
        // 1. 解析PID和LEN
        if (offset + 2 > frame.data.size()) {
            break;  // 数据不足
        }
        
        uint8_t pid = frame.data[offset];
        uint8_t len = frame.data[offset + 1];
        
        // 2. 检查数据完整性
        if (offset + 2 + len > frame.data.size()) {
            break;  // 数据长度不足
        }
        
        // 3. 根据PID分发处理
        const uint8_t* payload = frame.data.data() + offset + 2;
        dispatchByPid(pid, len, payload);
        
        // 4. 移动到下一个包
        offset += 2 + len;
    }
}

void PacketProcessor::dispatchByPid(uint8_t pid, uint8_t len, const uint8_t* payload) {
    switch (pid) {
        case 0x01: {
            // PID 0x01: CHASSIS_CTRL
            if (len != sizeof(generated::CHASSIS_CTRL_t)) {
                handleError("CHASSIS_CTRL length mismatch");
                return;
            }
            generated::CHASSIS_CTRL_t data;
            memcpy(&data, payload, sizeof(data));  // 直接拷贝到结构体
            
            if (handler_) {
                handler_->onChassisCtrl(data);  // 调用虚函数
            }
            break;
        }
        
        case 0x02: {
            // PID 0x02: CHASSIS_FEEDBACK
            if (len != sizeof(generated::CHASSIS_FEEDBACK_t)) {
                handleError("CHASSIS_FEEDBACK length mismatch");
                return;
            }
            generated::CHASSIS_FEEDBACK_t data;
            memcpy(&data, payload, sizeof(data));  // 直接拷贝到结构体
            
            if (handler_) {
                handler_->onChassisFeedback(data);  // 调用虚函数
            }
            break;
        }
        
        case 0x09: {
            // PID 0x09: TEST_PACKET
            if (len != sizeof(generated::TEST_PACKET_t)) {
                handleError("TEST_PACKET length mismatch");
                return;
            }
            generated::TEST_PACKET_t data;
            memcpy(&data, payload, sizeof(data));  // 直接拷贝到结构体
            
            if (handler_) {
                handler_->onTestPacket(data);  // 调用虚函数
            }
            break;
        }
        
        default:
            handleUnknownPid(pid);
            break;
    }
}

} // namespace processor
} // namespace mcu_comm
```

## 4. 用户使用示例

```cpp
// user_application.cpp
#include "mcu_comm/processor/packet_handlers.hpp"
#include "mcu_comm/generated/data_types.hpp"
#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/imu.hpp>

class MyRobotHandler : public mcu_comm::processor::IPacketHandler {
public:
    MyRobotHandler(rclcpp::Node::SharedPtr node) 
        : node_(node) {
        // 创建ROS发布者
        imu_pub_ = node_->create_publisher<sensor_msgs::msg::Imu>("imu/data", 10);
    }
    
    // 实现虚函数：处理底盘控制数据（PID: 0x01）
    void onChassisCtrl(const mcu_comm::generated::CHASSIS_CTRL_t& data) override {
        // 数据已经通过memcpy填充到结构体，直接使用
        float v_mps = data.v_mps / 1000.0f;
        float d_rad = data.d_rad / 1000.0f;
        float w = data.w / 1000.0f;
        float heading = data.heading_angle / 1000.0f;
        
        RCLCPP_INFO(node_->get_logger(), 
            "Chassis Control: v=%.2f m/s, d=%.2f rad, w=%.2f rad/s, heading=%.2f rad",
            v_mps, d_rad, w, heading);
        
        // 这里可以调用底盘控制API
        // robot_chassis_.setVelocity(v_mps, d_rad, w);
    }
    
    // 实现虚函数：处理底盘反馈数据（PID: 0x02）
    void onChassisFeedback(const mcu_comm::generated::CHASSIS_FEEDBACK_t& data) override {
        // 直接使用结构体成员
        RCLCPP_INFO(node_->get_logger(),
            "Chassis Feedback: vx=%.2f, vy=%.2f, odom=(%.2f, %.2f)",
            data.vx_mps, data.vy_mps, data.odom_x_mm, data.odom_y_mm);
    }
    
    // 实现虚函数：处理测试数据包（PID: 0x09）
    void onTestPacket(const mcu_comm::generated::TEST_PACKET_t& data) override {
        RCLCPP_INFO(node_->get_logger(),
            "Test Packet: int16=%d, float=%.2f, uint8=%u",
            data.test_int16, data.test_float, data.test_uint8);
    }
    
private:
    rclcpp::Node::SharedPtr node_;
    rclcpp::Publisher<sensor_msgs::msg::Imu>::SharedPtr imu_pub_;
};

// 主函数
int main(int argc, char** argv) {
    rclcpp::init(argc, argv);
    auto node = std::make_shared<rclcpp::Node>("robot_node");
    
    // 创建用户处理器
    auto handler = std::make_shared<MyRobotHandler>(node);
    
    // 创建包处理器并设置处理器
    auto packet_processor = std::make_shared<mcu_comm::processor::PacketProcessor>();
    packet_processor->setHandler(handler);
    
    // ... 启动通信线程
    
    rclcpp::spin(node);
    rclcpp::shutdown();
    return 0;
}
```

## 5. STM32端（下位机）实现

```c
// stm32_firmware/APP/robot_interface.h
#ifndef ROBOT_INTERFACE_H
#define ROBOT_INTERFACE_H

#include <stdint.h>

// 自动生成的结构体（C版本）
struct CHASSIS_CTRL_t {
    int16_t v_mps;
    int16_t d_rad;
    int16_t w;
    int16_t heading_angle;
};

// 虚函数声明（使用弱符号）
__attribute__((weak)) void onChassisCtrlReceived(const struct CHASSIS_CTRL_t* data);

#endif
```

```c
// stm32_firmware/APP/robot_interface.c
#include "robot_interface.h"
#include <string.h>

// 默认空实现（弱符号）
__attribute__((weak)) void onChassisCtrlReceived(const struct CHASSIS_CTRL_t* data) {
    // 默认空实现
    (void)data;
}

// 协议解析回调
void handlePacket(uint8_t pid, uint8_t len, const uint8_t* payload) {
    switch (pid) {
        case 0x01: {
            struct CHASSIS_CTRL_t chassis_ctrl;
            memcpy(&chassis_ctrl, payload, sizeof(chassis_ctrl));
            onChassisCtrlReceived(&chassis_ctrl);  // 调用虚函数
            break;
        }
        // ... 其他PID
    }
}
```

```c
// 用户实现（在APP层重写弱符号）
#include "robot_interface.h"
#include "chassis_driver.h"

// 重写虚函数实现
void onChassisCtrlReceived(const struct CHASSIS_CTRL_t* data) {
    // 直接使用结构体数据控制底盘
    float v = data->v_mps / 1000.0f;
    float d = data->d_rad / 1000.0f;
    float w = data->w / 1000.0f;
    
    chassis_set_velocity(v, d, w);
}
```

## 6. 关键优势

| 特性 | 实现方式 | 优势 |
|------|----------|------|
| **结构体定义** | JSON自动生成 | 与协议定义完全一致 |
| **数据解析** | `memcpy`直接拷贝 | 高效，无需逐字段解析 |
| **用户接口** | 虚函数回调 | 类型安全，IDE自动补全 |
| **跨平台** | STM32类型为基准 | 确保PL值计算一致 |
| **扩展性** | 新增PID只需修改JSON | 自动生成代码 |

## 7. 注意事项

1. **字节序问题**：STM32是小端，ROS2端需要确认主机字节序，必要时进行转换
2. **结构体对齐**：确保结构体没有填充字节，可以使用`__attribute__((packed))`
3. **PL值计算**：统一以STM32类型大小为基准
