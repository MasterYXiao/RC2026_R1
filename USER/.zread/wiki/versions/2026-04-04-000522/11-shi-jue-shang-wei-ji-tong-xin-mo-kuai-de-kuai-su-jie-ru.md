本页只解决一件事：**把现有仓库中的视觉上位机通信模块接进你的应用，并形成“可初始化、可发、可收、可恢复”的最短业务闭环**。这里不展开更完整的协议设计，也不讨论更通用的通信框架，只围绕 `Modules/master_machine` 已经暴露出来的接口、依赖和接入顺序来说明“应用层应该怎么接”。如果你还没有跑通最小通信链路，建议先阅读 [PC/上位机通信链路的最小联调](10-pc-shang-wei-ji-tong-xin-lian-lu-de-zui-xiao-lian-diao)。Sources: [master_process.h](Modules/master_machine/master_process.h#L84-L112), [master_process.c](Modules/master_machine/master_process.c#L17-L21), [master_process.c](Modules/master_machine/master_process.c#L76-L116)

## 先建立正确心智模型：这个模块接入后会做什么

从应用层视角看，视觉模块的接入并不是“调用一次发送函数”这么简单，而是四件事同时成立：**初始化底层传输实例、持有接收数据视图、周期更新发送数据、依赖 daemon 完成离线恢复**。`VisionInit` 负责注册 USART/VCP 通道并返回 `Vision_Recv_s*`；`VisionSetFlag` 与 `VisionSetAltitude` 负责填充内部发送缓存；`VisionSend` 负责打包并发出一帧；接收回调 `DecodeVision` 则在收到数据时解包到 `recv_data`，同时调用 `DaemonReload` 维持在线状态。Sources: [master_process.c](Modules/master_machine/master_process.c#L23-L35), [master_process.c](Modules/master_machine/master_process.c#L68-L93), [master_process.c](Modules/master_machine/master_process.c#L101-L116), [master_process.c](Modules/master_machine/master_process.c#L123-L160)

在仓库结构里，快速接入真正涉及的核心文件并不多，建议先把它们对应关系看清，再下手改业务代码。Sources: [README.md](Modules/master_machine/README.md#L23-L32), [master_process.h](Modules/master_machine/master_process.h#L4-L8), [seasky_protocol.h](Modules/master_machine/seasky_protocol.h#L7-L35), [daemon.h](Modules/daemon/daemon.h#L81-L106), [bsp_usart.h](BSP/usart/bsp_usart.h#L69-L107)

```text
视觉快速接入相关文件
├── Modules/master_machine
│   ├── master_process.h      # 对外接口、枚举、收发结构体
│   ├── master_process.c      # 初始化、发送、接收回调、离线恢复
│   ├── seasky_protocol.h     # 协议接口
│   └── seasky_protocol.c     # 打包/解包与 CRC
├── BSP/usart
│   ├── bsp_usart.h           # USART 实例注册与发送接口
│   └── bsp_usart.c           # DMA+IDLE 接收回调与重启
├── Modules/daemon
│   ├── daemon.h
│   └── daemon.c
└── APP
    └── robot_task.h          # DaemonTask 100Hz 调度位置
```

下面这张图可以帮助你把“快速接入”理解成一条完整但很短的业务路径。Sources: [master_process.c](Modules/master_machine/master_process.c#L76-L116), [bsp_usart.c](BSP/usart/bsp_usart.c#L41-L49), [bsp_usart.c](BSP/usart/bsp_usart.c#L155-L179), [daemon.c](Modules/daemon/daemon.c#L63-L79), [APP/robot_task.h](APP/robot_task.h#L113-L145)

```mermaid
flowchart LR
    A[应用初始化] --> B[VisionInit]
    B --> C[注册 USARTInstance 或 USB 路径]
    B --> D[注册 DaemonInstance]
    B --> E[返回 Vision_Recv_s*]

    F[业务周期任务] --> G[VisionSetFlag]
    F --> H[VisionSetAltitude]
    G --> I[更新 send_data]
    H --> I
    I --> J[VisionSend]
    J --> K[get_protocol_send_data]
    K --> L[USARTSend / USBTransmit]
    L --> M[视觉上位机]

    M --> N[MCU 接收回调]
    N --> O[DecodeVision]
    O --> P[get_protocol_info]
    P --> Q[写入 recv_data]
    O --> R[DaemonReload]

    S[DaemonTask 100Hz] --> T{超时未喂狗?}
    T -- 是 --> U[VisionOfflineCallback]
    U --> V[重启接收服务]
```

## 接入前先确认 3 个前提

**第一，先确认你要走 UART 还是 VCP。** 当前 `master_process.c` 明确用 `#ifdef VISION_USE_UART` 和 `#ifdef VISION_USE_VCP` 分成两套实现，且两边都提供同名的 `VisionInit` 与 `VisionSend`。README 也把这两种通信方式列成二选一，因此快速接入的第一步不是写业务逻辑，而是先确认编译条件到底会进入哪条分支。Sources: [master_process.c](Modules/master_machine/master_process.c#L51-L57), [master_process.c](Modules/master_machine/master_process.c#L57-L118), [master_process.c](Modules/master_machine/master_process.c#L120-L162), [README.md](Modules/master_machine/README.md#L222-L230)

**第二，确认系统里的 `DaemonTask()` 确实在跑。** 视觉模块的在线检测并不会自己起任务，而是依赖系统守护任务周期调用。当前仓库里 `StartDAEMONTASK` 以 `osDelay(10)` 的节拍运行，在循环里执行 `DaemonTask()`；而视觉模块注册 daemon 时，UART 分支设置 `reload_count = 10`，也就是如果连续约 100ms 没有被 `DecodeVision` 喂狗，就会进入离线逻辑。Sources: [master_process.c](Modules/master_machine/master_process.c#L84-L90), [daemon.h](Modules/daemon/daemon.h#L22-L27), [daemon.h](Modules/daemon/daemon.h#L81-L106), [APP/robot_task.h](APP/robot_task.h#L113-L145)

**第三，确认你的接收帧长度与模块预期一致。** 头文件把 `VISION_RECV_SIZE` 定义为 `18u`，`VisionInit` 在 UART 分支注册 USART 时也直接把这个值填给 `recv_buff_size`。这意味着快速接入阶段，上位机发回来的单帧长度必须至少与当前实现的接收约束对齐，否则你可能看到串口有电气活动，但 `recv_data` 不会稳定刷新。Sources: [master_process.h](Modules/master_machine/master_process.h#L7-L8), [master_process.c](Modules/master_machine/master_process.c#L76-L83), [seasky_protocol.c](Modules/master_machine/seasky_protocol.c#L114-L132)

## 你需要掌握的 4 个接口

当前对外接口非常集中，快速接入时基本只围绕这 4 个函数展开。Sources: [master_process.h](Modules/master_machine/master_process.h#L84-L112)

| 接口 | 作用 | 什么时候调用 | 结果 |
|---|---|---|---|
| `VisionInit(UART_HandleTypeDef *_handle)` | 初始化视觉通信模块 | 应用初始化阶段，仅一次 | 返回 `Vision_Recv_s*` |
| `VisionSetFlag(enemy_color, work_mode, bullet_speed)` | 设置发送侧标志位语义 | 初始化后、模式变化时 | 更新内部 `send_data` |
| `VisionSetAltitude(yaw, pitch, roll)` | 设置发送姿态数据 | 周期任务中持续调用 | 更新内部 `send_data` |
| `VisionSend()` | 打包并发送一帧 | 周期任务中持续调用 | 数据经 UART/VCP 发出 |

Sources: [master_process.h](Modules/master_machine/master_process.h#L89-L112), [master_process.c](Modules/master_machine/master_process.c#L23-L35), [master_process.c](Modules/master_machine/master_process.c#L101-L116), [master_process.c](Modules/master_machine/master_process.c#L150-L159)

同时要明确两个结构体的角色分工：`Vision_Recv_s` 是应用层读取视觉回传数据的“接收视图”，`Vision_Send_s` 是模块内部发送缓存的抽象。前者由 `VisionInit` 返回指针给应用持有，后者不直接暴露给外部，而是通过 `VisionSetFlag` 和 `VisionSetAltitude` 间接写入。Sources: [master_process.h](Modules/master_machine/master_process.h#L38-L46), [master_process.h](Modules/master_machine/master_process.h#L72-L81), [master_process.c](Modules/master_machine/master_process.c#L19-L20), [master_process.c](Modules/master_machine/master_process.c#L23-L35), [master_process.c](Modules/master_machine/master_process.c#L92-L93)

## 快速接入步骤

### 步骤 1：在应用中包含头文件并准备串口句柄

如果你走的是 UART 路径，应用层首先需要能访问实际使用的 `UART_HandleTypeDef`，然后包含 `master_process.h`。README 给出的最小使用示例也是这样组织的。Sources: [README.md](Modules/master_machine/README.md#L234-L250), [master_process.h](Modules/master_machine/master_process.h#L4-L5), [master_process.h](Modules/master_machine/master_process.h#L84-L90)

```c
#include "master_process.h"

extern UART_HandleTypeDef huart1;
```

### 步骤 2：初始化模块并保存接收数据指针

初始化时调用 `VisionInit(&huart1)`，把返回的 `Vision_Recv_s *` 保存下来。这个返回值很关键，因为当前模块接收数据不是通过消息总线转发，而是直接写到静态 `recv_data` 中，再把它的地址提供给应用层使用。Sources: [README.md](Modules/master_machine/README.md#L246-L254), [master_process.c](Modules/master_machine/master_process.c#L19-L21), [master_process.c](Modules/master_machine/master_process.c#L76-L93)

```c
static Vision_Recv_s *vision_data;

void AppInit(void)
{
    vision_data = VisionInit(&huart1);
}
```

### 步骤 3：初始化后先设置一次发送侧固定信息

颜色、工作模式、弹速属于发送侧的“相对静态信息”，建议在初始化后先设置一次，后续只在模式切换时更新。当前模块专门提供了 `VisionSetFlag` 入口来完成这件事。Sources: [master_process.h](Modules/master_machine/master_process.h#L97-L104), [master_process.c](Modules/master_machine/master_process.c#L23-L28), [README.md](Modules/master_machine/README.md#L249-L254), [README.md](Modules/master_machine/README.md#L313-L337)

```c
void AppInit(void)
{
    vision_data = VisionInit(&huart1);
    VisionSetFlag(COLOR_RED, VISION_MODE_AIM, SMALL_AMU_18);
}
```

### 步骤 4：在周期任务里持续更新姿态并发送

真正的业务接入重点在这里：你的周期任务里要持续把当前姿态写入模块，然后调用 `VisionSend()` 周期发送。README 的最小示例也是“先读接收数据，再更新姿态，再发送”，这与当前实现完全一致，因为 `VisionSend()` 本身不接受参数，而是直接发送模块内部的静态 `send_data`。Sources: [README.md](Modules/master_machine/README.md#L256-L308), [master_process.h](Modules/master_machine/master_process.h#L95-L112), [master_process.c](Modules/master_machine/master_process.c#L30-L35), [master_process.c](Modules/master_machine/master_process.c#L101-L116)

```c
void AppTask(void)
{
    float yaw = get_current_yaw();
    float pitch = get_current_pitch();
    float roll = get_current_roll();

    VisionSetAltitude(yaw, pitch, roll);
    VisionSend();
}
```

### 步骤 5：在业务逻辑里读取 `vision_data`

只要接收链路正常，上位机发来的数据会经 `DecodeVision` 解包并写到 `recv_data`，应用层持有的 `vision_data` 就能读到刷新后的内容。当前结构体里已定义的接收字段包括 `fire_mode`、`target_state`、`target_type`、`pitch`、`yaw`。Sources: [master_process.h](Modules/master_machine/master_process.h#L11-L46), [master_process.c](Modules/master_machine/master_process.c#L68-L74), [seasky_protocol.c](Modules/master_machine/seasky_protocol.c#L122-L129)

```c
void AppTask(void)
{
    if (vision_data->target_state != NO_TARGET)
    {
        float target_pitch = vision_data->pitch;
        float target_yaw = vision_data->yaw;
        use_vision_target(target_yaw, target_pitch);
    }

    VisionSetAltitude(get_current_yaw(), get_current_pitch(), get_current_roll());
    VisionSend();
}
```

下面这张流程图适合作为“快速接入时的实际操作顺序”。Sources: [README.md](Modules/master_machine/README.md#L246-L308), [master_process.c](Modules/master_machine/master_process.c#L76-L116)

```mermaid
flowchart TD
    A[选择 UART 或 VCP 分支] --> B[包含 master_process.h]
    B --> C[调用 VisionInit]
    C --> D[保存 Vision_Recv_s*]
    D --> E[调用 VisionSetFlag 设置初始模式]
    E --> F[进入周期任务]
    F --> G[读取 vision_data 参与业务判断]
    G --> H[调用 VisionSetAltitude 更新姿态]
    H --> I[调用 VisionSend 发包]
    I --> J[上位机回发测试帧]
    J --> K[观察 vision_data 是否刷新]
    K --> L[暂停上位机发送]
    L --> M[确认离线恢复是否触发]
```

## 接入前后代码骨架对比

把“没接视觉”和“已完成最小接入”放在一起看，最容易抓住该加哪些调用点。Sources: [README.md](Modules/master_machine/README.md#L234-L308), [master_process.h](Modules/master_machine/master_process.h#L84-L112)

| 场景 | 接入前 | 接入后 |
|---|---|---|
| 头文件 | 无视觉模块头文件 | `#include "master_process.h"` |
| 初始化 | 无 | `vision_data = VisionInit(&huart1);` |
| 固定发送字段 | 无 | `VisionSetFlag(...);` |
| 周期发送姿态 | 无 | `VisionSetAltitude(yaw, pitch, roll);` |
| 实际发包 | 无 | `VisionSend();` |
| 读取回传数据 | 无 | `vision_data->pitch / yaw / target_state` |

Sources: [README.md](Modules/master_machine/README.md#L236-L254), [README.md](Modules/master_machine/README.md#L256-L308), [master_process.h](Modules/master_machine/master_process.h#L89-L112)

## 接入后你应该看到哪些“成功信号”

快速接入不能只看“编译通过”，而应至少观察到四类现象：发送侧有合法帧发出；接收侧 `vision_data` 有变化；持续收包时不会被判离线；停止收包后能触发离线恢复。只有这四类信号都出现，才能说明你接入的不是“单向发送函数”，而是一条完整的视觉通信模块。Sources: [master_process.c](Modules/master_machine/master_process.c#L44-L55), [master_process.c](Modules/master_machine/master_process.c#L68-L74), [master_process.c](Modules/master_machine/master_process.c#L101-L116), [bsp_usart.c](BSP/usart/bsp_usart.c#L155-L179), [daemon.c](Modules/daemon/daemon.c#L92-L137)

| 验收项 | 应观察到的现象 | 代码依据 |
|---|---|---|
| 初始化成功 | `VisionInit` 返回非空接收指针 | `VisionInit` 返回 `&recv_data` |
| 发送成功 | 上位机能收到一帧打包后的视觉数据 | `get_protocol_send_data` + `USARTSend/USBTransmit` |
| 接收成功 | `vision_data->pitch/yaw` 出现更新 | `get_protocol_info` 把数据拷入 `recv_data` |
| 恢复成功 | 停止发包后触发离线回调并重启接收 | `VisionOfflineCallback` 调用 `USARTServiceInit` |

Sources: [master_process.c](Modules/master_machine/master_process.c#L76-L93), [master_process.c](Modules/master_machine/master_process.c#L101-L116), [master_process.c](Modules/master_machine/master_process.c#L132-L147), [master_process.c](Modules/master_machine/master_process.c#L44-L55), [seasky_protocol.c](Modules/master_machine/seasky_protocol.c#L72-L109), [seasky_protocol.c](Modules/master_machine/seasky_protocol.c#L114-L132)

## 接入时必须知道的当前实现限制

这里有一个非常重要的代码考古结论：**当前接收侧并没有完成标志位解析。** 无论 UART 还是 VCP 分支，`DecodeVision` 在 `get_protocol_info(...)` 之后都保留了 `// TODO: code to resolve flag_register;`。这意味着虽然 `Vision_Recv_s` 中定义了 `fire_mode / target_state / target_type` 字段，但从当前实现上看，快速接入阶段真正可靠验证到的主要是浮点姿态数据区被写入，而不是这些高层语义字段已经被完整填充。Sources: [master_process.c](Modules/master_machine/master_process.c#L63-L74), [master_process.c](Modules/master_machine/master_process.c#L125-L130), [master_process.h](Modules/master_machine/master_process.h#L38-L46)

发送侧也有类似限制：`VisionSend()` 内部同样保留了 `// TODO: code to set flag_register`，并且当前直接把 `flag_register` 固定为 `30 << 8 | 0b00000001`，没有看到把 `send_data.enemy_color / work_mode / bullet_speed` 动态编码进去的实现。因此，`VisionSetFlag()` 在接口层是存在的、在缓存层也会写入 `send_data`，但你不能把它直接等价理解成“发送出去的标志位已经完全按接口参数编码”。Sources: [master_process.c](Modules/master_machine/master_process.c#L23-L28), [master_process.c](Modules/master_machine/master_process.c#L101-L112), [master_process.c](Modules/master_machine/master_process.c#L150-L159)

还有一个需要提前知晓的接口对齐问题：当前 `bsp_usart.h` 里把模块回调定义为 `void (*)(void* instance, uint8_t* data, uint16_t len)`，`HAL_UARTEx_RxEventCallback` 也按这个签名调用；但 `master_process.c` 的 UART 分支 `DecodeVision()` 被定义成无参函数，并在 `VisionInit` 中直接赋给 `conf.module_callback`。从代码文本上看，这两侧签名并不一致，快速接入前应先确认你本地分支是否已经修正过这一点。Sources: [bsp_usart.h](BSP/usart/bsp_usart.h#L34-L35), [bsp_usart.h](BSP/usart/bsp_usart.h#L57-L63), [bsp_usart.c](BSP/usart/bsp_usart.c#L164-L168), [master_process.c](Modules/master_machine/master_process.c#L68-L74), [master_process.c](Modules/master_machine/master_process.c#L78-L82)

## 常见接入问题排查表

如果你已经照步骤接了，但行为不对，建议先按下面这张表排查，而不是一开始就怀疑业务逻辑。Sources: [master_process.c](Modules/master_machine/master_process.c#L39-L55), [master_process.c](Modules/master_machine/master_process.c#L63-L74), [master_process.c](Modules/master_machine/master_process.c#L101-L116), [bsp_usart.c](BSP/usart/bsp_usart.c#L41-L49), [bsp_usart.c](BSP/usart/bsp_usart.c#L155-L179), [APP/robot_task.h](APP/robot_task.h#L113-L145)

| 现象 | 优先检查项 | 依据 |
|---|---|---|
| 初始化后完全无接收 | `DecodeVision` 与 USART 回调签名是否一致 | 当前代码存在签名不对齐迹象 |
| 上位机有发包但 `vision_data` 不更新 | 接收帧长度是否匹配 `VISION_RECV_SIZE=18u` | USART 注册按固定长度接收 |
| 经常触发离线恢复 | `DaemonTask()` 是否真的 100Hz 运行；上位机发包周期是否过慢 | `reload_count=10` 且守护周期 10ms |
| 发送了但上位机解析不符合预期 | 不要先假定 `VisionSetFlag` 已完整影响发包标志位 | 当前 `flag_register` 写死 |
| 读到 `pitch/yaw`，但状态字段异常 | 不要先依赖 `fire_mode/target_state/target_type` | 接收标志位解析仍是 TODO |

Sources: [master_process.h](Modules/master_machine/master_process.h#L7-L8), [master_process.c](Modules/master_machine/master_process.c#L68-L74), [master_process.c](Modules/master_machine/master_process.c#L84-L90), [master_process.c](Modules/master_machine/master_process.c#L105-L112), [daemon.h](Modules/daemon/daemon.h#L22-L27), [APP/robot_task.h](APP/robot_task.h#L121-L143)

## 一页内完成接入的最短清单

如果你只想快速落地，可以直接按这个顺序执行：**确认传输分支 → 调用 `VisionInit` 保存接收指针 → 初始化后调用一次 `VisionSetFlag` → 周期任务中调用 `VisionSetAltitude` 和 `VisionSend` → 读取 `vision_data` 验证接收刷新 → 暂停上位机发包验证离线恢复**。做到这里，就已经完成本页定义下的“视觉上位机通信模块快速接入”。Sources: [README.md](Modules/master_machine/README.md#L246-L308), [master_process.c](Modules/master_machine/master_process.c#L76-L116), [master_process.c](Modules/master_machine/master_process.c#L44-L55)

## 下一步阅读建议

如果你已经完成本页接入，下一步最自然的路径有三条：想先把链路稳定跑通并对照最小闭环，可回看 [PC/上位机通信链路的最小联调](10-pc-shang-wei-ji-tong-xin-lian-lu-de-zui-xiao-lian-diao)；想继续理解更底层的实现细节，可阅读 [视觉通信协议、双 CRC 校验与离线恢复机制](28-shi-jue-tong-xin-xie-yi-shuang-crc-xiao-yan-yu-chi-xian-hui-fu-ji-zhi)；如果你准备把视觉数据真正纳入机器人业务调度，则建议衔接 [如何接入新的应用并纳入机器人主循环](8-ru-he-jie-ru-xin-de-ying-yong-bing-na-ru-ji-qi-ren-zhu-xun-huan)。Sources: [master_process.h](Modules/master_machine/master_process.h#L84-L112), [seasky_protocol.h](Modules/master_machine/seasky_protocol.h#L7-L35), [APP/robot_task.h](APP/robot_task.h#L147-L168)