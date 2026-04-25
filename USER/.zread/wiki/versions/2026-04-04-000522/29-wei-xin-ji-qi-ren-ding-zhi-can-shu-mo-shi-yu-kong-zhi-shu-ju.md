本页只回答一个问题：**当你把这套代码迁移到一台新的机器人时，应该改哪些“定义层”内容，才能让车型、控制模式和通信控制数据与新机器人一致**。从代码结构看，这类定制并不集中在单一文件，而是分散在三组入口：`APP/robot_def.h` 负责机器人级参数与控制模式类型，`APP/chassis/chassis_def.h` 负责底盘车型与机械/运动学参数，`APP/data_def.h`、`APP/data_def.c` 与 `APP/robot_interface.c` 负责上位机控制数据的 PID、结构体、注册表和回调绑定。Sources: [robot_def.h](APP/robot_def.h#L20-L39) [robot_def.h](APP/robot_def.h#L48-L98) [data_def.h](APP/data_def.h#L21-L159) [data_def.c](APP/data_def.c#L36-L87) [robot_interface.c](APP/robot_interface.c#L46-L60) [chassis_def.h](APP/chassis/chassis_def.h#L28-L49) [chassis_def.h](APP/chassis/chassis_def.h#L78-L147)

## 定制入口总览

对于“新机器人适配”，代码里的定制入口可以按**机器人级定义、底盘级定义、通信级定义**三层理解。机器人级定义决定板型、云台零位与控制模式枚举；底盘级定义决定车型、轮数、几何尺寸和速度上限；通信级定义决定上位机究竟发什么字段、字段长度是多少、由哪个回调消费。只有这三层同时一致，新机器人才能在“编译通过、控制正确、通信匹配”三个维度上都成立。Sources: [robot_def.h](APP/robot_def.h#L20-L39) [robot_def.h](APP/robot_def.h#L54-L193) [chassis_def.h](APP/chassis/chassis_def.h#L28-L49) [chassis_def.h](APP/chassis/chassis_def.h#L59-L76) [chassis_def.h](APP/chassis/chassis_def.h#L78-L147) [data_def.h](APP/data_def.h#L23-L159)

```text
APP/
├── robot_def.h          # 机器人级参数、模式枚举、控制/反馈结构体
├── data_def.h/.c        # 上位机协议PID、数据结构、注册表、序列化
├── robot_interface.c    # PID回调注册、发送接口、默认弱回调
└── chassis/
    ├── chassis_def.h    # 车型选择、几何参数、速度限制、控制宏
    └── chassis.c        # 控制回调的实际消费与单位换算
```

上面的目录关系对应的是“**定义在头文件，生效在初始化，落地在回调与控制函数**”的路径：`RobotInit()` 会先初始化底盘，再初始化 `RobotInterface`；`RobotInterfaceInit()` 里注册 PID 回调；底盘文件中的 `ChassisCtrlCallback()` 则把接收到的协议数据转换成内部控制命令并进入 `chassis_control()`。Sources: [robot.c](APP/robot.c#L58-L119) [robot_interface.c](APP/robot_interface.c#L46-L60) [chassis.c](APP/chassis/chassis.c#L794-L821)

| 定制层级 | 核心文件 | 你需要改什么 | 改完影响什么 |
|---|---|---|---|
| 机器人级 | `APP/robot_def.h` | 板型宏、云台对齐参数、控制模式枚举、控制结构体 | 编译目标、模式表达、应用间共享控制数据 |
| 底盘级 | `APP/chassis/chassis_def.h` | 车型宏、轮数派生、几何参数、限速参数、偏航 PID 参数 | 运动学、里程计、速度上限、偏航控制 |
| 通信级 | `APP/data_def.h/.c`、`APP/robot_interface.c` | PID 编号、结构体长度、全局数据实例、回调注册 | 上位机协议兼容性、接收分发、发送反馈 |

这个表反映的不是“建议分层”，而是代码中已经实现的事实分层：`robot_def.h` 和 `data_def.h` 都使用 `#pragma pack(1)` 定义可传输结构；`chassis_def.h` 通过宏派生车型能力；`robot_interface.c` 通过 `PID_RegisterCallback()` 把 PID 与消费逻辑绑定起来。Sources: [robot_def.h](APP/robot_def.h#L48-L53) [robot_def.h](APP/robot_def.h#L157-L232) [data_def.h](APP/data_def.h#L45-L123) [chassis_def.h](APP/chassis/chassis_def.h#L37-L76) [robot_interface.c](APP/robot_interface.c#L51-L57)

## 一、先定“这是什么机器人”：板型与机器人级参数

新机器人定制的第一步不是改控制算法，而是先确定**编译时身份**。`APP/robot_def.h` 中只允许 `ONE_BOARD`、`CHASSIS_BOARD`、`GIMBAL_BOARD` 三者之一被定义，并通过预处理检查冲突；这意味着新机器人首先要决定自己是单板整机、底盘板还是云台板工程。如果这一步定义错误，后续初始化路径和参与编译的模块范围都会变化。Sources: [robot_def.h](APP/robot_def.h#L20-L24) [robot_def.h](APP/robot_def.h#L41-L46) [robot.c](APP/robot.c#L26-L34) [robot.c](APP/robot.c#L89-L99)

机器人级的机械零位与安装方向参数也都集中在 `robot_def.h`。其中 `YAW_CHASSIS_ALIGN_ECD`、`YAW_ECD_GREATER_THAN_4096`、`PITCH_HORIZON_ECD`、`PITCH_MAX_ANGLE`、`PITCH_MIN_ANGLE` 描述云台零位和角度边界；`CENTER_GIMBAL_OFFSET_X/Y` 描述云台旋转中心相对底盘几何中心的偏移；`GYRO2GIMBAL_DIR_YAW/PITCH/ROLL` 描述 IMU 与云台轴方向关系。这些宏都直接写在文件顶部注释明确要求“根据不同机器人进行修改”。Sources: [robot_def.h](APP/robot_def.h#L25-L39)

如果你的新机器人**没有改协议，但改了机构**，通常这里至少要核对两类参数：一类是“零位类”，例如云台编码器对齐值和水平位；另一类是“方向类”，例如陀螺仪轴向与机构正方向是否一致。代码没有提供运行时配置入口，这些值都是**编译期宏**，因此适配新机器人时应把它们视为首批必改项。Sources: [robot_def.h](APP/robot_def.h#L25-L39) [robot.c](APP/robot.c#L20-L24)

## 二、再定“它怎么跑”：底盘车型、几何尺寸与速度边界

底盘级适配的核心文件是 `APP/chassis/chassis_def.h`。当前支持的车型宏有 `CHASSIS_MODEL_MECANUM_O`、`CHASSIS_MODEL_MECANUM_X`、`CHASSIS_MODEL_OMNI3`、`CHASSIS_MODEL_SWERVE`、`CHASSIS_MODEL_DIFFERENTIAL`，并通过 `CHASSIS_PROJECT_SELECTED_MODEL -> CHASSIS_SELECTED_MODEL -> CHASSIS_MODEL/SELECTED_CHASSIS` 这一兼容链派生最终车型。因此，为新机器人切换车型时，最直接的入口是 `CHASSIS_PROJECT_SELECTED_MODEL` 或构建系统传入 `CHASSIS_SELECTED_MODEL`。Sources: [chassis_def.h](APP/chassis/chassis_def.h#L28-L57)

车型一旦选定，`chassis_def.h` 会继续自动派生 `CHASSIS_WHEEL_COUNT` 和 `CHASSIS_HAS_STEER`。这意味着车型选择不是单纯“换一个名字”，而是会影响后续公共结构体中轮组数组长度、是否存在转向电机以及不同车型源文件的行为边界。新机器人如果从麦轮切到舵轮或差速，必须先让这里的派生关系正确。Sources: [chassis_def.h](APP/chassis/chassis_def.h#L59-L76) [chassis.h](APP/chassis/chassis.h#L154-L168)

几何与运动限制参数也统一放在这个文件。`WHEELTRACK`、`WHEELBASE`、`WHEEL_TO_CORE_DISTANCE`、`WHEEL_RADIUS`、`WHEEL_PERIMETER_M`、`WHEEL_MOTOR_RATIO`、`ENC_TICKS_PER_REV` 用于描述底盘机械结构与传动；`MAX_LINEAR_VEL`、`MAX_LINEAR_VEL_X`、`MAX_LINEAR_VEL_Y`、`MAX_YAW_RATE_DEG`、`MAX_YAW_RATE_RAD` 描述允许的最大运动边界；`YAW_KP/KI/KD` 与 `YAW_RATE_KP/KI/KD` 描述偏航控制参数。Sources: [chassis_def.h](APP/chassis/chassis_def.h#L78-L130)

这些参数不是“仅供显示”的文档性宏，而是被实际控制代码消费。例如 `chassis_control()` 会用 `MAX_LINEAR_VEL` 对目标速度限幅，`chassis_PID()` 会把 `YAW_KP/KI/KD` 写入 PID 参数，而各车型文件会把 `WHEELTRACK` 等几何值写入 `ctx->geometry`。所以新机器人如果外形尺寸、减速比或允许车速不同，就不能只改上位机，而必须同步改这里。Sources: [chassis.c](APP/chassis/chassis.c#L776-L792) [chassis.c](APP/chassis/chassis.c#L860-L869) [chassis_mecanum_o.c](APP/chassis/chassis_mecanum_o.c#L337-L337) [chassis_mecanum_x.c](APP/chassis/chassis_mecanum_x.c#L337-L337) [chassis_omni3.c](APP/chassis/chassis_omni3.c#L366-L366) [chassis_swerve.c](APP/chassis/chassis_swerve.c#L658-L658) [chassis_differential.c](APP/chassis/chassis_differential.c#L346-L346)

| 参数类别 | 代表宏 | 含义 | 新机器人何时必须修改 |
|---|---|---|---|
| 车型选择 | `CHASSIS_PROJECT_SELECTED_MODEL` / `CHASSIS_SELECTED_MODEL` | 选择麦轮、三全向、舵轮、差速等 | 车型变化时必须修改 |
| 结构尺寸 | `WHEELTRACK`、`WHEELBASE`、`WHEEL_TO_CORE_DISTANCE` | 影响运动学与旋转几何 | 车体尺寸变化时必须修改 |
| 轮系参数 | `WHEEL_RADIUS`、`WHEEL_MOTOR_RATIO`、`ENC_TICKS_PER_REV` | 影响轮速、里程与电机映射 | 轮径/减速比/编码器变化时必须修改 |
| 运动限制 | `MAX_LINEAR_VEL*`、`MAX_YAW_RATE_*` | 影响控制限幅 | 最高速度或安全边界变化时修改 |
| 偏航控制 | `YAW_KP/KI/KD`、`YAW_RATE_KP/KI/KD` | 影响航向保持与旋转响应 | 车体惯量或控制目标变化时修改 |

这张表对应的是代码里真实存在的宏入口，而不是抽象建议。尤其要注意，`CTRL_DT`、`CHASSIS_CTRL_PERIOD_MS`、`CHASSIS_ODOM_TASK_PERIOD_MS` 也写在同一文件中，它们定义了控制与里程计任务的周期常量，因此如果你只是在更换机器人参数，通常优先改几何和限制，不应把任务周期与机构参数混为一谈。Sources: [chassis_def.h](APP/chassis/chassis_def.h#L110-L147)

## 三、定义“它有哪些模式”：控制模式枚举与控制结构体

新机器人若需要不同的工作模式，应该从 `APP/robot_def.h` 中的枚举和控制结构体入手。当前代码已经定义了 `Robot_Status_e`、`App_Status_e`、`chassis_mode_e`、`gimbal_mode_e`、`shoot_mode_e`、`friction_mode_e` 等基础模式类型，其中底盘模式包括 `CHASSIS_ZERO_FORCE`、`CHASSIS_ROTATE`、`CHASSIS_NO_FOLLOW`、`CHASSIS_FOLLOW_GIMBAL_YAW`，云台模式包括 `GIMBAL_ZERO_FORCE`、`GIMBAL_FREE_MODE`、`GIMBAL_GYRO_MODE`。Sources: [robot_def.h](APP/robot_def.h#L54-L124)

这些枚举不是孤立常量，而是作为控制数据结构的一部分被设计出来的。`Chassis_Ctrl_Cmd_s` 包含 `vx`、`vy`、`wz`、`offset_angle`、`chassis_mode`、`chassis_speed_buff`；`Gimbal_Ctrl_Cmd_s` 包含 `yaw`、`pitch`、`chassis_rotate_wz`、`gimbal_mode`。因此，如果新机器人需要新增一种“控制模式”，仅仅在业务逻辑里写 `if/else` 不够，应该先确认该模式是否需要成为跨模块共享的显式枚举值。Sources: [robot_def.h](APP/robot_def.h#L157-L193)

需要特别区分两组“控制表示”：一组是 `robot_def.h` 中面向应用层共享的 `Chassis_Ctrl_Cmd_s` / `Gimbal_Ctrl_Cmd_s`；另一组是 `data_def.h` 中面向通信协议的 `chassisCtrl_t`。前者字段是浮点与模式枚举，适合应用内部表达；后者字段是定长 `int16_t`，适合链路传输。新机器人如果只是改应用内部控制抽象，应优先改 `robot_def.h`；如果连上位机发送格式也要改，则还要同步改 `data_def.h`。Sources: [robot_def.h](APP/robot_def.h#L157-L193) [data_def.h](APP/data_def.h#L47-L54)

| 层次 | 结构体 | 典型字段 | 主要用途 |
|---|---|---|---|
| 应用层控制表达 | `Chassis_Ctrl_Cmd_s` | `vx`、`vy`、`wz`、`chassis_mode` | 应用间共享控制语义 |
| 应用层控制表达 | `Gimbal_Ctrl_Cmd_s` | `yaw`、`pitch`、`gimbal_mode` | 云台控制语义 |
| 协议层控制表达 | `chassisCtrl_t` | `v_mps`、`d_rad`、`w`、`heading_angle` | 固定长度传输载荷 |

如果你要给新机器人增加模式，最稳妥的做法是先判断它属于哪一层：**只是应用内部状态机差异**，改 `robot_def.h`；**需要跨上位机链路传输的新字段**，改 `data_def.h`；**既要新增模式又要从上位机直接配置它**，则两处都要改，且字段数量和长度必须保持发送端与接收端一致。Sources: [robot_def.h](APP/robot_def.h#L157-L193) [data_def.h](APP/data_def.h#L43-L123)

## 四、定义“上位机发什么”：PID、结构体长度与全局注册表

`APP/data_def.h` 是新机器人通信控制数据的协议根文件。这里定义了设备 ID，如 `PC_MASTER`、`PC_SLAVE`、`MCU_CHASSIS`、`MCU_ARM`、`MCU_ONE`；也定义了 PID 分配表，如 `PID_CHASSIS_CTRL`、`PID_CHASSIS_FEEDBACK`、`PID_MOTOR_DATA`、`PID_IMU_EULER`、`PID_IMU_QUATERNION`、`PID_ROBOT_SWITCH`、`PID_SYSTEM_STATUS`。如果新机器人引入新的控制数据类型，必须先在这里获得一个新的 PID。Sources: [data_def.h](APP/data_def.h#L21-L42)

协议数据结构本身也都在这里定义，并显式使用 `#pragma pack(1)` 做 1 字节对齐。现有的 `chassisCtrl_t` 包含四个 `int16_t` 字段，总长度 8 字节；`chassisFeedback_t` 为 16 字节；`motorData_t` 为 13 字节；`systemStatus_t` 为 1 字节。这意味着新机器人一旦修改控制结构字段，**字段类型和结构体总长度**都会直接影响链路兼容性。Sources: [data_def.h](APP/data_def.h#L45-L112)

`APP/data_def.c` 则把这些定义落到运行时。`PID_Registry_Init()` 会清空 `pid_registry[256]`，然后为每个 PID 绑定 `target_mid`、`data_len`、`callback`、`data_ptr`；同时文件内还定义了所有全局数据实例，例如 `g_chassis_ctrl`、`g_chassis_feedback`、`g_motor_data`、`g_robot_switch`。因此，当你给新机器人新增一个 PID 时，不仅要改头文件声明，还要改注册表初始化和全局实例。Sources: [data_def.c](APP/data_def.c#L21-L32) [data_def.c](APP/data_def.c#L36-L80)

序列化实现目前非常直接：各 `*_serialize()` 函数统一使用 `memcpy()` 按结构体原样拷贝到发送缓冲区。这说明当前协议假设发送端和接收端对结构体布局、字节序、字段含义已经完全一致。对新机器人来说，这意味着**改字段时不能只改一侧**，否则即使编译通过，也会在运行时产生错位解析。Sources: [data_def.c](APP/data_def.c#L89-L137)

| 你想做的事 | 必改文件 | 必改内容 |
|---|---|---|
| 增加一个新的上位机控制命令 | `data_def.h` | 新 PID 宏、新结构体定义、新 extern 声明 |
| 让该命令进入运行时注册表 | `data_def.c` | 新全局实例、`PID_Registry_Init()` 表项 |
| 让该命令被业务逻辑消费 | `robot_interface.c` 或具体模块源文件 | `PID_RegisterCallback()` 与实际回调实现 |
| 让该命令可被发送 | `robot_interface.h/.c` | 新发送接口与 `Comm_Send()` 封装 |

这张表的关键点在于：**当前工程没有自动反射式注册机制**。PID、数据长度、数据指针、回调注册、发送接口都是显式手写的，因此新机器人每增加一种控制数据，都要沿着“定义 → 注册 → 回调 → 发送/消费”完整补齐。Sources: [data_def.h](APP/data_def.h#L114-L159) [data_def.c](APP/data_def.c#L36-L87) [robot_interface.h](APP/robot_interface.h#L27-L53) [robot_interface.c](APP/robot_interface.c#L46-L60)

## 五、让新控制数据真正生效：初始化、回调注册与单位换算

控制数据真正进入系统的入口不在 `data_def.*`，而在 `RobotInterfaceInit()`。这里先调用 `Comm_Init(NULL)` 初始化通信管理器，再通过 `PID_RegisterCallback()` 把 `PID_CHASSIS_CTRL`、`PID_MOTOR_DATA`、`PID_ROBOT_SWITCH` 分别绑定到 `ChassisCtrlCallback`、`MotorDataCallback`、`RobotSwitchCallback`。因此，新机器人如果加了新的控制 PID，仅仅在注册表里加 `data_ptr` 还不够，还要在这里补回调注册。Sources: [robot_interface.c](APP/robot_interface.c#L46-L60)

`Comm_Init()` 内部会调用 `PID_Registry_Init()`，这构成了“协议定义生效”的初始化闭环：先选择默认传输层，再初始化协议帧，然后初始化 PID 注册表。也就是说，`data_def.c` 里的修改不会自动生效到系统，只有在 `RobotInterfaceInit() -> Comm_Init() -> PID_Registry_Init()` 这条链路执行后，运行时才能认出你的新结构体。Sources: [robot_interface.c](APP/robot_interface.c#L51-L57) [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L50-L69) [robot.c](APP/robot.c#L101-L110)

当前底盘控制的实际消费逻辑在 `APP/chassis/chassis.c` 中覆盖了默认弱回调。`ChassisCtrlCallback()` 会把 `chassisCtrl_t` 里的四个 `int16_t` 字段转换成内部使用的单位：`v_mps * 0.001f` 得到 `m/s`，`d_rad * 0.001f` 得到 `rad`，`w * 0.001f` 先视为 `rad/s` 再通过 `RAD_TO_DEG` 转成 `deg/s`，`heading_angle * 0.001f` 转成 `deg`，最后调用 `chassis_control()`。这说明新机器人若修改了协议字段单位，就必须同步改这里的换算。Sources: [chassis.c](APP/chassis/chassis.c#L794-L821)

`RobotSwitchCallback()` 也是新机器人常见的定制点。当前它只消费 `switch_mask` 中两位：`CHASSIS_SWITCH_FRAME_BODY_MASK` 用来切换 `body/world` 速度参考系，`CHASSIS_SWITCH_RESET_MASK` 用来触发系统复位。如果你希望给新机器人增加更多“开关位控制”，应沿用这个位掩码模式，在 `robotSwitch_t` 和回调解析逻辑两侧同时扩展。Sources: [data_def.h](APP/data_def.h#L99-L109) [chassis_def.h](APP/chassis/chassis_def.h#L136-L139) [chassis.c](APP/chassis/chassis.c#L823-L848)

## 六、推荐的定制顺序

下面这张流程图对应当前代码已经存在的依赖顺序。它的含义是：**先确定机器人和车型，再确定模式，再确定通信格式，最后补运行时注册和消费逻辑**。如果顺序反过来，比如先写回调再改结构体，最后往往会在长度不匹配或单位不一致时返工。Sources: [robot_def.h](APP/robot_def.h#L20-L39) [robot_def.h](APP/robot_def.h#L54-L193) [chassis_def.h](APP/chassis/chassis_def.h#L28-L130) [data_def.h](APP/data_def.h#L21-L159) [robot_interface.c](APP/robot_interface.c#L46-L60) [chassis.c](APP/chassis/chassis.c#L794-L848)

```mermaid
flowchart TD
    A[确认板型 ONE_BOARD / CHASSIS_BOARD / GIMBAL_BOARD] --> B[修改 robot_def.h 机器人级参数]
    B --> C[选择底盘车型 CHASSIS_SELECTED_MODEL]
    C --> D[修改 chassis_def.h 几何/限速/PID 参数]
    D --> E[确认是否需要新增模式枚举或控制字段]
    E --> F[如需跨链路传输 修改 data_def.h 的 PID 与结构体]
    F --> G[修改 data_def.c 注册表与全局实例]
    G --> H[在 RobotInterfaceInit 中注册回调]
    H --> I[在具体模块中实现回调与单位换算]
    I --> J[通过 RobotInit -> RobotInterfaceInit 生效]
```

按这个顺序操作时，可以把每一步的验证目标固定下来：板型和车型看能否正确编译；几何和限速看底盘是否按预期受限；模式枚举看结构体是否能表达新语义；协议层看 PID 长度和字段是否与对端一致；回调层看是否真正进入控制函数。这样能把“新机器人适配”拆成可验证的离散步骤。Sources: [robot.c](APP/robot.c#L58-L119) [robot_interface.c](APP/robot_interface.c#L46-L60) [data_def.c](APP/data_def.c#L36-L87) [chassis.c](APP/chassis/chassis.c#L776-L821)

## 七、修改前后对照：最常见的三类改法

最常见的第一类修改是**切换车型**。当前默认车型是 `CHASSIS_MODEL_MECANUM_O`；如果新机器人是舵轮，则入口应改为 `CHASSIS_MODEL_SWERVE`。Sources: [chassis_def.h](APP/chassis/chassis_def.h#L37-L49)

| 场景 | 修改前 | 修改后 |
|---|---|---|
| 默认麦轮 O 型 | `#define CHASSIS_PROJECT_SELECTED_MODEL CHASSIS_MODEL_MECANUM_O` | `#define CHASSIS_PROJECT_SELECTED_MODEL CHASSIS_MODEL_SWERVE` |

这类修改的本质不是“名字替换”，而是让后续轮数、是否有转向机构等派生宏自动变化，所以它应该发生在 `chassis_def.h` 的车型入口，而不是散落修改多个源文件。Sources: [chassis_def.h](APP/chassis/chassis_def.h#L37-L76)

第二类常见修改是**调整新机器人的机械尺寸和性能边界**，例如轮距、轴距和最高线速度。Sources: [chassis_def.h](APP/chassis/chassis_def.h#L78-L123)

| 场景 | 修改前 | 修改后示例 |
|---|---|---|
| 轮距/轴距适配 | `#define WHEELTRACK 500.0f` | `#define WHEELTRACK 420.0f` |
| 轮距/轴距适配 | `#define WHEELBASE 500.0f` | `#define WHEELBASE 380.0f` |
| 速度上限适配 | `#define MAX_LINEAR_VEL 5.0f` | `#define MAX_LINEAR_VEL 3.0f` |

这些宏会直接影响控制限幅和几何写入，因此它们属于“行为参数”，不是单纯的注释性文档。Sources: [chassis.c](APP/chassis/chassis.c#L776-L792) [chassis_mecanum_o.c](APP/chassis/chassis_mecanum_o.c#L337-L337)

第三类常见修改是**为新机器人增加一种新的协议控制数据**。当前底盘控制协议是 `PID_CHASSIS_CTRL` 对应 `chassisCtrl_t`；如果新机器人需要额外字段，就必须同时改协议结构体、注册表和回调注册。Sources: [data_def.h](APP/data_def.h#L34-L54) [data_def.c](APP/data_def.c#L36-L80) [robot_interface.c](APP/robot_interface.c#L54-L57)

| 步骤 | 修改点 |
|---|---|
| 1 | 在 `data_def.h` 新增 PID 宏和结构体 |
| 2 | 在 `data_def.c` 新增全局实例和 `pid_registry` 表项 |
| 3 | 在 `robot_interface.c` 的 `RobotInterfaceInit()` 注册回调 |
| 4 | 在具体模块中实现该回调的单位换算和业务消费 |

这类改法的关键不是“新增一个结构体”，而是保证**定义、注册、回调**三段全部连通；缺任一段，数据都只会停留在缓冲区或默认空实现里。Sources: [data_def.h](APP/data_def.h#L114-L159) [data_def.c](APP/data_def.c#L36-L87) [robot_interface.c](APP/robot_interface.c#L46-L60) [robot_interface.c](APP/robot_interface.c#L188-L228)

## 八、定制完成后的最小核对清单

当你完成新机器人适配后，最小核对清单可以收敛成五项：**板型是否唯一、车型是否正确、几何参数是否更新、协议长度是否一致、回调是否被实际注册并消费**。这五项都能在当前代码中找到明确落点，不需要靠经验猜测。Sources: [robot_def.h](APP/robot_def.h#L20-L24) [robot_def.h](APP/robot_def.h#L41-L46) [chassis_def.h](APP/chassis/chassis_def.h#L37-L76) [chassis_def.h](APP/chassis/chassis_def.h#L78-L130) [data_def.h](APP/data_def.h#L45-L123) [robot_interface.c](APP/robot_interface.c#L46-L60) [chassis.c](APP/chassis/chassis.c#L794-L848)

| 核对项 | 直接检查位置 | 通过标准 |
|---|---|---|
| 板型唯一 | `APP/robot_def.h` | 三种板型宏仅有一个启用 |
| 车型正确 | `APP/chassis/chassis_def.h` | `CHASSIS_SELECTED_MODEL` 符合目标车型 |
| 机械参数正确 | `APP/chassis/chassis_def.h` | 轮距、轴距、轮径、减速比与实物一致 |
| 协议一致 | `APP/data_def.h/.c` | PID、结构体长度、注册表项与对端完全一致 |
| 控制已接通 | `APP/robot_interface.c`、`APP/chassis/chassis.c` | 回调已注册，且能进入具体消费函数 |

如果你下一步要继续处理“新增应用、主题或传输通道”的问题，应转到[新增应用、主题或传输通道的扩展步骤](30-xin-zeng-ying-yong-zhu-ti-huo-chuan-shu-tong-dao-de-kuo-zhan-bu-zou)；如果你想继续做联调与问题定位，应转到[调试、日志、故障检测与健康状态指示](31-diao-shi-ri-zhi-gu-zhang-jian-ce-yu-jian-kang-zhuang-tai-zhi-shi)。这两个页面是当前页面之后最自然的下一步，但不属于本页的定制范围。Sources: [robot_interface.h](APP/robot_interface.h#L27-L53) [robot_interface.c](APP/robot_interface.c#L46-L60) [chassis.c](APP/chassis/chassis.c#L794-L848)