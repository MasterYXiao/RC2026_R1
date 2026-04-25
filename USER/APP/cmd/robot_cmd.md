# robot_cmd

## 1. 模块职责

`robot_cmd` 不是协议真源，也不负责定义 bit 布局。

它只负责两件事：

1. 消费 `USER/APP/data_def.h` 与 `USER/APP/robot_interface.h` 中的生成语义；
2. 把当前机器人业务挂到 `SYSTEM_CMD` / `SYSTEM_STATUS` 上。

协议真源固定在：

- `mcu_comm/protocol_generator/protocol_definition.json`
- `mcu_comm/protocol_generator/control_plane_enums.yaml`
- `mcu_comm/protocol_generator/system_cmd_schema.yaml`
- `mcu_comm/protocol_generator/system_status_schema.yaml`

## 2. 当前控制面布局

### 2.1 SYSTEM_STATUS

- `Byte0~1`：连续状态位流
  - `init_done`
  - `odom_ok`
  - `task_all_ok`
  - `peer_mcu_comm_ok`
  - `imu_state`
  - `ctrl_mode`
  - `heading_mode`
  - `velocity_frame`
- `Byte2`：service 回显
  - `service_id`
  - `service_result`
  - `service_ticket`
- `Byte3~4`：action 通用状态
  - `action_id`
  - `action_state`
  - `action_ticket`
  - `action_result`
  - `action_progress`

### 2.2 SYSTEM_CMD

- `Byte0`：service 请求
  - `service_id`
  - `service_arg`
  - `service_ticket`
- `Byte1`：action 请求
  - `action_id`
  - `action_cmd`
  - `action_ticket`
- `Byte2`：action 参数
  - `action_param`

> 精确 bit 偏移、位宽、保留位与枚举值，以 `USER/APP/data_def.h` 和 `mcu_comm/docs/generated/system_*_layout.md` 为准。

## 3. 当前 service

- `SYSTEM_CMD_SERVICE_ID_SET_CTRL_MODE`
  - 参数来自 `ChassisCtrlMode`
  - `RELAX`
    - 空闲模式，不对底盘电机下发控制
  - `MANUAL`
    - 当前与 `CMD_VEL` 共用现有速度输入链路
  - `CMD_VEL`
    - 正常执行速度控制解算
  - `BRAKE_STOP`
    - 所有速度与轮速目标清零
- `SYSTEM_CMD_SERVICE_ID_SET_HEADING_MODE`
  - 参数来自 `HeadingMode`
- `SYSTEM_CMD_SERVICE_ID_SET_VELOCITY_FRAME`
  - 参数来自 `VelocityFrame`
  - `WORLD=0`
    - 速度方向按世界坐标系定义，MCU 内部转换为机体系后解算
  - `BODY=1`
    - 速度方向直接按机体系定义

MCU 侧收到 service 后，只允许：

1. 校验参数是否合法；
2. 更新本地控制状态；
3. 立即写回 `SYSTEM_STATUS.service_*` 作为 ACK。

## 4. 当前 action

### 4.1 `step_transition`

- goal：`StepTransitionGoal`
  - `UP_STEP`
  - `DOWN_STEP`
- 阶段码来源：`SYSTEM_STATUS.action_progress`
- 业务阶段：
  - `IDLE`
  - `UP_STEP`
  - `DOWN_STEP`
  - `UP_STEP_DONE`
  - `DOWN_STEP_DONE`

### 4.2 `acquire_kfs`

- goal：`AcquireKfsGoal`
  - `PLUS_20CM`
  - `MINUS_20CM`
  - `PLUS_40CM`
- 阶段码来源：`SYSTEM_STATUS.action_progress`

### 4.3 `place_kfs`

- goal：`PlaceKfsGoal`
  - `PICK_KFS`
  - `OPEN_SUCTION`
  - `CLOSE_SUCTION`
  - `LIFT_KFS`
- 阶段码来源：`SYSTEM_STATUS.action_progress`
- 业务阶段：
  - `IDLE`
  - `PICKING_KFS`
  - `ACQUIRE_SUCCESS`
  - `ACQUIRE_FAIL`
  - `PLACING`
  - `PLACE_SUCCESS`
  - `PLACE_FAIL`
  - `OPEN_SUCTION`
  - `CLOSE_SUCTION`

## 5. MCU 侧如何使用

下行 `SYSTEM_CMD` 到达 MCU 后，生成链路会自动：

1. 写入 `g_system_cmd`
2. 调用 `SystemCmdCallback(void *data)`

业务代码应当：

- 只使用 `data_def.h` 中的生成枚举和 bit 宏
- 不手写偏移常量
- 不重新定义 service / action ID

本文件当前实现了一个最小非阻塞状态机：

- `RobotCmdTask()`
  - 推进三个 action 的阶段机
  - 刷新 `SYSTEM_STATUS`
- `RobotCmdCommPublishNow()`
  - `SYSTEM_CMD` 收到后立即回传一帧状态
  - 让 ROS2 尽快看到 service / action ACK
- `RobotCmdCommPublishTick()`
  - 周期发送当前 `SYSTEM_STATUS`
- `SystemCmdCallback()`
  - 解析 service / action 请求
  - 对重复 `ticket` 只回显，不重复执行

## 6. ROS2 侧如何使用

`mcu_comm` 节点直接对外暴露：

- Topic
  - `/odom`
  - `/imu/data`
  - `~/system_status`
  - `~/heading_target_deg`
- Service
  - `~/services/set_ctrl_mode`
  - `~/services/set_heading_mode`
  - `~/services/set_velocity_frame`
- Action
  - `~/actions/step_transition`
  - `~/actions/acquire_kfs`
  - `~/actions/place_kfs`

三个动作都不再绑定独立数据包。
ROS2 action feedback / result 中的 `task_state`，统一来自 `SYSTEM_STATUS.action_progress`。

其中底盘控制当前分为两路输入：

- `cmd_vel`
  - 提供平移速度向量和角速度；
  - ROS2 节点会编码为 `speed_mps / direction_cdeg / yaw_rate_radps`
- `~/heading_target_deg`
  - 使用 `std_msgs/Float32`
  - 单位 `deg`
  - ROS2 节点会编码为 `CHASSIS_CTRL.heading_cdeg`
  - 在 `TARGET_HEADING/FOLLOW_TARGET` 模式下生效

## 7. 修改流程

若要修改控制面协议，顺序必须固定：

1. 修改 `protocol_definition.json` / YAML schema
2. 运行 `python3 mcu_comm/deploy.py`
3. 重新编译：
   - `python3 -m unittest mcu_comm/protocol_generator/tests/test_control_plane_schema.py -v`
   - `python3 -m unittest mcu_comm/protocol_generator/tests/test_system_status_schema.py -v`
   - `source /opt/ros/humble/setup.bash && cmake -S mcu_comm -B /tmp/mcu_comm_build && cmake --build /tmp/mcu_comm_build -j8`
   - `source /opt/ros/humble/setup.bash && cmake -S mcu_comm/ros2_package -B /tmp/mcu_comm_ros2_build && cmake --build /tmp/mcu_comm_ros2_build -j8`
   - `cmake --preset Debug && cmake --build --preset Debug -j16`

禁止直接手改以下受管产物中的协议语义：

- `USER/APP/data_def.*`
- `USER/APP/robot_interface.*`
- `mcu_comm/msg/*`
- `mcu_comm/srv/*`
- `mcu_comm/action/*`
