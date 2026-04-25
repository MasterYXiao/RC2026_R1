这页是**入门指南**中的第 3 篇，位置在[仓库整体分层与阅读顺序](3-cang-ku-zheng-ti-fen-ceng-yu-yue-du-shun-xu)。它只回答两个初学者最常见的问题：**这个仓库大体分几层**，以及**第一次读代码时应该先看哪里、后看哪里**。这里不展开具体任务频率、消息机制细节、底盘控制实现或编译开关配置，而是先帮你建立一张“读仓库地图”。Sources: [application.md](APP/application.md#L25-L33), [bsp.md](BSP/bsp.md#L8-L14), [robot.h](APP/robot.h#L6-L16)

## 先用一句话理解整个仓库

从现有文档和入口代码看，这个仓库可以先粗分为三块：**APP 负责整机应用组织与业务逻辑，BSP 负责 MCU 片上外设封装，Modules 负责可复用功能模块**；而 `RobotInit()` 与 `RobotTask()` 则把这些内容收束成“初始化入口”和“运行入口”。对初学者来说，最重要的不是一开始看懂所有实现，而是先建立“**谁负责决策、谁负责硬件、谁负责通用能力**”的边界感。Sources: [application.md](APP/application.md#L25-L35), [bsp.md](BSP/bsp.md#L8-L14), [robot.c](APP/robot.c#L58-L119), [robot.h](APP/robot.h#L6-L16)

## 三层架构总览

下面这张图适合第一次读仓库时使用。读图时只抓一件事：**调用方向大致是 APP 向下使用 Modules 与 BSP，而 BSP 不负责业务决策**。Sources: [application.md](APP/application.md#L25-L35), [bsp.md](BSP/bsp.md#L8-L14), [bsp_init.h](BSP/bsp_init.h#L13-L20)

```mermaid
flowchart TD
    A[APP<br/>整机应用层] --> B[Modules<br/>通用功能模块层]
    A --> C[BSP<br/>片上外设封装层]
    B --> C

    A1[robot.c / robot.h<br/>整机入口]
    A2[chassis / gimbal / cmd 等应用]
    B1[message_center<br/>motor / imu / daemon / led]
    C1[can / usart / spi / tim / pwm / dwt]

    A --- A1
    A --- A2
    B --- B1
    C --- C1
```

这个图对应到代码中的证据非常直接：`RobotInit()` 先做 `BSPInit()`，再做 LED、IMU、信号量、故障检测、底盘等初始化，最后创建任务并初始化通信接口；这说明 APP 站在“整机组织者”的位置，把下层能力编排起来，而不是由某个底层模块反过来驱动整机。Sources: [robot.c](APP/robot.c#L58-L119), [bsp_init.h](BSP/bsp_init.h#L13-L20)

## 三层分别负责什么

| 层级 | 你可以先把它理解成 | 主要职责 | 初学者第一次该关注什么 | 代表证据 |
|---|---|---|---|---|
| APP | 整机业务层 | 组织机器人应用、初始化整机、调度运行任务、定义机器人参数与应用数据 | 看入口、看有哪些应用、看应用之间如何分工 | `robot.c`、`robot.h`、`application.md` |
| BSP | 硬件外设层 | 封装 MCU 片上外设，如 CAN、SPI、TIM、PWM、USART、DWT | 看“它只做外设封装，不做机器人业务” | `bsp.md`、`bsp_init.h` |
| Modules | 通用能力层 | 提供消息中心、电机、IMU、守护、LED、通信协议等模块 | 看有哪些模块可被 APP 复用，不急着深挖实现 | `message_center.h`、`motor_task.h`、各模块 README |

Sources: [application.md](APP/application.md#L9-L16), [application.md](APP/application.md#L25-L35), [bsp.md](BSP/bsp.md#L8-L14), [bsp_init.h](BSP/bsp_init.h#L13-L20), [message_center.h](Modules/message_center/message_center.h#L34-L84), [motor_task.h](Modules/motor/motor_task.h#L15-L23)

## APP 层：先把它当成“整机视角”

APP 文档明确说明，`robot.c` 是对**整个机器人**的抽象，其下组织 `robot_cmd`、`gimbal`、`chassis`、`shoot` 等应用；并且在主流程上，`main` 调用 `RobotInit()`，之后由 RTOS 任务驱动整机持续运行。对于初学者，这意味着你看 APP 层时，不是在看某个零件，而是在看“**整车怎么被拼起来**”。Sources: [application.md](APP/application.md#L11-L18), [application.md](APP/application.md#L25-L43), [robot.h](APP/robot.h#L6-L16)

更关键的是，APP 层文档反复强调：**应用之间不应该互相包含，而应该并行工作**。它们通过 `message_center` 做发布-订阅式通信，而不是靠全局变量或树状从属关系硬绑在一起。因此，第一次阅读 APP 时，不要急着追每个函数调用链到底，而要先接受这个仓库的基本阅读方式：**应用并列，消息解耦，整机统一组织**。Sources: [APP层应用编写指引.md](APP/APP层应用编写指引.md#L5-L15), [application.md](APP/application.md#L27-L35), [message_center.h](Modules/message_center/message_center.h#L50-L84)

## BSP 层：只看“外设封装”，不要带业务预期

BSP 文档把边界说得很清楚：它提供的是**对 MCU 片上外设的封装**，比如 CAN、SPI、TIM、PWM、USART、DWT；而像蜂鸣器、加热电阻、WiFi 这类板载模块，文档明确说应该放到 **module 层而不是 BSP**。这对初学者很重要，因为很多人第一次读嵌入式仓库时，容易把“所有和硬件相关的代码”都混成一层。这个仓库不是这样分的。Sources: [bsp.md](BSP/bsp.md#L8-L14)

`BSPInit()` 的注释进一步说明：它只是统一初始化**必须的 BSP 组件**，而其他实例型外设会在注册实例时自动初始化。这表示 BSP 更像一层“标准化硬件接口”，不是机器人业务入口。因此初读时，只需要知道它是**底座**，暂时不用深入到每个串口、定时器实现细节。Sources: [bsp_init.h](BSP/bsp_init.h#L13-L20)

## Modules 层：通用能力仓库，而不是单一业务目录

虽然 `Modules/module.md` 很短，但从目录和头文件可以验证，这一层承载的是可复用模块，例如 `message_center`、`motor`、`imu`、`daemon`、`led`、`master_machine`、`standard_cmd`、`transport` 等。它们既不是整机入口，也不是单片机外设最底层，而是处在“**被应用复用的中间能力层**”。Sources: [module.md](Modules/module.md#L1-L3), [message_center.h](Modules/message_center/message_center.h#L34-L84), [motor_task.h](Modules/motor/motor_task.h#L15-L23), [README.md](Modules/master_machine/README.md#L3-L16)

以 `message_center` 为例，它提供 `PubRegister`、`SubRegister`、`SubGetMessage`、`PubPushMessage` 这些接口，用于隔离不同应用间的通信；这正好支撑了 APP 文档中“应用并行、通过 pub-sub 解耦”的设计。对初学者来说，这意味着看到 Modules 时，应先把它理解成“**APP 的工具箱**”。Sources: [message_center.h](Modules/message_center/message_center.h#L50-L84), [APP层应用编写指引.md](APP/APP层应用编写指引.md#L5-L15)

## 用一个具体例子理解“目录不是平铺的”

如果你只看顶层目录，容易觉得 APP、BSP、Modules 只是三大文件夹；但深入一点看，会发现每层内部也有自己的阅读入口。比如 `APP/chassis/README.md` 已经把底盘子系统拆成了公共入口、宏定义、车型选择、双任务、车型实现、电机适配层，并明确指出哪些文档是“真源”。这说明这个仓库的阅读方式不是“从顶层一路 grep 到底”，而是“**先找每层入口文档，再决定是否下钻**”。Sources: [README.md](APP/chassis/README.md#L3-L18), [README.md](APP/chassis/README.md#L34-L45), [README.md](APP/chassis/README.md#L63-L74)

同样，`Modules/master_machine/README.md` 也先给出模块概述、功能特性、文件结构、核心数据结构和 API，再进入实现细节。这种组织方式很适合初学者：**优先读 README / .md 作为地图，再决定是否看 `.c/.h`**。Sources: [README.md](Modules/master_machine/README.md#L3-L16), [README.md](Modules/master_machine/README.md#L23-L32), [README.md](Modules/master_machine/README.md#L156-L194)

## 推荐阅读顺序：第一次读仓库怎么走

如果你是第一次接触这个仓库，推荐按下面的顺序读，而不是一上来就钻进某个控制算法文件。这个顺序的原则是：**先建立全局地图，再看入口，再看参数，再看单个子系统**。Sources: [robot.h](APP/robot.h#L6-L16), [robot.c](APP/robot.c#L58-L119), [APP层应用编写指引.md](APP/APP层应用编写指引.md#L17-L35), [README.md](APP/chassis/README.md#L63-L74)

```mermaid
flowchart TD
    A[1. 先读当前页<br/>建立目录地图] --> B[2. 读 APP/application.md<br/>理解整机应用视角]
    B --> C[3. 读 APP/robot.h 与 APP/robot.c<br/>抓住入口函数]
    C --> D[4. 读 APP/robot_def.h<br/>知道参数与板型宏集中在哪里]
    D --> E[5. 读 BSP/bsp.md 与 BSP/bsp_init.h<br/>知道硬件层边界]
    E --> F[6. 读 Modules 中关键 README / .h<br/>识别可复用模块]
    F --> G[7. 再进入你关心的应用子目录<br/>如 chassis / gimbal / comm]
```

把这个顺序再翻译得更白一点：先知道“仓库怎么分层”，再知道“整机从哪里启动”，再知道“哪些宏和结构体是全局配置点”，然后才去看某个子系统。这样读，最不容易在海量目录里迷路。Sources: [application.md](APP/application.md#L9-L18), [robot.c](APP/robot.c#L58-L119), [robot_def.h](APP/robot_def.h#L20-L48), [bsp.md](BSP/bsp.md#L8-L14)

## 初学者优先阅读的文件清单

| 阅读阶段 | 建议先看 | 为什么先看它 |
|---|---|---|
| 第 1 步 | `APP/application.md` | 给出 application 层定位、整机流程、应用关系 |
| 第 2 步 | `APP/robot.h`、`APP/robot.c` | 找到整机初始化入口与主任务入口 |
| 第 3 步 | `APP/robot_def.h` | 了解板型宏、机器人参数、基础控制数据结构 |
| 第 4 步 | `BSP/bsp.md`、`BSP/bsp_init.h` | 明确 BSP 只管片上外设与初始化边界 |
| 第 5 步 | `Modules/message_center/message_center.h` | 看应用之间如何被解耦 |
| 第 6 步 | 目标子系统 README，例如 `APP/chassis/README.md` | 进入某个业务域前先拿到局部地图 |

Sources: [application.md](APP/application.md#L9-L18), [application.md](APP/application.md#L25-L43), [robot.h](APP/robot.h#L6-L16), [robot.c](APP/robot.c#L58-L119), [robot_def.h](APP/robot_def.h#L20-L48), [bsp.md](BSP/bsp.md#L8-L14), [bsp_init.h](BSP/bsp_init.h#L13-L20), [message_center.h](Modules/message_center/message_center.h#L50-L84), [README.md](APP/chassis/README.md#L3-L18)

## 一张更直观的项目结构图

下面不是完整目录转录，而是面向阅读顺序做的“**入口化视图**”。它的作用是帮助你先找入口文件，而不是试图一次性记住所有目录。Sources: [application.md](APP/application.md#L25-L43), [bsp.md](BSP/bsp.md#L8-L14), [README.md](APP/chassis/README.md#L5-L18), [README.md](Modules/master_machine/README.md#L23-L32)

```text
USER/
├── APP/                 ← 先看：整机应用与业务入口
│   ├── application.md
│   ├── robot.h
│   ├── robot.c
│   ├── robot_def.h
│   ├── robot_task.h
│   ├── chassis/         ← 子系统示例：有 README 入口
│   ├── gimbal/
│   ├── cmd/
│   └── comm/
├── BSP/                 ← 再看：片上外设封装
│   ├── bsp.md
│   ├── bsp_init.h
│   ├── can/
│   ├── usart/
│   ├── spi/
│   ├── tim/
│   └── pwm/
└── Modules/             ← 按需看：通用功能模块
    ├── message_center/
    ├── motor/
    ├── imu/
    ├── daemon/
    ├── led/
    ├── master_machine/
    └── transport/
```

这张结构图对应的阅读策略是：**APP 看“组织”，BSP 看“边界”，Modules 看“能力”**。只要先抓住这三件事，后面读任何具体功能时，你都更容易知道“应该去哪个目录找答案”。Sources: [application.md](APP/application.md#L25-L35), [bsp.md](BSP/bsp.md#L8-L14), [message_center.h](Modules/message_center/message_center.h#L50-L84)

## 不建议的阅读方式

对初学者来说，最容易踩的坑有三种。第一，**直接从某个 `.c` 文件钻到底**，结果看了大量局部实现，却不知道它在整机里的位置；第二，**把 BSP 和 Modules 混为一谈**，导致一遇到硬件相关代码就不知道该去哪个层找；第三，**没先看 `robot_def.h` 就开始改代码**，这样很容易忽略板型宏和全局数据定义的集中入口。Sources: [robot_def.h](APP/robot_def.h#L20-L48), [bsp.md](BSP/bsp.md#L8-L14), [APP层应用编写指引.md](APP/APP层应用编写指引.md#L17-L35)

相对更稳妥的办法是：先用文档和入口文件建立“地图”，然后只对当前目标子系统做局部深入。例如，如果你接下来要读底盘，就先看 `APP/chassis/README.md`；如果你要理解应用间通信，就先看 `message_center.h`；如果你只是想知道系统怎么启动，就先抓住 `RobotInit()` 与 `RobotTask()`。Sources: [README.md](APP/chassis/README.md#L63-L74), [message_center.h](Modules/message_center/message_center.h#L50-L84), [robot.c](APP/robot.c#L58-L135)

## 读完这一页后，下一步看什么

如果你现在已经知道 APP、BSP、Modules 的基本边界，下一步最顺的是去看[单板、底盘板与云台板的编译配置](4-dan-ban-di-pan-ban-yu-yun-tai-ban-de-bian-yi-pei-zhi)，因为 `robot_def.h` 已经展示了 `ONE_BOARD`、`CHASSIS_BOARD`、`GIMBAL_BOARD` 这些板型宏是如何作为条件编译入口存在的。Sources: [robot_def.h](APP/robot_def.h#L20-L46)

如果你更想先理解“程序到底怎么跑起来”，建议继续看[从 main 到整机初始化的启动链路](6-cong-main-dao-zheng-ji-chu-shi-hua-de-qi-dong-lian-lu)；因为从当前页继续往下，最自然的就是把这张“目录地图”接到 `RobotInit()` 的真实执行路径上。Sources: [robot.h](APP/robot.h#L6-L16), [robot.c](APP/robot.c#L58-L119)

如果你关心“这些应用为什么能并行、为什么没有直接互相调用”，可以在建立了分层概念后再读[系统设计哲学：并行应用 + 发布订阅解耦](12-xi-tong-she-ji-zhe-xue-bing-xing-ying-yong-fa-bu-ding-yue-jie-ou)和[消息中心的主题注册、订阅与消息投递机制](16-xiao-xi-zhong-xin-de-zhu-ti-zhu-ce-ding-yue-yu-xiao-xi-tou-di-ji-zhi)。但在当前阶段，你只需要记住：**先分层，后机制；先地图，后细节。** Sources: [APP层应用编写指引.md](APP/APP层应用编写指引.md#L5-L15), [application.md](APP/application.md#L29-L35), [message_center.h](Modules/message_center/message_center.h#L50-L84)