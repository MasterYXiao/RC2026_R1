本页聚焦仓库中**面向通用上位机/PC 通信**的协议层、PID 分配表与数据结构序列化约定，核心对象是 `APP/data_def.*` 中定义的协议数据模型，以及 `Modules/comm_manager/core/protocol.*`、`comm_manager.c` 和 `APP/robot_interface.c` 形成的收发闭环。这里讨论的是协议如何定义、如何分派、如何直接映射到内存；**不展开视觉专用 seasky 协议**，那属于另一条通信链路。Sources: [data_def.h](APP/data_def.h#L21-L163), [data_def.c](APP/data_def.c#L19-L137), [protocol.h](Modules/comm_manager/core/protocol.h#L24-L67), [protocol.c](Modules/comm_manager/core/protocol.c#L153-L200), [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L50-L69), [robot_interface.c](APP/robot_interface.c#L46-L60)

## 一、先看第一原则：协议层在这里解决什么问题

从实现上看，这套设计把“**字节流传输**”与“**业务结构体读写**”之间插入了一层稳定的协议抽象：上层只关心 `PID + 结构体`，通信管理器负责把它们包装成帧、在接收时按 PID 写回预注册的目标内存，并在完成后触发对应回调。这样，业务层既不需要手写逐字段拆包，也不需要理解底层 UART/USB/CAN 的读写细节。Sources: [data_def.h](APP/data_def.h#L114-L159), [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L97-L144), [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L166-L200), [protocol.c](Modules/comm_manager/core/protocol.c#L244-L307), [protocol.c](Modules/comm_manager/core/protocol.c#L370-L433)

这个抽象的关键不是“复杂协议”，而是**固定 PID 注册表 + 固定长度结构体 + 直接内存拷贝**。`pid_registry[256]` 为每个 PID 保存目标设备 ID、数据长度、回调函数与数据指针；发送时 `RobotSend*` 系列函数直接把结构体地址传给 `Comm_Send()`；接收时状态机拿到 PID 后，直接从注册表取出 `data_ptr` 与 `data_len`，将字节写入目标结构体，并在整帧校验通过后触发 callback。Sources: [data_def.h](APP/data_def.h#L116-L142), [data_def.c](APP/data_def.c#L32-L87), [robot_interface.c](APP/robot_interface.c#L78-L185), [protocol.c](Modules/comm_manager/core/protocol.c#L370-L433), [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L189-L200)

```mermaid
flowchart LR
    A[业务模块/RobotSend*] --> B[结构体实例]
    B --> C[Comm_Send]
    C --> D[Protocol_Pack]
    D --> E[传输层 send]

    F[传输层 receive] --> G[Comm_Process]
    G --> H[Protocol_Unpack 状态机]
    H --> I[按 PID 查 pid_registry]
    I --> J[直接写入 data_ptr 指向的结构体]
    J --> K[触发 callback]
```

上图描述的是本页的核心：**协议层并不解释业务字段语义，它只负责可靠地把某个 PID 对应的数据块送达或回填到指定内存**。这也是为什么数据定义、PID 分配和序列化策略必须放在同一个认知框架下理解。Sources: [data_def.h](APP/data_def.h#L32-L42), [data_def.h](APP/data_def.h#L114-L159), [protocol.c](Modules/comm_manager/core/protocol.c#L244-L307), [protocol.c](Modules/comm_manager/core/protocol.c#L320-L460), [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L97-L144), [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L166-L200)

## 二、协议帧格式：通用上位机链路实际使用的是哪一种

当前通用通信管理器使用的协议头定义在 `protocol.h`：帧头为 `0x52 0x43`，帧尾为 `0xED`，中间包含 `heart`、`mid`、`pl` 以及一个或多个 `PID + LEN + DATA` 子段。`PROTOCOL_FRAME_MIN_LEN` 被定义为 10，说明即使只有一个空数据段，也至少需要头、心跳、设备号、载荷长度、PID、数据长度、CRC 和帧尾。Sources: [protocol.h](Modules/comm_manager/core/protocol.h#L24-L30), [protocol.h](Modules/comm_manager/core/protocol.h#L33-L67)

单包发送由 `Protocol_Pack()` 完成，其布局是：`HEAD1 HEAD2 HEART MID PL PID LEN DATA CRC_H CRC_L TAIL`。这里的 `PL` 并不是整帧长度，而是从 `PID` 开始到数据区结束的**载荷长度**，在单包情况下等于 `1 + 1 + len`。CRC16 计算范围是 `out_buf[5]` 开始的 `PID + LEN + DATA` 三部分，不覆盖帧头、heart、mid 与 tail。Sources: [protocol.c](Modules/comm_manager/core/protocol.c#L244-L269)

多包发送则把同一帧内放入多个 `PID + LEN + DATA` 段。`Protocol_Pack_Begin()` 先写入帧头、心跳、MID 和占位的 `PL`；`Protocol_Pack_Add()` 依次追加各个 PID 数据块；`Protocol_Pack_End()` 最后反填 `PL`，再对整个载荷区计算 CRC16，并追加 CRC 与尾字节。这个设计意味着一帧内可以批量发送多个业务结构体，而接收端状态机也支持连续解析多个 PID 段。Sources: [protocol.c](Modules/comm_manager/core/protocol.c#L271-L307), [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L91-L164)

| 字段 | 字节数 | 作用 | 备注 |
|---|---:|---|---|
| HEAD1 | 1 | 固定帧头 1 | `0x52` |
| HEAD2 | 1 | 固定帧头 2 | `0x43` |
| HEART | 1 | 心跳/序号 | 发送时自增 |
| MID | 1 | 设备 ID | 谁发出的帧 |
| PL | 1 | 载荷长度 | 仅统计 `PID/LEN/DATA...` |
| PID | 1 | 业务类型 ID | 可多次出现 |
| LEN | 1 | 当前 PID 数据长度 | 对应结构体字节数 |
| DATA | N | 数据本体 | 原始字节块 |
| CRC16 | 2 | 载荷校验 | 覆盖载荷区 |
| TAIL | 1 | 固定帧尾 | `0xED` |

上表来自 `Protocol_Pack*` 与 `Protocol_Unpack()` 的组合行为，而不是注释推测。特别需要注意的是：这里的 `MID` 与 `PID` 分工明确，`MID` 表示**设备身份**，`PID` 表示**数据类型**。Sources: [protocol.h](Modules/comm_manager/core/protocol.h#L24-L30), [protocol.c](Modules/comm_manager/core/protocol.c#L244-L307), [protocol.c](Modules/comm_manager/core/protocol.c#L341-L460), [data_def.h](APP/data_def.h#L23-L30)

## 三、PID 分配表：协议语义是如何落到具体数据类型上的

`data_def.h` 给出了当前协议版本 `2.0.0` 下的 PID 分配表。已定义的业务类型包括：底盘控制、底盘反馈、电机数据、IMU 欧拉角、IMU 四元数、电池状态、机器人开关量与系统状态反馈。注释明确写出“此文件需与 PC 端完全一致”，这说明该文件是 MCU 与上位机共享的**协议契约源**。Sources: [data_def.h](APP/data_def.h#L6-L12), [data_def.h](APP/data_def.h#L32-L42)

| PID | 宏名 | 数据类型 | 方向语义 |
|---|---|---|---|
| `0x01` | `PID_CHASSIS_CTRL` | `chassisCtrl_t` | 底盘控制指令 |
| `0x02` | `PID_CHASSIS_FEEDBACK` | `chassisFeedback_t` | 底盘状态反馈 |
| `0x03` | `PID_MOTOR_DATA` | `motorData_t` | 电机控制/反馈 |
| `0x04` | `PID_IMU_EULER` | `imuEuler_t` | 欧拉角数据 |
| `0x05` | `PID_IMU_QUATERNION` | `imuQuaternion_t` | 四元数数据 |
| `0x06` | `PID_ROBOT_SWITCH` | `robotSwitch_t` | 开关量 |
| `0x07` | `PID_SYSTEM_STATUS` | `systemStatus_t` | 系统状态 |
| `0x08` | `PID_BATTERY_STATUS` | `batteryStatus_t` | 电池状态 |

这张表并非独立存在；在 `PID_Registry_Init()` 中，每个 PID 都会被初始化为固定 `data_len` 和固定 `data_ptr`，因此 **PID 本身已经隐含了结构体长度和目标内存地址**。这就是接收状态机能够在读到 PID 后立即知道“接下来该向哪里写、应当写多长”的原因。Sources: [data_def.h](APP/data_def.h#L34-L42), [data_def.h](APP/data_def.h#L118-L125), [data_def.c](APP/data_def.c#L36-L80), [protocol.c](Modules/comm_manager/core/protocol.c#L370-L418)

## 四、设备 ID（MID）与 PID 的关系：谁在发，发的是什么

仓库把**设备身份**定义为 `DeviceID_t`：`PC_MASTER=0x01`、`PC_SLAVE=0x02`、`MCU_CHASSIS=0x03`、`MCU_ARM=0x04`、`MCU_ONE=0x05`。与之对应，`robot_interface.c` 通过 `#define DEVICE_MID 0x05` 固定当前板卡身份为 `MCU_ONE`，随后所有 `RobotSend*` 接口都会把这个值作为 `Comm_Send()` 的 `mid` 传出。Sources: [data_def.h](APP/data_def.h#L23-L30), [robot_interface.c](APP/robot_interface.c#L25-L27), [robot_interface.c](APP/robot_interface.c#L78-L185)

当前 `PID_Registry_Init()` 中所有已注册 PID 的 `target_mid` 也都被设为 `0x05`。从代码事实看，这说明默认注册表是围绕一体化 MCU 设备身份建立的；但在现有接收状态机实现中，数据分派依赖的是 `pid_registry[frame->pid]`，并没有在分派前进一步检查 `target_mid == frame->mid`。因此，**MID 参与帧身份表达与发送封装，而当前接收派发的核心索引仍然是 PID**。Sources: [data_def.c](APP/data_def.c#L36-L80), [protocol.c](Modules/comm_manager/core/protocol.c#L346-L375), [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L189-L200)

```mermaid
classDiagram
    class DeviceID_t {
        +PC_MASTER = 0x01
        +PC_SLAVE = 0x02
        +MCU_CHASSIS = 0x03
        +MCU_ARM = 0x04
        +MCU_ONE = 0x05
    }

    class PID_Entry_t {
        +uint8_t target_mid
        +uint8_t data_len
        +PID_Callback_t callback
        +void* data_ptr
    }

    class ProtocolFrame_t {
        +uint8_t mid
        +uint8_t pid
        +uint8_t pidLen
    }

    DeviceID_t --> ProtocolFrame_t : 提供MID语义
    PID_Entry_t --> ProtocolFrame_t : 提供PID映射
```

对高级开发者而言，最值得注意的不是枚举值本身，而是这个设计把“设备身份”和“数据类型”拆成了两个正交维度：`MID` 负责**谁发送**，`PID` 负责**发什么结构**。这让同一数据类型可以理论上被不同设备发送，但当前默认初始化仍集中在 `MCU_ONE` 场景。Sources: [data_def.h](APP/data_def.h#L23-L30), [data_def.h](APP/data_def.h#L118-L123), [data_def.c](APP/data_def.c#L36-L80), [protocol.c](Modules/comm_manager/core/protocol.c#L244-L269)

## 五、序列化策略：为什么这里只有 memcpy，没有逐字段编码

`data_def.h` 对所有协议结构体使用了 `#pragma pack(1)`，明确启用了**1 字节对齐**。这一步的意义是把结构体在内存中的布局固定下来，避免编译器因默认对齐规则插入填充字节，导致 MCU 与 PC 两端对同一结构体的字节表示不一致。Sources: [data_def.h](APP/data_def.h#L45-L45), [data_def.h](APP/data_def.h#L47-L112)

对应地，`data_def.c` 中所有 `*_serialize()` 函数都只是 `memcpy(buf, data, sizeof(...))` 后返回结构体大小，注释也明确写着“**小端序，直接拷贝**”。这说明当前协议没有做字段级编码、TLV 编码、网络字节序转换或版本兼容包装，而是假设通信双方共享相同的小端浮点/整数布局。Sources: [data_def.c](APP/data_def.c#L89-L137)

这种策略的优点是实现极简、拷贝成本低、CPU 开销小，并且与接收端“按 PID 直接写回结构体”的模式完全对称；代价则是协议对 ABI 假设更强，要求双方在字节序、浮点表示和结构体定义上保持严格一致。就本仓库而言，这不是推断，而是头文件已经直接声明“此文件需与 PC 端完全一致”。Sources: [data_def.h](APP/data_def.h#L10-L12), [data_def.c](APP/data_def.c#L89-L137), [protocol.c](Modules/comm_manager/core/protocol.c#L416-L420)

| 设计点 | 当前实现 | 直接效果 |
|---|---|---|
| 对齐方式 | `#pragma pack(1)` | 去除填充字节 |
| 字节序 | 注释标明小端序 | 双端必须一致 |
| 序列化方式 | `memcpy` | 零逐字段开销 |
| 反序列化方式 | 直接写入 `data_ptr` | 零中间对象 |
| 版本兼容 | 无字段级协商 | 依赖头文件同步 |

这套序列化机制在仓库内部是“一致到底”的：发送路径可以直接把结构体地址交给 `Comm_Send()`，接收路径则由状态机把字节写入 `pid_registry` 中预注册的结构体实例。换句话说，`*_serialize()` 更像是**协议契约的显式化接口**，而不是当前发送链路中的必经步骤。Sources: [data_def.h](APP/data_def.h#L145-L159), [robot_interface.c](APP/robot_interface.c#L83-L185), [protocol.c](Modules/comm_manager/core/protocol.c#L412-L420)

## 六、结构体设计细节：每个 PID 实际承载什么数据

底盘控制 `chassisCtrl_t` 使用四个 `int16_t` 字段，分别表达速度大小、速度方向、旋转速度和方位角，并通过注释说明这些量都经过了 `*1000` 的定点缩放。这说明控制指令路径优先考虑**定长、紧凑、避免浮点依赖**，整个结构正好 8 字节。Sources: [data_def.h](APP/data_def.h#L47-L55)

底盘反馈 `chassisFeedback_t`、IMU 欧拉角 `imuEuler_t`、IMU 四元数 `imuQuaternion_t` 都使用 `float` 表达，其目标显然是提高上位机消费端的直接可读性，避免反向缩放；其中底盘反馈携带 `vx/vy` 和 `odom_x/odom_y`，IMU 则分别提供欧拉角和四元数两种姿态表示。Sources: [data_def.h](APP/data_def.h#L56-L89)

电机数据 `motorData_t` 将三个 `float` 与一个 `uint8_t motor_num` 放在一起，在 1 字节对齐下总长度为 13 字节；电池状态 `batteryStatus_t` 为 5 字节，机器人开关量 `robotSwitch_t` 为 2 字节，系统状态 `systemStatus_t` 则压缩到 1 字节 bitfield 语义。这些定义体现出一个明显模式：**高频连续量用 float，状态量与索引量尽量压缩为整型**。Sources: [data_def.h](APP/data_def.h#L65-L109)

| 结构体 | 大小 | 字段风格 | 典型用途 |
|---|---:|---|---|
| `chassisCtrl_t` | 8B | 定点 `int16_t` | 控制指令 |
| `chassisFeedback_t` | 16B | `float` | 运动反馈 |
| `motorData_t` | 13B | `float + uint8_t` | 电机状态/控制 |
| `imuEuler_t` | 12B | `float` | 姿态展示 |
| `imuQuaternion_t` | 16B | `float` | 姿态计算 |
| `batteryStatus_t` | 5B | 整型压缩 | 能源状态 |
| `robotSwitch_t` | 2B | bit mask | 开关量 |
| `systemStatus_t` | 1B | status byte | 系统标志 |

上表中的“大小”不是估算值，而是由 `#pragma pack(1)` 下的字段布局直接决定，并在 `PID_Registry_Init()` 中被作为 `data_len` 写入注册表。Sources: [data_def.h](APP/data_def.h#L45-L112), [data_def.c](APP/data_def.c#L40-L78)

## 七、PID 注册表：它不是表单，而是接收分派的运行时索引

`PID_Entry_t` 包含四个字段：`target_mid`、`data_len`、`callback`、`data_ptr`。其中真正驱动接收路径的，是 `data_len + data_ptr + callback` 三元组：前两者决定字节该写到哪里、最多写多少，后者决定写完后通知谁。Sources: [data_def.h](APP/data_def.h#L116-L123), [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L189-L200)

`PID_Registry_Init()` 会先对整个 `pid_registry` 清零，再为每个已知 PID 挂上全局结构体实例地址，例如 `PID_CHASSIS_CTRL -> &g_chassis_ctrl`、`PID_IMU_EULER -> &g_imu_euler`。这意味着协议层接收完成后，业务模块可以直接读取这些全局对象，而不需要再做一次解析或搬运。Sources: [data_def.c](APP/data_def.c#L36-L80)

`PID_RegisterCallback()` 允许业务层在初始化阶段覆写某个 PID 的处理逻辑。`RobotInterfaceInit()` 就注册了三个回调：底盘控制、电机数据和机器人开关量；之后 `Comm_Process()` 在整帧接收完成时，根据 `rx_frame.pid` 查表并调用这些回调，同时把 `pid_registry[pid].data_ptr` 作为参数传入。Sources: [data_def.c](APP/data_def.c#L82-L87), [robot_interface.c](APP/robot_interface.c#L46-L57), [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L185-L200)

```mermaid
flowchart TD
    A[Comm_Init] --> B[PID_Registry_Init]
    B --> C[为每个PID写入 data_len/data_ptr]

    D[RobotInterfaceInit] --> E[PID_RegisterCallback]
    E --> F[pid_registry[pid].callback = 用户函数]

    G[Comm_Process] --> H[Protocol_Unpack 完成整帧]
    H --> I[依据 rx_frame.pid 查 pid_registry]
    I --> J[callback(data_ptr)]
```

这个运行方式很像一个**静态反射表**：PID 是索引，注册表是元数据，状态机是解释器，结构体实例是目标对象。由于映射关系在初始化后固定，运行时开销基本只剩查表与回调分发。Sources: [data_def.h](APP/data_def.h#L116-L142), [data_def.c](APP/data_def.c#L36-L87), [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L50-L69), [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L185-L200)

## 八、收包状态机：反序列化不是函数调用，而是边接收边落地

`Protocol_Unpack()` 是逐字节状态机。它依次等待帧头、heart、mid、pl，然后进入 `PID`、`LEN` 和 `DATA` 解析阶段；一旦读到某个 PID，就立即执行 `rx_data_ptr = pid_registry[frame->pid].data_ptr` 与 `rx_expected_len = pid_registry[frame->pid].data_len`。这意味着目标内存地址在**数据区尚未完全到达之前**就已经确定。Sources: [protocol.c](Modules/comm_manager/core/protocol.c#L320-L409)

在 `STATE_WAIT_DATA` 中，状态机会把每个收到的数据字节写入 `frame->alldata_ptr`，同时在 `rx_data_ptr != NULL && rx_data_idx < rx_expected_len` 时，把同一字节复制到对应的业务结构体内存。换言之，反序列化并不是“先收完整帧，再解析成对象”，而是**边收边写**。Sources: [protocol.c](Modules/comm_manager/core/protocol.c#L412-L433)

只有在后续 CRC 与帧尾全部校验通过后，`Comm_Process()` 才会认为这是一帧完整有效数据，并触发该 PID 对应回调。因此，内存写入早于“帧完成”判定，但业务通知晚于 CRC 校验通过。这个顺序对于理解调试现象很重要：结构体内容可能已经被刷新，但 callback 不会在 CRC 失败的情况下被调用。Sources: [protocol.c](Modules/comm_manager/core/protocol.c#L442-L460), [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L185-L200)

## 九、发送侧实际使用方式：业务代码如何把结构体变成协议帧

`RobotInterfaceInit()` 完成 `Comm_Init(NULL)` 后，`Comm_Send()` 就成为统一发包入口。以 `RobotSendChassisFeedback()` 为例，函数先在栈上构造 `chassisFeedback_t data`，填入四个字段，再把 `(uint8_t*)&data` 和 `sizeof(data)` 交给 `Comm_Send(DEVICE_MID, PID_CHASSIS_FEEDBACK, ...)`。其他 `RobotSend*` 函数同理，都是“**组结构体 → 交给协议层**”的同构模式。Sources: [robot_interface.c](APP/robot_interface.c#L46-L57), [robot_interface.c](APP/robot_interface.c#L78-L185)

`Comm_Send()` 在非批量模式下调用 `Protocol_Pack(mid, pid, data, len, tx_buffer)`，随后把打好的整帧交给当前传输层的 `send()`。因此，业务层既不用手写序列化，也不用知道当前底层是 UART、USB 还是 CAN；只要给出 MID、PID 和结构体字节块即可。Sources: [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L97-L144), [protocol.c](Modules/comm_manager/core/protocol.c#L244-L269)

这也解释了为什么 `data_def.c` 中虽然提供了独立的 `*_serialize()` 函数，但在当前 `robot_interface.c` 发送路径里并未显式调用：当前默认路径直接把结构体内存作为 payload 使用，而不是先转存到另一块编码缓冲区。Sources: [data_def.h](APP/data_def.h#L145-L159), [data_def.c](APP/data_def.c#L91-L137), [robot_interface.c](APP/robot_interface.c#L83-L185)

## 十、校验与完整性边界：这套协议到底保证了什么

通用协议层使用的是 CRC16，相关实现位于 `protocol.c` 内部，注释给出了参数 `Poly=0x1021, Init=0xFFFF, RefIn=False, RefOut=False, XorOut=0x0000`，并使用查表法优化计算。`Protocol_Pack()` 与 `Protocol_Pack_End()` 都会对载荷区计算 CRC16；`Protocol_Unpack()` 则在收到 CRC 和尾字节后再做校验确认。Sources: [protocol.c](Modules/comm_manager/core/protocol.c#L34-L45), [protocol.c](Modules/comm_manager/core/protocol.c#L204-L242), [protocol.c](Modules/comm_manager/core/protocol.c#L244-L307), [protocol.c](Modules/comm_manager/core/protocol.c#L452-L460)

与视觉链路中采用帧头 CRC8 + 整包 CRC16 的 seasky 协议不同，当前通用上位机协议只在协议层代码中体现了**单层 CRC16** 校验。因为本页范围只讨论通用上位机协议，所以这里仅指出差异，不展开视觉链路的双 CRC 细节。Sources: [protocol.c](Modules/comm_manager/core/protocol.c#L244-L307), [seasky_protocol.h](Modules/master_machine/seasky_protocol.h#L7-L20), [seasky_protocol.c](Modules/master_machine/seasky_protocol.c#L18-L49)

## 十一、开发者应把哪些内容视为“硬约束”

第一，`data_def.h` 是双端共享契约文件，新增、删除或修改字段时，PC 与 MCU 必须同步；第二，所有结构体当前都建立在 `pack(1) + 小端序 + 直接拷贝` 假设上，不能只改一端；第三，PID 一旦对外使用，就同时绑定了**长度、内存布局与回调语义**，不是一个随意可复用的数字常量。Sources: [data_def.h](APP/data_def.h#L10-L12), [data_def.h](APP/data_def.h#L45-L112), [data_def.h](APP/data_def.h#L116-L159), [data_def.c](APP/data_def.c#L36-L87)

从代码实现看，当前最稳定的扩展路径不是“改状态机”，而是“新增结构体定义 → 分配新 PID → 在 `PID_Registry_Init()` 中注册长度和存储地址 → 按需注册 callback → 使用 `Comm_Send()` 发送”。状态机本身已经对任意 `PID + LEN + DATA` 子段做了通用处理。Sources: [data_def.c](APP/data_def.c#L36-L87), [protocol.c](Modules/comm_manager/core/protocol.c#L370-L433), [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L97-L144), [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L185-L200)

## 十二、相关页面导航

如果你接下来想继续理解**协议层与传输层如何解耦**，应阅读 [通信管理器的协议层与传输层解耦设计](26-tong-xin-guan-li-qi-de-xie-yi-ceng-yu-chuan-shu-ceng-jie-ou-she-ji)；如果你要研究**视觉链路那套 seasky 协议、双 CRC 与离线恢复**，应转到 [视觉通信协议、双 CRC 校验与离线恢复机制](28-shi-jue-tong-xin-xie-yi-shuang-crc-xiao-yan-yu-chi-xian-hui-fu-ji-zhi)；如果你要从更高层理解这些结构体为什么这样定义，则可回看 [跨应用共享数据的定义规范与打包约束](17-kua-ying-yong-gong-xiang-shu-ju-de-ding-yi-gui-fan-yu-da-bao-yue-shu)。Sources: [protocol.h](Modules/comm_manager/core/protocol.h#L24-L67), [comm_manager.c](Modules/comm_manager/core/comm_manager.c#L50-L69), [data_def.h](APP/data_def.h#L43-L159), [seasky_protocol.h](Modules/master_machine/seasky_protocol.h#L7-L35)