本页只解决一件事：**让 MCU 端与 PC/上位机之间的最小通信闭环先跑起来**。在当前仓库里，这条链路的最直接实现落在 `Modules/master_machine`：它暴露 `VisionInit`、`VisionSetFlag`、`VisionSetAltitude`、`VisionSend` 四个入口，底层依赖 `seasky_protocol` 做打包/解包，UART 路径再通过 `BSP/usart` 完成收发，并用 `daemon` 做离线恢复。本页不展开更完整的视觉协议设计，也不讨论更通用的通信管理器，只聚焦“先通起来”。Sources: [master_process.h](Modules/master_machine/master_process.h#L4-L5), [master_process.h](Modules/master_machine/master_process.h#L84-L112), [master_process.c](Modules/master_machine/master_process.c#L17-L21), [master_process.c](Modules/master_machine/master_process.c#L76-L116), [seasky_protocol.h](Modules/master_machine/seasky_protocol.h#L7-L35)

## 先看清最小链路长什么样

从第一性原理看，这条链路包含四段：**应用层准备发送数据**、**协议层打包**、**串口/USB 传输**、**接收后回调解包并写回共享结构体**。当前代码中，发送方向由 `VisionSetFlag` 和 `VisionSetAltitude` 填充 `send_data`，`VisionSend` 再调用 `get_protocol_send_data` 生成协议帧并发送；接收方向则在 `DecodeVision` 中调用 `get_protocol_info`，把接收到的浮点数据写入 `recv_data.pitch` 开始的连续内存区域。Sources: [master_process.c](Modules/master_machine/master_process.c#L23-L35), [master_process.c](Modules/master_machine/master_process.c#L68-L74), [master_process.c](Modules/master_machine/master_process.c#L101-L116), [seasky_protocol.c](Modules/master_machine/seasky_protocol.c#L72-L109), [seasky_protocol.c](Modules/master_machine/seasky_protocol.c#L114-L133)

在 UART 分支中，`VisionInit` 会注册一个 `USARTInstance`，设置接收缓冲区大小为 `VISION_RECV_SIZE`，并把解析回调挂到 USART 中间层；同时它还注册一个 `DaemonInstance`，用来在一段时间内收不到新包时触发离线回调，重新启动串口接收服务。因此，“最小联调”不是单纯的收发 API 调用，而是**收发 + 回调 + 在线检测**三件事同时成立。Sources: [master_process.h](Modules/master_machine/master_process.h#L7-L8), [master_process.c](Modules/master_machine/master_process.c#L76-L93), [daemon.h](Modules/daemon/daemon.h#L28-L36), [daemon.h](Modules/daemon/daemon.h#L81-L106)

下面这张图可以把最小闭环直接看成一条链路。Sources: [master_process.c](Modules/master_machine/master_process.c#L23-L35), [master_process.c](Modules/master_machine/master_process.c#L68-L93), [master_process.c](Modules/master_machine/master_process.c#L101-L116), [bsp_usart.c](BSP/usart/bsp_usart.c#L41-L49), [bsp_usart.c](BSP/usart/bsp_usart.c#L155-L179), [daemon.c](Modules/daemon/daemon.c#L63-L79), [daemon.c](Modules/daemon/daemon.c#L92-L137)

```mermaid
flowchart LR
    A[应用层调用 VisionInit] --> B[注册 USARTInstance]
    A --> C[注册 DaemonInstance]
    D[应用层调用 VisionSetFlag / VisionSetAltitude] --> E[更新 send_data]
    E --> F[VisionSend]
    F --> G[get_protocol_send_data 打包 seasky 帧]
    G --> H[USARTSend / USBTransmit]
    H --> I[上位机]

    I --> J[串口收到数据]
    J --> K[HAL_UARTEx_RxEventCallback]
    K --> L[模块回调 DecodeVision]
    L --> M[get_protocol_info 解包]
    M --> N[写入 recv_data]
    L --> O[DaemonReload 喂狗]

    P[DaemonTask 100Hz] --> Q{超时?}
    Q -- 是 --> R[VisionOfflineCallback]
    R --> S[USARTServiceInit 重启接收]
```

## 你最少需要认识的文件

如果你只想把链路跑通，核心文件并不多：`master_process.h/.c` 提供上层接口与状态结构体；`seasky_protocol.h/.c` 负责协议帧格式与 CRC 校验；`bsp_usart.h/.c` 负责 UART 实例注册、发送、DMA+IDLE 接收回调；`daemon.h/.c` 负责在线检测；`APP/robot_task.h` 则保证 `DaemonTask()` 真的以 100Hz 跑起来。Sources: [master_process.h](Modules/master_machine/master_process.h#L4-L5), [master_process.c](Modules/master_machine/master_process.c#L11-L16), [seasky_protocol.h](Modules/master_machine/seasky_protocol.h#L7-L35), [bsp_usart.h](BSP/usart/bsp_usart.h#L34-L63), [bsp_usart.c](BSP/usart/bsp_usart.c#L60-L87), [daemon.h](Modules/daemon/daemon.h#L74-L106), [APP/robot_task.h](APP/robot_task.h#L113-L145)

```text
最小联调相关文件
├── Modules/master_machine
│   ├── master_process.h
│   ├── master_process.c
│   ├── seasky_protocol.h
│   └── seasky_protocol.c
├── BSP/usart
│   ├── bsp_usart.h
│   └── bsp_usart.c
├── Modules/daemon
│   ├── daemon.h
│   └── daemon.c
└── APP
    └── robot_task.h
```

## 联调前先做 4 个检查

### 1）确认你走的是哪条传输路径

`master_process.c` 同时提供了 `VISION_USE_UART` 和 `VISION_USE_VCP` 两个编译分支；README 也明确要求二选一。也就是说，最小联调的第一步不是写业务逻辑，而是先确认本地编译配置到底进了哪个分支，否则你会看到同名 API 存在，但实际走的底层传输完全不同。Sources: [master_process.c](Modules/master_machine/master_process.c#L51-L57), [master_process.c](Modules/master_machine/master_process.c#L118-L162), [README.md](Modules/master_machine/README.md#L220-L230)

### 2）确认守护任务真的在跑

视觉通信的在线检测不在 `master_process` 内部单独起线程，而是依赖系统的 `DaemonTask()` 周期调用。仓库里这个任务被放在 `StartDAEMONTASK` 中，以 `osDelay(10)` 的节拍运行，也就是 100Hz；而 `daemon.h` 里同样把周期定义成 `DAEMON_TASK_PERIOD_MS 10U`。如果这个任务没跑，离线恢复机制就不会生效。Sources: [APP/robot_task.h](APP/robot_task.h#L113-L145), [daemon.h](Modules/daemon/daemon.h#L22-L27), [daemon.h](Modules/daemon/daemon.h#L101-L106)

### 3）确认 UART 句柄与缓冲区大小

`VisionInit` 的接口需要一个 `UART_HandleTypeDef *`，头文件注释直接说明视觉通信在 C 板上一般用某个 USART 口；UART 分支初始化时把 `recv_buff_size` 设为 `VISION_RECV_SIZE`，其值是 `18u`。这意味着最小联调时，**上位机发来的单帧长度必须与 MCU 侧接收预期对齐**，否则即使链路物理层通了，解析层也可能得不到稳定结果。Sources: [master_process.h](Modules/master_machine/master_process.h#L7-L8), [master_process.h](Modules/master_machine/master_process.h#L84-L90), [master_process.c](Modules/master_machine/master_process.c#L76-L83), [README.md](Modules/master_machine/README.md#L240-L254)

### 4）先检查接口是否已对齐

这里有一个非常关键的代码考古结论：`bsp_usart.h` 里把模块回调定义为 `void (*)(void* instance, uint8_t* data, uint16_t len)`，并且 `HAL_UARTEx_RxEventCallback` 也按这个签名去调用；但 `master_process.c` 里 UART 分支的 `DecodeVision` 当前被定义成**无参函数**。这说明在你本地分支里，最小联调前必须先确认两边接口是否已同步，否则链路文档是对的，代码接口却未必能直接接上。Sources: [bsp_usart.h](BSP/usart/bsp_usart.h#L34-L35), [bsp_usart.h](BSP/usart/bsp_usart.h#L56-L63), [bsp_usart.c](BSP/usart/bsp_usart.c#L163-L176), [master_process.c](Modules/master_machine/master_process.c#L68-L74)

## 最小联调步骤

### 步骤 1：包含头文件并初始化模块

README 给出的最小使用方式非常直接：先包含 `master_process.h`，再准备实际使用的 UART 句柄，然后调用 `VisionInit(&huart1)` 拿到一个 `Vision_Recv_s *` 指针。这个返回值很重要，因为后续接收数据不是通过消息中心转发，而是直接写到这个静态结构体里，再把地址返回给应用层持有。Sources: [README.md](Modules/master_machine/README.md#L234-L254), [master_process.c](Modules/master_machine/master_process.c#L19-L21), [master_process.c](Modules/master_machine/master_process.c#L76-L93)

### 步骤 2：先把发送侧的静态字段设好

最小联调时，发送侧至少要把敌方颜色、工作模式、弹速这三个标志位设好，再把姿态角 `yaw/pitch/roll` 周期性写入。代码层面分别对应 `VisionSetFlag` 与 `VisionSetAltitude`；它们只是把数据写进模块内部的 `send_data`，真正发包还没开始。Sources: [master_process.c](Modules/master_machine/master_process.c#L23-L35), [master_process.h](Modules/master_machine/master_process.h#L97-L112)

### 步骤 3：在周期任务里调用 `VisionSend`

真正的发送动作发生在 `VisionSend`。该函数会构造 `flag_register`，再调用 `get_protocol_send_data(0x02, ...)` 打包，最后通过 `USARTSend` 或 `USBTransmit` 发出去。对于“最小联调”来说，只要你能稳定周期性调用这个函数，并在上位机侧看到合法帧，就说明发送半链路已经通了。Sources: [master_process.c](Modules/master_machine/master_process.c#L101-L116), [master_process.c](Modules/master_machine/master_process.c#L150-L159), [seasky_protocol.c](Modules/master_machine/seasky_protocol.c#L72-L109)

### 步骤 4：观察接收结构体是否被刷新

接收半链路的判断标准更简单：上位机发包后，`DecodeVision` 会先 `DaemonReload`，然后调用 `get_protocol_info`，把接收到的浮点数据写入 `recv_data.pitch` 开始的连续区域；应用层持有的 `Vision_Recv_s *` 指针看到内容变化，说明“收包 → 回调 → 解包 → 写结构体”这一整段已经打通。Sources: [master_process.c](Modules/master_machine/master_process.c#L68-L74), [master_process.c](Modules/master_machine/master_process.c#L76-L93), [seasky_protocol.c](Modules/master_machine/seasky_protocol.c#L114-L133)

### 步骤 5：让离线恢复路径也跑一次

最小联调不要只验证“在线时能收发”，还要刻意停掉上位机发送，观察是否进入离线回调。UART 分支里，离线事件发生时会调用 `USARTServiceInit(vision_usart_instance)` 重启接收服务，并打印 warning；而这个离线判定由 `reload_count` 和 `DaemonTask()` 的周期共同决定。UART 分支当前把 `reload_count` 设为 `10`，配合 10ms 周期，意味着大约 **100ms 无新数据** 就会判离线。Sources: [master_process.c](Modules/master_machine/master_process.c#L44-L55), [master_process.c](Modules/master_machine/master_process.c#L84-L90), [daemon.c](Modules/daemon/daemon.c#L92-L137), [daemon.h](Modules/daemon/daemon.h#L23-L24)

下面这张流程图适合作为“最小联调执行顺序”。Sources: [README.md](Modules/master_machine/README.md#L246-L308), [master_process.c](Modules/master_machine/master_process.c#L76-L116), [APP/robot_task.h](APP/robot_task.h#L113-L145)

```mermaid
flowchart TD
    A[选择 VISION_USE_UART 或 VISION_USE_VCP] --> B[包含 master_process.h]
    B --> C[调用 VisionInit 获取 Vision_Recv_s*]
    C --> D[调用 VisionSetFlag 设置颜色/模式/弹速]
    D --> E[周期调用 VisionSetAltitude]
    E --> F[周期调用 VisionSend]
    F --> G[上位机观察是否收到合法帧]
    G --> H[上位机回发测试帧]
    H --> I[MCU 侧检查 vision_data 是否更新]
    I --> J[暂停上位机发送]
    J --> K[观察 Daemon 是否触发离线恢复]
```

## 最小接入前后，对比看最清楚

在“未接入”状态下，你的应用侧还没有初始化通信模块，也没有拿到接收数据指针；在“最小接入后”状态下，至少应出现 `VisionInit`、`VisionSetFlag`、`VisionSetAltitude`、`VisionSend` 这四类调用点。下面的对比表直接对应 README 的最小示例和头文件公开 API。Sources: [README.md](Modules/master_machine/README.md#L234-L308), [master_process.h](Modules/master_machine/master_process.h#L84-L112)

| 状态 | 代码骨架 | 目的 |
|---|---|---|
| 接入前 | 仅有普通业务循环，没有 `master_process.h`、没有 `VisionInit` | 通信链路尚未建立 |
| 接入后 | `Vision_Recv_s *vision_data = VisionInit(&huart1);` | 建立模块实例并获得接收视图 |
| 接入后 | `VisionSetFlag(...);` | 写入发送侧固定标志 |
| 接入后 | `VisionSetAltitude(yaw, pitch, roll);` | 更新发送姿态数据 |
| 接入后 | `VisionSend();` | 真正发出一帧协议包 |
| 接入后 | 读取 `vision_data->pitch / yaw / target_state` | 消费上位机回传数据 |

如果你更关心“调用顺序”，README 中给出的最小骨架是：初始化一次，循环内先读 `vision_data`，再更新姿态，最后 `VisionSend()`。这和当前实现是一致的，因为 `VisionSend` 本身不接受参数，而是直接发送模块内部静态 `send_data`。Sources: [README.md](Modules/master_machine/README.md#L248-L308), [master_process.h](Modules/master_machine/master_process.h#L89-L112), [master_process.c](Modules/master_machine/master_process.c#L19-L20), [master_process.c](Modules/master_machine/master_process.c#L101-L116)

## 当前“最小联调”真正能验证到什么程度

这里要特别注意：**当前代码并没有把接收标志位完整解析到 `fire_mode / target_state / target_type`**。在 UART 与 VCP 两个分支的 `DecodeVision` 中，都只有 `get_protocol_info(...);` 和 `// TODO: code to resolve flag_register;`。因此，本页所说的“最小联调成功”，更准确地说是：**协议帧能收发、CRC 路径能走通、浮点载荷能进入 `recv_data`、离线恢复能触发**；但不能把“高层语义字段已经完整可用”也视为已验证。Sources: [master_process.c](Modules/master_machine/master_process.c#L63-L74), [master_process.c](Modules/master_machine/master_process.c#L125-L130)

发送侧也有一个值得提前说明的限制：`VisionSend` 里当前把 `flag_register` 固定为 `30 << 8 | 0b00000001`，并没有根据 `send_data.enemy_color / work_mode / bullet_speed` 动态编码；代码里同样留着 `// TODO: code to set flag_register`。所以最小联调阶段，上位机更适合先验证**帧格式、长度、CRC 与 3 个浮点姿态字段**，不要过早假设标志位语义已经齐备。Sources: [master_process.c](Modules/master_machine/master_process.c#L105-L112), [seasky_protocol.c](Modules/master_machine/seasky_protocol.c#L82-L109)

## 你应该观察哪些“成功信号”

为了避免把“串口打开了”误判成“链路联调成功”，建议按下面四类信号验收。Sources: [master_process.c](Modules/master_machine/master_process.c#L68-L74), [master_process.c](Modules/master_machine/master_process.c#L101-L116), [seasky_protocol.c](Modules/master_machine/seasky_protocol.c#L72-L109), [daemon.c](Modules/daemon/daemon.c#L63-L79), [daemon.c](Modules/daemon/daemon.c#L92-L137)

| 验收项 | 观察点 | 代码依据 |
|---|---|---|
| 发送成功 | 上位机能收到 `VisionSend` 发出的 seasky 帧 | `get_protocol_send_data` + `USARTSend/USBTransmit` |
| 接收成功 | `Vision_Recv_s*` 指向的数据发生变化 | `get_protocol_info` 将数据拷入 `recv_data` |
| 在线检测成功 | 持续收包时不触发离线 | `DecodeVision` 中有 `DaemonReload` |
| 离线恢复成功 | 停止发包后触发离线回调并重启接收 | `VisionOfflineCallback` 调用 `USARTServiceInit` |

## 最常见的联调问题

### 问题排查表

当前仓库代码本身就暴露出几处容易卡住最小联调的点，下面这张表建议你按顺序排查。Sources: [master_process.c](Modules/master_machine/master_process.c#L39-L55), [master_process.c](Modules/master_machine/master_process.c#L63-L74), [master_process.c](Modules/master_machine/master_process.c#L101-L116), [bsp_usart.h](BSP/usart/bsp_usart.h#L34-L35), [bsp_usart.c](BSP/usart/bsp_usart.c#L155-L179), [daemon.h](Modules/daemon/daemon.h#L23-L24), [APP/robot_task.h](APP/robot_task.h#L121-L143)

| 现象 | 优先检查项 | 为什么 |
|---|---|---|
| 完全收不到数据 | `DecodeVision` 与 `bsp_usart` 回调签名是否一致 | 当前代码接口定义存在不对齐迹象 |
| 上位机能收、MCU 侧不更新 | 接收帧长度是否与 `VISION_RECV_SIZE=18u` 对齐 | UART 注册时就是按这个长度开接收 |
| 经常离线 | `DaemonTask()` 是否真的 100Hz 运行；上位机发送周期是否超过约 100ms | `reload_count=10`，周期 10ms |
| 发送后接收异常 | 注意当前代码注释与发送模式不一致 | 注释说应使用 IT，代码实际传入 `USART_TRANSFER_DMA` |
| 收到包但高层状态字段没意义 | 不要先依赖 `fire_mode / target_state / target_type` | 标志位解析仍是 TODO |

### 一个必须知道的实现细节

`VisionSend` 里的注释说明“和视觉通信使用 IT，防止和接收使用的 DMA 冲突”，但实际代码传给 `USARTSend` 的模式却是 `USART_TRANSFER_DMA`。这不是文档问题，而是当前实现与注释不一致。做最小联调时，你至少要意识到：**如果出现收发互相影响，这里是首要怀疑点之一**。Sources: [master_process.c](Modules/master_machine/master_process.c#L101-L116), [bsp_usart.h](BSP/usart/bsp_usart.h#L38-L44), [bsp_usart.c](BSP/usart/bsp_usart.c#L102-L125)

## 一页内的最小操作清单

如果你只需要一个可执行的检查顺序，可以直接照下面做：先确定 `VISION_USE_UART` 或 `VISION_USE_VCP`；在应用初始化里调用 `VisionInit` 保存返回指针；初始化后调用一次 `VisionSetFlag`；在周期循环里持续调用 `VisionSetAltitude` 与 `VisionSend`；在上位机侧回发测试帧；最后停发一小段时间，确认是否进入离线恢复。只要这六步都能观察到预期现象，这条最小通信链路就算联通。Sources: [README.md](Modules/master_machine/README.md#L220-L254), [README.md](Modules/master_machine/README.md#L256-L308), [master_process.c](Modules/master_machine/master_process.c#L76-L116), [master_process.c](Modules/master_machine/master_process.c#L44-L55)

## 下一步阅读建议

如果这条最小链路已经跑通，下一步最自然的阅读顺序是：先看 [视觉上位机通信模块的快速接入](11-shi-jue-shang-wei-ji-tong-xin-mo-kuai-de-kuai-su-jie-ru)，把最小联调扩展到具体业务接入；如果你想理解协议细节与字段设计，再看 [上位机协议、PID 分配表与序列化数据结构](27-shang-wei-ji-xie-yi-pid-fen-pei-biao-yu-xu-lie-hua-shu-ju-jie-gou) 与 [视觉通信协议、双 CRC 校验与离线恢复机制](28-shi-jue-tong-xin-xie-yi-shuang-crc-xiao-yan-yu-chi-xian-hui-fu-ji-zhi)；如果你发现问题出在系统任务和初始化顺序，则回看 [从 main 到整机初始化的启动链路](6-cong-main-dao-zheng-ji-chu-shi-hua-de-qi-dong-lian-lu) 和 [FreeRTOS 任务创建与推荐运行频率](7-freertos-ren-wu-chuang-jian-yu-tui-jian-yun-xing-pin-lu)。Sources: [master_process.h](Modules/master_machine/master_process.h#L84-L112), [APP/robot_task.h](APP/robot_task.h#L113-L145), [seasky_protocol.h](Modules/master_machine/seasky_protocol.h#L7-L35)