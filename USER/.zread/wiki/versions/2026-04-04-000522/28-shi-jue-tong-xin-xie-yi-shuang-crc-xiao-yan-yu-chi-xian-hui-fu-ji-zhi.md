本页聚焦仓库中**视觉上位机通信链路**的三个可验证核心：`seasky_protocol` 定义的数据帧格式，`crc8/crc16` 提供的双重校验，以及 `master_process + daemon` 组成的离线检测与恢复闭环。当前页位于“深入解析 / 模块与基础设施”中的 **[视觉通信协议、双 CRC 校验与离线恢复机制](28-shi-jue-tong-xin-xie-yi-shuang-crc-xiao-yan-yu-chi-xian-hui-fu-ji-zhi)**，只讨论视觉通信本身，不展开到底层串口框架通用设计或其他上位机协议页面。Sources: [seasky_protocol.h](Modules/master_machine/seasky_protocol.h#L7-L35), [seasky_protocol.c](Modules/master_machine/seasky_protocol.c#L13-L133), [master_process.c](Modules/master_machine/master_process.c#L17-L163)

## 模块边界：谁负责协议，谁负责收发，谁负责恢复

从实现分工看，这条链路被刻意拆成三层：**协议层**由 `seasky_protocol` 负责打包/解包与 CRC 校验；**业务收发层**由 `master_process` 负责维护 `Vision_Recv_s`、`Vision_Send_s`、注册串口/USB 回调并触发发送；**健康监测层**由 `daemon` 负责基于“喂狗”计数器判断在线、离线、恢复，并在离线时调用回调执行重启逻辑。这样的职责边界使协议格式修改、通信介质替换、离线策略调整三件事在代码上相对独立。Sources: [master_process.h](Modules/master_machine/master_process.h#L38-L113), [master_process.c](Modules/master_machine/master_process.c#L17-L163), [daemon.h](Modules/daemon/daemon.h#L28-L106), [daemon.c](Modules/daemon/daemon.c#L20-L137)

在接口层面，视觉模块对外暴露的核心只有四个：`VisionInit` 初始化链路并返回接收数据指针，`VisionSend` 发送一帧状态报文，`VisionSetFlag` 写入颜色/模式/弹速标志，`VisionSetAltitude` 写入 yaw/pitch/roll 姿态。这说明业务侧通常不直接接触原始字节流，而是通过结构体和 setter 函数与视觉模块交互。Sources: [master_process.h](Modules/master_machine/master_process.h#L72-L113), [master_process.c](Modules/master_machine/master_process.c#L23-L35)

下图用于说明三个层次的关系；阅读图之前，可以先记住一个原则：**数据正确性由协议层保证，通信连通性由 daemon 保证，业务语义由 master_process 保存。** Sources: [seasky_protocol.c](Modules/master_machine/seasky_protocol.c#L18-L132), [master_process.c](Modules/master_machine/master_process.c#L68-L116), [daemon.c](Modules/daemon/daemon.c#L63-L137)

```mermaid
flowchart LR
    A[业务代码<br/>VisionSetFlag / VisionSetAltitude] --> B[master_process]
    B --> C[seasky_protocol<br/>打包/解包]
    C --> D[crc8 + crc16]
    B --> E[USART/VCP 传输实例]
    E --> B
    E --> F[接收回调 DecodeVision]
    F --> G[DaemonReload]
    G --> H[daemon 在线/离线状态机]
    H -->|离线进入| I[VisionOfflineCallback]
    I -->|UART 下重启服务| E
```

该关系图对应的实际代码路径是：发送时 `VisionSend -> get_protocol_send_data -> USARTSend/USBTransmit`，接收时 `USART/USB 回调 -> DecodeVision -> get_protocol_info`，而在线状态由 `DaemonReload` 与 `DaemonTask` 协同维护。Sources: [master_process.c](Modules/master_machine/master_process.c#L68-L116), [daemon.c](Modules/daemon/daemon.c#L63-L137)

## 协议骨架：固定帧头 + 可变数据段 + 整包尾校验

`seasky_protocol.h` 将协议头抽象为 `protocol_rm_struct`，其中帧头包含 `sof`、`data_length`、`crc_check`，其后是 `cmd_id`，最后是 `frame_tail`。常量 `PROTOCOL_CMD_ID` 固定为 `0xA5`，`OFFSET_BYTE` 固定为 `8`，明确表示除数据段外，整帧还有 8 个额外字节：帧头 4 字节、命令码 2 字节、帧尾 CRC16 2 字节。Sources: [seasky_protocol.h](Modules/master_machine/seasky_protocol.h#L7-L20)

协议说明文档对这一布局给出了文字版定义：数据以**低位在前**发送，结构为 `protocol_header(4-byte) + cmd_id(2-byte) + data(n-byte) + frame_tail(2-byte)`；其中帧头偏移 0，`sof` 固定为 `0xA5`，`data_length` 位于偏移 1~2，`crc_check` 位于偏移 3。Sources: [湖南大学RoboMaster电控组通信协议.md](Modules/master_machine/湖南大学RoboMaster电控组通信协议.md#L18-L35)

结合代码与文档，可以把当前视觉帧理解为一个**“帧头校验 + 业务载荷 + 整包校验”**的紧凑二进制协议。其中 `data_length` 不是整帧长度，而是**数据段本身长度**；在当前实现里，这个数据段始终由 `flags_register(2字节) + float 数据区(4 * N 字节)` 组成。Sources: [seasky_protocol.c](Modules/master_machine/seasky_protocol.c#L82-L108), [湖南大学RoboMaster电控组通信协议.md](Modules/master_machine/湖南大学RoboMaster电控组通信协议.md#L43-L49)

下表汇总了协议字段与实现中的字节布局。Sources: [seasky_protocol.h](Modules/master_machine/seasky_protocol.h#L7-L20), [seasky_protocol.c](Modules/master_machine/seasky_protocol.c#L82-L108), [湖南大学RoboMaster电控组通信协议.md](Modules/master_machine/湖南大学RoboMaster电控组通信协议.md#L22-L49)

| 字段 | 偏移 | 长度 | 当前实现含义 |
|---|---:|---:|---|
| SOF | 0 | 1 | 固定 `0xA5` |
| data_length | 1~2 | 2 | 数据段长度，低位在前 |
| CRC8 | 3 | 1 | 对帧头前 3 字节做 CRC8 |
| cmd_id | 4~5 | 2 | 业务命令字 |
| flags_register | 6~7 | 2 | 16 位标志寄存器 |
| float data | 8~ | `4*N` | 连续 float 原始字节 |
| CRC16 | 末尾 2 字节 | 2 | 对整包前部做 CRC16 |

## 视觉数据模型：接收 2 个角度，发送 3 个姿态角

视觉模块定义了两类业务结构。接收侧 `Vision_Recv_s` 包含 `fire_mode`、`target_state`、`target_type`、`pitch`、`yaw`；发送侧 `Vision_Send_s` 包含 `enemy_color`、`work_mode`、`bullet_speed`、`yaw`、`pitch`、`roll`。这些字段与具体协议字节流之间并不是一一显式映射到独立字段，而是分成两部分：**枚举信息走 `flags_register`，浮点姿态走 `float data`。** Sources: [master_process.h](Modules/master_machine/master_process.h#L10-L82), [master_process.md](Modules/master_machine/master_process.md#L20-L94)

从缓冲区大小也能看出这一点。`VISION_RECV_SIZE` 定义为 `18`，`VISION_SEND_SIZE` 定义为 `36`。结合解包/打包函数的长度计算方式，接收一帧若包含 2 个 float，则数据段长度是 `2 + 2*4 = 10` 字节，整帧长度是 `10 + 8 = 18`；发送时当前代码实际发送 3 个 float，因此真实 `tx_len` 会按公式动态算出，而不是固定发满 36 字节。也就是说，`VISION_SEND_SIZE` 是缓冲区容量，而非固定协议长度。Sources: [master_process.h](Modules/master_machine/master_process.h#L7-L8), [master_process.c](Modules/master_machine/master_process.c#L101-L112), [seasky_protocol.c](Modules/master_machine/seasky_protocol.c#L82-L108)

当前实现中，发送路径明确把 `&send_data.yaw` 作为 float 数据起点，长度传入 `3`，因此打包顺序就是 `yaw -> pitch -> roll` 三个 float；接收路径则把 `&recv_data.pitch` 作为写入起点，意味着解包后的 float 数据顺序会落入 `pitch -> yaw` 这两个字段对应的内存区域。Sources: [master_process.c](Modules/master_machine/master_process.c#L72-L73), [master_process.c](Modules/master_machine/master_process.c#L109-L112), [master_process.h](Modules/master_machine/master_process.h#L38-L46), [master_process.h](Modules/master_machine/master_process.h#L72-L81)

## 双 CRC 校验：帧头先过 CRC8，整包再过 CRC16

这套协议的可靠性核心是**两级校验**。在接收侧，`protocol_heade_Check` 先验证 `rx_buf[0]` 是否为 `0xA5`，然后对前 4 字节做 `CRC8_Check_Sum`；只有帧头合法时，才会继续读取 `data_length` 与 `cmd_id`。之后 `get_protocol_info` 再根据 `date_length = OFFSET_BYTE + pro.header.data_length` 对整帧执行 `CRC16_Check_Sum`，两步都通过后才写出 `flags_register` 和数据区。Sources: [seasky_protocol.c](Modules/master_machine/seasky_protocol.c#L23-L66), [seasky_protocol.c](Modules/master_machine/seasky_protocol.c#L114-L132)

发送侧与此严格对称。`get_protocol_send_data` 先写入 `SOF`、`data_length`，随后对前 3 字节计算 CRC8 放到 `tx_buf[3]`；写完 `cmd_id`、`flags_register` 和全部 float 数据后，再对 `data_len + 6` 字节求 CRC16，把低字节和高字节依次放到帧尾，并将实际发送长度设置为 `data_len + 8`。Sources: [seasky_protocol.c](Modules/master_machine/seasky_protocol.c#L72-L109)

这种设计的意义是分层过滤错误：**CRC8 快速确认帧头可信，CRC16 最终确认整帧完整。** 当首字节或长度字段被破坏时，系统会在较早阶段拒绝该帧；当数据区或尾部被破坏时，则会在整包校验阶段被拒绝。代码中没有“部分接受”逻辑，只要任一层校验失败，`get_protocol_info` 就返回 `0`。Sources: [seasky_protocol.c](Modules/master_machine/seasky_protocol.c#L24-L31), [seasky_protocol.c](Modules/master_machine/seasky_protocol.c#L40-L49), [seasky_protocol.c](Modules/master_machine/seasky_protocol.c#L122-L132)

CRC 算法本身并不写在视觉模块内，而是复用算法库。CRC8 的起始值是 `0x00`，通过查表函数 `crc_8` 逐字节累积；CRC16 的起始值是 `0xFFFF`，多项式定义为 `0xA001`，同样通过查表形式执行。协议层只是调用 `crc_8` 与 `crc_16`，并未自行维护另一套校验逻辑。Sources: [crc8.h](Modules/algorithm/crc/crc8.h#L4-L9), [crc8.c](Modules/algorithm/crc/crc8.c#L35-L61), [crc16.h](Modules/algorithm/crc/crc16.h#L3-L12), [crc16.c](Modules/algorithm/crc/crc16.c#L14-L29), [crc16.c](Modules/algorithm/crc/crc16.c#L80-L100)

下表总结了双 CRC 在当前协议中的职责分配。Sources: [seasky_protocol.c](Modules/master_machine/seasky_protocol.c#L18-L49), [seasky_protocol.c](Modules/master_machine/seasky_protocol.c#L51-L66), [seasky_protocol.c](Modules/master_machine/seasky_protocol.c#L103-L108)

| 校验层级 | 覆盖范围 | 写入位置 | 接收时机 | 作用 |
|---|---|---|---|---|
| CRC8 | 帧头前 3 字节：SOF + data_length | 字节 3 | 解析头部前 | 快速验证帧头 |
| CRC16 | 整包除最后 2 字节外的全部内容 | 帧尾最后 2 字节 | 提取 payload 前 | 验证整帧完整性 |

为了帮助理解接收顺序，下图把双 CRC 的判定过程画成了一个顺序图。Sources: [seasky_protocol.c](Modules/master_machine/seasky_protocol.c#L51-L66), [seasky_protocol.c](Modules/master_machine/seasky_protocol.c#L114-L132)

```mermaid
sequenceDiagram
    participant RX as 原始接收缓冲区
    participant P as protocol_heade_Check
    participant C8 as CRC8_Check_Sum
    participant C16 as CRC16_Check_Sum
    participant M as master_process

    RX->>P: 检查 SOF == 0xA5
    P->>C8: 校验前 4 字节中的 CRC8
    C8-->>P: 通过 / 失败
    alt 帧头通过
        P-->>M: 得到 data_length 与 cmd_id
        M->>C16: 按 OFFSET_BYTE + data_length 校验整包
        C16-->>M: 通过 / 失败
        alt 整包通过
            M->>M: 提取 flags_register
            M->>M: memcpy float 数据到结构体
        else 整包失败
            M-->>M: 丢弃该帧
        end
    else 帧头失败
        M-->>M: 丢弃该帧
    end
```

## 打包与解包的真实字节路径

`get_protocol_send_data` 的打包逻辑非常直接：先根据 `float_length * 4 + 2` 计算数据段长度，其中额外的 `2` 来自 `flags_register`；随后把命令字和标志位按低字节在前写入，再通过循环把每个 float 的原始 4 字节逐个复制到缓冲区。这里没有任何结构体整体序列化，也没有类型标签，协议完全依赖双方预先约定的字段顺序。Sources: [seasky_protocol.c](Modules/master_machine/seasky_protocol.c#L72-L108), [湖南大学RoboMaster电控组通信协议.md](Modules/master_machine/湖南大学RoboMaster电控组通信协议.md#L43-L49)

解包过程同样保持“最小解释”。`get_protocol_info` 只负责做两次 CRC 校验、解析 `flags_register`、把 `rx_buf + 8` 起始的数据区拷贝到调用者提供的缓存，然后返回 `cmd_id`。这意味着**命令字解释、标志位语义拆解、数据类型约束都不在协议层内部完成**，而是留给上层处理。Sources: [seasky_protocol.c](Modules/master_machine/seasky_protocol.c#L114-L132)

这一点在 `master_process` 里看得更清楚：`DecodeVision` 只调用 `get_protocol_info` 并留下 `// TODO: code to resolve flag_register;` 注释；发送时 `VisionSend` 也暂时把 `flag_register` 写成固定值 `30 << 8 | 0b00000001`，注释同样写着 `// TODO: code to set flag_register`。因此，当前仓库中**协议骨架是完整的，但 flags 的业务编码/解码仍是待补全状态**。Sources: [master_process.c](Modules/master_machine/master_process.c#L68-L74), [master_process.c](Modules/master_machine/master_process.c#L101-L111), [master_process.md](Modules/master_machine/master_process.md#L5-L8)

下表把“已经实现的协议职责”和“明确留作 TODO 的业务职责”分开列出，便于联调时判断问题所在。Sources: [seasky_protocol.c](Modules/master_machine/seasky_protocol.c#L72-L132), [master_process.c](Modules/master_machine/master_process.c#L68-L74), [master_process.c](Modules/master_machine/master_process.c#L105-L111)

| 层次 | 已实现内容 | 当前状态 |
|---|---|---|
| 协议层 | SOF、长度、CRC8、CRC16、cmd_id、flags、float 数据打包解包 | 已实现 |
| 接收业务层 | 接收回调、daemon 喂狗、结构体缓存写入 | 已实现 |
| flags 解码 | 从 `flags_register` 还原 fire/target 等枚举 | 留有 TODO |
| flags 编码 | 把颜色/模式/弹速编码进 `flag_register` | 留有 TODO |

## 发送链路：业务结构体如何落到一帧字节流

发送前，业务代码通过 `VisionSetFlag` 写入 `enemy_color`、`work_mode`、`bullet_speed`，通过 `VisionSetAltitude` 写入 `yaw`、`pitch`、`roll`。这两个函数只改写 `send_data` 静态结构体，并不立即发送，因此视觉报文的组帧时机完全由后续 `VisionSend` 控制。Sources: [master_process.c](Modules/master_machine/master_process.c#L23-L35)

真正发送时，`VisionSend` 使用三个 `static` 本地变量：`flag_register`、`send_buff[VISION_SEND_SIZE]`、`tx_len`。代码注释明确解释了原因：为了保证 DMA 或异步发送尚未结束时，函数退出后缓冲区不会失效。随后它调用 `get_protocol_send_data(0x02, flag_register, &send_data.yaw, 3, send_buff, &tx_len)` 完成组帧，再通过 `USARTSend(..., USART_TRANSFER_DMA)` 或 `USBTransmit` 发出。Sources: [master_process.c](Modules/master_machine/master_process.c#L95-L116), [master_process.c](Modules/master_machine/master_process.c#L150-L159)

UART 分支旁的注释还给出了一个很关键的实现背景：由于 HAL 库在“DMA 接收 + 同时发送”场景下可能因 `__HAL_LOCK()` 发生死锁，代码选择**接收走 DMA、发送走 IT 或受控方式**来规避无法重新进入接收中断的问题；并指出如果依赖 daemon 做恢复，也可以容忍使用 DMA 发送。这里记录的是作者在本仓库中的实际设计取舍，而不是抽象通信理论。Sources: [master_process.c](Modules/master_machine/master_process.c#L37-L55), [master_process.c](Modules/master_machine/master_process.c#L112-L116)

## 接收链路：回调解包 + 在线刷新

UART 版本中，`VisionInit` 先构造 `USART_Init_Config_s`，把 `DecodeVision` 注册为 `module_callback`，接收缓冲区大小设置为 `VISION_RECV_SIZE`，再通过 `USARTRegister` 获得 `vision_usart_instance`。这说明视觉模块并不直接处理中断，而是依赖 BSP 层封装好的 USART 实例在接收完成时回调业务解码函数。Sources: [master_process.c](Modules/master_machine/master_process.c#L76-L83)

UART 版 `DecodeVision` 的顺序是：先声明 `flag_register`，接着调用 `DaemonReload(vision_daemon_instance)` 喂狗，再调用 `get_protocol_info(vision_usart_instance->recv_buff, &flag_register, (uint8_t *)&recv_data.pitch)` 解包数据。只要回调被触发，就会刷新在线计数；而真正是否接受这帧，则由 `get_protocol_info` 内部的双 CRC 结果决定。Sources: [master_process.c](Modules/master_machine/master_process.c#L68-L74), [seasky_protocol.c](Modules/master_machine/seasky_protocol.c#L114-L132)

VCP 版本保留了与 UART 近似的接口形状：`VisionInit` 通过 `USBInit` 获取接收缓冲区，`VisionSend` 通过 `USBTransmit` 发包，`DecodeVision(uint16_t recv_len)` 使用同一个 `get_protocol_info` 解包。需要注意的是，在当前可见代码里，VCP 版 `DecodeVision` 中**没有看到 `DaemonReload` 调用**，但仍然注册了 daemon 实例。这里能确认的是“注册存在、解包存在、回调存在”；至于 VCP 在线状态在运行时如何保持，当前页不做超出代码证据的推断。Sources: [master_process.c](Modules/master_machine/master_process.c#L120-L160)

## 离线检测：一个基于计数器的在线/离线状态机

`daemon` 模块的数据结构表明，它并不是传统硬件看门狗，而是一个**软件在线性检测器**。每个实例都有 `reload_count`、`temp_count`、`is_online`、`pending_event`、`owner_id` 等字段；外部在收到新数据或执行关键动作时调用 `DaemonReload` 重装计数，RTOS 周期任务 `DaemonTask` 则按固定周期递减 `temp_count` 并在计数归零时切换到离线状态。Sources: [daemon.h](Modules/daemon/daemon.h#L22-L72), [daemon.c](Modules/daemon/daemon.c#L28-L79), [daemon.c](Modules/daemon/daemon.c#L92-L137)

事件模型也写得很明确：当在线实例超时，`pending_event` 被置为 `DAEMON_EVENT_OFFLINE_ENTER`；当离线实例再次被 `DaemonReload`，它会转为在线并置 `DAEMON_EVENT_ONLINE_RECOVER`；若配置了提醒周期，还可周期性产生 `DAEMON_EVENT_OFFLINE_REMIND`。最终这些事件会在 `DaemonTask` 中通过 `DaemonEmitEvent` 回调给模块自身。Sources: [daemon.h](Modules/daemon/daemon.h#L28-L36), [daemon.c](Modules/daemon/daemon.c#L20-L26), [daemon.c](Modules/daemon/daemon.c#L71-L79), [daemon.c](Modules/daemon/daemon.c#L107-L135)

视觉模块在 `VisionInit` 中为自己注册了一个 daemon。UART 版把 `owner_id` 设为 `vision_usart_instance`，`reload_count` 设为 `10`；VCP 版把 `owner_id` 设为 `NULL`，`reload_count` 设为 `5`，并在注释中标明 `5` 对应 `50ms`。配合 `daemon.h` 中 `DAEMON_TASK_PERIOD_MS 10U` 的定义，可以直接验证这些数字确实是以 10ms 为粒度的倒计时。Sources: [master_process.c](Modules/master_machine/master_process.c#L84-L90), [master_process.c](Modules/master_machine/master_process.c#L139-L145), [daemon.h](Modules/daemon/daemon.h#L22-L27)

下图展示了视觉通信离线恢复的事件流。Sources: [master_process.c](Modules/master_machine/master_process.c#L37-L55), [master_process.c](Modules/master_machine/master_process.c#L68-L90), [daemon.c](Modules/daemon/daemon.c#L63-L137)

```mermaid
stateDiagram-v2
    [*] --> 在线等待
    在线等待 --> 在线等待: 接收到视觉数据\nDaemonReload()
    在线等待 --> 离线进入: temp_count 递减到 0
    离线进入 --> 执行离线回调: DAEMON_EVENT_OFFLINE_ENTER
    执行离线回调 --> 重启通信服务: UART 分支调用 USARTServiceInit()
    重启通信服务 --> 等待新数据
    等待新数据 --> 在线恢复: 再次收到数据并 Reload
    在线恢复 --> 在线等待: DAEMON_EVENT_ONLINE_RECOVER
```

## 离线恢复：不是“重连协议”，而是“重启接收服务”

视觉离线回调 `VisionOfflineCallback` 的行为非常具体：它只在事件为 `DAEMON_EVENT_OFFLINE_ENTER` 时执行，UART 分支下调用 `USARTServiceInit(vision_usart_instance)`，并打印日志 `"[vision] vision offline, restart communication."`。因此，本仓库中的“离线恢复”不是高层握手重连，也不是清空重建整个视觉模块，而是**针对串口接收服务进行一次重新启动**。Sources: [master_process.c](Modules/master_machine/master_process.c#L37-L55)

代码注释同时说明了触发这一设计的原因：在 HAL 库中，串口开启 DMA 接收后若同时发送，有概率因 `__HAL_LOCK()` 造成死锁，进而无法进入接收中断；因此作者通过 daemon 观察“是否持续收到更新”，一旦掉线就重新调用服务启动函数来恢复接收。这个机制的恢复目标不是数据内容，而是**中断/接收链路本身**。Sources: [master_process.c](Modules/master_machine/master_process.c#L37-L44)

换句话说，双 CRC 与 daemon 解决的是两个不同问题：CRC 处理“这帧对不对”，daemon 处理“链路还活着吗”。前者在每一帧内部工作，后者在多帧的时间序列上工作；前者决定是否接受数据，后者决定是否重启通信服务。Sources: [seasky_protocol.c](Modules/master_machine/seasky_protocol.c#L114-L132), [daemon.c](Modules/daemon/daemon.c#L92-L137), [master_process.c](Modules/master_machine/master_process.c#L37-L55)

## 一个完整收发周期的代码级交互

如果把一次“正常接收 + 可能恢复”的周期压缩成代码级步骤，那么顺序是：底层传输层收到字节流并触发 `DecodeVision`；`DecodeVision` 在 UART 路径下先喂狗，再调用 `get_protocol_info`；`get_protocol_info` 先校验 SOF 和 CRC8，再根据长度校验 CRC16，成功后回填 `flags_register` 和 float 数据；只要后续接收持续到来，daemon 计数器就会不断重装，否则 `DaemonTask` 会在超时后投递离线事件，由视觉模块的回调重启串口服务。Sources: [master_process.c](Modules/master_machine/master_process.c#L68-L90), [seasky_protocol.c](Modules/master_machine/seasky_protocol.c#L51-L132), [daemon.c](Modules/daemon/daemon.c#L63-L137)

下表把这个周期拆成“数据正确性”和“链路存活性”两个维度，便于调试时定位现象。Sources: [seasky_protocol.c](Modules/master_machine/seasky_protocol.c#L23-L49), [master_process.c](Modules/master_machine/master_process.c#L68-L74), [daemon.c](Modules/daemon/daemon.c#L92-L137)

| 观察现象 | 首先对应的机制 | 代码入口 |
|---|---|---|
| 收到回调但 `recv_data` 不更新 | SOF / CRC8 / CRC16 校验失败 | `get_protocol_info()` |
| 长时间没有任何新帧 | daemon 计数超时 | `DaemonTask()` |
| 日志提示 vision offline | 离线事件已进入回调 | `VisionOfflineCallback()` |
| 发送长度不是固定 36 字节 | 动态由 `tx_len` 计算 | `get_protocol_send_data()` |

## 当前实现的边界与联调时应注意的事实

当前代码已经稳定提供了**二进制帧格式、双 CRC 校验、发送/接收封装、UART/VCP 两种介质入口、daemon 离线恢复钩子**，这是视觉链路能够工作的骨架。Sources: [README.md](Modules/master_machine/README.md#L7-L21), [master_process.c](Modules/master_machine/master_process.c#L76-L116), [master_process.c](Modules/master_machine/master_process.c#L132-L160)

但也有两个必须正视的边界。第一，`flags_register` 的接收解析和发送设置都在代码中保留了 TODO，所以当前文档只能确认“flags 存在且占 16 位”，不能把业务位定义写成既成事实。第二，协议层的数据区本质上是按 float 原始字节直接拷贝，因此双方必须预先约定字段顺序和数量，代码中没有自描述元数据。Sources: [master_process.c](Modules/master_machine/master_process.c#L68-L74), [master_process.c](Modules/master_machine/master_process.c#L105-L111), [seasky_protocol.c](Modules/master_machine/seasky_protocol.c#L97-L101), [湖南大学RoboMaster电控组通信协议.md](Modules/master_machine/湖南大学RoboMaster电控组通信协议.md#L64-L74)

如果你接下来要继续阅读与本页紧密相关的内容，建议先看 [上位机协议、PID 分配表与序列化数据结构](27-shang-wei-ji-xie-yi-pid-fen-pei-biao-yu-xu-lie-hua-shu-ju-jie-gou) 了解更广义的上位机数据组织，再看 [通信管理器的协议层与传输层解耦设计](26-tong-xin-guan-li-qi-de-xie-yi-ceng-yu-chuan-shu-ceng-jie-ou-she-ji) 对照本页的“协议/传输分层”思想；若你的目标是实际接线联调，则更适合回到 [视觉上位机通信模块的快速接入](11-shi-jue-shang-wei-ji-tong-xin-mo-kuai-de-kuai-su-jie-ru)。Sources: [master_process.h](Modules/master_machine/master_process.h#L84-L113), [README.md](Modules/master_machine/README.md#L132-L180)