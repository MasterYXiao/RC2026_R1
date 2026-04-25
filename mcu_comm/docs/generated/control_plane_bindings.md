# Control Plane Bindings

## Service Definitions
| Service | Enum Entry | Service ID | Request Field | Description |
| --- | --- | --- | --- | --- |
| `set_ctrl_mode` | `SET_CTRL_MODE` | `1` | `ctrl_mode` | 设置底盘控制模式 |
| `set_heading_mode` | `SET_HEADING_MODE` | `2` | `heading_mode` | 设置车头控制模式 |
| `set_velocity_frame` | `SET_VELOCITY_FRAME` | `3` | `velocity_frame` | 设置速度参考系 |

## Action Definitions
| Action | Enum Entry | Action ID | Goal Field | Feedback State Enum | Feedback Source |
| --- | --- | --- | --- | --- | --- |
| `step_transition` | `STEP_TRANSITION` | `1` | `target` | `StepTransitionTaskState` | `SYSTEM_STATUS.action_progress` |
| `acquire_kfs` | `ACQUIRE_KFS` | `2` | `target` | `AcquireKfsTaskState` | `SYSTEM_STATUS.action_progress` |
| `place_kfs` | `PLACE_KFS` | `3` | `command` | `PlaceKfsTaskState` | `SYSTEM_STATUS.action_progress` |
