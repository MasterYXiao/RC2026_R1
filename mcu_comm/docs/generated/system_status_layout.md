# SYSTEM_STATUS Layout

## Summary
- Packet Direction: `mcu_to_pc`
- Bytes: `5`
- Fields: `16`

## Fields
| Field | Enum | Bit Offset | Bit Width | Value Range | Sync Direction | Apply Mode | Description |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `init_done` | `RAW` | `0` | `1` | `0-1` | `mcu_to_pc` | `passive` | 初始化完成标志 |
| `odom_ok` | `RAW` | `1` | `1` | `0-1` | `mcu_to_pc` | `passive` | odom 状态 |
| `task_all_ok` | `RAW` | `2` | `1` | `0-1` | `mcu_to_pc` | `passive` | 任务运行状态 |
| `peer_mcu_comm_ok` | `RAW` | `3` | `1` | `0-1` | `mcu_to_pc` | `passive` | 多 MCU 通信状态 |
| `imu_state` | `ImuState` | `4` | `2` | `0-2` | `mcu_to_pc` | `passive` | IMU 状态 |
| `ctrl_mode` | `ChassisCtrlMode` | `6` | `2` | `0-3` | `mcu_to_pc` | `passive` | 当前底盘控制模式 |
| `heading_mode` | `HeadingMode` | `8` | `2` | `0-3` | `mcu_to_pc` | `passive` | 当前车头控制模式 |
| `velocity_frame` | `VelocityFrame` | `10` | `1` | `0-1` | `mcu_to_pc` | `passive` | 当前速度参考系 |
| `service_id` | `ServiceId` | `16` | `2` | `0-3` | `mcu_to_pc` | `passive` | 服务回显标识 |
| `service_result` | `ServiceResult` | `18` | `2` | `0-3` | `mcu_to_pc` | `passive` | 服务执行结果 |
| `service_ticket` | `RAW` | `20` | `2` | `0-3` | `mcu_to_pc` | `passive` | 服务票据回显 |
| `action_id` | `ActionId` | `24` | `2` | `0-3` | `mcu_to_pc` | `passive` | 当前动作标识 |
| `action_state` | `ActionState` | `26` | `3` | `0-7` | `mcu_to_pc` | `passive` | 当前动作状态 |
| `action_ticket` | `RAW` | `29` | `2` | `0-3` | `mcu_to_pc` | `passive` | 动作票据回显 |
| `action_result` | `ActionResult` | `32` | `2` | `0-3` | `mcu_to_pc` | `passive` | 动作结果 |
| `action_progress` | `RAW` | `34` | `6` | `0-63` | `mcu_to_pc` | `passive` | 当前 action 阶段码 |

## Enums
### `ImuState`

| Value | Name | Description |
| --- | --- | --- |
| `0` | `DISABLED` | IMU 状态 |
| `1` | `OK` | IMU 状态 |
| `2` | `FAULT` | IMU 状态 |

### `ChassisCtrlMode`

| Value | Name | Description |
| --- | --- | --- |
| `0` | `RELAX` | 底盘控制模式 |
| `1` | `MANUAL` | 底盘控制模式 |
| `2` | `CMD_VEL` | 底盘控制模式 |
| `3` | `BRAKE_STOP` | 底盘控制模式 |

### `HeadingMode`

| Value | Name | Description |
| --- | --- | --- |
| `0` | `DISABLED` | 车头控制模式 |
| `1` | `LOCK_ZERO` | 车头控制模式 |
| `2` | `TARGET_HEADING` | 车头控制模式 |
| `3` | `FOLLOW_TARGET` | 车头控制模式 |

### `VelocityFrame`

| Value | Name | Description |
| --- | --- | --- |
| `0` | `WORLD` | 速度参考系 |
| `1` | `BODY` | 速度参考系 |

### `ServiceId`

| Value | Name | Description |
| --- | --- | --- |
| `0` | `NONE` | 轻量服务标识 |
| `1` | `SET_CTRL_MODE` | 轻量服务标识 |
| `2` | `SET_HEADING_MODE` | 轻量服务标识 |
| `3` | `SET_VELOCITY_FRAME` | 轻量服务标识 |

### `ServiceResult`

| Value | Name | Description |
| --- | --- | --- |
| `0` | `NONE` | 轻量服务执行结果 |
| `1` | `OK` | 轻量服务执行结果 |
| `2` | `REJECT` | 轻量服务执行结果 |
| `3` | `ERROR` | 轻量服务执行结果 |

### `ActionId`

| Value | Name | Description |
| --- | --- | --- |
| `0` | `NONE` | 轻量动作标识 |
| `1` | `STEP_TRANSITION` | 轻量动作标识 |
| `2` | `ACQUIRE_KFS` | 轻量动作标识 |
| `3` | `PLACE_KFS` | 轻量动作标识 |

### `ActionCmd`

