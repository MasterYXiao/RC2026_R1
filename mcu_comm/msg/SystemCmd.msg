uint8[3] cmd_bytes  # 控制面原始字节数组
uint8 service_id  # 服务标识
uint8 service_arg  # 服务参数
uint8 service_ticket  # 服务票据
uint8 action_id  # 动作标识
uint8 action_cmd  # 动作命令
uint8 action_ticket  # 动作票据
uint8 action_param  # 动作参数
uint8 SERVICE_ID_NONE=0
uint8 SERVICE_ID_SET_CTRL_MODE=1
uint8 SERVICE_ID_SET_HEADING_MODE=2
uint8 SERVICE_ID_SET_VELOCITY_FRAME=3
uint8 ACTION_ID_NONE=0
uint8 ACTION_ID_STEP_TRANSITION=1
uint8 ACTION_ID_ACQUIRE_KFS=2
uint8 ACTION_ID_PLACE_KFS=3
uint8 ACTION_CMD_START=0
uint8 ACTION_CMD_CANCEL=1
uint8 ACTION_CMD_QUERY=2
uint8 ACTION_CMD_RESERVED=3
