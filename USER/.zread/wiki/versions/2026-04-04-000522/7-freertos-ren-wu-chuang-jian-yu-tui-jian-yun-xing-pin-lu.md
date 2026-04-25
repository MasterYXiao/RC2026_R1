本页位于“首次跑通核心流程”中的第 2 步，目标是帮助初学者看清：**这个仓库当前到底创建了哪些 FreeRTOS 任务、这些任务各自多久运行一次、为什么这样分频**。内容只覆盖任务创建与运行频率本身，不展开各应用内部算法、消息中心或底盘控制细节；如果你刚看完 [从 main 到整机初始化的启动链路](6-cong-main-dao-zheng-ji-chu-shi-hua-de-qi-dong-lian-lu)，这一页就是继续理解“初始化完成后，系统如何进入周期调度”的自然下一步。Sources: [robot.c](APP/robot.c#L58-L118) [robot_task.h](APP/robot_task.h#L48-L60)

## 先抓主线：任务是在什么时候被创建的

对初学者来说，最关键的事实只有一条：**任务不是在各个模块里分散偷偷创建的，而是在 `RobotInit()` 中统一调用 `OSTaskInit()` 完成创建**。在 `RobotInit()` 里，代码先做 BSP、LED、IMU、信号量、故障检测、底盘等初始化，随后调用 `OSTaskInit()` 创建基础任务；这说明本仓库采用的是“**先完成系统资源初始化，再统一注册长期运行任务**”的启动顺序。Sources: [robot.c](APP/robot.c#L58-L118)

下面这张图只描述本页关心的主路径：从整机初始化进入 FreeRTOS 任务创建，再进入各自的周期循环。图中不展开每个应用内部逻辑，只强调“谁负责创建、谁负责持续运行”。Sources: [robot.c](APP/robot.c#L96-L118) [robot_task.h](APP/robot_task.h#L219-L272)

```mermaid
flowchart TD
    A[main 中先调用 RobotInit] --> B[RobotInit 完成 BSP/LED/IMU/信号量/底盘初始化]
    B --> C[RobotInit 调用 OSTaskInit]
    C --> D[创建 motortask]
    C --> E[创建 daemontask]
    C --> F[创建 robottask]
    C --> G[创建 robotcommtask]
    C --> H[创建 chassisodomtask]
    C --> I[创建 chassistask]
    D --> J[各任务进入 for(;;) 周期循环]
    E --> J
    F --> J
    G --> J
    H --> J
    I --> J
```

## 当前代码里实际创建了哪些任务

虽然早期说明文档提到过 INS、UI 等任务，但**以当前代码为准**，`OSTaskInit()` 实际创建的是 6 个任务：电机控制、守护、机器人核心、USB 通信、底盘里程计、底盘运动控制。其中 `chassisodomtask` 的优先级是 `osPriorityAboveNormal`，其余几个当前都使用 `osPriorityNormal`。这意味着当前版本里，**底盘里程计任务在调度上被刻意抬高了一档**。Sources: [robot_task.h](APP/robot_task.h#L219-L272)

| 任务名 | 入口函数 | 优先级 | 栈大小 | 周期/触发方式 | 主要角色 |
|---|---|---:|---:|---|---|
| motortask | `StartMOTORTASK` | Normal | 256×4 Byte | 1ms 周期 | 统一发电机控制 |
| daemontask | `StartDAEMONTASK` | Normal | 128×4 Byte | 10ms 周期 | 守护、蜂鸣器、状态灯 |
| robottask | `StartROBOTTASK` | Normal | 1024×4 Byte | 5ms 周期 | 核心控制主循环 |
| robotcommtask | `StartRobotCommTask` | Normal | 512×4 Byte | 事件驱动 + 5ms 超时轮询 | 上下位机通信处理 |
| chassisodomtask | `StartChassisOdomTask` | AboveNormal | 256×4 Byte | 2ms 周期 | 500Hz 里程计采样与快照发布 |
| chassistask | `ChassisTask` | Normal | 256×4 Byte | 5ms 周期 | 底盘运动控制循环 |

Sources: [robot_task.h](APP/robot_task.h#L219-L272)

如果你想快速建立“任务文件在哪”的空间感，可以先记住下面这个最小结构：`APP/robot.c` 负责在初始化阶段调用 `OSTaskInit()`，`APP/robot_task.h` 直接定义各个任务入口与创建逻辑，而像 `Modules/motor/motor_task.c`、`APP/chassis/chassis_task.c` 则提供被任务周期调用的具体执行函数。Sources: [robot.c](APP/robot.c#L101-L103) [robot_task.h](APP/robot_task.h#L62-L272) [motor_task.c](Modules/motor/motor_task.c#L8-L25) [chassis_task.c](APP/chassis/chassis_task.c#L227-L238)

```text
APP/
├── robot.c               # RobotInit() 中调用 OSTaskInit()
├── robot_task.h          # 任务入口函数 + osThreadNew 创建点
└── chassis/
    └── chassis_task.c    # 底盘 odom 任务主体（500Hz）

Modules/
└── motor/
    └── motor_task.c      # 电机控制任务主体
```

## 推荐先记住的频率总表

对新人最实用的不是“所有理论”，而是“**先背下当前仓库的运行节拍**”。当前代码已经把几个核心周期写死在任务里：电机 1kHz、守护 100Hz、机器人核心 200Hz、底盘 odom 500Hz、底盘控制 200Hz，而通信任务属于“**有事件时尽快处理，没有事件时最多等 5ms 再轮询一次**”。Sources: [robot_task.h](APP/robot_task.h#L80-L87) [robot_task.h](APP/robot_task.h#L96-L110) [robot_task.h](APP/robot_task.h#L121-L144) [robot_task.h](APP/robot_task.h#L153-L168) [robot_task.h](APP/robot_task.h#L180-L215) [chassis_task.c](APP/chassis/chassis_task.c#L22-L24) [chassis_task.c](APP/chassis/chassis_task.c#L227-L238)

| 模块/任务 | 当前代码频率 | 如何从代码看出来 | 初学者理解 |
|---|---:|---|---|
| 电机控制 | 1000Hz | `vTaskDelayUntil(..., 1ms)` | 最快节拍，保证执行器控制及时 |
| 守护任务 | 100Hz | `osDelay(10)` | 做健康检查、灯效、蜂鸣器足够 |
| 机器人核心 | 200Hz | `osDelay(5)` | 负责主控制逻辑，频率中等偏高 |
| 底盘 odom | 500Hz | `CHASSIS_ODOM_TASK_PERIOD_MS = 2` | 比主控制更快，保证反馈更新 |
| 底盘控制 | 200Hz | `vTaskDelayUntil(..., 5ms)` | 与机器人核心节拍一致 |
| 通信任务 | 事件驱动，5ms 超时 | `xSemaphoreTake(..., 5ms)` | 有数据尽快处理，无数据也会周期检查 |

Sources: [robot_task.h](APP/robot_task.h#L80-L87) [robot_task.h](APP/robot_task.h#L96-L110) [robot_task.h](APP/robot_task.h#L121-L144) [robot_task.h](APP/robot_task.h#L153-L168) [robot_task.h](APP/robot_task.h#L182-L200) [chassis_task.c](APP/chassis/chassis_task.c#L22-L24) [chassis_task.c](APP/chassis/chassis_task.c#L227-L238)

## 逐个任务理解：为什么是这个频率

### 1. 电机控制任务：当前代码按 1kHz 运行

`StartMOTORTASK()` 使用 `vTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(1))`，这意味着它被设计成**严格 1ms 一次的固定周期任务**。任务体里调用 `MotorControlTask()`，而后者会统一执行 `DJIMotorControl()`、`LKMotorControl()` 等电机控制函数；代码还专门统计执行耗时，若超过 1ms 就报延迟错误，说明这里默认把 1ms 视为电机控制的实时预算。Sources: [robot_task.h](APP/robot_task.h#L91-L110) [motor_task.c](Modules/motor/motor_task.c#L8-L25)

不过，电机任务虽然当前跑在 1kHz，源码并没有说“所有电机都必须 1kHz”。相反，`motor_task.c` 里的注释明确写了：可以通过计数分频让某些电机逻辑以 200Hz 或 100Hz 运行；同时还提醒 HT04 这类电机如果连续发送 CAN 帧，可能造成总线拥塞，因此高频控制要结合驱动实现方式考虑。**结论不是“越快越好”，而是“在总线与驱动允许的前提下尽量快”**。Sources: [motor_task.c](Modules/motor/motor_task.c#L8-L25)

### 2. 守护任务：100Hz 足够承担健康检查

`StartDAEMONTASK()` 每次循环末尾执行 `osDelay(10)`，因此它是 **100Hz**。任务内容包括：上报守护心跳、运行 `DaemonTask()`、根据在线状态更新电机/底盘/通信状态灯、执行蜂鸣器任务、刷新状态灯。这里做的都不是高速闭环控制，而是**健康监测与系统提示类工作**，所以 10ms 一次就够了。Sources: [robot_task.h](APP/robot_task.h#L113-L145)

从初学者角度可以把它理解为“系统保健医生”：它不直接控制机器人动作，但负责告诉你系统是否还活着、外设是否在线、是否需要告警。因此如果你以后新增的逻辑只是“定期检查状态”或“做 LED 提示”，优先思考它是否应该归入这类低频任务，而不是盲目塞进 1kHz 任务里。Sources: [robot_task.h](APP/robot_task.h#L126-L143)

### 3. 机器人核心任务：当前实际按 200Hz 跑

`StartROBOTTASK()` 在注释中写的是“200–500Hz，根据需要可提升到 1kHz”，但**当前实际实现**是每轮 `osDelay(5)`，即 **200Hz**。它先记录心跳，再调用 `RobotTask()` 执行核心控制逻辑，并在耗时超过 5ms 时输出延迟错误。因此文档阅读时要区分“代码注释给出的可调范围”和“当前仓库的实际配置值”。Sources: [robot_task.h](APP/robot_task.h#L147-L168)

`RobotTask()` 当前并没有执行云台、射击、底盘主循环等完整内容，实际保留的是 `DebugFaultTask()`，而一些调用被注释掉了。这说明本页讨论的重点应放在**调度框架已经搭好**，而不是误以为所有业务逻辑都已全部挂接完成。也就是说，初学者现在最应该学会的是“如何看任务节拍”，不是先纠结某个应用是否完整启用。Sources: [robot.c](APP/robot.c#L121-L135)

### 4. 通信任务：不是固定频率，而是事件驱动优先

`StartRobotCommTask()` 的关键不是 `osDelay()`，而是先等待 `xCommDataAvailableSemaphore`。代码会调用 `xSemaphoreTake(..., 5ms)`：若有通信事件，则尽快进入处理；若 5ms 内没等到事件，也会继续执行一次 `RobotInterfaceProcess()`，兼容无事件通知的传输层。这个设计意味着通信任务更像“**事件触发 + 轮询兜底**”，而不是传统固定频率任务。Sources: [robot.c](APP/robot.c#L38-L55) [robot_task.h](APP/robot_task.h#L171-L215)

这里对初学者非常重要的一点是：**通信处理的“响应速度”不等于“固定频率高”**。如果传输层能及时释放信号量，那么该任务会比单纯 200Hz 轮询更快地响应新数据；如果没有事件，也最多 5ms 会自查一次，因此系统不会完全卡死在等待上。Sources: [robot.c](APP/robot.c#L41-L55) [robot_task.h](APP/robot_task.h#L182-L205)

### 5. 底盘里程计任务：500Hz，且优先级更高

`APP/chassis/chassis_task.c` 里定义了 `CHASSIS_ODOM_TASK_PERIOD_MS (2U)`，`ChassisOdomTask()` 中使用 `vTaskDelayUntil(..., 2ms)` 周期执行，所以它是 **500Hz**。任务职责不是直接发控制量，而是完成一次 odom 采样、正解、坐标变换，并把 body/map odom 结果发布到双缓冲 snapshot 中。Sources: [chassis_task.c](APP/chassis/chassis_task.c#L22-L24) [chassis_task.c](APP/chassis/chassis_task.c#L221-L238) [chassis_task.c](APP/chassis/chassis_task.c#L240-L296)

在 `OSTaskInit()` 里，`chassisodomtask` 的优先级是 `osPriorityAboveNormal`，高于普通任务。这和它的职责是一致的：**底盘反馈更新要比普通业务循环更稳定、更及时**，这样其他模块读取到底盘 odom 时，更可能拿到新鲜且一致的数据。对初学者而言，可以把它理解为“反馈链路比决策链路更靠前”。Sources: [robot_task.h](APP/robot_task.h#L249-L257) [chassis_task.c](APP/chassis/chassis_task.c#L240-L296)

### 6. 底盘运动控制任务：200Hz

`ChassisTask(void* argument)` 中每轮调用一次 `Chassis()`，然后 `vTaskDelayUntil(..., 5ms)`，因此它是 **200Hz**。和 500Hz 的 odom 任务相比，它频率更低，说明当前底盘被拆成了“**高频反馈更新**”与“**中频控制执行**”两个层次。Sources: [robot_task.h](APP/robot_task.h#L74-L88)

这组 500Hz + 200Hz 的分工，对初学者可以这样理解：传感反馈更新得更勤一些，控制主循环稍慢一些，二者并行工作。这样做的具体底盘语义会在 [500Hz 里程计任务与 200Hz 控制任务的双任务模型](19-500hz-li-cheng-ji-ren-wu-yu-200hz-kong-zhi-ren-wu-de-shuang-ren-wu-mo-xing) 里展开；本页只需要记住，它们**确实是两个独立任务，且频率不同**。Sources: [robot_task.h](APP/robot_task.h#L74-L88) [robot_task.h](APP/robot_task.h#L249-L267)

## 任务之间的节拍关系

把这些任务放在一起看，当前系统不是所有任务都追求同一个频率，而是采用了**按职责分层分频**的策略：执行器控制最快，反馈更新次之，主控制循环居中，守护与指示较慢，通信则走事件驱动。这比“所有东西都 1kHz”更符合实际工程约束。Sources: [robot_task.h](APP/robot_task.h#L91-L168) [robot_task.h](APP/robot_task.h#L171-L215) [chassis_task.c](APP/chassis/chassis_task.c#L22-L24) [motor_task.c](Modules/motor/motor_task.c#L19-L23)

下面这张图用时间节拍而不是模块依赖来表示当前调度直觉：谁更快，谁更慢，一眼就能看出来。Sources: [robot_task.h](APP/robot_task.h#L80-L87) [robot_task.h](APP/robot_task.h#L96-L110) [robot_task.h](APP/robot_task.h#L121-L144) [robot_task.h](APP/robot_task.h#L153-L168) [robot_task.h](APP/robot_task.h#L182-L200) [chassis_task.c](APP/chassis/chassis_task.c#L227-L238)

```mermaid
flowchart LR
    A[1ms / 1000Hz<br/>motortask] --> B[2ms / 500Hz<br/>chassisodomtask]
    B --> C[5ms / 200Hz<br/>robottask]
    B --> D[5ms / 200Hz<br/>chassistask]
    C --> E[10ms / 100Hz<br/>daemontask]
    F[robotcommtask] --> G[有数据立即处理<br/>无数据最多等5ms]
```

## “推荐运行频率”应该怎样理解

如果只看旧说明文档，能看到“INStask 必须 1kHz、motortask 推荐 200Hz~1000Hz、monitortask 100Hz、robottask 需要一定频率运行”等建议；但**当前仓库真正能验证的推荐值，应优先以现代码实现为准**。尤其是本仓库现在已经明确落地了：电机 1kHz、守护 100Hz、机器人核心 200Hz、底盘 odom 500Hz、底盘控制 200Hz、通信事件驱动。Sources: [application.md](APP/application.md#L9-L18) [robot_task.h](APP/robot_task.h#L91-L168) [robot_task.h](APP/robot_task.h#L171-L215) [chassis_task.c](APP/chassis/chassis_task.c#L227-L238)

对新人来说，可以按下面这条规则理解“推荐频率”：**越靠近硬件闭环与状态估计，频率通常越高；越偏监控、提示、维护，频率通常越低；通信则更适合按事件处理**。这条规则不是抽象理论，而是当前代码已经在任务周期上直接体现出来的工程取舍。Sources: [robot_task.h](APP/robot_task.h#L113-L145) [robot_task.h](APP/robot_task.h#L147-L168) [robot_task.h](APP/robot_task.h#L171-L215) [chassis_task.c](APP/chassis/chassis_task.c#L221-L238)

## 当前代码与历史说明之间，哪些地方要特别注意

一个很容易让初学者困惑的点是：`application.md` 仍然提到需要把 `INStask`、`motortask`、`ledtask`、`monitortask` 等加入 `freertos.c`，但当前 `OSTaskInit()` 采用的是在 `APP/robot_task.h` 里集中 `osThreadNew()` 创建任务，而且当前并没有在这里创建 INS/UI 任务。**因此阅读仓库时要优先相信现行代码，而不是把旧说明文档当作最新实现。** Sources: [application.md](APP/application.md#L9-L18) [robot_task.h](APP/robot_task.h#L219-L272)

另一个需要注意的点是：有些任务用了 `vTaskDelayUntil()`，有些用了 `osDelay()`。前者更强调固定周期对齐，适合电机控制、底盘控制、里程计这类“节拍要稳”的任务；后者在当前代码里用于守护与部分一般循环。即便你暂时不深入 FreeRTOS 机制，也应先建立一个直觉：**关键闭环任务更偏向固定周期调度**。Sources: [robot_task.h](APP/robot_task.h#L80-L87) [robot_task.h](APP/robot_task.h#L96-L110) [robot_task.h](APP/robot_task.h#L121-L144) [chassis_task.c](APP/chassis/chassis_task.c#L227-L238)

## 新人最常见的误区

下面这张表只总结本页能从源码直接验证的几个高频误区，方便你第一次改任务时少踩坑。Sources: [motor_task.c](Modules/motor/motor_task.c#L10-L23) [robot_task.h](APP/robot_task.h#L96-L110) [robot_task.h](APP/robot_task.h#L147-L168) [robot_task.h](APP/robot_task.h#L171-L205) [chassis_task.c](APP/chassis/chassis_task.c#L22-L24)

| 常见误区 | 代码里能验证的事实 | 正确理解 |
|---|---|---|
| 所有任务都应该 1kHz | 当前只有 motortask 明确按 1ms 跑 | 频率按职责分层，不是统一拉满 |
| 通信任务就是 200Hz 轮询 | 实际先等信号量，超时 5ms 再兜底 | 它是事件驱动优先 |
| robottask 当前是 500Hz | 注释写 200–500Hz，但实现是 `osDelay(5)` | 当前实际值是 200Hz |
| 底盘只有一个任务 | 当前同时有 `chassistask` 和 `chassisodomtask` | 控制与 odom 已拆分 |
| 电机频率越高越安全 | 源码提示高频 CAN 可能带来总线拥塞 | 还要考虑总线负载与电机反馈方式 |

Sources: [motor_task.c](Modules/motor/motor_task.c#L10-L23) [robot_task.h](APP/robot_task.h#L147-L168) [robot_task.h](APP/robot_task.h#L171-L205) [robot_task.h](APP/robot_task.h#L249-L267) [chassis_task.c](APP/chassis/chassis_task.c#L221-L238)

## 你现在应该形成的最小认知模型

如果你只打算先把系统跑起来，请记住这一句话：**`RobotInit()` 负责统一创建任务，而任务运行频率由各自循环里的延时决定；当前仓库采用的是分层分频调度，而不是单一频率大循环。** 这已经足够支持你继续阅读后续内容。Sources: [robot.c](APP/robot.c#L58-L118) [robot_task.h](APP/robot_task.h#L74-L272)

推荐你的下一步阅读顺序是：先去看 [如何接入新的应用并纳入机器人主循环](8-ru-he-jie-ru-xin-de-ying-yong-bing-na-ru-ji-qi-ren-zhu-xun-huan)，理解新逻辑应该挂到哪个任务；如果你特别关注底盘节拍拆分，再继续看 [500Hz 里程计任务与 200Hz 控制任务的双任务模型](19-500hz-li-cheng-ji-ren-wu-yu-200hz-kong-zhi-ren-wu-de-shuang-ren-wu-mo-xing)。Sources: [robot_task.h](APP/robot_task.h#L147-L168) [robot_task.h](APP/robot_task.h#L249-L267) [chassis_task.c](APP/chassis/chassis_task.c#L221-L238)