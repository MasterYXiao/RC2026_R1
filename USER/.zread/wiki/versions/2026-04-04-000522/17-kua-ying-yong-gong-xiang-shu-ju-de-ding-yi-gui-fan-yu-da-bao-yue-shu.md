本页只解释**跨应用共享数据本身应当如何定义**，以及这些数据在应用内共享、进入通信打包链路时分别受到什么约束。核心结论是：仓库里存在两类“共享数据”载体——一类是面向 APP 层并行应用的共享控制/反馈结构，主要放在 `APP/robot_def.h`；另一类是面向 MCU 与外部设备通信协议的数据结构，主要放在 `APP/data_def.h`。二者都强调**固定长度、明确字段、避免隐式布局差异**，但用途和约束边界并不相同。Sources: [robot_def.h](APP/robot_def.h#L48-L52), [robot_def.h](APP/robot_def.h#L157-L219), [data_def.h](APP/data_def.h#L43-L45), [data_def.h](APP/data_def.h#L114-L123), [APP层应用编写指引.md](APP/APP层应用编写指引.md#L17-L35)

## 先看本质：共享的是“结构化字节布局”，不是彼此直接包含

APP 层应用编写指引明确要求：应用之间不应通过包含关系或全局变量直接耦合，而应以发布订阅方式共享消息；同时，共用的状态变量和结构体应定义在 `robot_def.h` 中，并对用于通信的结构体使用 `#pragma pack(1)` / `#pragma pack()` 包裹。这说明该工程对“共享数据”的第一性原则不是“谁能访问谁的实现”，而是“大家围绕同一份**稳定结构定义**交换数据”。Sources: [APP层应用编写指引.md](APP/APP层应用编写指引.md#L5-L15), [APP层应用编写指引.md](APP/APP层应用编写指引.md#L17-L35)

```mermaid
flowchart LR
    A[APP/robot_def.h<br/>定义应用间共享结构] --> B[message_center<br/>按话题名发布/订阅]
    C[APP/data_def.h<br/>定义协议结构 + PID] --> D[comm_manager/protocol<br/>按长度和PID收发]
    B --> E[应用内跨模块共享]
    D --> F[跨设备/上位机共享]
```

这个图表达的是两条不同的数据路径：**应用内共享路径**依赖 `robot_def.h` 中定义的数据结构和 `message_center` 的话题机制；**跨设备共享路径**依赖 `data_def.h` 中定义的协议结构、PID 注册表以及通信管理器。它们都在传递“按字节可复制的结构”，但一个以话题和长度为边界，另一个以 PID、目标设备、结构长度为边界。Sources: [robot_def.h](APP/robot_def.h#L157-L219), [message_center.h](Modules/message_center/message_center.h#L17-L20), [message_center.h](Modules/message_center/message_center.h#L50-L83), [data_def.h](APP/data_def.h#L32-L45), [data_def.h](APP/data_def.h#L114-L159), [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L50-L69)

## 共享数据定义放在哪里：`robot_def.h` 与 `data_def.h` 的职责边界

`robot_def.h` 承载的是**APP 层共用语义**。这里既定义了机器人状态、应用状态、底盘/云台/发射模式等枚举，也定义了 `Chassis_Ctrl_Cmd_s`、`Gimbal_Ctrl_Cmd_s`、`Chassis_Upload_Data_s` 这类由某应用发布、其他应用订阅的数据结构。文件注释直接说明：这些枚举和结构体会作为 CMD 控制数据和各应用反馈数据的一部分。也就是说，凡是“机器人内部多个应用需要共同理解”的控制量与反馈量，优先在这里建模。Sources: [robot_def.h](APP/robot_def.h#L48-L52), [robot_def.h](APP/robot_def.h#L54-L155), [robot_def.h](APP/robot_def.h#L157-L219)

`data_def.h` 承载的是**协议层共识**。它定义了设备 ID、PID 分配表、每个 PID 对应的结构体、全局实例、PID 注册表以及序列化函数，并在文件头明确声明“此文件需与 PC 端完全一致”。因此，这里的结构体不是单纯给 APP 内部使用，而是给通信协议收发双方共享的**外部接口契约**。一旦这里的字段、顺序、长度变化，就不再只是本仓库内的重构，而是协议变更。Sources: [data_def.h](APP/data_def.h#L6-L12), [data_def.h](APP/data_def.h#L21-L42), [data_def.h](APP/data_def.h#L43-L112), [data_def.h](APP/data_def.h#L114-L159)

| 维度 | `APP/robot_def.h` | `APP/data_def.h` |
|---|---|---|
| 主要对象 | APP 层控制/反馈共享数据 | MCU 与外部设备通信协议数据 |
| 使用场景 | 应用之间发布订阅 | Comm/Protocol 收发与回调 |
| 语义边界 | 机器人内部控制语义 | 跨设备协议契约 |
| 变更影响 | 影响本仓库内相关应用 | 影响本仓库和 PC 端一致性 |
| 长度约束来源 | `message_center` 的 `data_len` | `pid_registry[pid].data_len` |

该表揭示的不是“哪一个更重要”，而是**变更风险层级不同**：`robot_def.h` 更像内部领域模型，`data_def.h` 更像外部 ABI/协议模型。写共享数据时，先判断它是“内部应用协作语义”，还是“要落到协议帧上的固定载荷”。Sources: [message_center.h](Modules/message_center/message_center.h#L38-L48), [message_center.h](Modules/message_center/message_center.h#L57-L83), [data_def.h](APP/data_def.h#L118-L123), [protocol.c](Modules/comm_manager/core/protocol.c#L370-L374)

## 定义规范一：共享结构必须是定长、字段顺序稳定的 Plain Data

从现有代码看，不管是 `robot_def.h` 中的控制/反馈结构，还是 `data_def.h` 中的协议结构，都采用**简单标量字段顺序排列**的方式定义，没有把指针、变长数组或复杂所有权对象放进共享载荷中。例如 `Chassis_Ctrl_Cmd_s` 由 `float`、枚举、整型组成；`chassisCtrl_t` 由四个 `int16_t` 组成；`motorData_t` 由三个 `float` 加一个 `uint8_t` 组成。这种模式直接服务于后续的按长度复制和按字节发送。Sources: [robot_def.h](APP/robot_def.h#L167-L193), [data_def.h](APP/data_def.h#L47-L109)

之所以必须保持这种“普通数据块”风格，是因为两个核心通路都在做**裸内存拷贝**。`message_center` 在发布时用 `memcpy(iter->queue[iter->back_idx], data_ptr, pub->data_len)`，在订阅读取时用 `memcpy(data_ptr, sub->queue[sub->front_idx], sub->data_len)`；`data_def.c` 的各类序列化函数也全部直接 `memcpy(buf, data, sizeof(...))`。只要结构中出现地址相关字段、布局不稳定字段，复制出来的就不再是稳定可解释的数据。Sources: [message_center.c](Modules/message_center/message_center.c#L84-L93), [message_center.c](Modules/message_center/message_center.c#L96-L116), [data_def.c](APP/data_def.c#L89-L137)

## 定义规范二：跨应用共享结构应统一集中定义，避免每个应用各写一份

`APP层应用编写指引.md` 直接规定：APP 层共用的状态变量和结构体等应该定义在 `robot_def.h`。实际代码也遵循了这个模式，像底盘控制指令、云台控制指令、底盘上传反馈等都集中放在该文件，而不是分散定义在各个应用源文件中。这种集中化定义的价值在于：发布方和订阅方都围绕同一个头文件编译，避免出现“话题名相同但结构理解不同”的问题。Sources: [APP层应用编写指引.md](APP/APP层应用编写指引.md#L17-L35), [robot_def.h](APP/robot_def.h#L157-L219)

与此对应，协议结构也不是散落在各模块发送函数中临时拼接，而是集中放在 `data_def.h`，并由 `PID_Registry_Init()` 将 PID、数据长度、默认数据指针绑定到统一注册表 `pid_registry`。这意味着发送、接收、回调分发都依赖同一份结构定义，而不是每个模块各自维护对某个 PID 的理解。Sources: [data_def.h](APP/data_def.h#L114-L159), [data_def.c](APP/data_def.c#L30-L80), [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L50-L69)

## 打包约束一：所有用于共享/传输的结构都显式采用 1 字节对齐

该仓库在两个关键位置都显式使用了 `#pragma pack(1)`。`robot_def.h` 在共享控制/反馈类型定义前开启 1 字节对齐，并在文件末尾关闭；`data_def.h` 也在协议结构定义区开启 1 字节对齐，再在末尾恢复默认。APP 层应用编写指引同样把这件事作为明确要求给出示例。可验证的事实是：仓库把“取消字节对齐”视为共享数据定义时的标准动作，而不是可选优化。Sources: [robot_def.h](APP/robot_def.h#L48-L52), [robot_def.h](APP/robot_def.h#L232-L234), [data_def.h](APP/data_def.h#L45-L45), [data_def.h](APP/data_def.h#L112-L112), [APP层应用编写指引.md](APP/APP层应用编写指引.md#L21-L34)

这样做的直接目的，不是追求运行时性能，而是锁定**结构体的字节布局**。例如 `motorData_t` 注释标明总长度为 13 字节，`batteryStatus_t` 为 5 字节，`systemStatus_t` 为 1 字节；这些长度只有在关闭编译器默认填充后，才能与 `sizeof(struct)` 和协议期望一致。当前实现里 `PID_Registry_Init()` 正是用 `sizeof(结构体)` 写入 `data_len`，随后协议层按这个长度接收和分发，因此对齐策略与协议行为直接耦合。Sources: [data_def.h](APP/data_def.h#L65-L109), [data_def.c](APP/data_def.c#L36-L80), [protocol.c](Modules/comm_manager/core/protocol.c#L370-L374)

## 打包约束二：长度必须在系统中保持单一真值

在应用内路径上，`message_center` 通过话题名和 `data_len` 共同定义一种消息类型。`PubRegister` 遇到同名话题时会调用 `CheckLen(data_len, node->data_len)`，若长度不一致则直接报错并停机；`SubRegister` 也把传入的 `data_len` 绑定到订阅者实例。这里的约束非常硬：**同一话题只能对应一种固定长度的数据结构**。Sources: [message_center.c](Modules/message_center/message_center.c#L12-L30), [message_center.c](Modules/message_center/message_center.c#L32-L53), [message_center.c](Modules/message_center/message_center.c#L55-L80)

在协议路径上，长度真值来自 `pid_registry`。协议解包状态机在读到 `pid` 后，立刻从 `pid_registry[frame->pid]` 中取出 `data_ptr` 与 `data_len`；随后只有当接收到的数据字节数达到该 PID 的 `pidLen` 时，才会完成一次数据段解析。通信管理器在 `status == 3` 时再依据 `pid_registry[pid].callback` 分发回调。换言之，**PID 到结构长度的映射不是注释约定，而是接收链路的执行依据**。Sources: [protocol.c](Modules/comm_manager/core/protocol.c#L370-L430), [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L185-L200), [data_def.c](APP/data_def.c#L36-L80)

| 场景 | 类型标识 | 长度来源 | 长度不一致的后果 |
|---|---|---|---|
| 应用内发布订阅 | 话题名 | `PubRegister/SubRegister` 传入的 `data_len` | `CheckLen` 报错并进入死循环 |
| 协议收发 | PID | `pid_registry[pid].data_len` | 接收/回调按注册长度解释数据 |

这张表说明“共享数据定义”不能只写结构体，还必须同步维护“它在系统里被如何识别”和“长度由谁负责”。否则结构本身看似合法，但实际链路不会按你的预期解释它。Sources: [message_center.c](Modules/message_center/message_center.c#L22-L30), [message_center.c](Modules/message_center/message_center.c#L32-L80), [data_def.h](APP/data_def.h#L118-L123), [protocol.c](Modules/comm_manager/core/protocol.c#L370-L374)

## 打包约束三：协议结构必须与发送函数、接收回调、全局缓存保持一致

`data_def.h` 中每个 PID 不仅有结构定义，还有对应的全局实例声明；`data_def.c` 则为它们提供实体，并在 `PID_Registry_Init()` 中把 `data_ptr` 指向这些全局实例。这意味着协议数据从接收侧进入系统时，首先会落入这些固定缓存，而不是直接传给业务层临时变量。Sources: [data_def.h](APP/data_def.h#L127-L141), [data_def.c](APP/data_def.c#L19-L32), [data_def.c](APP/data_def.c#L36-L80)

后续接收链路也严格遵循这个设计。协议解包时会把收到的数据字节写入 `pid_registry[frame->pid].data_ptr` 指向的区域；通信管理器在一帧完成后再调用已注册的回调函数，并把同一个 `data_ptr` 作为参数传入。因此，协议结构若发生修改，至少要同时检查：结构定义、注册表长度、默认缓存对象、回调解释逻辑是否仍一致。Sources: [protocol.c](Modules/comm_manager/core/protocol.c#L370-L430), [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L185-L200)

底盘控制就是一个可验证例子。`RobotInterfaceInit()` 把 `PID_CHASSIS_CTRL` 绑定到 `ChassisCtrlCallback`；默认弱符号实现允许业务层覆盖；底盘模块中的真实实现会把传入的 `chassisCtrl_t` 按单位约定做转换：`v_mps` 与 `d_rad` 按 `*0.001f` 还原，`w` 与 `heading_angle` 再从弧度转成角度，最终进入底盘控制函数。这里说明共享结构不仅要求“长度对”，还要求**字段语义和单位约定在生产者/消费者两端一致**。Sources: [robot_interface.c](APP/robot_interface.c#L46-L60), [robot_interface.c](APP/robot_interface.c#L188-L200), [chassis.c](APP/chassis/chassis.c#L794-L821), [data_def.h](APP/data_def.h#L47-L55)

## 现有代码中可直接观察到的字段设计模式

从 `robot_def.h` 与 `data_def.h` 的结构体可以看出三种稳定模式。第一种是**控制命令结构**，字段围绕目标量组织，例如 `Chassis_Ctrl_Cmd_s` 的 `vx/vy/wz/offset_angle/chassis_mode`，以及 `chassisCtrl_t` 的 `v_mps/d_rad/w/heading_angle`。第二种是**状态反馈结构**，字段围绕测量值组织，例如 `Chassis_Upload_Data_s` 与 `chassisFeedback_t`。第三种是**压缩状态字/掩码结构**，例如 `robotSwitch_t` 的 `switch_mask` 和 `systemStatus_t` 的 `status_byte`，用位语义压缩多个布尔或枚举状态。Sources: [robot_def.h](APP/robot_def.h#L167-L219), [data_def.h](APP/data_def.h#L47-L109)

这些模式共同指向一个定义规范：**共享结构的字段应优先表达稳定语义，而不是表达调用过程中的临时状态**。现有结构几乎都没有把内部指针、缓存句柄、队列节点之类运行时对象暴露出去，而是只保留能被订阅方或协议对端独立理解的数据值。这样它们才能同时满足消息拷贝与协议打包这两种传递方式。Sources: [robot_def.h](APP/robot_def.h#L167-L219), [data_def.h](APP/data_def.h#L47-L109), [message_center.c](Modules/message_center/message_center.c#L90-L110)

## 应用内共享与协议共享的约束差异

虽然两条路径都依赖固定布局结构，但约束强度并不相同。应用内发布订阅更多是**仓库内一致性问题**：话题名一致、长度一致即可完成数据中转；消息中心只负责复制，不负责解释字段语义。协议共享则是**跨端兼容性问题**：除长度一致外，还要求设备 ID、PID、结构布局、字段单位与 PC 端文件保持一致，因为文件头已明确声明这份定义“需与 PC 端完全一致”。Sources: [message_center.h](Modules/message_center/message_center.h#L51-L83), [data_def.h](APP/data_def.h#L6-L12), [data_def.h](APP/data_def.h#L21-L42)

| 维度 | 应用内共享 | 协议共享 |
|---|---|---|
| 中转机制 | `message_center` | `comm_manager + protocol` |
| 核心键 | 话题名 | PID |
| 系统检查 | 长度一致性检查 | 按 PID 查表解释 |
| 语义耦合面 | 仓库内发布者/订阅者 | MCU 与外部端双方 |
| 典型定义文件 | `robot_def.h` | `data_def.h` |

因此，若某数据只在本仓库 APP 之间流转，优先考虑放在 `robot_def.h` 的共享结构体系中；若它必须进入 `Comm_Send()` / 协议解包链路，就必须进入 `data_def.h` 的 PID 体系，并接受更严格的打包约束。Sources: [robot_def.h](APP/robot_def.h#L157-L219), [data_def.h](APP/data_def.h#L114-L159), [robot_interface.c](APP/robot_interface.c#L78-L185)

## 可以直接遵循的定义清单

为保持与现有架构一致，新增跨应用共享数据时可以直接套用下面这套检查顺序：先判断它属于**应用内共享**还是**协议共享**；如果是应用内共享，就把结构集中定义在 `robot_def.h` 的打包区域内，并保证发布者与订阅者使用同一 `sizeof`；如果是协议共享，就在 `data_def.h` 中新增 PID、结构体、全局实例声明、序列化函数声明，并在 `data_def.c` 中补全实例、注册表初始化和序列化实现。这个顺序不是经验建议，而是对现有代码组织方式的抽象总结。Sources: [APP层应用编写指引.md](APP/APP层应用编写指引.md#L17-L35), [robot_def.h](APP/robot_def.h#L48-L52), [robot_def.h](APP/robot_def.h#L157-L219), [data_def.h](APP/data_def.h#L32-L45), [data_def.h](APP/data_def.h#L114-L159), [data_def.c](APP/data_def.c#L19-L137)

| 检查项 | 应用内共享是否需要 | 协议共享是否需要 |
|---|---|---|
| 放入统一头文件集中定义 | 需要 | 需要 |
| `#pragma pack(1)` 包裹 | 需要 | 需要 |
| 固定字段顺序与定长布局 | 需要 | 需要 |
| 长度注册/校验 | 需要 | 需要 |
| 与外部端同步修改 | 不一定 | 必须 |
| 回调/发送链路联动调整 | 视使用情况 | 必须 |

如果你下一步要继续看“这些共享数据如何在应用内被投递”，应阅读[消息中心的主题注册、订阅与消息投递机制](16-xiao-xi-zhong-xin-de-zhu-ti-zhu-ce-ding-yue-yu-xiao-xi-tou-di-ji-zhi)；如果你要看“这些协议结构如何真正进入通信管理器与序列化流程”，应阅读[上位机协议、PID 分配表与序列化数据结构](27-shang-wei-ji-xie-yi-pid-fen-pei-biao-yu-xu-lie-hua-shu-ju-jie-gou)。Sources: [message_center.h](Modules/message_center/message_center.h#L51-L83), [data_def.h](APP/data_def.h#L114-L159), [robot_interface.h](APP/robot_interface.h#L27-L52)