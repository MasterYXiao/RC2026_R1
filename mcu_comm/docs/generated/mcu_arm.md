# MCU_ARM

- MID: `0x04`
- 描述: 机械臂MCU
- MCU系列: `h7`
- 下位机通信方式: `usb`
- 串口波特率: `115200`
- ROS2 节点名: `mcu_arm_node`
- ROS2 Launch: `mcu_arm.launch.py`
- 上位机连接方式: `serial`
- 串口设备: `/dev/NCU_STM_ARM`
- 上位机波特率: `115200`

## 归属数据包
- `0x03` `MOTOR_DATA`: `bidirectional`
- `0x06` `ROBOT_SWITCH`: `pc_to_mcu`
