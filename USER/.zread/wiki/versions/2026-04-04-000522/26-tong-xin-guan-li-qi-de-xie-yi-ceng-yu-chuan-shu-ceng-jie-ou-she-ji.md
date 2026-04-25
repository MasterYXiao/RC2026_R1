本页只解释 `Modules/comm_manager` 中**通信管理器如何把“协议编解码”与“底层链路收发”拆成两个独立层次**，以及这种拆分如何在 APP 层被接入到任务调度中。这里不展开具体 PID 数据结构定义，也不展开视觉协议或其他历史通信模块，而是聚焦于当前 `comm_manager` 的层次边界、调用路径与可扩展性。Sources: [comm_manager.h](Modules/comm_manager/core/comm_manager.h#L18-L38) [protocol.h](Modules/comm_manager/core/protocol.h#L18-L67) [transport_interface.h](Modules/comm_manager/transports/transport_interface.h#L18-L76)

## 先看结论：它解耦了什么

这个通信管理器把问题拆成了两个正交维度：**协议层负责“字节流如何组织成帧、如何校验、如何还原为 PID 数据”**，**传输层负责“这些字节通过 USB / UART / CAN 如何发送与接收”**。`Comm_Send` 与 `Comm_Process` 只依赖统一的 `Transport_interface_t` 接口和 `Protocol_*` 编解码函数，因此管理器本身不需要知道底层是 CDC、串口 DMA 还是 CAN 字节流桥接。Sources: [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L39-L69) [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L97-L144) [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L166-L217) [transport_interface.h](Modules/comm_manager/transports/transport_interface.h#L67-L75)

```mermaid
flowchart LR
    A[APP/RobotInterface] --> B[Comm Manager]
    B --> C[Protocol Layer]
    B --> D[Transport Interface]

    C --> C1[Pack]
    C --> C2[Unpack]
    C --> C3[CRC16]
    C --> C4[PID映射写入]

    D --> D1[USB Transport]
    D --> D2[UART Transport]
    D --> D3[CAN Transport]
```

上图对应的不是抽象设计图，而是代码中的真实依赖方向：APP 通过 `Comm_Init/Comm_Send/Comm_Process` 进入通信管理器；管理器内部调用协议层函数完成帧处理，再通过统一传输接口落到 USB、UART、CAN 三种实现。Sources: [robot_interface.c](APP/robot_interface.c#L46-L60) [robot_interface.c](APP/robot_interface.c#L236-L263) [comm_manager.h](Modules/comm_manager/core/comm_manager.h#L25-L37) [transport_can.c](Modules/comm_manager/transports/transport_can.c#L80-L87) [transport_uart.c](Modules/comm_manager/transports/transport_uart.c#L292-L299) [transport_usb.c](Modules/comm_manager/transports/transport_usb.c#L223-L231)

## 模块边界：谁负责什么，谁不负责什么

从目录结构上看，这个模块已经按职责切成 `core` 与 `transports` 两个子目录：`core` 下的 `comm_manager.*` 是编排层，`protocol.*` 是协议编解码层；`transports` 下则是具体链路适配实现和统一接口定义。这个物理目录布局本身就在强化“协议规则”和“链路实现”分离。Sources: [目录结构](Modules/comm_manager)

```text
Modules/comm_manager
├── core
│   ├── comm_manager.c
│   ├── comm_manager.h
│   ├── protocol.c
│   └── protocol.h
└── transports
    ├── transport_interface.h
    ├── transport_usb.c/.h
    ├── transport_uart.c/.h
    └── transport_can.c/.h
```

若从代码职责继续下钻，可以把边界总结成下面这张表。它最关键的一点是：**传输层不理解 PID，不做 CRC；协议层不直接操作外设，不关心 USB/UART/CAN 的 API 差异。** Sources: [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L50-L69) [protocol.c](Modules/comm_manager/core/protocol.c#L244-L308) [protocol.c](Modules/comm_manager/core/protocol.c#L310-L503) [transport_interface.h](Modules/comm_manager/transports/transport_interface.h#L67-L75)

| 层次 | 关键文件 | 核心职责 | 明确不负责 |
|---|---|---|---|
| 管理层 | `core/comm_manager.*` | 选择默认传输、初始化、发送编排、接收分发、批量发送控制 | 不定义帧格式、不直接实现外设收发 |
| 协议层 | `core/protocol.*` | 帧头尾、心跳、MID、PL、PID/LEN、CRC16、状态机解包 | 不关心 USB/UART/CAN |
| 传输抽象层 | `transports/transport_interface.h` | 定义统一 `init/send/receive/is_connected` 合约 | 不包含任何协议字段 |
| 传输实现层 | `transport_usb/uart/can.*` | 各链路收发、环形缓冲、在线判定、溢出标志 | 不做 PID 路由、不做协议 CRC 校验 |

这意味着更换链路时，APP 层调用点不需要变化；反过来，即便协议层以后修改帧组织方式，只要 `Comm_Send/Comm_Process` 与 `Transport_interface_t` 契约不变，USB/UART/CAN 实现也不必一起重写。Sources: [comm_manager.h](Modules/comm_manager/core/comm_manager.h#L25-L37) [transport_interface.h](Modules/comm_manager/transports/transport_interface.h#L67-L75)

## 统一传输接口：解耦真正成立的最小契约

解耦能成立，不在于“有多个 `.c` 文件”，而在于存在一个足够小、足够稳定的抽象接口。这里的 `Transport_interface_t` 只有 6 个函数指针：初始化、发送、接收、接收溢出检测、溢出清除、连接状态判断。通信管理器只面向这 6 个入口工作。Sources: [transport_interface.h](Modules/comm_manager/transports/transport_interface.h#L62-L76)

| 接口字段 | 作用 | 被谁调用 |
|---|---|---|
| `init` | 初始化具体链路 | `Comm_Init` |
| `send` | 发送打包后的字节流 | `Comm_Send` / `Comm_Batch_End` |
| `receive` | 读取原始字节流 | `Comm_Process` |
| `rx_overflowed` | 查询接收缓存溢出 | `Comm_HasRxOverflow` / `Comm_Process` |
| `clear_rx_overflow` | 清除溢出状态 | `Comm_Process` |
| `is_connected` | 判断链路是否在线 | `Comm_IsConnected` |

这个接口设计还有两个值得注意的实现细节。第一，`Comm_Init(NULL)` 支持**默认传输选择**，通过宏在 USB、CAN、UART 中选择默认实现；第二，管理层并不要求所有传输都完整实现全部能力，例如 CAN 传输把 `rx_overflowed` 与 `clear_rx_overflow` 置为 `NULL`，管理层仍能工作。Sources: [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L50-L69) [transport_interface.h](Modules/comm_manager/transports/transport_interface.h#L23-L48) [transport_can.c](Modules/comm_manager/transports/transport_can.c#L80-L87)

## 协议层：把“消息”变成“帧”，再把“帧”还原成 PID 数据

协议头文件给出了完整帧要素：双字节帧头 `0x52 0x43`、心跳字段 `heart`、设备标识 `mid`、载荷总长 `pl`、数据段中的 `pid + len + data`、双字节 CRC 与帧尾 `0xED`。因此协议层不是简单“包一层 header”，而是明确规定了**单帧内可承载一个或多个 PID 数据段**。Sources: [protocol.h](Modules/comm_manager/core/protocol.h#L24-L47)

`Protocol_Pack` 用于单个 PID 的完整打包；`Protocol_Pack_Begin / Add / End` 则支持把多个 PID 数据段拼进同一帧。单包和批量包都以 `pl` 表示从第一个 PID 开始到 CRC 之前的总载荷长度，并统一对这段载荷做 CRC16。Sources: [protocol.c](Modules/comm_manager/core/protocol.c#L244-L308)

在接收侧，`Protocol_Unpack` 以状态机逐字节推进：依次等待帧头、心跳、MID、PL、PID、LEN、DATA、CRC、TAIL。只有当尾字节正确且 CRC 校验通过时，才返回 `3` 表示完整帧可被上层分发；解析过程中的中间态会返回 `0/1/2`，错误则返回负值。Sources: [protocol.c](Modules/comm_manager/core/protocol.c#L153-L178) [protocol.c](Modules/comm_manager/core/protocol.c#L310-L503)

```mermaid
stateDiagram-v2
    [*] --> WAIT_H1
    WAIT_H1 --> WAIT_H2: 0x52
    WAIT_H2 --> WAIT_HEART: 0x43
    WAIT_HEART --> WAIT_MID
    WAIT_MID --> WAIT_PL
    WAIT_PL --> WAIT_PID: pl > 0
    WAIT_PL --> WAIT_CRC_H: pl == 0
    WAIT_PID --> WAIT_LEN
    WAIT_LEN --> WAIT_DATA: len > 0
    WAIT_LEN --> WAIT_PID: len == 0 且仍有剩余段
    WAIT_LEN --> WAIT_CRC_H: len == 0 且段结束
    WAIT_DATA --> WAIT_PID: 当前PID段结束且仍有剩余段
    WAIT_DATA --> WAIT_CRC_H: 最后一个PID段结束
    WAIT_CRC_H --> WAIT_CRC_L
    WAIT_CRC_L --> WAIT_TAIL
    WAIT_TAIL --> [*]: CRC OK + Tail OK
    WAIT_TAIL --> WAIT_H1: CRC/Tail Error
```

这个状态机的关键解耦点在于：**协议层直接面对“连续字节流”，而不是某种特定总线的一帧语义**。换句话说，无论字节来自 USB CDC、UART DMA 缓冲，还是 CAN 流式桥接，协议层看到的都只是 `receive()` 拿出来的一串字节。Sources: [protocol.c](Modules/comm_manager/core/protocol.c#L310-L503) [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L166-L217)

## 管理层：把协议层和传输层编排在一起

`Comm_Init` 是两个世界的接缝。它先决定实际使用的 `g_transport`，若调用者传入 `NULL`，就根据编译期宏选择默认链路；然后调用该链路的 `init` 完成底层准备；最后初始化 `rx_frame` 并执行 `PID_Registry_Init`，让协议层解析出的 PID 能映射到全局数据区。Sources: [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L50-L69) [data_def.c](APP/data_def.c#L32-L80)

发送方向上，`Comm_Send` 并不自己拼字段，而是把工作委托给协议层。非批量模式下，它调用 `Protocol_Pack` 得到完整帧，再通过 `g_transport->send()` 发送；批量模式下，则先 `Protocol_Pack_Begin`，每次追加一个 PID 段时调用 `Protocol_Pack_Add`，在缓存接近上限或批量结束时再 `Protocol_Pack_End` 并统一发送。Sources: [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L91-L164) [protocol.c](Modules/comm_manager/core/protocol.c#L244-L308)

这里的批量发送不是传输层能力，而是**纯协议层能力**：底层链路看到的仍然只是一次字节数组发送，至于这一帧里放了 1 个还是多个 PID 段，传输层并不知道。这正是“协议层与传输层解耦”在发送路径上的直接体现。Sources: [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L107-L143) [protocol.c](Modules/comm_manager/core/protocol.c#L271-L307)

## 接收路径：从 ISR 收字节，到 PID 回调触发

接收路径由三个阶段组成：**传输层收字节并缓存**，**管理层轮询 `receive()` 拉取字节块**，**协议层按字节解包并把结果写入 PID 注册表对应的数据区，随后由管理层触发回调**。Sources: [transport_uart.c](Modules/comm_manager/transports/transport_uart.c#L109-L154) [transport_usb.c](Modules/comm_manager/transports/transport_usb.c#L182-L221) [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L166-L217) [protocol.c](Modules/comm_manager/core/protocol.c#L370-L503)

```mermaid
flowchart TD
    A[ISR/驱动回调收到字节] --> B[传输层环形缓冲区]
    B --> C[Comm_Process 调用 receive]
    C --> D[Protocol_Unpack 逐字节状态机]
    D --> E[按 pid_registry 写入 data_ptr]
    E --> F[完整帧校验通过]
    F --> G[Comm_Process 查找 callback]
    G --> H[callback(data_ptr)]
```

其中最关键的内部协作是：当状态机进入 `STATE_WAIT_PID` 后，会通过 `pid_registry[pid].data_ptr` 与 `data_len` 取得目标存储地址和预期长度；接下来在 `STATE_WAIT_DATA` 中，收到的字节被逐个写入该 `data_ptr` 指向的全局结构体。这说明协议层不仅“识别 PID”，还承担了**把帧内容落入应用数据区**的职责。Sources: [protocol.c](Modules/comm_manager/core/protocol.c#L370-L430) [data_def.h](APP/data_def.h#L116-L141) [data_def.c](APP/data_def.c#L36-L87)

管理层只在 `Protocol_Unpack` 返回 `3` 后才做分发，此时它读取 `rx_frame.pid`，查表找到对应 callback，并把注册表里的 `data_ptr` 传给回调函数。也就是说，**协议层负责还原数据，管理层负责事件分发**，这两个动作同样是解耦的。Sources: [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L185-L217)

## PID 注册表：协议层与应用数据区之间的桥

虽然本页不展开 PID 各字段的业务含义，但必须指出：这套解耦并不是“协议层完全不知道应用数据”。它通过 `pid_registry` 形成一座受控桥梁。每个 PID 条目包含 `target_mid`、`data_len`、`callback` 和 `data_ptr`，由 `PID_Registry_Init` 在启动时绑定到全局结构体实例。Sources: [data_def.h](APP/data_def.h#L114-L141) [data_def.c](APP/data_def.c#L21-L87)

这座桥的意义在于，协议层不需要依赖具体应用模块头文件，也不需要理解“底盘控制”“电池状态”的业务语义；它只需要根据 PID 找到“写到哪里、写多少字节”。应用层则通过 `PID_RegisterCallback` 决定收到某类数据后如何响应。Sources: [protocol.c](Modules/comm_manager/core/protocol.c#L370-L430) [data_def.c](APP/data_def.c#L82-L87) [robot_interface.c](APP/robot_interface.c#L51-L60)

## 三种传输实现：相同接口，不同链路语义

当前仓库已经给出三种传输实现，它们都实现了同一接口，但在线判定、接收缓存与底层依赖并不相同。比较它们时，最重要的不是 API 名称，而是它们如何满足统一契约。Sources: [transport_can.c](Modules/comm_manager/transports/transport_can.c#L29-L87) [transport_uart.c](Modules/comm_manager/transports/transport_uart.c#L181-L299) [transport_usb.c](Modules/comm_manager/transports/transport_usb.c#L73-L231)

| 传输实现 | 初始化方式 | 接收缓存方式 | 在线判定 | 溢出处理 |
|---|---|---|---|---|
| USB | `USB_Init()`，依赖 USB 设备已在别处初始化 | 本地环形缓冲区，CDC 回调写入 | `USB_DeviceConfigured` + 最近活动时间 | 有 `overflow_flag`，可清除 |
| UART | `UART_TransportInit()`，解析默认 UART 实例 | 本地环形缓冲区，DMA/BSP 回调或 IT 回调写入 | 初始化成功 + 未溢出 + 最近活动时间 | 有 `overflow_flag`，可清除 |
| CAN | `CAN_TransportInit()`，依赖 `can_comm` 流模式实例 | 由 `CANCommRead` 提供 | 已初始化且实例非空 | 未实现专门溢出接口 |

UART 版本最能体现“传输层细节被屏蔽”的价值。它内部根据 `hdmarx` 是否存在，在 `BSP DMA` 和 `HAL IT` 两种接收模式间切换，但对 `Comm_Process` 来说，外部感知永远只是 `receive(buffer, len)`。Sources: [transport_uart.c](Modules/comm_manager/transports/transport_uart.c#L181-L231) [transport_uart.c](Modules/comm_manager/transports/transport_uart.c#L252-L299)

USB 版本则把 CDC 回调直接接到本地环形缓冲区，并结合 `USBD_STATE_CONFIGURED` 与最近一次真实通信时间定义链路在线状态；这再次说明“是否在线”是传输层语义，不是协议层语义。协议层只知道有没有字节进来，并不理解“USB 是否已被主机枚举”。Sources: [transport_usb.c](Modules/comm_manager/transports/transport_usb.c#L73-L118) [transport_usb.c](Modules/comm_manager/transports/transport_usb.c#L182-L231)

CAN 版本更进一步说明了解耦的边界：它并没有自己实现环形缓冲，而是复用了 `can_comm` 提供的流式读写接口，把 CAN 通道抽象成了“字节流桥接”。因此协议层仍然可以沿用与 USB/UART 完全相同的字节流状态机。Sources: [transport_can.c](Modules/comm_manager/transports/transport_can.c#L29-L77)

## 事件驱动接入：传输层通知，管理层消费

这个通信管理器并不是裸轮询运行。`transport_interface.h` 暴露了全局信号量 `xCommDataAvailableSemaphore`，UART 与 USB 在 ISR/回调收到数据后都会 `xSemaphoreGiveFromISR`，提示通信任务尽快处理接收缓存。Sources: [transport_interface.h](Modules/comm_manager/transports/transport_interface.h#L62-L76) [transport_uart.c](Modules/comm_manager/transports/transport_uart.c#L136-L154) [transport_usb.c](Modules/comm_manager/transports/transport_usb.c#L207-L219)

信号量在 `APP/robot.c` 中创建，而 `StartRobotCommTask` 在 5ms 超时下等待该信号量；一旦有事件或者超时，就调用 `RobotInterfaceProcess()`，最终进入 `Comm_Process()`。因此这里的运行模型是**“事件优先 + 周期兜底”**，它兼容了有事件通知的 USB/UART，以及没有显式事件通知也能被周期轮询消费的其他传输实现。Sources: [robot.c](APP/robot.c#L38-L55) [robot_task.h](APP/robot_task.h#L171-L216) [robot_interface.c](APP/robot_interface.c#L236-L243)

这一步同样体现了解耦层次：**传输层负责发出“有数据来了”的提示，管理层负责真正消费与分发数据**。两者通过信号量协作，但并没有把协议解析塞进 ISR 中，从而避免了在中断上下文里执行 CRC、状态机和回调分发。Sources: [transport_uart.c](Modules/comm_manager/transports/transport_uart.c#L136-L154) [transport_usb.c](Modules/comm_manager/transports/transport_usb.c#L182-L221) [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L166-L217)

## 发送与接收中的健壮性边界

接收方向上，管理层会先检查 `Comm_HasRxOverflow()`；如果底层报告溢出，则打印错误日志，并在实现支持时调用 `clear_rx_overflow()` 清标志。之后才继续读取缓存并送入协议状态机。也就是说，**溢出检测属于传输层，溢出后的恢复编排属于管理层**。Sources: [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L171-L183) [transport_uart.c](Modules/comm_manager/transports/transport_uart.c#L156-L179) [transport_usb.c](Modules/comm_manager/transports/transport_usb.c#L63-L103)

协议方向上，健壮性边界由 `pl` 上限、`pidLen` 上限、尾字节校验和 CRC16 校验构成。若 `pl` 或 `pidLen` 超限，或尾字节、CRC 不匹配，状态机都会回到 `STATE_WAIT_H1` 重新同步。这保证了协议层能够从字节流中的异常片段恢复，而不依赖传输层为它提供“天然分帧”。Sources: [protocol.h](Modules/comm_manager/core/protocol.h#L24-L30) [protocol.c](Modules/comm_manager/core/protocol.c#L351-L358) [protocol.c](Modules/comm_manager/core/protocol.c#L388-L494)

另一个实际约束是发送缓存大小。管理层的 `tx_buffer` 固定为 256 字节，批量发送时若继续追加会超出缓存，就会先结束当前帧并立即下发，再重新开启下一帧。因此批量发送不是“无限聚合”，而是在固定缓冲预算下做分段输出。Sources: [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L41-L45) [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L107-L130)

## 为什么这种解耦对扩展有效

从现有代码可以直接验证，APP 层初始化时只调用一次 `Comm_Init(NULL)`，后续发送各种业务数据都统一走 `Comm_Send(mid, pid, data, len)`，完全不区分当前底层是 USB、UART 还是 CAN。这个调用面的稳定，正是解耦设计带来的直接收益。Sources: [robot_interface.c](APP/robot_interface.c#L46-L60) [robot_interface.c](APP/robot_interface.c#L78-L185)

同样，接收回调注册也不依赖链路类型。APP 只需要用 `PID_RegisterCallback` 声明“某个 PID 到来时怎么处理”，并不需要知道这个 PID 是从 CDC 包、DMA 串口块还是 CAN 流式桥接中来的。Sources: [robot_interface.c](APP/robot_interface.c#L51-L60) [data_def.c](APP/data_def.c#L82-L87) [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L192-L208)

如果要继续阅读本主题的相邻内容，建议下一步看 [上位机协议、PID 分配表与序列化数据结构](27-shang-wei-ji-xie-yi-pid-fen-pei-biao-yu-xu-lie-hua-shu-ju-jie-gou) 以理解 `pid_registry` 背后的数据模型，再看 [新增应用、主题或传输通道的扩展步骤](30-xin-zeng-ying-yong-zhu-ti-huo-chuan-shu-tong-dao-de-kuo-zhan-bu-zou) 以把本页的解耦边界转化为实际扩展操作。Sources: [data_def.h](APP/data_def.h#L21-L159) [transport_interface.h](Modules/comm_manager/transports/transport_interface.h#L23-L76)

## 一句话总结

**这套通信管理器的核心不是“支持三种链路”，而是把“协议帧逻辑”收敛到 `protocol.*`，把“底层收发逻辑”收敛到 `transport_*.*`，再由 `comm_manager.*` 只通过最小接口把两者编排起来。** 因而，协议演进与链路替换都可以在各自边界内局部发生，而不必把 APP 调用面与整条通信链一起推倒重来。Sources: [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L50-L69) [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L97-L217) [protocol.c](Modules/comm_manager/core/protocol.c#L244-L503) [transport_interface.h](Modules/comm_manager/transports/transport_interface.h#L67-L75)