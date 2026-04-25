# RSCF_C MCU-ROS2 通信开发说明

> 范围：本文档仅描述 `RSCF_C` 当前保留的通信配置、串口映射和联调入口，不再保留旧板卡链路、旧串口实例方案或固定串口路径假设。

## 1. 当前通信拓扑

### 1.1 板端

- 设备标识：`MCU_ONE`，`MID = 0x05`
- MCU：`STM32F407IGHx`
- MCU 间通信：开发板丝印 `UART2` -> `USART1 (PA9/PB7)` -> `115200 8N1`
- 上下位机通信：`USB OTG FS CDC`
- 外部串口 IMU：开发板丝印 `UART1` -> `USART6 (PG14/PG9)` -> `115200 8N1`

### 1.2 主机侧

- 默认串口路径使用稳定的 `by-id` 设备名，而不是固定的 `ttyUSB*`
- 默认通信参数：`115200`
- 当前串口样例配置文件：
  - `mcu_comm/config/mcu_one_serial_usb_cdc.yaml`
  - `mcu_comm/ros2_package/config/mcu_one_serial_usb_cdc.yaml`

## 2. 当前保留的配置文件

| 文件 | 用途 |
|------|------|
| `mcu_comm/config/mcu_one_config.json` | 当前设备快照与默认串口路径 |
| `mcu_comm/config/mcu_one_serial_usb_cdc.yaml` | 直接运行 ROS2 节点时的串口参数样例 |
| `mcu_comm/ros2_package/config/mcu_one_serial_usb_cdc.yaml` | ROS2 包镜像目录中的同名样例 |

如果 PC 侧串口路径变化，只修改 `port_name`，保持波特率为 `115200`。

## 3. 推荐联调方式

### 3.1 直接指定串口参数

```bash
ros2 launch mcu_comm mcu_one.launch.py \
  transport_type:=serial \
  fallback_transport_type:=serial \
  port_name:=/dev/serial/by-id/usb-NCUEmbedded_Virtual_ComPort_347D38553133-if00 \
  baud_rate:=115200
```

### 3.2 加载 YAML 参数文件

```bash
ros2 run mcu_comm mcu_comm_node \
  --ros-args \
  --params-file mcu_comm/config/mcu_one_serial_usb_cdc.yaml \
  -r __node:=mcu_one_serial
```

## 4. 当前有效文档

- `mcu_comm/docs/DEVELOPMENT.md`
- `mcu_comm/docs/文档索引.md`
- `mcu_comm/docs/generated/mcu_one.md`
- `mcu_comm/docs/generated/system_cmd_layout.md`
- `mcu_comm/docs/generated/system_status_layout.md`
- `mcu_comm/docs/generated/control_plane_bindings.md`

## 5. 维护约束

- 不再保留固定 `ttyUSB*` 命名样例。
- 不再保留旧串口实例、蓝牙串口桥接和旧板卡路径说明。
- 若协议生成结果发生变化，应同步刷新 `mcu_comm/docs/generated/` 中对应快照文件。
