你现在位于“深入解析”中的 **[机器人核心入口的职责划分与调度策略](14-ji-qi-ren-he-xin-ru-kou-de-zhi-ze-hua-fen-yu-diao-du-ce-lue)**。本页只讨论一个问题：**整机入口 `RobotInit()`、核心轮询入口 `RobotTask()`、以及 `OSTaskInit()` 创建出的多个 FreeRTOS 任务，究竟如何分工，以及系统为何采用“初始化集中、运行期分任务调度、通信事件驱动补充轮询”的策略**。这里不展开消息中心协议细节、底盘算法细节或 BSP 外设实现细节。Sources: [APP/robot.h](APP/robot.h#L6-L16) [APP/robot.c](APP/robot.c#L58-L135) [APP/robot_task.h](APP/robot_task.h#L48-L60)

先给结论：当前工程把“机器人核心入口”拆成了三层职责。**`RobotInit()` 负责一次性装配整机；`OSTaskInit()` 负责把长期运行职责拆成并发任务；`RobotTask()` 则只保留少量 APP 层核心轮询逻辑**。这说明所谓“核心入口”并不是单一函数，而是一个从初始化入口到调度入口再到运行期任务体的分层入口体系。Sources: [APP/robot.c](APP/robot.c#L58-L119) [APP/robot.c](APP/robot.c#L121-L135) [APP/robot_task.h](APP/robot_task.h#L219-L272)

## 先从第一性原理看：入口为什么必须拆层

从代码事实看，系统同时面对三类完全不同的时序问题：第一类是**只能执行一次**的装配动作，例如 BSP、IMU、信号量、接口初始化；第二类是**强周期**任务，例如 1ms 电机控制、5ms 机器人核心控制、10ms 守护；第三类是**异步触发**的数据到达事件，例如 USB/UART 收包后唤醒通信处理任务。把这三类逻辑塞进同一个入口会直接混淆生命周期，因此当前架构将它们分离到 `RobotInit()`、多个 RTOS 任务体以及基于信号量的通信任务中。Sources: [APP/robot.c](APP/robot.c#L66-L118) [APP/robot_task.h](APP/robot_task.h#L91-L216) [Modules/comm_manager/transports/transport_interface.h](Modules/comm_manager/transports/transport_interface.h#L20-L23) [Modules/comm_manager/transports/transport_usb.c](Modules/comm_manager/transports/transport_usb.c#L207-L220) [Modules/comm_manager/transports/transport_uart.c](Modules/comm_manager/transports/transport_uart.c#L136-L154)

这种拆法的核心收益不是“代码更好看”，而是**把职责边界直接映射到调度模型**：初始化阶段追求原子性和确定顺序，运行阶段追求并发与周期稳定，通信阶段追求低延迟响应且不丢失无事件场景下的兼容性。因此本页讨论的“调度策略”，本质上是**生命周期驱动的职责切分**，而不是简单的任务列表罗列。Sources: [APP/robot.c](APP/robot.c#L58-L119) [APP/robot_task.h](APP/robot_task.h#L147-L216)

## 入口体系总览

在当前实现里，可以把核心入口关系理解为下面这张图。阅读这张图时要注意：`RobotInit()` 并不直接承担长期控制循环，它只负责把系统推进到“可调度”状态；真正的运行期工作由 `OSTaskInit()` 创建出的任务持续执行；而 `RobotTask()` 只是其中“机器人核心任务”的一个子入口。Sources: [APP/robot.c](APP/robot.c#L101-L135) [APP/robot_task.h](APP/robot_task.h#L147-L272)

```mermaid
flowchart TD
    A[main 调用 RobotInit] --> B[RobotInit: 关闭中断与防重入]
    B --> C[BSP / LED / IMU / 信号量 / DebugFault 初始化]
    C --> D[条件化底盘初始化 Chassis]
    D --> E[OSTaskInit 创建并发任务]
    E --> F[RobotInterfaceInit 初始化通信管理器与回调]
    F --> G[开中断并标记启动完成]

    E --> T1[MotorTask 1ms 固定周期]
    E --> T2[DaemonTask 10ms 固定周期]
    E --> T3[RobotTask 5ms 固定周期]
    E --> T4[RobotCommTask 事件驱动+5ms 超时轮询]
    E --> T5[ChassisOdomTask 固定周期]
    E --> T6[ChassisTask 5ms 固定周期]

    T3 --> R1[RobotTask: APP核心轮询]
    T4 --> R2[RobotInterfaceProcess -> Comm_Process]
    T5 --> R3[里程计写入 snapshot]
    T6 --> R4[底盘控制消费 snapshot]
```

Sources: [APP/robot.c](APP/robot.c#L58-L119) [APP/robot_task.h](APP/robot_task.h#L62-L88) [APP/robot_task.h](APP/robot_task.h#L91-L216) [APP/chassis/chassis.c](APP/chassis/chassis.c#L882-L931) [APP/chassis/chassis_task.c](APP/chassis/chassis_task.c#L227-L237) [APP/robot_interface.c](APP/robot_interface.c#L46-L60) [APP/robot_interface.c](APP/robot_interface.c#L236-L263)

## 职责划分：哪个入口负责什么

下面这张表可以直接对应当前代码中的职责边界。要点在于：**`RobotInit()` 是启动入口，`RobotTask()` 是逻辑入口，任务体才是调度入口**。Sources: [APP/robot.h](APP/robot.h#L6-L16) [APP/robot.c](APP/robot.c#L58-L135) [APP/robot_task.h](APP/robot_task.h#L219-L272)

| 入口/层次 | 生命周期 | 直接职责 | 不负责的内容 |
|---|---|---|---|
| `RobotInit()` | 上电后一次 | 初始化 BSP、LED、IMU、通信信号量、故障调试、条件化底盘、创建任务、初始化机器人通信接口 | 不承担长期控制循环 |
| `OSTaskInit()` | 初始化阶段一次 | 创建电机、守护、机器人核心、通信、底盘里程计、底盘控制任务 | 不直接处理业务逻辑 |
| `RobotTask()` | 周期执行 | 聚合 APP 层核心轮询逻辑，当前主要执行 `DebugFaultTask()`，并为云台/底盘/射击等逻辑保留位置 | 不负责通信处理、不负责电机底层周期控制 |
| `StartMOTORTASK()` | 持续运行 | 1ms 周期执行 `MotorControlTask()`，并监控耗时 | 不处理上层业务编排 |
| `StartDAEMONTASK()` | 持续运行 | 10ms 周期执行守护、蜂鸣器、状态灯刷新与在线状态汇总 | 不做控制解算 |
| `StartROBOTTASK()` | 持续运行 | 5ms 周期执行 `RobotTask()`，上报心跳并监控耗时 | 不直接处理通信中断事件 |
| `StartRobotCommTask()` | 持续运行 | 基于信号量唤醒通信处理，同时保留超时轮询兼容路径 | 不承担控制环闭环 |
| `StartChassisOdomTask()` | 持续运行 | 周期写入底盘 odom snapshot | 不直接下发轮组目标 |
| `ChassisTask()` | 持续运行 | 5ms 周期执行 `Chassis()` 进行底盘控制 | 不负责 odom 生产 |

Sources: [APP/robot.c](APP/robot.c#L58-L135) [APP/robot_task.h](APP/robot_task.h#L62-L88) [APP/robot_task.h](APP/robot_task.h#L91-L216) [APP/robot_task.h](APP/robot_task.h#L219-L272)

## `RobotInit()`：整机装配入口，而不是“超级主循环”

`robot.h` 对 `RobotInit()` 的定位非常明确：它是**在开启 RTOS 之前调用**的机器人初始化函数，并且是“唯一需要放入 main 函数的函数”。这意味着当前工程故意把启动复杂度从 `main` 收敛到 APP 层总入口，而不是让 `main` 手工拼接多个模块初始化调用。Sources: [APP/robot.h](APP/robot.h#L6-L10) [APP/application.md](APP/application.md#L11-L13)

`RobotInit()` 的执行顺序同样体现了装配型入口的特征。它先用静态标志 `s_robot_inited` 防止重入，再关闭中断；随后依次完成 `BSPInit()`、`LedStatusInit()`、`SaberInit()`、`SemaphoreInit()`、`DebugFaultInit()`；之后根据板型条件执行底盘初始化入口 `Chassis()`；再调用 `OSTaskInit()` 创建所有持续运行任务；最后初始化 `RobotInterfaceInit()`，点亮启动健康灯，重新开中断并标记初始化完成。整个过程严格是**线性、一次性、可验证顺序**。Sources: [APP/robot.c](APP/robot.c#L36-L55) [APP/robot.c](APP/robot.c#L58-L119)

这里尤其值得注意的是：`RobotInit()` 里调用了一次 `Chassis()`，但这并不意味着底盘控制在初始化阶段就进入长期循环。`Chassis()` 内部先检查 `chassis_parameter.init_flag`；若尚未初始化，就执行默认参数装配、车型 `ops` 初始化、注册电机，然后设置 `init_flag` 并直接返回。也就是说，**同一个 `Chassis()` 入口同时承担“一次性初始化”和“周期性控制”两种角色，靠内部 init flag 分流**。Sources: [APP/robot.c](APP/robot.c#L96-L103) [APP/chassis/chassis.c](APP/chassis/chassis.c#L882-L901)

从职责边界上看，`RobotInit()` 只负责把系统推进到“任务都已创建、通信接口已就绪、系统允许调度”的状态；它不负责进入应用控制循环，也不负责在初始化之后继续维持系统运行。这正是“装配入口”与“运行入口”的根本区别。Sources: [APP/robot.c](APP/robot.c#L101-L119) [APP/robot_task.h](APP/robot_task.h#L219-L272)

## `RobotTask()`：APP 层核心逻辑入口，但已经被刻意做薄

`RobotTask()` 在接口注释中的定义是“放入实时系统以一定频率运行，内部会调用各个应用的任务”。但当前实现里，云台、射击、底盘相关轮询调用都被注释掉了，仅保留 `DebugFaultTask()`。这说明从代码现状来看，**`RobotTask()` 是一个保留型的 APP 聚合入口：语义上是整机核心逻辑入口，现实中却被压缩成轻量轮询点**。Sources: [APP/robot.h](APP/robot.h#L12-L16) [APP/robot.c](APP/robot.c#L121-L135)

这类“做薄”的设计有一个直接效果：上层 APP 聚合逻辑不再吞掉所有控制职责，而是把高实时、强耦合、可独立周期化的能力拆散到专门任务中。于是 `RobotTask()` 不再是“大一统主循环”，而更像一个**APP 层保底协调点**。在当前版本中，这种分层已经在事实层面发生：底盘控制被放进独立 `ChassisTask()`，通信处理被放进 `StartRobotCommTask()`，电机控制则有自己的 1ms 周期任务。Sources: [APP/robot.c](APP/robot.c#L121-L135) [APP/robot_task.h](APP/robot_task.h#L75-L88) [APP/robot_task.h](APP/robot_task.h#L91-L110) [APP/robot_task.h](APP/robot_task.h#L171-L216)

## `OSTaskInit()`：真正把“职责”映射成“调度”的地方

如果说 `RobotInit()` 决定了启动顺序，那么 `OSTaskInit()` 决定的就是**运行期的并发拓扑**。当前实现中，它明确创建了电机控制、守护、机器人核心、机器人通信、底盘里程计、底盘控制六类任务，并为每个任务指定了名称、优先级和栈大小。说明系统运行后谁与谁并发、谁使用更高优先级，并不是隐含在各模块里，而是集中表达在这个函数中。Sources: [APP/robot_task.h](APP/robot_task.h#L219-L272)

从优先级配置看，底盘里程计任务 `chassisodomtask` 使用 `osPriorityAboveNormal`，其余列出的任务大多使用 `osPriorityNormal`。这意味着当前版本显式给了里程计生产路径更高的调度优先级，而电机、守护、核心逻辑、通信、底盘控制则处于同一优先级层级，由各自周期和阻塞行为共同决定运行节奏。Sources: [APP/robot_task.h](APP/robot_task.h#L221-L263)

从栈大小看，`robottask` 为 `1024 * 4` 字节，`robotcommtask` 为 `512 * 4` 字节，电机和底盘任务则较小。这并不能单独推出复杂度结论，但至少能验证一个事实：**任务划分不是形式化拆分，而是伴随资源配额一起定义的**。也就是说，入口职责边界已经落实到 RTOS 资源配置层。Sources: [APP/robot_task.h](APP/robot_task.h#L221-L263)

## 周期调度策略：固定周期为主，按实时性分档

系统当前采用的是非常典型的**多速率固定周期调度**。电机任务使用 `vTaskDelayUntil(..., 1ms)`；机器人核心任务使用 `osDelay(5)`，注释标为约 200Hz；守护任务使用 `osDelay(10)` 即 100Hz；底盘控制任务使用 `vTaskDelayUntil(..., 5ms)`；底盘里程计任务则按 `CHASSIS_ODOM_TASK_PERIOD_MS` 固定周期运行。不同任务的周期不是统一的，而是围绕实时性需求分档。Sources: [APP/robot_task.h](APP/robot_task.h#L92-L110) [APP/robot_task.h](APP/robot_task.h#L113-L145) [APP/robot_task.h](APP/robot_task.h#L147-L168) [APP/robot_task.h](APP/robot_task.h#L75-L88) [APP/chassis/chassis_task.c](APP/chassis/chassis_task.c#L227-L237)

这种分档可以概括为三层。**最内层**是 1ms 电机控制，强调执行器闭环实时性；**中间层**是 5ms 左右的机器人核心与底盘控制，承担整车级控制逻辑；**外层**是 10ms 守护与状态可视化任务，负责健康管理和指示。这不是理论划分，而是直接由任务体中的延时参数体现出来的工程分层。Sources: [APP/robot_task.h](APP/robot_task.h#L92-L110) [APP/robot_task.h](APP/robot_task.h#L113-L145) [APP/robot_task.h](APP/robot_task.h#L147-L168)

下表把当前代码中能直接验证的调度档位整理出来。Sources: [APP/robot_task.h](APP/robot_task.h#L62-L168) [APP/chassis/chassis_task.c](APP/chassis/chassis_task.c#L227-L237)

| 任务 | 周期/触发方式 | 代码证据 | 调度含义 |
|---|---|---|---|
| `StartMOTORTASK` | 1ms 固定周期 | `vTaskDelayUntil(..., pdMS_TO_TICKS(1))` | 执行器级高实时闭环 |
| `StartROBOTTASK` | 5ms 固定周期 | `osDelay(5)` | APP 层核心控制轮询 |
| `ChassisTask` | 5ms 固定周期 | `vTaskDelayUntil(..., pdMS_TO_TICKS(5))` | 独立底盘控制循环 |
| `StartDAEMONTASK` | 10ms 固定周期 | `osDelay(10)` | 健康监测、蜂鸣器、状态灯 |
| `StartChassisOdomTask` | 宏定义周期 | `vTaskDelayUntil(..., CHASSIS_ODOM_TASK_PERIOD_MS)` | odom 生产者 |
| `StartRobotCommTask` | 信号量事件 + 5ms 超时 | `xSemaphoreTake(..., 5ms)` | 异步优先、轮询兜底 |

Sources: [APP/robot_task.h](APP/robot_task.h#L62-L168) [APP/chassis/chassis_task.c](APP/chassis/chassis_task.c#L227-L237)

## 通信调度策略：事件驱动优先，但不完全依赖事件

机器人通信任务 `StartRobotCommTask()` 的设计是本页最值得关注的调度策略之一。它并不是简单的固定频率轮询，也不是纯中断里做完所有逻辑，而是先尝试在 `xCommDataAvailableSemaphore` 上等待最多 5ms；若有数据到达事件，就立即被唤醒；若没有，也会在超时后继续执行一次 `RobotInterfaceProcess()`。代码注释把这个策略说得很清楚：**“有事件时立即处理，超时后也轮询一次，兼容无事件通知的传输层”**。Sources: [APP/robot_task.h](APP/robot_task.h#L171-L216)

这个信号量并不是在通信模块内部私建，而是由 `RobotInit()` 提前通过 `SemaphoreInit()` 统一创建成全局 `xCommDataAvailableSemaphore`。随后传输层头文件把它声明为 `extern`，USB/UART 的 ISR 接收回调在收到数据后用 `xSemaphoreGiveFromISR()` 释放该信号量。因此，**通信事件从中断上下文跨越到任务上下文的桥梁，被明确建模成一个全局同步对象**。Sources: [APP/robot.c](APP/robot.c#L38-L55) [Modules/comm_manager/transports/transport_interface.h](Modules/comm_manager/transports/transport_interface.h#L20-L23) [Modules/comm_manager/transports/transport_interface.h](Modules/comm_manager/transports/transport_interface.h#L62-L63) [Modules/comm_manager/transports/transport_usb.c](Modules/comm_manager/transports/transport_usb.c#L207-L220) [Modules/comm_manager/transports/transport_uart.c](Modules/comm_manager/transports/transport_uart.c#L136-L154)

这种策略的价值在于同时满足两件事。第一，**低延迟**：只要 USB/UART 收到数据，就能尽快唤醒通信任务；第二，**兼容性**：即便某种传输层没有正确发事件，通信任务仍会因为 5ms 超时而继续调用 `RobotInterfaceProcess()`，不会完全饿死。换句话说，这里采用的是“**事件驱动优先，轮询作为容错兜底**”的调度模型。Sources: [APP/robot_task.h](APP/robot_task.h#L179-L200) [APP/robot_interface.c](APP/robot_interface.c#L236-L243)

`RobotInterfaceProcess()` 本身又被刻意做得很薄：它只在接口已初始化时调用 `Comm_Process()`；连接状态和接收溢出状态也分别通过 `Comm_IsConnected()`、`Comm_HasRxOverflow()` 暴露给上层。这意味着通信任务的职责不是解释业务，而是**提供一个稳定的“协议栈推进点”**。Sources: [APP/robot_interface.c](APP/robot_interface.c#L236-L263)

## 底盘调度策略：把“里程计生产”和“控制消费”拆成双任务

底盘相关入口的拆分比 `RobotTask()` 更彻底。`StartChassisOdomTask()` 内部直接调用 `ChassisOdomTask()`；后者维护自己的 `lastWakeTime`，固定周期执行 `chassis_odom_step(&s_odom_ctx)`。与之对应，`ChassisTask()` 每 5ms 调用一次 `Chassis()`，用于底盘控制。可见当前底盘体系已经不是单循环模型，而是明确拆成了**里程计生产者任务**与**控制消费者任务**。Sources: [APP/robot_task.h](APP/robot_task.h#L62-L88) [APP/chassis/chassis_task.c](APP/chassis/chassis_task.c#L227-L237)

`Chassis()` 的运行态也验证了这种角色拆分。在非初始化分支中，它会先把当前上下文设置为 `CHASSIS_ODOM_WRITE_ROLE_CONSUMER`，随后调用 `ChassisGetOdomSnapshotPair()` 读取最近一次稳定的 body/map odom snapshot，再继续做速度规划、运动命令解析、航向 PID、逆解和目标下发。这说明控制任务并不自己生产 odom，而是**消费由 odom 任务发布的快照数据**。Sources: [APP/chassis/chassis.c](APP/chassis/chassis.c#L904-L931)

而 `ChassisOdomPublishSnapshot()` 则把 odom 写入双缓冲 snapshot，并维护 `sample_seq`、`publish_tick`、活动槽位等元数据，明显是在为跨任务一致性读取服务。也就是说，底盘双任务并不只是“把函数拆开”，而是配套采用了**快照发布/一致性读取**的任务间数据交接策略。Sources: [APP/chassis/chassis_task.c](APP/chassis/chassis_task.c#L240-L312)

为便于理解，这里用一张关系图展示底盘入口如何嵌入整机调度。Sources: [APP/robot_task.h](APP/robot_task.h#L62-L88) [APP/chassis/chassis.c](APP/chassis/chassis.c#L904-L931) [APP/chassis/chassis_task.c](APP/chassis/chassis_task.c#L240-L312)

```mermaid
flowchart LR
    O[ChassisOdomTask] --> P[chassis_odom_step]
    P --> S[Publish Snapshot]

    C[ChassisTask] --> M[Chassis]
    S --> M
    M --> G[SpeedPlanner / MotionResolve / YawPID]
    G --> IK[Inverse Kinematics]
    IK --> A[Apply Targets]
```

Sources: [APP/robot_task.h](APP/robot_task.h#L62-L88) [APP/chassis/chassis.c](APP/chassis/chassis.c#L904-L931) [APP/chassis/chassis_task.c](APP/chassis/chassis_task.c#L240-L312)

## 健康状态与调度的耦合：守护任务是运行态观测面板

`StartDAEMONTASK()` 的职责不是控制，而是**把多个任务的运行结果汇总为系统健康视图**。它先进行 `BuzzerInit()`，随后周期性执行 `DaemonTask()`，并根据 `ChassisAnyMotorOnline()`、`ChassisAllMotorsOnline()`、`RobotIsConnected()` 更新电机、底盘、通信状态灯，再统一刷新 LED。也就是说，当前工程把“运行态可观测性”集中挂到了守护任务上。Sources: [APP/robot_task.h](APP/robot_task.h#L113-L145) [APP/chassis/chassis.h](APP/chassis/chassis.h#L316-L319) [APP/robot_interface.h](APP/robot_interface.h#L35-L39)

这件事对“核心入口”的意义在于：系统不是只把控制任务调起来就结束了，还显式安排了一个较低频率的**健康汇总层**。因此当前调度不是简单的“谁先谁后”，而是形成了控制层、通信层、监控层并行存在的运行结构。Sources: [APP/robot_task.h](APP/robot_task.h#L113-L145)

## 板型条件编译如何影响核心入口边界

`robot_def.h` 规定 `ONE_BOARD`、`CHASSIS_BOARD`、`GIMBAL_BOARD` 三种板型宏只能三选一，且当前默认开启的是 `ONE_BOARD`。在 `robot.c` 中，只有定义了 `ONE_BOARD` 或 `CHASSIS_BOARD` 时才会包含 `chassis.h`，并在 `RobotInit()` 中调用 `Chassis()`；`RobotTask()` 中云台/射击相关调用则位于 `ONE_BOARD` 或 `GIMBAL_BOARD` 分支下，但当前被注释。说明**核心入口并不是对所有板型做同样的职责承诺，而是通过编译期开关裁剪入口内容**。Sources: [APP/robot_def.h](APP/robot_def.h#L20-L46) [APP/robot.c](APP/robot.c#L26-L34) [APP/robot.c](APP/robot.c#L89-L99) [APP/robot.c](APP/robot.c#L121-L133)

这意味着“职责划分”不仅是运行时问题，也是编译期问题。入口函数名可以相同，但其实际纳入的子系统由板型宏决定。因此在阅读当前代码时，必须把**入口边界理解为“源码 + 条件编译结果”的共同产物**。Sources: [APP/robot_def.h](APP/robot_def.h#L20-L46) [APP/robot.c](APP/robot.c#L26-L34) [APP/robot.c](APP/robot.c#L89-L99)

## 这套调度策略的架构含义

综合前面的证据，当前系统的核心入口调度策略可以概括成一句话：**用 `RobotInit()` 集中组装，用 `OSTaskInit()` 展开并发，用 `RobotTask()` 保留上层逻辑聚合点，用专门任务承接高实时与异步职责**。这比传统“一个 super loop 处理全部事情”的做法更适合同时容纳执行器闭环、底盘控制、里程计生产、通信处理和健康监测。Sources: [APP/robot.c](APP/robot.c#L58-L135) [APP/robot_task.h](APP/robot_task.h#L62-L272)

从实现现状看，入口职责已经明显向“**初始化集中化、运行期去中心化**”演进。`RobotTask()` 语义上仍是整机核心逻辑入口，但实际上高实时职责已迁移到独立任务；通信采用事件驱动补轮询；底盘采用生产者/消费者双任务。这些都表明，当前工程中的“机器人核心入口”更应该被理解为**一组协同入口**，而不是某个单函数神经中枢。Sources: [APP/robot.c](APP/robot.c#L121-L135) [APP/robot_task.h](APP/robot_task.h#L171-L216) [APP/chassis/chassis.c](APP/chassis/chassis.c#L904-L931) [APP/chassis/chassis_task.c](APP/chassis/chassis_task.c#L240-L312)

## 建议的继续阅读路径

如果你想继续沿着当前页往下深入，最自然的下一步有三条：想看任务频率与线程配置，请读 [FreeRTOS 任务创建与推荐运行频率](7-freertos-ren-wu-chuang-jian-yu-tui-jian-yun-xing-pin-lu)；想理解为什么系统会从单入口演化成并行应用，请读 [系统设计哲学：并行应用 + 发布订阅解耦](12-xi-tong-she-ji-zhe-xue-bing-xing-ying-yong-fa-bu-ding-yue-jie-ou)；想继续深挖底盘双任务模型，请读 [500Hz 里程计任务与 200Hz 控制任务的双任务模型](19-500hz-li-cheng-ji-ren-wu-yu-200hz-kong-zhi-ren-wu-de-shuang-ren-wu-mo-xing)。Sources: [APP/robot.c](APP/robot.c#L58-L135) [APP/robot_task.h](APP/robot_task.h#L62-L272) [APP/chassis/chassis_task.c](APP/chassis/chassis_task.c#L227-L312)