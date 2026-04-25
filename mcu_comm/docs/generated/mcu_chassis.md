# MCU_CHASSIS

- MID: `0x03`
- 描述: 底盘MCU
- MCU系列: `f4`
- 下位机通信方式: `usb`
- 串口波特率: `115200`
- ROS2 节点名: `mcu_chassis_node`
- ROS2 Launch: `mcu_chassis.launch.py`
- 上位机连接方式: `tcp`
- TCP 主机: `192.168.1.10`
- TCP 端口: `8899`

## 归属数据包
- `0x01` `CHASSIS_CTRL`: `pc_to_mcu`
- `0x02` `CHASSIS_FEEDBACK`: `mcu_to_pc`
- `0x03` `MOTOR_DATA`: `bidirectional`
- `0x04` `IMU_EULER`: `mcu_to_pc`
- `0x05` `IMU_QUATERNION`: `mcu_to_pc`
- `0x06` `ROBOT_SWITCH`: `pc_to_mcu`
