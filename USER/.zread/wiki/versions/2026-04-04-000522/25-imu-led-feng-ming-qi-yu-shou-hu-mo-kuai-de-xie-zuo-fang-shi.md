本页只解释四类模块之间的**健康状态协作链**：IMU 负责产生姿态数据与“有数据到达”的事实，LED 负责把系统健康状态可视化，守护模块负责把“是否持续在线”抽象为统一事件，而蜂鸣器在当前仓库中承担的是**统一轮询的声音输出端**。重点不是各模块自身 API 细节，而是它们在启动、周期任务、在线/离线反馈中的配合关系。Sources: [robot.c](APP/robot.c#L58-L118) [robot_task.h](APP/robot_task.h#L113-L145) [IMU.c](Modules/imu/IMU.c#L119-L156) [led.c](Modules/led/led.c#L190-L325) [daemon.c](Modules/daemon/daemon.c#L20-L137) [buzzer.c](Modules/alarm/buzzer.c#L44-L196)

## 从第一性原理看：这四个模块分别输出什么信号

从代码可验证的角度看，这套协作机制不是“互相直接控制”，而是围绕**健康信号**建立的分工：IMU 输出串口接收成功与新数据；守护模块输出在线、离线进入、离线提醒、在线恢复等状态事件；LED 将这些状态映射为板载灯的常亮或闪烁；蜂鸣器则在 100Hz 周期中统一扫描各告警实例，依据实例状态决定是否输出 PWM 声音。也就是说，系统把“感知事实”“在线判定”“视觉提示”“声音提示”拆成了四层。Sources: [IMU.c](Modules/imu/IMU.c#L119-L135) [daemon.h](Modules/daemon/daemon.h#L28-L72) [led.h](Modules/led/led.h#L25-L96) [buzzer.h](Modules/alarm/buzzer.h#L46-L124)

在当前仓库中，**显式存在的协作路径**有两条：其一是 IMU → LED，IMU 初始化成功后设置 IMU 灯健康，接收回调中上报心跳并标记活跃闪烁；其二是 守护任务 → LED/蜂鸣器，守护任务在 100Hz 周期里先执行 `DaemonTask()`，再更新多路 LED 健康状态，随后执行 `BuzzerTask()`，最后统一刷新 LED。相比之下，**守护模块 → 蜂鸣器** 这条路径在本仓库中目前没有查到直接接线代码，蜂鸣器模块已具备实例注册与状态控制能力，但未发现由 IMU 或守护事件直接调用 `BuzzerRegister` / `AlarmSetStatus` 的实现。Sources: [IMU.c](Modules/imu/IMU.c#L247-L263) [IMU.c](Modules/imu/IMU.c#L119-L135) [robot_task.h](APP/robot_task.h#L113-L145) [buzzer.c](Modules/alarm/buzzer.c#L69-L196) [buzzer.md](Modules/alarm/buzzer.md#L5-L20)

## 协作总览图

下面这张图用于说明**当前代码中真实存在的调用方向**。图中实线表示仓库内可直接验证的调用，虚线表示能力存在但本页未发现直接接线实现。

```mermaid
flowchart LR
    A[RobotInit] --> B[LedStatusInit]
    A --> C[SaberInit]
    A --> D[OSTaskInit]

    C --> E[SaberRegister]
    E --> F[USART Rx Callback]
    F --> G[Saber_DataDecode]
    F --> H[LedStatusBeat IMU]
    F --> I[LedStatusMarkActivity IMU]

    D --> J[StartDAEMONTASK 100Hz]
    J --> K[DaemonTask]
    J --> L[LedStatusSetHealthy MOTOR/CHASSIS/COMM]
    J --> M[BuzzerTask]
    J --> N[LedStatusRefresh10ms]

    K -. emits .-> O[Daemon callback events]
    O -. optional .-> P[Buzzer alarm instance]

    C --> Q[LedStatusSetHealthy IMU]
```

这张图对应的关键事实是：LED 并不是由每个模块直接点灯，而是通过 `LedStatusBeat`、`LedStatusSetHealthy`、`LedStatusMarkActivity` 写入通道状态，最后由 `LedStatusRefresh10ms()` 统一计算并写 GPIO；守护模块也不是直接操作 LED，而是在守护任务周期中与 LED 刷新处于同一调度链上。Sources: [robot.c](APP/robot.c#L77-L112) [IMU.c](Modules/imu/IMU.c#L119-L135) [IMU.c](Modules/imu/IMU.c#L247-L263) [robot_task.h](APP/robot_task.h#L113-L145) [led.c](Modules/led/led.c#L212-L325) [daemon.c](Modules/daemon/daemon.c#L20-L137)

## 模块职责边界

| 模块 | 直接职责 | 输入 | 输出 | 在协作链中的位置 |
|---|---|---|---|---|
| IMU | 注册串口、解码 Saber 数据、维护最新欧拉角 | USART 接收数据 | `data_updated_flag`、欧拉角数据、IMU LED 心跳/活跃标记 | 健康事实来源 |
| LED | 维护 8 路状态灯状态机并统一刷 GPIO | 心跳、健康位、活跃窗口、致命锁存 | 物理灯亮灭/闪烁 | 可视化终端 |
| 守护模块 | 维护在线计数器并发出离线/恢复事件 | 模块喂狗、周期任务递减 | 在线状态、回调事件 | 在线判定中枢 |
| 蜂鸣器 | 注册告警实例并按优先级输出 PWM | 告警实例状态 | PWM 占空比与频率 | 声音提示终端 |

Sources: [IMU.h](Modules/imu/IMU.h#L159-L224) [led.h](Modules/led/led.h#L25-L96) [led.c](Modules/led/led.c#L22-L42) [daemon.h](Modules/daemon/daemon.h#L28-L106) [buzzer.h](Modules/alarm/buzzer.h#L28-L124) [buzzer.c](Modules/alarm/buzzer.c#L69-L196)

需要特别注意的是，LED 通道已经被预先分配语义：`BOOT`、`MOTOR`、`DAEMON`、`ROBOT`、`CHASSIS`、`COMM`、`IMU`、`FAULT` 共 8 路，其中 `IMU` 通道既开启了心跳超时判定，也开启了活跃闪烁；`DAEMON` 通道则用于反映守护任务自身是否按时运行。这样的设计说明 LED 层关注的是“状态语义”，而不是某个具体模块的 GPIO 直接控制。Sources: [led.h](Modules/led/led.h#L25-L36) [led.c](Modules/led/led.c#L38-L99)

## 启动阶段：先建立显示能力，再接入 IMU

系统初始化时，`RobotInit()` 先完成 `BSPInit()`，随后调用 `LedStatusInit()` 初始化板载状态灯控制器，再执行 `SaberInit()` 初始化 IMU，最后创建任务并在全部启动路径完成后将 `BOOT` 状态灯设为健康。这个顺序的直接结果是：IMU 初始化期间已经具备 LED 状态承载能力，因此 IMU 初始化成功或失败可以立即反映到 `LED_STATUS_IMU`。Sources: [robot.c](APP/robot.c#L58-L118)

`LedStatusInit()` 会先清空所有通道状态，关闭所有 LED，然后把 `FAULT` 通道标记为健康并立即点亮。这意味着系统启动后的默认视觉语义是：先建立统一状态灯状态机，再让“故障监视灯”进入默认可用状态。这里的实现不是每个模块独立初始化某一盏灯，而是由 LED 模块建立统一的状态基线。Sources: [led.c](Modules/led/led.c#L171-L204)

`SaberInit()` 内部通过 `SaberRegister()` 注册 USART 实例，并在注册成功后调用 `LedStatusSetHealthy(LED_STATUS_IMU, 1U)`；如果注册失败，则把 IMU 通道设为不健康。这里可验证的是，IMU 模块与 LED 的首次协作发生在**注册阶段**，并且采用的是“健康位设置”而非“直接写 GPIO”。Sources: [IMU.c](Modules/imu/IMU.c#L142-L156) [IMU.c](Modules/imu/IMU.c#L247-L263)

## 运行阶段：IMU 如何驱动 LED 显示

IMU 的接收回调 `Saber_RxCallback()` 在收到一帧满足包头 `Ax`、包尾 `m` 的数据后，会复制接收缓存、调用 `Saber_DataDecode()` 解码、把 `data_updated_flag` 置位，然后执行两次 LED 上报：`LedStatusBeat(LED_STATUS_IMU)` 和 `LedStatusMarkActivity(LED_STATUS_IMU, 200U)`。前者说明“最近确实收到过有效 IMU 数据”，后者说明“在未来 200ms 内把 IMU 灯按活跃模式闪烁”。Sources: [IMU.c](Modules/imu/IMU.c#L119-L135)

`LedStatusBeat()` 的语义是把对应通道设为健康，并把 `last_beat_tick` 刷新到当前时刻；`LedStatusMarkActivity()` 则把该通道的 `activity_until_tick` 设为当前时间加保持窗口。换句话说，IMU 每收到一帧合法数据，都会同时更新**在线时基**和**活跃显示窗口**。Sources: [led.c](Modules/led/led.c#L212-L260)

真正决定灯是否亮、是否闪的，是 `LedStatusRefresh10ms()`。它会在每个 10ms 周期检查：如果某通道启用了 beat 机制，且距离最近一次 beat 超过配置的超时阈值，就自动把该通道判为不健康；若通道健康且处于 activity 窗口内，并且该通道允许 activity flash，则按 250ms 半周期计算闪烁相位。`LED_STATUS_IMU` 的超时阈值被配置为 200ms，因此 IMU 灯的最终语义是：**持续收到数据时保持健康，并在有近期活动时闪烁；超过 200ms 没有新的 beat，则自动熄灭**。Sources: [led.c](Modules/led/led.c#L38-L42) [led.c](Modules/led/led.c#L85-L99) [led.c](Modules/led/led.c#L268-L309)

## 守护模块如何提供统一的“在线/离线事件”

守护模块的核心数据结构 `DaemonInstance` 里包含 `reload_count`、`temp_count`、`remind_count_reload`、`remind_countdown`、`is_online`、`pending_event` 与 `callback`。注册时，模块把自己的实例地址作为 `owner_id` 传入，这样在发生离线或恢复时，回调就能知道具体是哪一个对象出问题。Sources: [daemon.h](Modules/daemon/daemon.h#L37-L72) [daemon.c](Modules/daemon/daemon.c#L28-L60)

`DaemonReload()` 是“喂狗”接口。每次成功接收数据或完成一次关键动作后，调用该函数就会把当前计数恢复到 `reload_count`，并重置离线提醒倒计时。如果实例之前处于离线状态，重新喂狗时还会把 `pending_event` 置为 `DAEMON_EVENT_ONLINE_RECOVER`。因此守护模块不只判断“是否超时”，还显式区分了**首次离线**与**恢复上线**。Sources: [daemon.c](Modules/daemon/daemon.c#L63-L79)

`DaemonTask()` 在周期上下文中遍历全部守护实例：当 `temp_count > 0` 时递减；当计数减到 0 且之前在线，就把状态切到离线并产生 `DAEMON_EVENT_OFFLINE_ENTER`；如果已经离线且配置了提醒周期，则在倒计时归零时产生 `DAEMON_EVENT_OFFLINE_REMIND`；所有待发事件最后统一通过 `DaemonEmitEvent()` 在任务上下文中调用回调。这个实现避免了在中断或异步接收上下文中直接做重处理。Sources: [daemon.c](Modules/daemon/daemon.c#L20-L27) [daemon.c](Modules/daemon/daemon.c#L92-L137)

守护任务的周期基准被定义为 10ms，头文件里同时提供了 `DAEMON_MS_TO_TICKS(ms)` 宏，因此 `reload_count` 与 `remind_count` 都是以 10ms 为单位的计数值。当前系统中 `StartDAEMONTASK()` 也确实以 `osDelay(10)` 运行，并在每轮先上报 `LED_STATUS_DAEMON` 心跳，再执行 `DaemonTask()`。这使得“守护模块本身是否还活着”也能通过一盏 LED 被看见。Sources: [daemon.h](Modules/daemon/daemon.h#L22-L27) [robot_task.h](APP/robot_task.h#L113-L145)

## LED 与守护任务的协同，不是替代关系，而是上下游关系

LED 与守护模块在当前实现中是**并行协作**而不是互相覆盖。守护模块负责把“持续喂狗/超时/恢复”转成事件；LED 模块负责把“健康状态/心跳超时/活跃闪烁”转成灯态。两者都在 `StartDAEMONTASK()` 中被调度，但作用对象不同：`DaemonTask()` 维护的是所有注册守护实例，`LedStatusRefresh10ms()` 维护的是 8 路板载状态灯的最终显示。Sources: [robot_task.h](APP/robot_task.h#L121-L143) [daemon.c](Modules/daemon/daemon.c#L92-L137) [led.c](Modules/led/led.c#L268-L309)

当前仓库里可以直接看到的 LED 更新项包括：守护任务心跳映射到 `LED_STATUS_DAEMON`，机器人主任务心跳映射到 `LED_STATUS_ROBOT`，底盘相关状态通过 `ChassisAnyMotorOnline()` 和 `ChassisAllMotorsOnline()` 更新 `MOTOR` 与 `CHASSIS`，通信健康通过 `RobotIsConnected()` 更新 `COMM`，IMU 则由接收回调更新 `IMU`。因此 LED 是整个系统健康信息的**统一观察面板**。Sources: [robot_task.h](APP/robot_task.h#L126-L137) [robot_task.h](APP/robot_task.h#L147-L168) [IMU.c](Modules/imu/IMU.c#L119-L135)

## 蜂鸣器在这条链中的实际位置

蜂鸣器模块本身实现了三件事：`BuzzerInit()` 注册 PWM 通道；`BuzzerRegister()` 按告警级别创建一个蜂鸣器实例；`AlarmSetStatus()` 改变实例是 `ALARM_ON` 还是 `ALARM_OFF`；`BuzzerTask()` 在周期轮询中扫描实例列表，按告警级别优先处理并设置 PWM 占空比和频率。由此可见，蜂鸣器是一个**被动执行器**：它不会自己判断离线，也不会自己订阅 IMU 数据，它只根据外部设置好的告警实例状态发声。Sources: [buzzer.c](Modules/alarm/buzzer.c#L44-L93) [buzzer.c](Modules/alarm/buzzer.c#L103-L196) [buzzer.h](Modules/alarm/buzzer.h#L46-L124)

`BuzzerTask()` 被放在 `StartDAEMONTASK()` 中执行，这意味着蜂鸣器与守护扫描、LED 刷新共享同一个 100Hz 时基。这样的安排让“声音提示”和“健康扫描”在调度上是同步的：如果未来有模块在守护回调里切换蜂鸣器实例状态，那么声音输出最多在下一个 10ms 周期就会体现在 PWM 上。这里能确认的是**时序上的并列关系**，而不是当前已有业务已经把它们接起来。Sources: [robot_task.h](APP/robot_task.h#L113-L145) [buzzer.c](Modules/alarm/buzzer.c#L117-L196)

更关键的一点是：在当前仓库检索结果中，没有找到 IMU 模块或守护模块回调直接调用 `BuzzerRegister()`、`AlarmSetStatus()` 的代码。因此，“蜂鸣器与 IMU/守护联动”在当前版本中更多体现为**运行在同一健康管理任务里、具备接入能力**，而不是已经形成了和 LED 一样明确的现成调用链。Sources: [buzzer.md](Modules/alarm/buzzer.md#L5-L20) [robot_task.h](APP/robot_task.h#L113-L145) [master_process.c](Modules/master_machine/master_process.c#L44-L55)

## 一张表看清：四者之间目前已经落地的协作关系

| 协作关系 | 当前是否有直接代码路径 | 证据 |
|---|---|---|
| IMU → LED 健康置位 | 是 | `SaberInit()` 中 `LedStatusSetHealthy(LED_STATUS_IMU, ...)` |
| IMU → LED 心跳/活跃闪烁 | 是 | `Saber_RxCallback()` 中 `LedStatusBeat` 与 `LedStatusMarkActivity` |
| 守护任务 → LED 守护心跳 | 是 | `StartDAEMONTASK()` 中 `LedStatusBeat(LED_STATUS_DAEMON)` |
| 守护任务 → LED 统一刷新 | 是 | `StartDAEMONTASK()` 中调用 `LedStatusRefresh10ms()` |
| 守护模块 → 模块回调事件 | 是 | `DaemonTask()` 中发出 offline/remind/recover 事件 |
| 守护模块 → 蜂鸣器告警 | 仓库中未见直接接线 | 未检索到守护回调调用 `AlarmSetStatus()` |
| IMU → 守护模块 | 仓库中未见直接接线 | IMU 代码未注册 `DaemonInstance` |
| 蜂鸣器 → LED | 否 | 蜂鸣器仅操作 PWM，不写 LED |

Sources: [IMU.c](Modules/imu/IMU.c#L119-L135) [IMU.c](Modules/imu/IMU.c#L247-L263) [robot_task.h](APP/robot_task.h#L113-L145) [daemon.c](Modules/daemon/daemon.c#L92-L137) [buzzer.c](Modules/alarm/buzzer.c#L103-L196)

## 故障灯的特殊语义：它与 IMU/守护并列，但代表更高层的故障锁存

`FAULT` 通道与 IMU、DAEMON 等状态灯不同，它带有一层**致命锁存**语义。`LedStatusInit()` 默认把故障灯置为健康并点亮；如果调用 `LedStatusLatchFatal()`，则会锁存致命故障并立即关闭故障灯，之后刷新过程中也会强制让 `FAULT` 通道保持熄灭。也就是说，故障灯不是普通“活跃/超时”显示，而是承载了更高优先级的系统故障语义。Sources: [led.c](Modules/led/led.c#L190-L204) [led.c](Modules/led/led.c#L302-L325)

调试故障模块中，当任意调试故障场景触发时，会立即执行 `LedStatusSetHealthy(LED_STATUS_FAULT, 0U)`。这表明故障灯虽然和 IMU、守护灯共用同一 LED 状态机，但它所表达的是**异常注入/严重故障状态**，而不是某个单独模块的数据活跃性。Sources: [debug_fault.c](Modules/debug_fault/debug_fault.c#L64-L93)

## 对中级开发者最有用的理解方式

如果你把这套系统当成一条“观测链”来理解，会更容易维护：**IMU 提供事实，守护模块提供判定，LED 提供可视化，蜂鸣器提供可听化**。但在当前仓库里，真正已经完整接通的是“IMU/守护 → LED”这部分；蜂鸣器虽然已经被纳入同一个 100Hz 健康任务，却还没有看到由 IMU 或守护事件直接驱动的现成业务逻辑。Sources: [IMU.c](Modules/imu/IMU.c#L119-L135) [daemon.c](Modules/daemon/daemon.c#L63-L137) [robot_task.h](APP/robot_task.h#L113-L145) [buzzer.c](Modules/alarm/buzzer.c#L117-L196)

因此，阅读本页后，建议把 LED 看作**现有系统的状态事实板**，把守护模块看作**在线状态机**，把蜂鸣器看作**尚待业务接线的统一声音出口**。如果你接下来想继续理解“系统如何做健康监测与故障反馈”，下一页最自然的是 [调试、日志、故障检测与健康状态指示](31-diao-shi-ri-zhi-gu-zhang-jian-ce-yu-jian-kang-zhuang-tai-zhi-shi)；如果你想理解守护对象通常如何落在通信或电机实例上，可回看 [电机控制任务的时序要求与总线负载考量](24-dian-ji-kong-zhi-ren-wu-de-shi-xu-yao-qiu-yu-zong-xian-fu-zai-kao-liang) 与 [视觉通信协议、双 CRC 校验与离线恢复机制](28-shi-jue-tong-xin-xie-yi-shuang-crc-xiao-yan-yu-chi-xian-hui-fu-ji-zhi)。Sources: [robot_task.h](APP/robot_task.h#L113-L145) [master_process.c](Modules/master_machine/master_process.c#L37-L55) [daemon.h](Modules/daemon/daemon.h#L28-L72)