| Value | Name | Description |
| --- | --- | --- |
| `0` | `START` | 轻量动作控制命令 |
| `1` | `CANCEL` | 轻量动作控制命令 |
| `2` | `QUERY` | 轻量动作控制命令 |
| `3` | `RESERVED` | 轻量动作控制命令 |

### `ActionState`

| Value | Name | Description |
| --- | --- | --- |
| `0` | `IDLE` | 轻量动作执行状态 |
| `1` | `ACCEPTED` | 轻量动作执行状态 |
| `2` | `RUNNING` | 轻量动作执行状态 |
| `3` | `CANCELING` | 轻量动作执行状态 |
| `4` | `SUCCEEDED` | 轻量动作执行状态 |
| `5` | `CANCELED` | 轻量动作执行状态 |
| `6` | `ABORTED` | 轻量动作执行状态 |
| `7` | `REJECTED` | 轻量动作执行状态 |

### `ActionResult`

| Value | Name | Description |
| --- | --- | --- |
| `0` | `NONE` | 轻量动作最终结果 |
| `1` | `OK` | 轻量动作最终结果 |
| `2` | `FAIL` | 轻量动作最终结果 |
| `3` | `TIMEOUT` | 轻量动作最终结果 |

### `StepTransitionGoal`

| Value | Name | Description |
| --- | --- | --- |
| `0` | `UP_STEP` | 上下台阶目标 |
| `1` | `DOWN_STEP` | 上下台阶目标 |

### `StepTransitionTaskState`

| Value | Name | Description |
| --- | --- | --- |
| `0` | `IDLE` | 上下台阶动作阶段 |
| `1` | `UP_STEP` | 上下台阶动作阶段 |
| `2` | `DOWN_STEP` | 上下台阶动作阶段 |
| `3` | `UP_STEP_DONE` | 上下台阶动作阶段 |
| `4` | `DOWN_STEP_DONE` | 上下台阶动作阶段 |

### `AcquireKfsGoal`

| Value | Name | Description |
| --- | --- | --- |
| `0` | `PLUS_20CM` | 取 KFS 目标位置 |
| `1` | `MINUS_20CM` | 取 KFS 目标位置 |
| `2` | `PLUS_40CM` | 取 KFS 目标位置 |

### `AcquireKfsTaskState`

| Value | Name | Description |
| --- | --- | --- |
| `0` | `IDLE` | 取 KFS 动作阶段 |
| `1` | `STARTED` | 取 KFS 动作阶段 |
| `2` | `APPROACHING` | 取 KFS 动作阶段 |
| `3` | `ACQUIRING` | 取 KFS 动作阶段 |
| `4` | `ACQUIRE_SUCCESS` | 取 KFS 动作阶段 |
| `5` | `ACQUIRE_FAIL` | 取 KFS 动作阶段 |
| `6` | `PLACING` | 取 KFS 动作阶段 |
| `7` | `PLACE_SUCCESS` | 取 KFS 动作阶段 |
| `8` | `PLACE_FAIL` | 取 KFS 动作阶段 |
| `9` | `TASK_DONE` | 取 KFS 动作阶段 |
| `10` | `TASK_FAIL` | 取 KFS 动作阶段 |

### `PlaceKfsGoal`

| Value | Name | Description |
| --- | --- | --- |
| `0` | `PICK_KFS` | 放置 KFS 动作命令 |
| `1` | `OPEN_SUCTION` | 放置 KFS 动作命令 |
| `2` | `CLOSE_SUCTION` | 放置 KFS 动作命令 |
| `3` | `LIFT_KFS` | 放置 KFS 动作命令 |

### `PlaceKfsTaskState`

| Value | Name | Description |
| --- | --- | --- |
| `0` | `IDLE` | 放置 KFS 动作阶段 |
| `1` | `PICKING_KFS` | 放置 KFS 动作阶段 |
| `2` | `ACQUIRE_SUCCESS` | 放置 KFS 动作阶段 |
| `3` | `ACQUIRE_FAIL` | 放置 KFS 动作阶段 |
| `4` | `PLACING` | 放置 KFS 动作阶段 |
| `5` | `PLACE_SUCCESS` | 放置 KFS 动作阶段 |
| `6` | `PLACE_FAIL` | 放置 KFS 动作阶段 |
| `7` | `OPEN_SUCTION` | 放置 KFS 动作阶段 |
| `8` | `CLOSE_SUCTION` | 放置 KFS 动作阶段 |

