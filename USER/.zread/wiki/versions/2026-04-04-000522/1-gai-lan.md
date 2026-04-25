你当前所在的位置是入门指南的第一篇：[概览](1-gai-lan)。这一页只回答三个最基础的问题：**这个仓库是干什么的、代码大致怎么分层、初学者应该先从哪里读起**。对于第一次接触该工程的开发者，可以先把它理解成一个面向机器人控制的嵌入式代码框架：它提供整机初始化入口、任务调度骨架、应用层模块组织方式，以及与底层外设和通用模块协作的基本结构。Sources: [robot.h](APP/robot.h#L6-L16) [APP/application.md](APP/application.md#L9-L18)

这个工程当前的公开结构清晰地围绕三类内容展开：**APP** 负责整机应用组织，**BSP** 负责 MCU 片上外设封装，**Modules** 负责可复用功能模块；在整机启动时，`RobotInit()` 会先完成 BSP 和关键模块初始化，再创建任务并初始化机器人通信接口，随后进入实时任务调度。对初学者而言，最重要的不是一开始读懂每个算法，而是先建立“**入口在哪里、层次怎么分、模块怎么协作**”这张地图。Sources: [APP/application.md](APP/application.md#L25-L37) [robot.c](APP/robot.c#L58-L118) [BSP/bsp.md](BSP/bsp.md#L8-L14)

## 先用一句话理解这个仓库

从第一性原理看，这个仓库试图解决的是“**如何把一个机器人拆成可初始化、可调度、可扩展的多个应用与模块**”。`RobotInit()` 是整机入口，`RobotTask()` 是核心周期任务入口；不同机器人或不同控制板形态，则通过 `robot_def.h` 中的板型宏和参数宏进行切换。这意味着你阅读代码时，可以优先把注意力放在“整机装配关系”上，而不是一开始就陷入单个驱动细节。Sources: [robot.h](APP/robot.h#L6-L16) [robot.c](APP/robot.c#L58-L118) [robot_def.h](APP/robot_def.h#L20-L46)

## 这套工程的三层认识

下表给出最适合初学者建立整体印象的三层划分。这里的“职责边界”不是抽象理论，而是直接体现在仓库文档和初始化代码中的组织方式。Sources: [APP/application.md](APP/application.md#L25-L37) [BSP/bsp.md](BSP/bsp.md#L8-L14) [Modules/module.md](Modules/module.md#L1-L3)

| 层级 | 你会在这里看到什么 | 主要职责 | 初学者阅读目标 |
|---|---|---|---|
| **APP** | `robot.c`、底盘/云台/命令相关应用 | 组织整机初始化、应用协作、核心任务逻辑 | 搞清楚“整机怎么跑起来” |
| **BSP** | CAN、USART、PWM、TIM、SPI 等封装 | 封装 MCU 片上外设，提供注册/初始化与基础接口 | 搞清楚“硬件能力怎么被软件使用” |
| **Modules** | message_center、motor、imu、daemon、comm_manager 等 | 提供跨应用复用的通用能力 | 搞清楚“公共机制如何支撑 APP” |

## 架构总览图

先看这张图，再去读代码会更容易。图中只保留了概览层面可直接验证的内容：APP 在上层组织整机流程，BSP 提供底层外设能力，Modules 提供消息、通信、传感器、电机等通用能力；整机入口会先走初始化，再进入 FreeRTOS 任务。Sources: [robot.c](APP/robot.c#L58-L118) [APP/application.md](APP/application.md#L25-L33) [BSP/bsp.md](BSP/bsp.md#L8-L14)

```mermaid
graph TD
    A[main 中调用 RobotInit] --> B[BSPInit]
    A --> C[APP 关键模块初始化]
    A --> D[OSTaskInit 创建任务]
    A --> E[RobotInterfaceInit 通信接口初始化]

    B --> B1[BSP: 片上外设封装]
    C --> C1[APP: 整机应用组织]
    C --> C2[Modules: IMU/LED/Debug/Message/Comm/Motor 等]
    D --> F[FreeRTOS 周期任务运行]
    F --> G[RobotTask / MotorTask / DaemonTask / CommTask]
```

## 代码结构可以先这样看

如果你现在只想知道“从目录上怎么快速分辨代码位置”，可以先用下面这张简化结构图建立空间感。它不是完整清单，而是面向入门阅读的最小导航视图。Sources: [APP/application.md](APP/application.md#L5-L13) [BSP/bsp.md](BSP/bsp.md#L8-L14) [Modules/module.md](Modules/module.md#L1-L3)

```text
USER/
├── APP/        整机应用与机器人入口
│   ├── robot.c
│   ├── robot.h
│   ├── robot_def.h
│   └── chassis/ gimbal/ cmd/ ...
├── BSP/        片上外设封装
│   ├── bsp_init.c
│   ├── can/ usart/ pwm/ tim/ ...
└── Modules/    通用功能模块
    ├── message_center/
    ├── motor/
    ├── imu/
    ├── daemon/
    ├── comm_manager/
    └── ...
```

## 这个仓库是如何“跑起来”的

从当前代码可直接验证的启动路径是：`RobotInit()` 会先防止重复初始化，然后关闭中断，执行 `BSPInit()`、LED 初始化、IMU 相关初始化、信号量初始化和故障调试初始化；在底盘板或单板配置下，还会调用底盘初始化；之后再通过 `OSTaskInit()` 创建任务，并执行 `RobotInterfaceInit()` 初始化通信接口，最后重新开启中断。对新手来说，这说明整机不是由某个单独模块“自动跑起来”的，而是由一个明确的总入口统一装配。Sources: [robot.c](APP/robot.c#L58-L118)

与启动链路对应，运行阶段的核心认识也很简单：仓库把持续执行的工作拆成多个 FreeRTOS 任务。当前头文件中可以看到至少包含机器人核心任务、电机控制任务、守护任务、机器人通信任务，以及底盘控制和底盘里程计任务；其中注释明确给出了部分推荐周期，例如电机任务按 1ms 周期固定调度、守护任务约 100Hz、机器人核心任务约 200Hz、底盘控制任务约 5ms 周期。现在你不必记住所有频率，只需先建立“**这是一个多任务系统**”这个基本认识。Sources: [APP/robot_task.h](APP/robot_task.h#L43-L89) [APP/robot_task.h](APP/robot_task.h#L91-L169) [APP/application.md](APP/application.md#L11-L18)

## 应用之间不是互相包含，而是通过消息协作

这一点是理解整个工程风格的关键。应用层说明文档明确写到：APP 层中的多个应用采用**并列的发布-订阅机制**，而不是互相直接包含；应用之间的通信通过 `message_center` 完成，应用会向话题发布消息，也会从话题订阅消息。对应地，`message_center.h` 中可以直接看到发布者 `Publisher_t`、订阅者 `Subscriber_t`、注册接口 `PubRegister()` / `SubRegister()` 和消息收发接口。对初学者来说，这意味着你读代码时不要急着找“某个应用直接调用另一个应用”的路径，因为框架设计本来就在尽量避免这种耦合。Sources: [APP/application.md](APP/application.md#L27-L33) [APP/application.md](APP/application.md#L56-L59) [message_center.h](Modules/message_center/message_center.h#L17-L85)

## BSP 和 Modules 分别扮演什么角色

BSP 层的职责非常明确：它封装的是 **MCU 片上外设**，例如通信、定时、GPIO、PWM 等，并建议采用 `XXXRegister()` 或 `XXXInit()` 风格提供初始化接口；同时，部分外设实例会在“注册”时自动完成初始化。当前 `BSPInit()` 也体现了这个思想：它只初始化最基础、最必要的组件，例如 DWT 和日志，而不是把所有外设一次性全开。这说明 BSP 更像“硬件能力底座”，而不是整机业务逻辑所在。Sources: [BSP/bsp.md](BSP/bsp.md#L8-L14) [bsp_init.c](BSP/bsp_init.c#L7-L18)

Modules 层则承载那些**可被多个应用复用的公共能力**。虽然 `module.md` 目前内容很少，但从目录和被 APP 实际包含的头文件可以直接看到，这一层已经承载了 LED、IMU、调试故障、消息中心、通信管理、电机等模块；例如 `robot.c` 在初始化阶段直接使用了 `led.h`、`IMU.h`、`debug_fault.h`，而 `robot_interface.h` 又通过 `comm_manager.h` 接入通信管理器。这说明 Modules 是 APP 之下的重要“能力库”。Sources: [Modules/module.md](Modules/module.md#L1-L3) [robot.c](APP/robot.c#L14-L18) [robot_interface.h](APP/robot_interface.h#L18-L22)

## 这个工程已经包含上位机通信接口

从当前接口定义可以确认，这个仓库已经内置了面向机器人通信的接口层。`robot_interface.h` 暴露了初始化、主循环处理、连接状态查询，以及底盘反馈、电机数据、IMU、电池与系统状态发送接口；实现中则通过 `Comm_Init()` 和 `Comm_Send()` 接入通信管理器，并使用 `data_def.h` 中定义的设备 ID、PID 和数据结构。这对新手的意义是：你不需要从零设计“PC 和 MCU 怎么通信”的最外层骨架，仓库里已经有了统一入口。Sources: [robot_interface.h](APP/robot_interface.h#L27-L53) [robot_interface.c](APP/robot_interface.c#L46-L61) [robot_interface.c](APP/robot_interface.c#L78-L185) [data_def.h](APP/data_def.h#L21-L42)

## 你最先需要关心的配置项

对于第一次编译或移植的人，最关键的配置入口是 `robot_def.h`。这里直接定义了板型宏：`ONE_BOARD`、`CHASSIS_BOARD`、`GIMBAL_BOARD`，并通过预处理检查保证三者只能选一个；同一文件中还放置了多个与机器人本体相关的参数，例如云台对齐编码器值、底盘几何偏移、姿态方向关系等。概览层面你只需要知道：**这份文件决定“我是谁”和“我的机械参数是什么”**。Sources: [robot_def.h](APP/robot_def.h#L20-L46) [robot_def.h](APP/robot_def.h#L25-L39)

为了帮助你建立“配置项是什么类型”的印象，下表列出这一页范围内最值得先知道的几类内容。Sources: [robot_def.h](APP/robot_def.h#L20-L46) [robot_def.h](APP/robot_def.h#L54-L98) [robot_def.h](APP/robot_def.h#L157-L193)

| 配置类别 | 位置 | 作用 | 入门阶段是否必须理解细节 |
|---|---|---|---|
| 板型宏 | `APP/robot_def.h` | 指定单板、底盘板或云台板编译目标 | **必须知道** |
| 机器人参数 | `APP/robot_def.h` | 描述云台对齐、机械偏移等实体参数 | **必须知道有这类配置** |
| 控制模式枚举 | `APP/robot_def.h` | 定义底盘、云台、发射机构的模式类型 | 先知道存在即可 |
| 控制/反馈结构体 | `APP/robot_def.h` | 约定应用之间传递的数据格式 | 先建立概念即可 |

## 给初学者的推荐阅读顺序

如果你现在准备继续往下读，最自然的路径不是立刻钻进某个算法文件，而是沿着“**先搭地图，再走链路，再做配置**”的顺序推进。建议按下面顺序继续：先读 [快速开始](2-kuai-su-kai-shi) 建立第一次编译和运行的心理模型，再读 [仓库整体分层与阅读顺序](3-cang-ku-zheng-ti-fen-ceng-yu-yue-du-shun-xu) 把三层结构看清楚；之后进入 [单板、底盘板与云台板的编译配置](4-dan-ban-di-pan-ban-yu-yun-tai-ban-de-bian-yi-pei-zhi) 和 [机器人参数与结构体配置方法](5-ji-qi-ren-can-shu-yu-jie-gou-ti-pei-zhi-fang-fa)，最后再进入“首次跑通核心流程”中的启动链路与任务页面。Sources: [robot.h](APP/robot.h#L6-L16) [robot.c](APP/robot.c#L58-L118) [robot_def.h](APP/robot_def.h#L20-L46)

## 下一步读什么

下表给出面向新手的最短路线。你可以把这一页当作地图首页，而不是功能说明书。Sources: [APP/application.md](APP/application.md#L9-L18) [robot.c](APP/robot.c#L58-L118)

| 你的目标 | 下一篇建议阅读 |
|---|---|
| 想尽快把工程跑起来 | [快速开始](2-kuai-su-kai-shi) |
| 想先建立全局分层认知 | [仓库整体分层与阅读顺序](3-cang-ku-zheng-ti-fen-ceng-yu-yue-du-shun-xu) |
| 想知道不同控制板怎么切换 | [单板、底盘板与云台板的编译配置](4-dan-ban-di-pan-ban-yu-yun-tai-ban-de-bian-yi-pei-zhi) |
| 想知道参数应该去哪里改 | [机器人参数与结构体配置方法](5-ji-qi-ren-can-shu-yu-jie-gou-ti-pei-zhi-fang-fa) |
| 想沿着启动过程读代码 | [从 main 到整机初始化的启动链路](6-cong-main-dao-zheng-ji-chu-shi-hua-de-qi-dong-lian-lu) |