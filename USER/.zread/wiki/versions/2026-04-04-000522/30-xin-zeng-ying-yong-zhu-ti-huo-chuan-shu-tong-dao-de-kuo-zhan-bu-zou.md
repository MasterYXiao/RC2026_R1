本页位于“扩展与维护”中的 **[新增应用、主题或传输通道的扩展步骤](30-xin-zeng-ying-yong-zhu-ti-huo-chuan-shu-tong-dao-de-kuo-zhan-bu-zou)**，只回答三个高频扩展动作：**如何把一个新应用纳入整机初始化与运行链路、如何新增一个应用间共享主题、如何在通信管理器中新增一个传输通道**。这里不展开底盘控制、消息中心原理或通信协议设计细节；如果你需要先理解这些机制，再回到本页操作，建议分别阅读 [如何接入新的应用并纳入机器人主循环](8-ru-he-jie-ru-xin-de-ying-yong-bing-na-ru-ji-qi-ren-zhu-xun-huan)、[消息中心的主题注册、订阅与消息投递机制](16-xiao-xi-zhong-xin-de-zhu-ti-zhu-ce-ding-yue-yu-xiao-xi-tou-di-ji-zhi)、[通信管理器的协议层与传输层解耦设计](26-tong-xin-guan-li-qi-de-xie-yi-ceng-yu-chuan-shu-ceng-jie-ou-she-ji)。  
Sources: [robot.c](APP/robot.c#L58-L119), [application.md](APP/application.md#L9-L16), [APP层应用编写指引.md](APP/APP层应用编写指引.md#L5-L16)

## 先看清三类扩展分别落在哪一层

这套仓库把三类扩展放在不同位置：**新增应用**主要发生在 `APP/`，通过 `RobotInit()`、`RobotTask()` 和 `OSTaskInit()` 接入运行链；**新增主题**发生在 `Modules/message_center/` 提供的 `PubRegister`、`SubRegister`、`PubPushMessage`、`SubGetMessage` 之上；**新增传输通道**发生在 `Modules/comm_manager/transports/`，并通过 `Transport_interface_t` 挂到 `Comm_Init()` 所使用的全局传输对象上。  
Sources: [robot.c](APP/robot.c#L58-L119), [robot_task.h](APP/robot_task.h#L219-L273), [message_center.h](Modules/message_center/message_center.h#L50-L83), [transport_interface.h](Modules/comm_manager/transports/transport_interface.h#L64-L75), [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L50-L69)

```text
扩展相关目录
.
├── APP
│   ├── robot.c
│   ├── robot_task.h
│   ├── robot_interface.c
│   ├── data_def.h
│   └── <your_app>/
├── Modules
│   ├── message_center
│   │   ├── message_center.h
│   │   └── message_center.c
│   └── comm_manager
│       ├── core
│       │   ├── comm_manager.c
│       │   └── protocol.h
│       └── transports
│           ├── transport_interface.h
│           ├── transport_uart.c
│           ├── transport_can.c
│           └── transport_usb.c
```

这个分布意味着扩展时应遵守一个简单原则：**应用扩展改 APP 编排，主题扩展改应用中的注册/订阅点，链路扩展改 transport 实现，不要把三者混写成一个大模块**。APP 层文档也明确要求应用之间保持并行关系，通过 `message_center` 交换消息，而不是直接互相包含或依赖全局变量。  
Sources: [APP层应用编写指引.md](APP/APP层应用编写指引.md#L5-L16), [application.md](APP/application.md#L25-L33)

## 扩展总流程图

下面这张图不是实现原理图，而是你实际做扩展时的操作顺序图。先决定你新增的是“应用”“主题”还是“传输通道”，然后进入对应链路；其中应用和主题通常只影响 APP 内部，而传输通道会影响 `robot_interface -> comm_manager -> transport` 这一整条上下位机链路。  
Sources: [robot_interface.c](APP/robot_interface.c#L46-L60), [message_center.h](Modules/message_center/message_center.h#L57-L83), [comm_manager.h](Modules/comm_manager/core/comm_manager.h#L25-L38)

```mermaid
flowchart TD
    A[确定扩展目标] --> B{扩展类型}
    B --> C[新增应用]
    B --> D[新增主题]
    B --> E[新增传输通道]

    C --> C1[实现 AppInit / AppTask]
    C1 --> C2[在 robot.c 中加入初始化与调度入口]
    C2 --> C3[必要时在 robot_task.h 新增独立任务]
    C3 --> C4[通过 message_center 接入其他应用]

    D --> D1[定义共享数据结构]
    D1 --> D2[发布端 PubRegister]
    D2 --> D3[订阅端 SubRegister]
    D3 --> D4[运行时 PubPushMessage / SubGetMessage]

    E --> E1[实现 Transport_interface_t 六个函数槽]
    E1 --> E2[提供全局 transport 实例]
    E2 --> E3[在 Comm_Init 处显式传入或加入默认选择]
    E3 --> E4[由 RobotInterfaceProcess 周期调用 Comm_Process]
```

Sources: [robot.c](APP/robot.c#L58-L119), [robot_task.h](APP/robot_task.h#L171-L243), [message_center.h](Modules/message_center/message_center.h#L57-L83), [transport_interface.h](Modules/comm_manager/transports/transport_interface.h#L67-L75), [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L50-L69)

## 一、新增应用：接入的是“初始化 + 调度”，不是“互相包含”

现有机器人入口 `RobotInit()` 会在 BSP、LED、IMU、信号量和故障检测之后，按板级条件编译初始化应用模块；随后 `OSTaskInit()` 创建持续运行任务；运行阶段 `StartROBOTTASK()` 周期调用 `RobotTask()`，而 `StartRobotCommTask()` 周期调用 `RobotInterfaceProcess()`。这说明一个新应用要么被挂进 `RobotInit()/RobotTask()` 的主循环式调度，要么被挂进 `OSTaskInit()` 的独立任务式调度。  
Sources: [robot.c](APP/robot.c#L58-L119), [robot_task.h](APP/robot_task.h#L147-L168), [robot_task.h](APP/robot_task.h#L171-L243)

APP 层文档对新增应用的边界约束很明确：应用之间必须是**并行工作**的，不能通过包含关系形成树状控制，也不建议通过全局变量传递消息；共享数据应通过 `message_center` 完成。双板或多板场景下，还需要在条件编译宏中补上对应板型支持，并在 `robot.c` 增加初始化和任务调用入口。  
Sources: [APP层应用编写指引.md](APP/APP层应用编写指引.md#L5-L16), [APP层应用编写指引.md](APP/APP层应用编写指引.md#L63-L67)

### 1.1 新增应用的最小接入步骤

第一步，在 `APP/` 下创建你的应用目录与头/源文件，实现至少两个入口：一个用于初始化，一个用于周期运行。现有代码虽然没有统一的接口命名约束，但 `robot.c` 已经按“初始化函数 + 任务函数”的模式组织应用，因此遵循这一对入口最容易接入。  
Sources: [robot.c](APP/robot.c#L89-L99), [robot.h](APP/robot.h#L6-L16)

第二步，在 `robot.c` 中把你的应用纳入启动链。若该应用属于某块板子或某种机器人形态，应像底盘一样放到条件编译块中；否则它不会进入整机初始化路径。当前 `RobotInit()` 已经展示了这种接入方式：根据 `ONE_BOARD`、`CHASSIS_BOARD`、`GIMBAL_BOARD` 宏裁剪初始化内容。  
Sources: [robot.c](APP/robot.c#L26-L34), [robot.c](APP/robot.c#L89-L99), [application.md](APP/application.md#L18-L23)

第三步，在 `RobotTask()` 或 `OSTaskInit()` 中决定它的运行方式。如果你的应用逻辑轻量、适合跟随机器人核心频率运行，就像现有 `DebugFaultTask()` 一样挂在 `RobotTask()`；如果它有独立实时性要求，则像底盘里程计任务、通信任务那样在 `robot_task.h` 中创建独立线程。  
Sources: [robot.c](APP/robot.c#L121-L135), [robot_task.h](APP/robot_task.h#L62-L88), [robot_task.h](APP/robot_task.h#L171-L243)

第四步，不要直接把其他应用头文件塞进新应用里做双向调用。APP 层说明已经明确要求应用之间通过 `message_center` 共享控制量和反馈量；因此新应用接入后，下一步通常不是“调用别人的函数”，而是“新增发布主题或订阅已有主题”。  
Sources: [application.md](APP/application.md#L27-L33), [APP层应用编写指引.md](APP/APP层应用编写指引.md#L7-L16)

### 1.2 新增应用的接入前后对比

下面的对比不是模板代码，而是**当前仓库真实接入点的抽象对照**。你真正需要改动的关键文件只有两类：`robot.c` 负责把应用放入整机生命周期，`robot_task.h` 负责把它放入线程调度体系。  
Sources: [robot.c](APP/robot.c#L58-L119), [robot_task.h](APP/robot_task.h#L219-L273)

| 场景 | 接入前 | 接入后 |
|---|---|---|
| 初始化 | `RobotInit()` 只调用现有应用初始化 | 在条件编译块中增加 `YourAppInit()` |
| 主循环调度 | `RobotTask()` 只执行已有应用任务 | 增加 `YourAppTask()` |
| 独立线程 | `OSTaskInit()` 没有该任务 | 新增 `osThreadNew(StartYourAppTask, ...)` |
| 应用通信 | 直接调用其他应用风险高 | 通过 `PubRegister/SubRegister` 解耦 |

Sources: [robot.c](APP/robot.c#L58-L119), [robot_task.h](APP/robot_task.h#L219-L273), [message_center.h](Modules/message_center/message_center.h#L57-L83)

| 文件 | 你要做的事 | 是否必改 |
|---|---|---|
| `APP/robot.c` | 接入初始化和主循环 | 是 |
| `APP/robot_task.h` | 新增独立任务时创建线程 | 按需 |
| `APP/robot_def.h` | 新增板型/机器人条件编译宏 | 按需 |
| `APP/data_def.h` | 若要新增跨链路通信数据结构则定义 | 按需 |
| `Modules/message_center/*` | 一般不改模块本身，只调用 API | 否 |

Sources: [robot.c](APP/robot.c#L58-L119), [APP层应用编写指引.md](APP/APP层应用编写指引.md#L17-L35), [message_center.h](Modules/message_center/message_center.h#L57-L83)

### 1.3 新增应用的流程图

```mermaid
flowchart TD
    A[创建新应用目录与源文件] --> B[实现初始化入口]
    B --> C[实现周期运行入口]
    C --> D[在 robot.c 的 RobotInit 中接入]
    D --> E{需要独立实时性?}
    E -- 否 --> F[在 RobotTask 中调用]
    E -- 是 --> G[在 robot_task.h 新建线程]
    F --> H[通过 message_center 与其他应用交互]
    G --> H
```

Sources: [robot.c](APP/robot.c#L58-L119), [robot.c](APP/robot.c#L121-L135), [robot_task.h](APP/robot_task.h#L219-L273), [APP层应用编写指引.md](APP/APP层应用编写指引.md#L7-L16)

## 二、新增主题：本质是新增“话题名 + 数据长度 + 发布/订阅点”

`message_center` 的接口非常薄：`PubRegister(name, data_len)` 注册发布者，`SubRegister(name, data_len)` 注册订阅者，运行时通过 `PubPushMessage()` 推送消息，通过 `SubGetMessage()` 读取消息。这里没有额外的 topic 描述文件，也没有中心化配置表，因此**新增主题不是去改 message_center 模块本身，而是在应用里选择一个新的话题字符串并保证数据长度一致**。  
Sources: [message_center.h](Modules/message_center/message_center.h#L50-L83), [message_center.c](Modules/message_center/message_center.c#L32-L81), [message_center.c](Modules/message_center/message_center.c#L83-L117)

`message_center` 在内部用发布者链表管理话题，用订阅者链表管理同一话题的所有订阅者；如果相同话题被重复注册，会检查 `data_len` 是否一致，不一致会直接进入错误死循环。因此新增主题时最重要的约束不是命名风格，而是**同一 topic_name 在所有发布者/订阅者之间必须使用相同的数据结构长度**。  
Sources: [message_center.h](Modules/message_center/message_center.h#L17-L18), [message_center.c](Modules/message_center/message_center.c#L12-L30), [message_center.c](Modules/message_center/message_center.c#L32-L43), [message_center.c](Modules/message_center/message_center.c#L55-L62)

### 2.1 新增主题的最小步骤

第一步，先定义共享数据结构。APP 层指南明确指出，应用间通信数据应定义在公共头文件中，并用 `#pragma pack(1)` 取消字节对齐；如果你新增的主题同时还要走上下位机通信，`APP/data_def.h` 也是现成的放置位置。  
Sources: [APP层应用编写指引.md](APP/APP层应用编写指引.md#L17-L35), [data_def.h](APP/data_def.h#L43-L45), [data_def.h](APP/data_def.h#L112-L123)

第二步，在发布端初始化时调用 `PubRegister("your_topic", sizeof(your_struct))` 获取 `Publisher_t*`，并在运行过程中调用 `PubPushMessage()` 发布最新数据。由于队列深度固定为 `QUEUE_SIZE 1`，后续发布会覆盖旧消息，所以主题更适合传播“最新状态”，而不是积压大量历史数据。  
Sources: [message_center.h](Modules/message_center/message_center.h#L19-L20), [message_center.h](Modules/message_center/message_center.h#L65-L83), [message_center.c](Modules/message_center/message_center.c#L96-L117)

第三步，在订阅端初始化时调用 `SubRegister("your_topic", sizeof(your_struct))`，运行时通过 `SubGetMessage()` 拉取消息；如果返回值为 `0`，表示当前没有新消息。现有实现是单元素 FIFO，读走后 `temp_size--`，因此不要假设它具备多帧缓存能力。  
Sources: [message_center.h](Modules/message_center/message_center.h#L57-L74), [message_center.c](Modules/message_center/message_center.c#L55-L81), [message_center.c](Modules/message_center/message_center.c#L83-L94)

第四步，控制好 topic 名称。`MAX_TOPIC_NAME_LEN` 为 32，超过长度检查会报错并停机；因此主题名应短而稳定，不要把运行时拼接字符串当成话题标识。  
Sources: [message_center.h](Modules/message_center/message_center.h#L17-L18), [message_center.c](Modules/message_center/message_center.c#L12-L20)

### 2.2 新增主题的发布/订阅时序

```mermaid
sequenceDiagram
    participant P as 发布应用
    participant M as message_center
    participant S as 订阅应用

    P->>M: PubRegister("topic", sizeof(data))
    S->>M: SubRegister("topic", sizeof(data))
    loop 运行期
        P->>M: PubPushMessage(pub, &data)
        S->>M: SubGetMessage(sub, &recv)
        M-->>S: 0 或 1
    end
```

Sources: [message_center.h](Modules/message_center/message_center.h#L57-L83), [message_center.c](Modules/message_center/message_center.c#L55-L81), [message_center.c](Modules/message_center/message_center.c#L83-L117)

### 2.3 新增主题时最该检查的三件事

| 检查项 | 现有约束 | 违反后果 |
|---|---|---|
| 话题名长度 | `MAX_TOPIC_NAME_LEN = 32` | `CheckName()` 报错并停机 |
| 数据长度一致性 | 同一 topic 的 `data_len` 必须相同 | `CheckLen()` 报错并停机 |
| 缓存深度 | `QUEUE_SIZE = 1` | 新消息覆盖旧消息，不保留历史 |

Sources: [message_center.h](Modules/message_center/message_center.h#L17-L20), [message_center.c](Modules/message_center/message_center.c#L12-L30), [message_center.c](Modules/message_center/message_center.c#L103-L112)

### 2.4 新增主题的前后对比

| 项目 | 扩展前 | 扩展后 |
|---|---|---|
| 共享数据 | 只有本应用内部变量 | 抽为公共结构体 |
| 发布端 | 无 `Publisher_t*` | 初始化时 `PubRegister` |
| 订阅端 | 无 `Subscriber_t*` | 初始化时 `SubRegister` |
| 运行方式 | 直接函数调用或无共享 | `PubPushMessage` / `SubGetMessage` |

Sources: [APP层应用编写指引.md](APP/APP层应用编写指引.md#L7-L16), [message_center.h](Modules/message_center/message_center.h#L57-L83)

## 三、新增传输通道：核心是实现 `Transport_interface_t`

通信管理器并不关心底层是 USB、CAN 还是 UART；它只依赖一个 `Transport_interface_t`，其中包含 `init/send/receive/rx_overflowed/clear_rx_overflow/is_connected` 六个函数槽。`Comm_Init()` 会保存这个 transport 指针；如果传入 `NULL`，则按编译宏选择默认通道。  
Sources: [transport_interface.h](Modules/comm_manager/transports/transport_interface.h#L67-L75), [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L39-L69)

当前仓库已经有三个参考实现：UART 传输层使用环形缓冲区、支持 DMA/IT 接收并通过 `xCommDataAvailableSemaphore` 通知通信任务；CAN 传输层基于 `can_comm` 做字节流桥接；USB 传输层内部维护 CDC 接收缓冲区与链路活跃状态。新增传输通道时，最稳妥的方式不是重写 `comm_manager`，而是**复制一种现有 transport 的骨架，再适配自己的底层外设**。  
Sources: [transport_uart.c](Modules/comm_manager/transports/transport_uart.c#L46-L65), [transport_uart.c](Modules/comm_manager/transports/transport_uart.c#L136-L154), [transport_can.c](Modules/comm_manager/transports/transport_can.c#L20-L29), [transport_can.c](Modules/comm_manager/transports/transport_can.c#L60-L87), [transport_usb.c](Modules/comm_manager/transports/transport_usb.c#L42-L57), [transport_usb.c](Modules/comm_manager/transports/transport_usb.c#L182-L234)

### 3.1 新增传输通道的最小步骤

第一步，在 `Modules/comm_manager/transports/` 下新增 `transport_xxx.h/.c`，并实现一个全局 `Transport_interface_t g_xxx_transport`。这个全局对象是接入点，因为 `Comm_Init()` 接收的正是 `Transport_interface_t*`。  
Sources: [transport_uart.h](Modules/comm_manager/transports/transport_uart.h#L20-L29), [transport_can.h](Modules/comm_manager/transports/transport_can.h#L21-L24), [transport_usb.h](Modules/comm_manager/transports/transport_usb.h#L29-L34), [comm_manager.h](Modules/comm_manager/core/comm_manager.h#L25-L33)

第二步，实现最少六个能力中的前三个：`init`、`send`、`receive`。`Comm_Send()` 会直接调用 `g_transport->send()`，`Comm_Process()` 会循环调用 `g_transport->receive()`，所以这两个函数决定了数据能否真正进出协议层。  
Sources: [transport_interface.h](Modules/comm_manager/transports/transport_interface.h#L67-L75), [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L97-L144), [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L166-L185)

第三步，补齐连接与溢出状态接口。`Comm_IsConnected()`、`Comm_HasRxOverflow()` 都只是代理调用 transport 的状态函数；而守护任务又会通过 `RobotIsConnected()` 和 `RobotRxOverflowed()` 更新通信健康灯。因此若新 transport 不提供这些状态，链路虽然可能能收发，但健康监测会退化。  
Sources: [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L71-L89), [robot_interface.c](APP/robot_interface.c#L245-L263), [robot_task.h](APP/robot_task.h#L127-L137), [transport_interface.h](Modules/comm_manager/transports/transport_interface.h#L71-L75)

第四步，决定接入方式。若你只想临时切换链路，最直接的方法是在 `RobotInterfaceInit()` 中把 `Comm_Init(NULL)` 改为 `Comm_Init(&g_xxx_transport)`；若你想让它成为默认链路，则需要像现有 `Comm_Init()` 那样补上编译期默认选择逻辑。  
Sources: [robot_interface.c](APP/robot_interface.c#L46-L57), [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L50-L62)

第五步，如果底层接收是中断或 DMA 驱动，记得像 UART/USB 那样在接收完成时通知通信任务。当前仓库用 `xCommDataAvailableSemaphore` 作为事件触发点；它在 `RobotInit()` 中创建，在 `StartRobotCommTask()` 中等待，从而实现“有数据尽快处理，超时也轮询一次”的兼容机制。  
Sources: [robot.c](APP/robot.c#L38-L55), [transport_interface.h](Modules/comm_manager/transports/transport_interface.h#L62-L63), [transport_uart.c](Modules/comm_manager/transports/transport_uart.c#L136-L154), [robot_task.h](APP/robot_task.h#L171-L205)

### 3.2 新增传输通道的流程图

```mermaid
flowchart TD
    A[新增 transport_xxx.h/.c] --> B[实现 init/send/receive]
    B --> C[实现 is_connected / overflow 接口]
    C --> D[定义 g_xxx_transport]
    D --> E{如何接入?}
    E -- 显式指定 --> F[RobotInterfaceInit 中 Comm_Init(&g_xxx_transport)]
    E -- 作为默认 --> G[Comm_Init 中加入默认分支]
    F --> H[RobotCommTask 驱动 RobotInterfaceProcess]
    G --> H
```

Sources: [robot_interface.c](APP/robot_interface.c#L46-L57), [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L50-L69), [robot_task.h](APP/robot_task.h#L171-L205)

### 3.3 现有三种传输实现对照

| 传输 | 初始化方式 | 接收模型 | 在线判定 | 溢出接口 |
|---|---|---|---|---|
| UART | `UART_TransportInit()` 解析默认串口实例 | 环形缓冲区，DMA/IT 回调入队 | 最近活动时间 + 未溢出 | 有 |
| CAN | `CAN_TransportInit()` 创建 `CANCommInstance` | 通过 `CANCommRead()` 取字节流 | 已初始化且实例非空 | 无 |
| USB | `USB_Init()` 本身几乎无额外初始化 | CDC 回调写入环形缓冲区 | 设备已配置 + 最近活动时间 + 未溢出 | 有 |

Sources: [transport_uart.c](Modules/comm_manager/transports/transport_uart.c#L166-L200), [transport_uart.c](Modules/comm_manager/transports/transport_uart.c#L156-L179), [transport_can.c](Modules/comm_manager/transports/transport_can.c#L23-L29), [transport_can.c](Modules/comm_manager/transports/transport_can.c#L60-L87), [transport_usb.c](Modules/comm_manager/transports/transport_usb.c#L63-L103), [transport_usb.c](Modules/comm_manager/transports/transport_usb.c#L113-L118), [transport_usb.c](Modules/comm_manager/transports/transport_usb.c#L164-L172)

## 四、如果你的扩展还涉及上下位机数据项，别漏掉 `data_def` 和 PID 注册

对上位机协议来说，仅仅新增一个 transport 还不够；如果你还增加了新的数据项，必须同步修改 `APP/data_def.h` 与 `APP/data_def.c`。其中 `data_def.h` 定义 PID 常量、`#pragma pack(1)` 的数据结构、PID 注册表项和全局数据实例声明；`data_def.c` 在 `PID_Registry_Init()` 中为每个 PID 绑定 `data_len` 和 `data_ptr`。  
Sources: [data_def.h](APP/data_def.h#L32-L45), [data_def.h](APP/data_def.h#L114-L142), [data_def.c](APP/data_def.c#L21-L38), [data_def.c](APP/data_def.c#L40-L80)

`RobotInterfaceInit()` 还会进一步为若干 PID 注册回调函数，而 `RobotInterfaceProcess()` 通过 `Comm_Process()` 驱动协议解包与回调分发。这意味着新增一个会被接收处理的新 PID 时，完整闭环至少包含三步：**新增 PID 与结构体定义、在 PID 注册表中挂载长度和存储地址、为该 PID 注册回调或在业务层主动读取对应全局结构体**。  
Sources: [robot_interface.c](APP/robot_interface.c#L46-L60), [robot_interface.c](APP/robot_interface.c#L230-L243), [data_def.c](APP/data_def.c#L36-L87), [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L185-L200)

### 4.1 上下位机数据项扩展检查表

| 项目 | 必改文件 | 原因 |
|---|---|---|
| 新 PID 常量 | `APP/data_def.h` | 协议号入口 |
| 新结构体定义 | `APP/data_def.h` | 指定数据布局 |
| 新全局实例 | `APP/data_def.h/.c` | 提供存储位置 |
| 新 PID 注册表项 | `APP/data_def.c` | 让协议层知道长度与目标地址 |
| 新回调注册 | `APP/robot_interface.c` | 接收后触发业务逻辑 |
| 新发送封装 | `APP/robot_interface.c` | 方便业务统一调用 `Comm_Send` |

Sources: [data_def.h](APP/data_def.h#L32-L45), [data_def.h](APP/data_def.h#L127-L159), [data_def.c](APP/data_def.c#L21-L38), [data_def.c](APP/data_def.c#L40-L87), [robot_interface.c](APP/robot_interface.c#L51-L57), [robot_interface.c](APP/robot_interface.c#L74-L186)

## 五、最常见的扩展失败点

**新增应用后完全不运行**，通常不是应用代码本身错，而是没有接入 `RobotInit()`、`RobotTask()` 或 `OSTaskInit()` 之一。当前架构不会自动发现新模块；没有显式接入，就不会进入整机生命周期。  
Sources: [robot.c](APP/robot.c#L58-L119), [robot.c](APP/robot.c#L121-L135), [robot_task.h](APP/robot_task.h#L219-L273)

**新增主题后订阅端始终拿不到消息**，优先检查三件事：发布端是否真的执行了 `PubPushMessage()`，订阅端是否定期调用 `SubGetMessage()`，以及两边 `sizeof(struct)` 是否一致。现有 `message_center` 若长度不一致会直接报错停机，而不是静默兼容。  
Sources: [message_center.h](Modules/message_center/message_center.h#L57-L83), [message_center.c](Modules/message_center/message_center.c#L22-L30), [message_center.c](Modules/message_center/message_center.c#L83-L117)

**新增传输通道后能编译但没有通信**，优先检查 `Comm_Init()` 是否真的拿到了你的 transport、`send/receive` 函数是否被填入、接收中断/DMA 回调是否把数据写入缓冲区，以及通信任务是否仍在运行 `RobotInterfaceProcess()`。  
Sources: [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L50-L69), [transport_interface.h](Modules/comm_manager/transports/transport_interface.h#L67-L75), [robot_interface.c](APP/robot_interface.c#L236-L243), [robot_task.h](APP/robot_task.h#L171-L205)

**链路看起来在线但状态灯异常**，通常与 `is_connected`、`rx_overflowed`、`clear_rx_overflow` 没有正确实现有关，因为守护任务会直接用 `RobotIsConnected()` 和 `RobotRxOverflowed()` 驱动通信健康显示。  
Sources: [robot_interface.c](APP/robot_interface.c#L245-L263), [robot_task.h](APP/robot_task.h#L127-L137), [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L71-L89)

### 5.1 故障排查表

| 现象 | 优先检查 | 对应文件 |
|---|---|---|
| 新应用无效果 | 是否接入 `RobotInit/RobotTask/OSTaskInit` | `APP/robot.c`, `APP/robot_task.h` |
| 主题无消息 | topic 名、`sizeof`、是否持续调用 pub/sub API | `Modules/message_center/*` |
| 新链路无收发 | `Comm_Init` 传参、transport 函数槽、回调入缓冲 | `comm_manager.c`, `transport_xxx.c` |
| 通信灯异常 | `is_connected` 和溢出状态函数 | `transport_xxx.c`, `robot_interface.c` |
| 新 PID 无回调 | `data_def` 注册表、`PID_RegisterCallback` | `APP/data_def.*`, `APP/robot_interface.c` |

Sources: [robot.c](APP/robot.c#L58-L119), [robot_task.h](APP/robot_task.h#L171-L243), [message_center.h](Modules/message_center/message_center.h#L57-L83), [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L50-L89), [data_def.c](APP/data_def.c#L36-L87), [robot_interface.c](APP/robot_interface.c#L46-L60)

## 六、建议的扩展顺序

如果你的目标是“加一个新机构应用”，推荐顺序是：先完成应用生命周期接入，再补主题，再做数据链路。因为 APP 层已经把“应用并行 + 发布订阅”作为默认协作方式，先让应用在机器人侧稳定运行，再决定哪些数据需要对外暴露，会比一开始就改协议和传输层更稳。  
Sources: [application.md](APP/application.md#L25-L33), [APP层应用编写指引.md](APP/APP层应用编写指引.md#L7-L16), [robot.c](APP/robot.c#L58-L119)

如果你的目标是“换一种上下位机链路”，推荐顺序则相反：先把 transport 跑通，再验证 `RobotInterfaceProcess() -> Comm_Process()` 的接收闭环，最后才新增 PID 和业务回调。因为现有通信管理器已经把协议层与传输层分离，链路不通时先改业务层通常没有收益。  
Sources: [robot_interface.c](APP/robot_interface.c#L230-L243), [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L166-L200), [transport_interface.h](Modules/comm_manager/transports/transport_interface.h#L67-L75)

如果你接下来要继续读相关页面，最自然的顺序是：先看 [消息中心的主题注册、订阅与消息投递机制](16-xiao-xi-zhong-xin-de-zhu-ti-zhu-ce-ding-yue-yu-xiao-xi-tou-di-ji-zhi) 理清主题模型，再看 [如何接入新的应用并纳入机器人主循环](8-ru-he-jie-ru-xin-de-ying-yong-bing-na-ru-ji-qi-ren-zhu-xun-huan) 对照生命周期接入点，最后看 [通信管理器的协议层与传输层解耦设计](26-tong-xin-guan-li-qi-de-xie-yi-ceng-yu-chuan-shu-ceng-jie-ou-she-ji) 补齐新链路扩展的设计背景。