## Bit Layout
| Byte | Bit | Field | Enum | Value Range | Sync Direction | Apply Mode | Description |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `0` | `0` | `init_done` | `` | `0-1` | `mcu_to_pc` | `passive` | 初始化完成标志 |
| `0` | `1` | `odom_ok` | `` | `0-1` | `mcu_to_pc` | `passive` | odom 状态 |
| `0` | `2` | `task_all_ok` | `` | `0-1` | `mcu_to_pc` | `passive` | 任务运行状态 |
| `0` | `3` | `peer_mcu_comm_ok` | `` | `0-1` | `mcu_to_pc` | `passive` | 多 MCU 通信状态 |
| `0` | `4` | `imu_state` | `ImuState` | `0-2` | `mcu_to_pc` | `passive` | IMU 状态 |
| `0` | `5` | `imu_state` | `ImuState` | `0-2` | `mcu_to_pc` | `passive` | IMU 状态 |
| `0` | `6` | `ctrl_mode` | `ChassisCtrlMode` | `0-3` | `mcu_to_pc` | `passive` | 当前底盘控制模式 |
| `0` | `7` | `ctrl_mode` | `ChassisCtrlMode` | `0-3` | `mcu_to_pc` | `passive` | 当前底盘控制模式 |
| `1` | `0` | `heading_mode` | `HeadingMode` | `0-3` | `mcu_to_pc` | `passive` | 当前车头控制模式 |
| `1` | `1` | `heading_mode` | `HeadingMode` | `0-3` | `mcu_to_pc` | `passive` | 当前车头控制模式 |
| `1` | `2` | `velocity_frame` | `VelocityFrame` | `0-1` | `mcu_to_pc` | `passive` | 当前速度参考系 |
| `1` | `3` | `NULL` | `-` | `-` | `-` | `-` | Auto byte align before service_id |
| `1` | `4` | `NULL` | `-` | `-` | `-` | `-` | Auto byte align before service_id |
| `1` | `5` | `NULL` | `-` | `-` | `-` | `-` | Auto byte align before service_id |
| `1` | `6` | `NULL` | `-` | `-` | `-` | `-` | Auto byte align before service_id |
| `1` | `7` | `NULL` | `-` | `-` | `-` | `-` | Auto byte align before service_id |
| `2` | `0` | `service_id` | `ServiceId` | `0-3` | `mcu_to_pc` | `passive` | 服务回显标识 |
| `2` | `1` | `service_id` | `ServiceId` | `0-3` | `mcu_to_pc` | `passive` | 服务回显标识 |
| `2` | `2` | `service_result` | `ServiceResult` | `0-3` | `mcu_to_pc` | `passive` | 服务执行结果 |
| `2` | `3` | `service_result` | `ServiceResult` | `0-3` | `mcu_to_pc` | `passive` | 服务执行结果 |
| `2` | `4` | `service_ticket` | `` | `0-3` | `mcu_to_pc` | `passive` | 服务票据回显 |
| `2` | `5` | `service_ticket` | `` | `0-3` | `mcu_to_pc` | `passive` | 服务票据回显 |
| `2` | `6` | `NULL` | `-` | `-` | `-` | `-` | Auto byte align before action_id |
| `2` | `7` | `NULL` | `-` | `-` | `-` | `-` | Auto byte align before action_id |
| `3` | `0` | `action_id` | `ActionId` | `0-3` | `mcu_to_pc` | `passive` | 当前动作标识 |
| `3` | `1` | `action_id` | `ActionId` | `0-3` | `mcu_to_pc` | `passive` | 当前动作标识 |
| `3` | `2` | `action_state` | `ActionState` | `0-7` | `mcu_to_pc` | `passive` | 当前动作状态 |
| `3` | `3` | `action_state` | `ActionState` | `0-7` | `mcu_to_pc` | `passive` | 当前动作状态 |
| `3` | `4` | `action_state` | `ActionState` | `0-7` | `mcu_to_pc` | `passive` | 当前动作状态 |
| `3` | `5` | `action_ticket` | `` | `0-3` | `mcu_to_pc` | `passive` | 动作票据回显 |
| `3` | `6` | `action_ticket` | `` | `0-3` | `mcu_to_pc` | `passive` | 动作票据回显 |
| `3` | `7` | `NULL` | `-` | `-` | `-` | `-` | Padding / unused |
| `4` | `0` | `action_result` | `ActionResult` | `0-3` | `mcu_to_pc` | `passive` | 动作结果 |
| `4` | `1` | `action_result` | `ActionResult` | `0-3` | `mcu_to_pc` | `passive` | 动作结果 |
| `4` | `2` | `action_progress` | `` | `0-63` | `mcu_to_pc` | `passive` | 当前 action 阶段码 |
| `4` | `3` | `action_progress` | `` | `0-63` | `mcu_to_pc` | `passive` | 当前 action 阶段码 |
| `4` | `4` | `action_progress` | `` | `0-63` | `mcu_to_pc` | `passive` | 当前 action 阶段码 |
| `4` | `5` | `action_progress` | `` | `0-63` | `mcu_to_pc` | `passive` | 当前 action 阶段码 |
| `4` | `6` | `action_progress` | `` | `0-63` | `mcu_to_pc` | `passive` | 当前 action 阶段码 |
| `4` | `7` | `action_progress` | `` | `0-63` | `mcu_to_pc` | `passive` | 当前 action 阶段码 |
