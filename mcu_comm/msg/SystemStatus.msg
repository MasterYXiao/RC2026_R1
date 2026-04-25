uint8[5] status_bytes  # 控制面原始字节数组
uint8 init_done  # 初始化完成标志
uint8 odom_ok  # odom 状态
uint8 task_all_ok  # 任务运行状态
uint8 peer_mcu_comm_ok  # 多 MCU 通信状态
uint8 imu_state  # IMU 状态
uint8 ctrl_mode  # 当前底盘控制模式
uint8 heading_mode  # 当前车头控制模式
uint8 velocity_frame  # 当前速度参考系
uint8 service_id  # 服务回显标识
uint8 service_result  # 服务执行结果
uint8 service_ticket  # 服务票据回显
uint8 action_id  # 当前动作标识
uint8 action_state  # 当前动作状态
uint8 action_ticket  # 动作票据回显
uint8 action_result  # 动作结果
uint8 action_progress  # 当前 action 阶段码
uint8 IMU_STATE_DISABLED=0
uint8 IMU_STATE_OK=1
uint8 IMU_STATE_FAULT=2
uint8 CTRL_MODE_RELAX=0
uint8 CTRL_MODE_MANUAL=1
uint8 CTRL_MODE_CMD_VEL=2
uint8 CTRL_MODE_BRAKE_STOP=3
uint8 HEADING_MODE_DISABLED=0
uint8 HEADING_MODE_LOCK_ZERO=1
uint8 HEADING_MODE_TARGET_HEADING=2
uint8 HEADING_MODE_FOLLOW_TARGET=3
uint8 VELOCITY_FRAME_WORLD=0
uint8 VELOCITY_FRAME_BODY=1
uint8 SERVICE_ID_NONE=0
uint8 SERVICE_ID_SET_CTRL_MODE=1
uint8 SERVICE_ID_SET_HEADING_MODE=2
uint8 SERVICE_ID_SET_VELOCITY_FRAME=3
uint8 SERVICE_RESULT_NONE=0
uint8 SERVICE_RESULT_OK=1
uint8 SERVICE_RESULT_REJECT=2
uint8 SERVICE_RESULT_ERROR=3
uint8 ACTION_ID_NONE=0
uint8 ACTION_ID_STEP_TRANSITION=1
uint8 ACTION_ID_ACQUIRE_KFS=2
uint8 ACTION_ID_PLACE_KFS=3
uint8 ACTION_STATE_IDLE=0
uint8 ACTION_STATE_ACCEPTED=1
uint8 ACTION_STATE_RUNNING=2
uint8 ACTION_STATE_CANCELING=3
uint8 ACTION_STATE_SUCCEEDED=4
uint8 ACTION_STATE_CANCELED=5
uint8 ACTION_STATE_ABORTED=6
uint8 ACTION_STATE_REJECTED=7
uint8 ACTION_RESULT_NONE=0
uint8 ACTION_RESULT_OK=1
uint8 ACTION_RESULT_FAIL=2
uint8 ACTION_RESULT_TIMEOUT=3
