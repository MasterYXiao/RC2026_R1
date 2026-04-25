本页只讨论这一套固件里与**调试输出、结构化日志、离线/故障检测、以及 LED 健康状态指示**直接相关的机制：包括 BSP 日志通道、Daemon 守护超时检测、状态灯刷新逻辑，以及用于验证异常处理路径的调试故障注入模块。不展开机器人控制、底盘算法、通信协议细节本身；它们只在作为“被观测对象”时被引用。Sources: [bsp_log.h](BSP/log/bsp_log.h#L9-L150) [daemon.h](Modules/daemon/daemon.h#L22-L106) [led.h](Modules/led/led.h#L25-L96) [debug_fault.h](Modules/debug_fault/debug_fault.h#L23-L49)

## 一图看清：这套观测与健康链路如何协同

从实现上看，系统把“**文本/结构化日志**”“**超时守护**”“**板载状态灯**”“**故障注入**”分成四条独立但可联动的链路：BSP 在启动最早阶段初始化 RTT 日志；守护任务以 100Hz 周期运行 `DaemonTask()`、`BuzzerTask()` 和 `LedStatusRefresh10ms()`；业务模块在收到数据或完成周期执行时通过 `DaemonReload()`、`LedStatusBeat()`、`LedStatusSetHealthy()` 上报状态；调试故障模块则通过全局场景值主动制造诊断事件或 CPU 异常，以验证整条观测链路是否可靠。Sources: [BSP/bsp_init.c](BSP/bsp_init.c#L14-L18) [APP/robot.c](APP/robot.c#L73-L88) [APP/robot_task.h](APP/robot_task.h#L113-L145) [debug_fault.c](Modules/debug_fault/debug_fault.c#L64-L93)

```mermaid
flowchart TD
    A[BSPInit] --> B[BSPLogInit]
    A --> C[RobotInit]
    C --> D[LedStatusInit]
    C --> E[DebugFaultInit]
    C --> F[OSTaskInit]

    F --> G[Daemon Task 100Hz]
    G --> H[DaemonTask]
    G --> I[BuzzerTask]
    G --> J[LedStatusRefresh10ms]

    K[业务模块收到数据/完成周期任务] --> L[DaemonReload / LedStatusBeat / LedStatusSetHealthy / LedStatusMarkActivity]
    L --> H
    L --> J

    M[DebugFaultTask] --> N[复位诊断通道或注入异常]
    N --> B
    N --> J

    B --> O[RTT boot/diag/runtime/plot 通道]
    H --> P[离线回调]
    P --> Q[通信重启/接收状态复位]
```

Sources: [BSP/bsp_init.c](BSP/bsp_init.c#L14-L18) [APP/robot.c](APP/robot.c#L58-L119) [APP/robot_task.h](APP/robot_task.h#L113-L145) [daemon.c](Modules/daemon/daemon.c#L29-L137) [led.c](Modules/led/led.c#L190-L325) [debug_fault.c](Modules/debug_fault/debug_fault.c#L49-L166)

## 日志体系：RTT 四通道 + 文本宏 + 结构化诊断帧

日志基础设施建立在 **SEGGER RTT** 上，并明确分为四个上行通道：`boot`、`diag`、`runtime`、`plot`。其中 `boot` 用于启动链路日志，`diag` 用于诊断信息，`runtime` 用于一般运行日志，`plot` 用于绘图输出。初始化时分别配置独立缓冲区，且通道模式统一是 `SEGGER_RTT_MODE_NO_BLOCK_TRIM`，这意味着写入不会阻塞当前执行流，但当缓冲区不足时可能发生裁剪丢弃。Sources: [bsp_log.h](BSP/log/bsp_log.h#L9-L16) [bsp_log.c](BSP/log/bsp_log.c#L10-L19) [bsp_log.c](BSP/log/bsp_log.c#L159-L177)

面向日常开发的接口分两层：第一层是 `LOGINFO/LOGWARNING/LOGERROR`、`LOGBOOT*`、`LOGDIAG*` 这类彩色文本宏；第二层是 `BSPLogDiagEvent()`、`BSPLogDiagMeta()`、`BSPLogDiagCounter()` 这类结构化输出接口。前者更适合人工盯串口/RTT 控制台，后者更适合脚本、上位机或 AI 工具按字段解析。若定义了 `DISABLE_LOG_SYSTEM`，这些文本级宏会被编译为空。Sources: [bsp_log.h](BSP/log/bsp_log.h#L107-L146) [bsp_log.md](BSP/log/bsp_log.md#L7-L18) [bsp_log.md](BSP/log/bsp_log.md#L70-L85)

结构化诊断帧的格式在代码中是明确固定的：`@evt` 记录事件，包含 `tick_ms`、`seq`、等级、模块名、事件名和可选 `k=v` 参数；`@meta` 记录元数据；`@cnt` 记录计数器。实现细节上，模块名、事件名和键值字符串都会先经过 `BSPLogSanitizeToken()` 清洗，把逗号和换行替换为下划线，避免破坏 CSV 风格协议。Sources: [bsp_log.c](BSP/log/bsp_log.c#L45-L80) [bsp_log.c](BSP/log/bsp_log.c#L505-L599) [bsp_log.md](BSP/log/bsp_log.md#L70-L85)

绘图通道并不是始终开启的。`BSPLogPlotF32()` 只有在 `g_bsp_log_plot_enabled` 被置位时才会真正输出 `@plot2` 帧；否则直接返回，不占用正常日志链路。初始化时，日志模块还把 `g_bsp_log_plot_enabled`、`BSPLogPlotSetEnabled`、`BSPLogPlotIsEnabled`、`BSPLogPlotF32` 这些符号地址暴露出去，供宿主侧工具控制绘图开关。Sources: [bsp_log.c](BSP/log/bsp_log.c#L168-L177) [bsp_log.c](BSP/log/bsp_log.c#L363-L414) [bsp_log.md](BSP/log/bsp_log.md#L26-L69)

日志模块还内建了**通道统计**：每次写 RTT 时都会累加 `write_count`；若实际写入字节数少于期望值，则 `drop_count` 加一；同时每个通道维护独立 `seq` 序号。外部可通过 `BSPLogGetChannelStats()` 读取这些值；也可通过 `BSPLogResetChannel()` 直接把某个 RTT 通道的读写偏移对齐，并清零计数器与序号。Sources: [bsp_log.c](BSP/log/bsp_log.c#L20-L35) [bsp_log.c](BSP/log/bsp_log.c#L82-L116) [bsp_log.c](BSP/log/bsp_log.c#L140-L157) [bsp_log.c](BSP/log/bsp_log.c#L622-L661)

### 日志接口分工总表

| 类别 | 主要接口 | 典型用途 | 输出目标 |
|---|---|---|---|
| 启动日志 | `LOGBOOTINFO/WARNING/ERROR` | 上电初始化、任务启动、致命初始化失败 | RTT `boot` 通道 |
| 运行日志 | `LOGINFO/WARNING/ERROR` | 普通运行信息、周期超时告警 | RTT `runtime` 通道 |
| 诊断文本 | `LOGDIAGINFO/WARNING/ERROR` | 面向人工阅读的诊断提示 | RTT `diag` 通道 |
| 结构化诊断 | `BSPLogDiagEvent/Meta/Counter` | 脚本解析、统计汇总、事件追踪 | RTT `diag` 通道 |
| 绘图 | `BSPLogPlotF32` | 实时波形观察 | RTT `plot` 通道 |
| 通道运维 | `BSPLogGetChannelStats` / `BSPLogResetChannel` | 查看丢帧、清空诊断通道 | 内部状态管理 |

Sources: [bsp_log.h](BSP/log/bsp_log.h#L69-L149) [bsp_log.c](BSP/log/bsp_log.c#L363-L414) [bsp_log.c](BSP/log/bsp_log.c#L505-L661)

## 故障检测：Daemon 的核心不是“报警”，而是“有超时语义的在线性判断”

`daemon` 模块的核心数据结构是 `DaemonInstance`。每个实例有一个 `reload_count`、一个当前倒计时 `temp_count`、一个 `callback`、一个 `owner_id`，以及用于提醒逻辑和在线状态的若干字段。其事件模型也不是单一“离线”状态，而是分为 `DAEMON_EVENT_OFFLINE_ENTER`、`DAEMON_EVENT_OFFLINE_REMIND`、`DAEMON_EVENT_ONLINE_RECOVER` 三种可观测转移。Sources: [daemon.h](Modules/daemon/daemon.h#L22-L72)

使用方式是标准的“注册—喂狗—周期递减—超时回调”。模块初始化时调用 `DaemonRegister()` 建立实例；每次成功接收数据或完成一次能证明模块在线的动作时调用 `DaemonReload()`；系统中的 `DaemonTask()` 以固定 10ms 周期运行，递减所有实例倒计时。当计数减到 0 时，实例从在线变为离线并挂起 `OFFLINE_ENTER`；离线后若配置了提醒周期，还会周期性触发 `OFFLINE_REMIND`；而在离线状态再次喂狗时，会切换回在线并挂起 `ONLINE_RECOVER`。Sources: [daemon.h](Modules/daemon/daemon.h#L23-L26) [daemon.c](Modules/daemon/daemon.c#L29-L79) [daemon.c](Modules/daemon/daemon.c#L92-L137)

一个值得注意的实现细节是：回调不是在 `DaemonReload()` 里立即触发，而是通过 `pending_event` 延迟到 `DaemonTask()` 的统一上下文中发出。这种做法避免了“在中断或任意业务上下文直接执行恢复动作”的混乱局面，使离线恢复逻辑集中发生在守护任务线程里。Sources: [daemon.c](Modules/daemon/daemon.c#L20-L27) [daemon.c](Modules/daemon/daemon.c#L71-L79) [daemon.c](Modules/daemon/daemon.c#L130-L135)

当前仓库里可以直接验证到两类典型用法。第一类是**通信在线检测**：视觉模块在解包成功后 `DaemonReload(vision_daemon_instance)`，若长时间收不到数据，离线回调会重新初始化串口服务并打印告警。第二类是 **CAN 通信在线检测**：`can_comm` 在完整接收一帧并校验通过后 `DaemonReload(ins->comm_daemon)`，离线回调会重置接收状态机并打出 `[can_comm] ... lost` 日志。Sources: [master_process.c](Modules/master_machine/master_process.c#L44-L55) [master_process.c](Modules/master_machine/master_process.c#L68-L90) [can_comm.c](Modules/can_comm/can_comm.c#L128-L146) [can_comm.c](Modules/can_comm/can_comm.c#L238-L308)

### Daemon 事件语义对照表

| 事件 | 触发条件 | 典型动作 |
|---|---|---|
| `DAEMON_EVENT_OFFLINE_ENTER` | 在线实例倒计时减为 0 | 复位接收状态、重启通信、打印离线告警 |
| `DAEMON_EVENT_OFFLINE_REMIND` | 已离线且提醒倒计时归零 | 周期性提示仍未恢复 |
| `DAEMON_EVENT_ONLINE_RECOVER` | 离线实例再次被 `DaemonReload()` | 记录恢复事件或清理离线状态 |
| `DAEMON_EVENT_NONE` | 无事件 | 不触发回调 |

Sources: [daemon.h](Modules/daemon/daemon.h#L28-L37) [daemon.c](Modules/daemon/daemon.c#L71-L79) [daemon.c](Modules/daemon/daemon.c#L107-L127)

## 健康状态指示：LED 不是简单开关，而是一个 10ms 刷新的状态机

板载健康指示由 `led` 模块统一管理，定义了 8 个状态通道：`BOOT`、`MOTOR`、`DAEMON`、`ROBOT`、`CHASSIS`、`COMM`、`IMU`、`FAULT`。每个通道都绑定到一个具体 GPIO，并可分别配置“是否启用心跳超时”“是否支持活跃闪烁”“超时阈值”等属性。Sources: [led.h](Modules/led/led.h#L25-L36) [led.c](Modules/led/led.c#L22-L29) [led.c](Modules/led/led.c#L38-L99)

它的工作模型分三层。第一层是 `LedStatusBeat()`：表示某个周期任务或数据流刚刚活跃过，会把 `healthy` 置 1 并更新 `last_beat_tick`。第二层是 `LedStatusSetHealthy()`：直接把某个通道设为健康或异常。第三层是 `LedStatusMarkActivity()`：给支持闪烁的通道增加一个短时间活动窗口。在 10ms 刷新函数 `LedStatusRefresh10ms()` 中，系统会综合这三类状态，最终计算每个灯当前该亮还是该灭。Sources: [led.c](Modules/led/led.c#L207-L260) [led.c](Modules/led/led.c#L262-L309)

对启用心跳检测的通道，如果当前是健康态，但距离最近一次 `Beat` 已超过该通道的 `beat_timeout_ms`，刷新时会自动把它降为不健康。这使 LED 不需要业务代码显式“关灯”，只需要业务代码稳定地上报心跳即可。当前代码中，`MOTOR`、`DAEMON`、`ROBOT`、`CHASSIS`、`IMU` 都启用了心跳超时，而 `COMM` 与 `FAULT` 没有启用这一机制。Sources: [led.c](Modules/led/led.c#L50-L99) [led.c](Modules/led/led.c#L280-L307)

`COMM` 和 `IMU` 两个通道还支持**活动闪烁**。当通道本身处于健康态且存在活动窗口时，LED 并不是常亮，而是按 250ms 半周期闪烁。仓库中可直接看到：IMU 串口接收回调在成功解码后同时调用 `LedStatusBeat(LED_STATUS_IMU)` 和 `LedStatusMarkActivity(LED_STATUS_IMU, 200U)`；机器人通信任务则在确实取到通信事件、且连接状态正常、且未溢出时，对 `LED_STATUS_COMM` 增加 `250ms` 活动窗口。Sources: [led.c](Modules/led/led.c#L153-L162) [led.c](Modules/led/led.c#L293-L300) [IMU.c](Modules/imu/IMU.c#L119-L135) [APP/robot_task.h](APP/robot_task.h#L182-L206)

最容易误读的是 `FAULT` 灯语义。`LedStatusInit()` 在上电时会先关闭全部状态灯，然后**单独把 `FAULT` 通道设为健康并点亮**；而一旦发生调试故障注入或调用 `LedStatusLatchFatal()`，`FAULT` 灯会被立即熄灭，并且致命锁存后即使后续刷新也不会再点亮。因此，这个实现里的 `FAULT` 更接近“**系统尚未报告致命故障**”指示，而不是常见的“有故障就亮红灯”。Sources: [led.c](Modules/led/led.c#L190-L204) [led.c](Modules/led/led.c#L302-L325) [debug_fault.c](Modules/debug_fault/debug_fault.c#L83-L90)

### LED 通道职责表

| 通道 | 更新方式 | 自动超时 | 活动闪烁 | 代码中可验证的驱动来源 |
|---|---|---|---|---|
| `BOOT` | `LedStatusSetHealthy()` | 否 | 否 | 启动完成后置健康 |
| `MOTOR` | `LedStatusSetHealthy()` | 是 | 否 | 守护任务根据 `ChassisAnyMotorOnline()` 更新 |
| `DAEMON` | `LedStatusBeat()` | 是 | 否 | 守护任务自身每轮上报 |
| `ROBOT` | `LedStatusBeat()` | 是 | 否 | 机器人核心任务每轮上报 |
| `CHASSIS` | `LedStatusSetHealthy()` | 是 | 否 | 守护任务根据 `ChassisAllMotorsOnline()` 更新 |
| `COMM` | `LedStatusSetHealthy()` + `MarkActivity()` | 否 | 是 | 守护任务按连接状态设置；通信事件时闪烁 |
| `IMU` | `LedStatusBeat()` + `MarkActivity()` | 是 | 是 | IMU 接收成功时上报 |
| `FAULT` | `LedStatusSetHealthy()` / `LatchFatal()` | 否 | 否 | 启动默认点亮，故障时熄灭 |

Sources: [APP/robot.c](APP/robot.c#L111-L112) [APP/robot_task.h](APP/robot_task.h#L121-L145) [APP/robot_task.h](APP/robot_task.h#L202-L206) [IMU.c](Modules/imu/IMU.c#L119-L135) [led.c](Modules/led/led.c#L42-L99) [led.c](Modules/led/led.c#L190-L325)

## 调试故障注入：它不是通用容错框架，而是“可重复触发的验证开关”

`debug_fault` 模块通过全局变量 `g_debug_fault_scenario` 暴露一个**调试注入入口**。该模块默认由 `RSCF_ENABLE_DEBUG_FAULT_CAMPAIGN` 控制开启；机器人初始化时调用 `DebugFaultInit()` 清零场景、清理内部状态，并输出一条 boot 日志说明故障注入符号已就绪。机器人核心任务循环中持续调用 `DebugFaultTask()` 轮询该场景值。Sources: [debug_fault.h](Modules/debug_fault/debug_fault.h#L23-L32) [APP/robot.c](APP/robot.c#L87-L88) [APP/robot.c](APP/robot.c#L121-L135) [debug_fault.c](Modules/debug_fault/debug_fault.c#L49-L56)

实现中定义了 4 个已知场景：`1` 为 IMU 通信故障注入，`2` 为 Flash 参数故障注入，`3` 为通过非法地址写入触发 HardFault，`4` 为通过未定义指令触发 UsageFault 或升级后的 HardFault。触发逻辑是**一次性消费**：任务读到非 0 场景后，会记录本次场景、把全局值清回 0，并避免同一场景在保持不变时重复触发。Sources: [debug_fault.c](Modules/debug_fault/debug_fault.c#L24-L40) [debug_fault.c](Modules/debug_fault/debug_fault.c#L64-L93)

所有场景在执行前都会先把 `LED_STATUS_FAULT` 置为不健康；而场景 `1` 和 `2` 还会额外调用 `BSPLogResetChannel(BSP_LOG_CHANNEL_DIAG)` 清空诊断通道和统计计数，再写入新的诊断日志。这样做的直接效果是：在人工调试这类可恢复故障时，RTT `diag` 通道更容易只保留本次注入后的新事件。Sources: [debug_fault.c](Modules/debug_fault/debug_fault.c#L83-L92) [bsp_log.c](BSP/log/bsp_log.c#L647-L661)

从当前代码可验证到两类注入结果。对于场景 `1/2`，模块只会输出 `LOGDIAGWARNING` 或 `LOGDIAGERROR` 文本，属于**软性诊断事件**。对于场景 `3/4`，模块会先打印一条诊断日志，然后进入硬故障触发代码：场景 `3` 对地址 `0x00000001` 写入，场景 `4` 执行 `UDF` 或 `__builtin_trap()`。这两类都不会返回。Sources: [debug_fault.c](Modules/debug_fault/debug_fault.c#L102-L127) [debug_fault.c](Modules/debug_fault/debug_fault.c#L136-L165)

### 调试故障场景表

| 场景值 | 名称 | 动作类型 | 可恢复性 |
|---|---|---|---|
| `0` | `NONE` | 不做任何动作 | 是 |
| `1` | `IMU_COMM_FAULT` | 清空 `diag` 通道并输出 warning 诊断日志 | 是 |
| `2` | `FLASH_PARAM_FAULT` | 清空 `diag` 通道并输出 error 诊断日志 | 是 |
| `3` | `HARDFAULT_BAD_PTR` | 非法地址写入触发硬故障 | 否 |
| `4` | `USAGEFAULT_UDF` | 执行未定义指令触发异常 | 否 |

Sources: [debug_fault.c](Modules/debug_fault/debug_fault.c#L24-L29) [debug_fault.c](Modules/debug_fault/debug_fault.c#L83-L127) [debug_fault.c](Modules/debug_fault/debug_fault.c#L136-L165)

## 任务侧落点：系统如何把这些观测点真正串起来

在启动阶段，`BSPInit()` 先做 `DWT_Init()` 和 `BSPLogInit()`；随后 `RobotInit()` 初始化 LED 状态灯、IMU、信号量、调试故障模块，再创建任务，并在所有启动路径完成后把 `BOOT` 灯置为健康。这说明日志系统是最早可用的调试设施之一，而 LED 是在 BSP 完成后、业务初始化前建立的。Sources: [BSP/bsp_init.c](BSP/bsp_init.c#L14-L18) [APP/robot.c](APP/robot.c#L58-L119)

守护任务 `StartDAEMONTASK()` 是这套健康系统的刷新中枢。它先初始化蜂鸣器，然后每 10ms 依次上报 `DAEMON` 心跳、执行 `DaemonTask()`、根据底盘与通信真实状态更新 `MOTOR/CHASSIS/COMM` 三个通道、执行 `BuzzerTask()`，最后统一 `LedStatusRefresh10ms()`。也就是说，**状态灯最终显示并不是谁先写谁生效，而是由这个 100Hz 任务统一“出图”**。Sources: [APP/robot_task.h](APP/robot_task.h#L113-L145)

机器人核心任务 `StartROBOTTASK()` 每轮上报 `ROBOT` 心跳，然后调用 `RobotTask()`；而 `RobotTask()` 当前能直接看到的调试相关逻辑就是 `DebugFaultTask()`。因此，故障注入并不在中断或宿主命令处理线程里直接执行，而是被放在机器人核心任务节拍中消费。Sources: [APP/robot_task.h](APP/robot_task.h#L147-L168) [APP/robot.c](APP/robot.c#L121-L135)

通信任务 `StartRobotCommTask()` 则补上了“有数据活动”的可视化部分：当信号量表明确有一批数据到达、且机器人连接正常且未发生 RX 溢出时，它给 `COMM` 灯添加一个 250ms 的活动窗口。与之对应，USB 传输层在环形缓冲区溢出时会立刻把 `COMM` 通道置为不健康。这样，`COMM` 灯同时表达了“链路是否健康”和“最近是否有通信活动”两层信息。Sources: [APP/robot_task.h](APP/robot_task.h#L182-L206) [transport_usb.c](Modules/comm_manager/transports/transport_usb.c#L182-L220)

关于蜂鸣器，当前代码只能验证到两点：其一，`BuzzerTask()` 被和 `DaemonTask()` 放在同一个 100Hz 任务里；其二，`buzzer` 模块提供 `AlarmSetStatus()` 用于设置告警实例开关。但在本次检查的代码范围内，**没有看到 daemon 事件、LED 故障状态或 debug_fault 场景直接调用 `AlarmSetStatus()` 的链路**，因此本页不把蜂鸣器描述为已实现的“统一故障声学告警中心”。Sources: [APP/robot_task.h](APP/robot_task.h#L113-L145) [buzzer.h](Modules/alarm/buzzer.h#L116-L125) [buzzer.c](Modules/alarm/buzzer.c#L69-L117)

## 面向开发者的排障阅读法：先看灯，再看守护，再看日志

当你面对“模块像是掉线了”的问题时，代码提供的最短观测路径通常是：先看板载 LED 的哪个通道不健康；再确认该模块是否通过 `DaemonReload()` 或 `LedStatusBeat()` 持续上报；最后进入 RTT 日志区分是普通运行告警、结构化诊断事件，还是仅仅发生了绘图关闭/日志裁剪。这个顺序符合实现中的职责分层：LED 负责**一眼判断**，Daemon 负责**在线性语义**，RTT 日志负责**证据细化**。Sources: [led.c](Modules/led/led.c#L262-L325) [daemon.c](Modules/daemon/daemon.c#L92-L137) [bsp_log.c](BSP/log/bsp_log.c#L82-L116) [bsp_log.c](BSP/log/bsp_log.c#L505-L661)

### 常见现象与代码级定位点

| 现象 | 第一观察点 | 第二观察点 | 代码级原因入口 |
|---|---|---|---|
| `COMM` 灯灭 | `RobotIsConnected()` 结果、USB 是否溢出 | 是否还有活动闪烁窗口 | `StartDAEMONTASK()`、`StartRobotCommTask()`、`BSP_USB_RxCpltCallback()` |
| `IMU` 灯不稳定 | 是否持续收到合法 `Ax...m` 帧 | 是否调用 `LedStatusBeat()` | `Saber_RxCallback()` |
| 视觉/CAN 模块偶发离线 | `DaemonReload()` 是否在成功收包后执行 | 离线回调是否在重置通信状态 | `master_process.c`、`can_comm.c` |
| `FAULT` 灯突然灭 | 是否触发 `DebugFaultTask()` 或 `LedStatusLatchFatal()` | 是否发生硬故障注入 | `debug_fault.c`、`led.c` |
| RTT 诊断信息缺失 | `drop_count` 是否增加 | 是否主动调用过 `BSPLogResetChannel()` | `bsp_log.c` |

Sources: [APP/robot_task.h](APP/robot_task.h#L121-L145) [APP/robot_task.h](APP/robot_task.h#L182-L206) [IMU.c](Modules/imu/IMU.c#L119-L135) [master_process.c](Modules/master_machine/master_process.c#L44-L90) [can_comm.c](Modules/can_comm/can_comm.c#L128-L146) [transport_usb.c](Modules/comm_manager/transports/transport_usb.c#L182-L220) [debug_fault.c](Modules/debug_fault/debug_fault.c#L64-L127) [bsp_log.c](BSP/log/bsp_log.c#L622-L661)

## 你接下来最适合读什么

如果你想继续追“守护任务为什么是 100Hz、其他任务又如何配合它”，下一页应读 [FreeRTOS 任务创建与推荐运行频率](7-freertos-ren-wu-chuang-jian-yu-tui-jian-yun-xing-pin-lu)；如果你想进一步理解健康判断依赖的模块协作关系，应读 [IMU、LED、蜂鸣器与守护模块的协作方式](25-imu-led-feng-ming-qi-yu-shou-hu-mo-kuai-de-xie-zuo-fang-shi)；如果你要继续看通信异常如何恢复，建议转到 [视觉通信协议、双 CRC 校验与离线恢复机制](28-shi-jue-tong-xin-xie-yi-shuang-crc-xiao-yan-yu-chi-xian-hui-fu-ji-zhi) 和 [PC/上位机通信链路的最小联调](10-pc-shang-wei-ji-tong-xin-lian-lu-de-zui-xiao-lian-diao)。Sources: [APP/robot_task.h](APP/robot_task.h#L113-L145) [IMU.c](Modules/imu/IMU.c#L119-L135) [can_comm.c](Modules/can_comm/can_comm.c#L188-L248) [master_process.c](Modules/master_machine/master_process.c#L37-L55)