这页只回答一个问题：**当你要把这套工程适配到自己的机器人时，应该改哪些宏、看哪些结构体、以及这些配置最终会流向哪里**。从仓库现状看，参数配置并不是集中在单一文件里完成，而是分成三层：**整机级编译/姿态参数在 `APP/robot_def.h`，底盘机械与控制参数在 `APP/chassis/chassis_def.h`，通信打包结构在 `APP/data_def.h`，而运行时公共结构体则统一收口在 `APP/chassis/chassis.h`**。`RobotInit()` 会在启动时显式提醒开发者检查 `robot_def.h`，然后按板型条件进入底盘初始化与接口注册，因此“参数是否配置正确”直接影响后续模块能否按预期工作。Sources: [robot.c](APP/robot.c#L20-L24) [robot.c](APP/robot.c#L58-L119) [robot_def.h](APP/robot_def.h#L20-L39) [chassis_def.h](APP/chassis/chassis_def.h#L28-L148) [data_def.h](APP/data_def.h#L21-L159) [chassis.h](APP/chassis/chassis.h#L35-L325)

## 先建立心智模型：参数分布在哪些文件

如果从“第一性原理”看，机器人配置本质上分为四类：**编译目标选择、机械/传感器常量、控制命令与反馈结构、通信协议结构**。当前工程把它们分别放在不同文件中：`robot_def.h` 负责板型宏、云台/底盘关键常量以及跨应用共享的枚举和控制结构；`chassis_def.h` 负责底盘车型、几何、限幅、任务周期与控制器宏；`chassis.h` 负责运行态结构体定义，例如底盘几何、命令、反馈、轮组状态与统一上下文；`data_def.h` 负责上位机协议中的 PID 和打包结构，且明确要求与 PC 端保持一致。Sources: [robot_def.h](APP/robot_def.h#L20-L39) [robot_def.h](APP/robot_def.h#L48-L98) [robot_def.h](APP/robot_def.h#L157-L219) [chassis_def.h](APP/chassis/chassis_def.h#L28-L148) [chassis.h](APP/chassis/chassis.h#L56-L285) [data_def.h](APP/data_def.h#L10-L12) [data_def.h](APP/data_def.h#L21-L159)

```mermaid
flowchart TD
    A[APP/robot_def.h<br/>整机级编译与共享控制结构] --> B[APP/robot.c<br/>RobotInit 启动检查]
    C[APP/chassis/chassis_def.h<br/>底盘车型/几何/限幅宏] --> D[APP/chassis/chassis.h<br/>公共结构体]
    D --> E[APP/chassis/chassis.c<br/>上下文同步与运行]
    F[APP/data_def.h<br/>协议PID与打包结构] --> G[APP/data_def.c<br/>全局实例与PID注册表]
    G --> H[APP/robot_interface.c<br/>回调注册与发送接口]
    B --> E
    E --> H
```

上图可以这样理解：**宏定义文件决定“编译时长什么样”，结构体头文件决定“运行时数据长什么样”，接口文件决定“这些数据怎么和外部通信”**。因此配置一个新机器人时，不是只改一个头文件，而是沿着“编译宏 → 机械参数 → 运行态结构 → 通信结构”的顺序检查。Sources: [robot.c](APP/robot.c#L58-L119) [chassis.c](APP/chassis/chassis.c#L69-L118) [data_def.c](APP/data_def.c#L36-L87) [robot_interface.c](APP/robot_interface.c#L46-L61)

## 相关文件地图

下面这些文件就是本页真正会涉及的“配置面”。如果你的目标只是**让机器人参数与结构体定义正确落位**，优先阅读它们即可。Sources: [robot_def.h](APP/robot_def.h#L1-L235) [chassis_def.h](APP/chassis/chassis_def.h#L1-L149) [chassis.h](APP/chassis/chassis.h#L1-L331) [data_def.h](APP/data_def.h#L1-L166)

```text
APP/
├── robot.c                  # 启动时提示检查 robot_def.h，并按板型初始化
├── robot_def.h              # 板型宏、姿态/安装参数、共享控制与反馈结构
├── data_def.h               # 上位机协议PID与打包结构
├── data_def.c               # 协议全局实例、PID注册表
├── robot_interface.c        # 回调注册、发送接口
└── chassis/
    ├── chassis_def.h        # 底盘车型、几何、控制器、周期宏
    ├── chassis.h            # 底盘公共结构体与上下文
    ├── chassis.c            # legacy结构与新上下文同步
    └── docs/底盘使用与配置.md  # 底盘配置使用说明
```

## 第一步：确定编译目标板型

最先要确认的是**这份固件到底给哪块板编译**。`robot_def.h` 提供了 `ONE_BOARD`、`CHASSIS_BOARD`、`GIMBAL_BOARD` 三组选项，并通过预处理检查保证三者只能同时存在一个；一旦定义冲突，编译阶段直接报错。`robot.c` 随后使用这些宏来决定是否编译底盘初始化路径，因此板型宏是整机参数配置的第一入口。Sources: [robot_def.h](APP/robot_def.h#L20-L24) [robot_def.h](APP/robot_def.h#L41-L46) [robot.c](APP/robot.c#L26-L34) [robot.c](APP/robot.c#L89-L99)

### 板型宏修改示例

| 场景 | 修改前 | 修改后 |
|---|---|---|
| 单板整车 | `#define ONE_BOARD` | 保持不变 |
| 仅底盘板 | `#define ONE_BOARD` | `// #define ONE_BOARD`<br>`#define CHASSIS_BOARD` |
| 仅云台板 | `#define ONE_BOARD` | `// #define ONE_BOARD`<br>`#define GIMBAL_BOARD` |

这个表的重点不是语法本身，而是提醒你：**板型切换属于编译期决定，不是运行期开关**。改完以后必须重新编译，而且只能保留一个定义。Sources: [robot_def.h](APP/robot_def.h#L20-L24) [robot_def.h](APP/robot_def.h#L41-L46)

## 第二步：填写整机级安装与姿态参数

`robot_def.h` 中第二类关键内容是**与机器人实体装配直接相关的常量**。包括云台与底盘对齐时的编码器基准值、Pitch 水平位、Pitch 角度限位、云台相对底盘中心的安装偏移，以及 IMU 到云台欧拉角方向的符号定义。它们都写成宏，注释也明确指出：**如果有机械改动，需要同步修改这些值**。Sources: [robot_def.h](APP/robot_def.h#L25-L39)

### 整机级参数一览

| 参数 | 含义 | 当前文件位置 |
|---|---|---|
| `YAW_CHASSIS_ALIGN_ECD` | 云台与底盘同向时的 yaw 编码器值 | `APP/robot_def.h` |
| `YAW_ECD_GREATER_THAN_4096` | 对齐编码值是否大于 4096 | `APP/robot_def.h` |
| `PITCH_HORIZON_ECD` | Pitch 水平位置编码器值 | `APP/robot_def.h` |
| `PITCH_MAX_ANGLE` / `PITCH_MIN_ANGLE` | Pitch 角度限位 | `APP/robot_def.h` |
| `CENTER_GIMBAL_OFFSET_X/Y` | 云台中心相对底盘几何中心偏移 | `APP/robot_def.h` |
| `GYRO2GIMBAL_DIR_YAW/PITCH/ROLL` | IMU 姿态方向与云台定义是否同向 | `APP/robot_def.h` |

配置这些宏时，应把它们理解为**“机械装配到软件坐标系的映射层”**。如果这些常量不对，后续算法即使结构体、任务、接口都正确，也会建立在错误的基准之上。Sources: [robot_def.h](APP/robot_def.h#L25-L39)

## 第三步：确认共享控制枚举与控制结构

当前工程把跨应用共享的控制模式和控制数据都放在 `robot_def.h` 中，并使用 `#pragma pack(1)` 压缩结构体。这意味着这里定义的不仅是“代码里的数据结构”，也是**不同模块之间默认共享的数据布局**。文件中可直接看到机器人状态、应用状态、底盘模式、云台模式、发射模式、敌方颜色、弹速限制等枚举，以及 `Chassis_Ctrl_Cmd_s`、`Gimbal_Ctrl_Cmd_s`、`Chassis_Upload_Data_s` 这类控制/反馈结构。Sources: [robot_def.h](APP/robot_def.h#L48-L155) [robot_def.h](APP/robot_def.h#L157-L232)

### 共享结构体该怎么读

| 结构体 | 用途 | 关键字段 |
|---|---|---|
| `Chassis_Ctrl_Cmd_s` | CMD 发布、底盘订阅的控制指令 | `vx` `vy` `wz` `offset_angle` `chassis_mode` |
| `Gimbal_Ctrl_Cmd_s` | CMD 发布、云台订阅的控制指令 | `yaw` `pitch` `chassis_rotate_wz` `gimbal_mode` |
| `Chassis_Upload_Data_s` | 底盘发布给上层的反馈 | `rest_heat` `bullet_speed` `enemy_color` |

这里的一个实用判断标准是：**凡是跨应用都要理解的数据，优先放在 `robot_def.h` 这类共享定义文件里；凡是仅底盘内部使用的运行态，优先放在 `chassis.h`**。这正是当前工程对“共享协议结构”和“内部运行结构”的实际划分。Sources: [robot_def.h](APP/robot_def.h#L157-L219) [chassis.h](APP/chassis/chassis.h#L56-L285)

## 第四步：选择底盘车型

对于底盘部分，第一项配置不是 PID，也不是轮径，而是**车型宏**。`chassis_def.h` 定义了 `CHASSIS_MODEL_MECANUM_O`、`CHASSIS_MODEL_MECANUM_X`、`CHASSIS_MODEL_OMNI3`、`CHASSIS_MODEL_SWERVE`、`CHASSIS_MODEL_DIFFERENTIAL` 五种模型；项目默认通过 `CHASSIS_PROJECT_SELECTED_MODEL` 设为 `CHASSIS_MODEL_MECANUM_O`，然后再派生出 `CHASSIS_SELECTED_MODEL`、`CHASSIS_MODEL`、`SELECTED_CHASSIS` 等兼容入口。接着，代码会根据所选车型自动给出 `CHASSIS_WHEEL_COUNT` 和 `CHASSIS_HAS_STEER`。Sources: [chassis_def.h](APP/chassis/chassis_def.h#L28-L76)

### 车型切换前后对比

| 操作 | 修改前 | 修改后 |
|---|---|---|
| 默认 O 型麦轮 | `#define CHASSIS_PROJECT_SELECTED_MODEL CHASSIS_MODEL_MECANUM_O` | 保持不变 |
| 改成舵轮 | `#define CHASSIS_PROJECT_SELECTED_MODEL CHASSIS_MODEL_MECANUM_O` | `#define CHASSIS_PROJECT_SELECTED_MODEL CHASSIS_MODEL_SWERVE` |
| 改成差速 | `#define CHASSIS_PROJECT_SELECTED_MODEL CHASSIS_MODEL_MECANUM_O` | `#define CHASSIS_PROJECT_SELECTED_MODEL CHASSIS_MODEL_DIFFERENTIAL` |

这个切换会引发两个直接结果：**轮子数量变化**，以及**是否存在转向执行器变化**。因此车型宏应先于具体结构体字段填写，否则你可能会按四轮结构去理解一个两轮或三轮底盘。Sources: [chassis_def.h](APP/chassis/chassis_def.h#L37-L76)

## 第五步：填写底盘机械与控制宏

车型选定后，才轮到底盘的机械参数与控制宏。`chassis_def.h` 当前集中给出了轮距、轴距、核心到轮中心距离、轮半径、轮周长、减速比、编码器分辨率、控制周期、里程计周期、最大线速度、最大角速度、Yaw PID 参数、质心高度、整车质量、转动惯量等常量。这个文件的作用非常明确：**它是底盘内部结构体初始化和控制计算所依赖的“物理世界输入”**。Sources: [chassis_def.h](APP/chassis/chassis_def.h#L78-L148)

### 底盘宏的职责划分

| 类别 | 宏示例 | 作用 |
|---|---|---|
| 几何参数 | `WHEELTRACK` `WHEELBASE` `WHEEL_RADIUS` | 描述实体尺寸 |
| 传动参数 | `M3508_RATIO` `M2006_RATIO` `WHEEL_MOTOR_RATIO` | 描述电机到轮子的传动关系 |
| 编码器参数 | `ENC_TICKS_PER_REV` | 描述位置计量分辨率 |
| 时序参数 | `CHASSIS_CTRL_PERIOD_MS` `CHASSIS_ODOM_TASK_PERIOD_MS` | 描述任务运行周期 |
| 限幅参数 | `MAX_LINEAR_VEL_X/Y` `MAX_YAW_RATE_DEG/RAD` | 描述控制上限 |
| 控制器参数 | `YAW_KP/KI/KD` `YAW_RATE_KP/KI/KD` | 描述偏航控制器 |
| 动力学参数 | `COM_HEIGHT` `MASS` `INERTIA_Z` | 描述整车物理属性 |

如果只想记一个优先级，请记住：**先改几何与减速比，再改限幅，最后再调 PID**。这是因为前三者决定了“模型是否正确”，而 PID 只是在正确模型之上进一步优化控制效果。Sources: [chassis_def.h](APP/chassis/chassis_def.h#L78-L148)

## 第六步：理解底盘内部结构体如何承载这些参数

与 `chassis_def.h` 的“宏常量”不同，`chassis.h` 描述的是**运行时真正持有这些参数与状态的结构体**。例如 `MechanicalStructure_t` 保存轮周长、轮距、轴距与半径；`Chassis_Set_t` 保存线速度、方向角、角速度、速度参考系、Yaw 模式等控制命令；`Chassis_Feedback_t`、`FK_t`、`Chassis_IMU_t`、`Wheel_Group_t` 分别承载反馈、正运动学结果、IMU 状态和轮组状态；而 `chassis_parameter_struct` 则把这些内容收口成一个 legacy 运行态大结构。Sources: [chassis.h](APP/chassis/chassis.h#L56-L168)

### 底盘核心结构体关系图

```mermaid
classDiagram
    class MechanicalStructure_t {
      +float wheel_perimeter
      +float wheeltrack
      +float wheelbase
      +float Radius
    }
    class Chassis_Set_t {
      +float Linear_velocity
      +float Heading_angle
      +float Linear_velocity_X
      +float Linear_velocity_Y
      +float Angular_velocity
      +uint8_t velocity_frame
      +uint8_t yaw_mode
    }
    class Chassis_Feedback_t {
      +float Linear_velocity_X
      +float Linear_velocity_Y
      +float Linear_position_X
      +float Linear_position_Y
    }
    class Wheel_Group_t {
      +int direction_inv
      +float speed_rpm
      +float speed_mps
      +float position
      +float odometer_m
    }
    class Chassis_IMU_t {
      +float roll
      +float pitch
      +float yaw
      +float GYRO_Z
    }
    class chassis_parameter_struct {
      +MechanicalStructure_t structure
      +Chassis_Set_t Chassis_Set
      +Chassis_Feedback_t Chassis_Feedback
      +FK_t FK
      +Wheel_Group_t Wheel_Group[CHASSIS_WHEEL_COUNT]
      +Chassis_IMU_t IMU
    }
    chassis_parameter_struct --> MechanicalStructure_t
    chassis_parameter_struct --> Chassis_Set_t
    chassis_parameter_struct --> Chassis_Feedback_t
    chassis_parameter_struct --> Wheel_Group_t
    chassis_parameter_struct --> Chassis_IMU_t
```

这个关系图说明了一个关键点：**宏定义不会直接“跑起来”，真正参与运行的是结构体实例**。因此新机器人适配时，既要改宏，也要知道这些宏最终会落到哪些结构体字段里。Sources: [chassis.h](APP/chassis/chassis.h#L56-L168)

## 第七步：理解新旧运行态是如何衔接的

当前底盘代码并不是完全抛弃旧结构，而是通过 `ChassisContext_t` 做了一层统一上下文封装。`chassis.c` 中的 `ChassisContextInit()` 会把 `ctx->wheel_count` 和 `ctx->model_id` 从宏 `CHASSIS_WHEEL_COUNT`、`CHASSIS_SELECTED_MODEL` 派生出来，并把 `legacy_runtime` 指向全局 `chassis_parameter`。随后，`ChassisContextSyncInputsFromLegacy()` 和 `ChassisContextSyncFromLegacy()` 会把 legacy 结构中的命令、几何、IMU、轮组、反馈同步到 `ChassisContext_t`，而 `ChassisContextCommitToLegacy()` 又会把关键字段写回。Sources: [chassis.c](APP/chassis/chassis.c#L69-L94) [chassis.c](APP/chassis/chassis.c#L101-L166) [chassis.c](APP/chassis/chassis.c#L173-L200) [chassis.h](APP/chassis/chassis.h#L258-L299)

这意味着本工程当前采用的是一种**“宏定义决定默认形态，legacy 大结构承载兼容字段，统一上下文承载新接口”**的过渡式设计。对配置者来说，最重要的结论是：**不要只盯着 `chassis_parameter_struct`，也不要只看 `ChassisContext_t`，两者在现阶段是并存并同步的**。Sources: [chassis.c](APP/chassis/chassis.c#L69-L118) [chassis.c](APP/chassis/chassis.c#L125-L200) [chassis.h](APP/chassis/chassis.h#L258-L285)

## 第八步：通信结构体必须与 PC 端保持一致

如果你的机器人需要和上位机联调，那么 `data_def.h` 就不是“可选配置”，而是**协议契约**。文件头直接写明此文件需与 PC 端完全一致，并定义了设备 ID、PID 分配表，以及 `chassisCtrl_t`、`chassisFeedback_t`、`motorData_t`、`imuEuler_t`、`imuQuaternion_t`、`batteryStatus_t`、`robotSwitch_t`、`systemStatus_t` 等协议结构。这里同样使用了 `#pragma pack(1)`，说明字段布局和字节数是协议的一部分。Sources: [data_def.h](APP/data_def.h#L10-L12) [data_def.h](APP/data_def.h#L21-L42) [data_def.h](APP/data_def.h#L45-L112)

### 协议结构配置检查表

| 结构体 | 典型用途 | 风险点 |
|---|---|---|
| `chassisCtrl_t` | 上位机下发底盘控制指令 | 单位是放大后的整型，不是浮点内部量 |
| `chassisFeedback_t` | MCU 回传底盘速度与里程 | 字段顺序必须与 PC 端一致 |
| `imuEuler_t` / `imuQuaternion_t` | 回传姿态数据 | 浮点字节布局必须一致 |
| `robotSwitch_t` | 回传或接收开关掩码 | 位定义必须双方一致 |
| `systemStatus_t` | 回传状态字节 | bit 含义必须双方一致 |

如果你改了这里的字段名、类型或顺序，却没有同步修改 PC 端，最直接的后果不是编译失败，而是**通信能通但语义错误**。Sources: [data_def.h](APP/data_def.h#L45-L109)

## 第九步：全局实例与回调注册决定“结构体真的被谁用”

`data_def.c` 会为协议结构创建全局实例，如 `g_chassis_ctrl`、`g_chassis_feedback`、`g_motor_data` 等，并在 `PID_Registry_Init()` 中把每个 PID 绑定到对应的数据长度和数据指针。`robot_interface.c` 的 `RobotInterfaceInit()` 又在此基础上把 `PID_CHASSIS_CTRL`、`PID_MOTOR_DATA`、`PID_ROBOT_SWITCH` 绑定到回调函数。因此，**`data_def.h` 决定数据长什么样，`data_def.c` 决定数据放在哪，`robot_interface.c` 决定数据进来以后谁来处理**。Sources: [data_def.c](APP/data_def.c#L21-L32) [data_def.c](APP/data_def.c#L36-L87) [robot_interface.c](APP/robot_interface.c#L46-L61)

这一层对“结构体配置方法”的启发是：**新增字段时不能只改头文件定义，还要检查注册表长度、全局实例、发送接口和接收回调是否仍然匹配**。尤其是当前序列化函数几乎都是 `memcpy` 直接拷贝，这使得结构体布局的稳定性更加关键。Sources: [data_def.c](APP/data_def.c#L89-L137)

## 配置一个新机器人的推荐步骤

下面这条流程适合中级开发者直接照着执行。它不是抽象建议，而是根据当前仓库实际入口整理出的最小配置路径：先确定板型，再确认整机姿态参数，再选底盘车型并填机械宏，再核对底盘公共结构是否能表达你的控制需求，最后确认通信结构与 PC 一致。Sources: [robot_def.h](APP/robot_def.h#L20-L39) [chassis_def.h](APP/chassis/chassis_def.h#L28-L148) [chassis.h](APP/chassis/chassis.h#L56-L285) [data_def.h](APP/data_def.h#L21-L159)

```mermaid
flowchart TD
    A[1. 修改 robot_def.h 板型宏] --> B[2. 填写云台/安装/IMU方向参数]
    B --> C[3. 修改 chassis_def.h 车型宏]
    C --> D[4. 填写轮径/轮距/减速比/限幅/PID]
    D --> E[5. 检查 chassis.h 中命令/反馈/轮组结构]
    E --> F[6. 检查 data_def.h 与 PC 端协议一致]
    F --> G[7. 重新编译并观察 RobotInit 配置提醒]
```

### 最小落地清单

| 步骤 | 核心文件 | 必查项 |
|---|---|---|
| 1 | `APP/robot_def.h` | 仅保留一个板型宏 |
| 2 | `APP/robot_def.h` | Yaw/Pitch 基准值、中心偏移、IMU 方向 |
| 3 | `APP/chassis/chassis_def.h` | `CHASSIS_PROJECT_SELECTED_MODEL` |
| 4 | `APP/chassis/chassis_def.h` | 轮距、轴距、轮径、减速比、周期、限幅、PID |
| 5 | `APP/chassis/chassis.h` | `Chassis_Set_t`、`Wheel_Group_t`、`ChassisContext_t` 是否满足需求 |
| 6 | `APP/data_def.h` | PID、结构体字段、字节布局与 PC 一致 |
| 7 | `APP/robot.c` | 启动后是否走到对应初始化路径 |

这份清单的本质是把“参数修改”和“结构体验证”串在一起，避免只改宏不看数据结构，或只改结构不看通信契约。Sources: [robot.c](APP/robot.c#L20-L24) [robot.c](APP/robot.c#L58-L119) [robot_def.h](APP/robot_def.h#L20-L39) [chassis_def.h](APP/chassis/chassis_def.h#L28-L148) [chassis.h](APP/chassis/chassis.h#L56-L325) [data_def.h](APP/data_def.h#L21-L159)

## 常见修改点的“前后对照”

### 1. 板型切换

| 修改前 | 修改后 |
|---|---|
| `#define ONE_BOARD` | `// #define ONE_BOARD`<br>`#define CHASSIS_BOARD` |

这样做的含义是：后续 `robot.c` 里与底盘相关的编译路径仍会保留，但与云台相关的板级路径会受板型宏控制。Sources: [robot_def.h](APP/robot_def.h#L20-L24) [robot.c](APP/robot.c#L26-L34) [robot.c](APP/robot.c#L89-L99)

### 2. 底盘车型切换

| 修改前 | 修改后 |
|---|---|
| `#define CHASSIS_PROJECT_SELECTED_MODEL CHASSIS_MODEL_MECANUM_O` | `#define CHASSIS_PROJECT_SELECTED_MODEL CHASSIS_MODEL_SWERVE` |

这样做的直接效果是轮数与是否带转向执行器的派生宏随之变化。Sources: [chassis_def.h](APP/chassis/chassis_def.h#L37-L76)

### 3. 协议结构核对

| 当前定义 | 你需要核对的对象 |
|---|---|
| `typedef struct { int16_t v_mps; int16_t d_rad; int16_t w; int16_t heading_angle; } chassisCtrl_t;` | PC 端同名包体的字段顺序、类型、单位 |
| `typedef struct { float vx_mps; float vy_mps; float odom_x_mm; float odom_y_mm; } chassisFeedback_t;` | 上位机解包顺序与浮点大小端假设 |

因为当前序列化实现采用直接拷贝，结构定义就是协议定义本身。Sources: [data_def.h](APP/data_def.h#L47-L63) [data_def.c](APP/data_def.c#L91-L100)

## 你什么时候应该改“宏”，什么时候应该改“结构体”

一个简单判断法是：**如果你改的是机器人固有物理属性、编译目标或默认控制边界，优先改宏；如果你改的是运行时要存储、传递、回调处理的数据形态，优先改结构体**。当前仓库中，`robot_def.h` 和 `chassis_def.h` 更偏向“宏配置层”，`chassis.h` 和 `data_def.h` 更偏向“数据结构层”。Sources: [robot_def.h](APP/robot_def.h#L20-L39) [chassis_def.h](APP/chassis/chassis_def.h#L28-L148) [chassis.h](APP/chassis/chassis.h#L56-L285) [data_def.h](APP/data_def.h#L21-L159)

进一步说，**宏决定系统边界，结构体决定系统接口**。改错宏，往往会让控制行为整体失真；改错结构体，往往会让模块协作或通信语义失真。两者都属于“配置”，但影响面不同。Sources: [chassis.c](APP/chassis/chassis.c#L69-L118) [data_def.c](APP/data_def.c#L36-L87) [robot_interface.c](APP/robot_interface.c#L46-L61)

## 本页之后建议怎么继续读

读完这页，如果你已经知道“该改哪些参数和结构体”，下一步最自然的问题就是“这些配置在启动时如何生效”。建议按目录顺序继续阅读 [从 main 到整机初始化的启动链路](6-cong-main-dao-zheng-ji-chu-shi-hua-de-qi-dong-lian-lu)，然后看 [FreeRTOS 任务创建与推荐运行频率](7-freertos-ren-wu-chuang-jian-yu-tui-jian-yun-xing-pin-lu)。如果你接下来主要做新机器人适配，则更直接的延伸页是 [为新机器人定制参数、模式与控制数据](29-wei-xin-ji-qi-ren-ding-zhi-can-shu-mo-shi-yu-kong-zhi-shu-ju)。Sources: [robot.c](APP/robot.c#L58-L119) [chassis_def.h](APP/chassis/chassis_def.h#L110-L148) [chassis.h](APP/chassis/chassis.h#L291-L325)