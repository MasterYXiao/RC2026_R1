本页聚焦 **电机控制任务如何安排执行频率**，以及 **CAN 总线发送策略如何反过来约束控制周期**。它不讨论底盘控制律、车型运动学或电机抽象接口本身，而是回答一个更底层的问题：在当前工程里，为什么电机控制既强调高频，又必须通过分组发送、非阻塞发送、独立任务等机制控制总线占用。当前页位于“深入解析 → 模块与基础设施 → 电机控制任务的时序要求与总线负载考量”。Sources: [motor_task.h](Modules/motor/motor_task.h#L15-L22), [motor_task.c](Modules/motor/motor_task.c#L8-L24), [bsp_can.h](BSP/can/bsp_can.h#L120-L132)

## 先看结论：时序约束来自两类“硬边界”

第一类边界是 **控制闭环本身的更新需求**。`MotorControlTask()` 被设计为由 RTOS 按固定频率调用，其中头文件明确要求电机闭环任务应设为 **1kHz**，而舵机控制任务则是 **20Hz 或更低**。这说明工程默认把常规电机闭环视为毫秒级更新任务。Sources: [motor_task.h](Modules/motor/motor_task.h#L15-L22)

第二类边界是 **总线发包能力与反馈行为**。`MotorControlTask()` 中集中调用了 `DJIMotorControl()` 与 `LKMotorControl()`，同时注释明确指出：HT04 这类“收到一帧立即回一帧”的协议，如果也采用同样的集中连续发送方式，会导致 **总线拥塞**；因此该类电机提供了按任务启动的控制接口，而不是继续放在统一控制任务里顺序群发。Sources: [motor_task.c](Modules/motor/motor_task.c#L8-L24)

可以把这套约束理解为：**控制频率越高，发送越密；发送越密，总线越容易成为瓶颈；一旦总线成了瓶颈，任务频率设得再高也无法真实兑现成有效控制更新**。这也是本页后面会反复看到“1kHz任务 + 电机内部分频 + 非阻塞CAN + 特殊协议拆分任务”的原因。Sources: [motor_task.h](Modules/motor/motor_task.h#L15-L22), [motor_task.c](Modules/motor/motor_task.c#L18-L24), [bsp_can.c](BSP/can/bsp_can.c#L274-L305)

## 概念关系图：任务周期、分频控制与总线发送的耦合

下面这张图先给出阅读坐标：它展示的是**当前仓库已实现的时序路径**，而不是抽象建议模型。Sources: [motor_task.c](Modules/motor/motor_task.c#L8-L24), [dji_motor.c](Modules/motor/DJImotor/dji_motor.c#L366-L420), [HT04.c](Modules/motor/HTmotor/HT04.c#L159-L215)

```mermaid
flowchart TD
    A[RTOS周期调用 MotorControlTask] --> B[DJIMotorControl]
    A --> C[LKMotorControl]
    B --> D[遍历已注册DJI电机]
    D --> E[按control_freq决定本周期是否重算PID]
    E --> F[写入对应sender_group报文槽位]
    F --> G[遍历分组sender_assignment]
    G --> H[CANTransmitTry 非阻塞发送]

    I[HTMotorControlInit] --> J[为每个HT电机创建独立任务]
    J --> K[HTMotorTask]
    K --> L[每1ms执行一次闭环]
    L --> M[CANTransmit 阻塞式发送]
    M --> N[HT电机收到后立即反馈]
```

这张图对应两个不同策略。DJI 电机走的是 **集中式控制 + 分组发包**；HT 电机走的是 **每电机独立任务 + 单帧发送**。两者的差异，不在于 PID 是否存在，而在于 **协议特征不同，导致总线调度方式不同**。Sources: [dji_motor.c](Modules/motor/DJImotor/dji_motor.c#L29-L48), [dji_motor.c](Modules/motor/DJImotor/dji_motor.c#L366-L420), [HT04.c](Modules/motor/HTmotor/HT04.c#L155-L215), [motor_task.c](Modules/motor/motor_task.c#L18-L24)

## 基线时序：系统级任务是 1kHz，但电机可以内部降频

系统层面对电机控制给出的统一节拍是 1kHz，这一点来自 `motor_task.h` 的明确说明；但这不代表所有电机实例都必须真的每 1ms 重算一次输出。工程在电机实例层引入了 `Motor_Control_Freq_e`，支持 `1000Hz / 500Hz / 200Hz / 100Hz` 四档控制频率，并在 `Motor_Controller_s` 中保存 `control_freq` 与 `control_cache`。也就是说，**系统任务频率和单电机实际控制频率是两层概念**。Sources: [motor_task.h](Modules/motor/motor_task.h#L15-L22), [motor_def.h](Modules/motor/motor_def.h#L72-L116)

DJI 电机初始化时，控制频率默认被设为 `MOTOR_FREQ_1000HZ`，控制缓存初值为 0；之后可以通过 `DJIMotorSetFreq()` 单独修改某个电机实例的频率档位。这说明该工程不是靠多个不同 RTOS 任务实现多频率，而是靠 **单任务遍历 + 每实例分频** 实现。Sources: [dji_motor.c](Modules/motor/DJImotor/dji_motor.c#L220-L239), [dji_motor.c](Modules/motor/DJImotor/dji_motor.c#L294-L301), [dji_motor.h](Modules/motor/DJImotor/dji_motor.h#L132-L138)

下表是代码中已定义的频率档位及其对应周期。Sources: [motor_def.h](Modules/motor/motor_def.h#L72-L82), [dji_motor.c](Modules/motor/DJImotor/dji_motor.c#L10-L12)

| 频率枚举 | 实际周期 | 代码含义 |
|---|---:|---|
| `MOTOR_FREQ_1000HZ` | 1 ms | 每次任务周期都更新 |
| `MOTOR_FREQ_500HZ` | 2 ms | 每 2 次 1kHz 调用更新一次 |
| `MOTOR_FREQ_200HZ` | 5 ms | 每 5 次调用更新一次 |
| `MOTOR_FREQ_100HZ` | 10 ms | 每 10 次调用更新一次 |

这个表并不是文档推导，而是 `FREQ_PERIOD_MS` 数组与枚举值的一一映射结果。Sources: [motor_def.h](Modules/motor/motor_def.h#L76-L82), [dji_motor.c](Modules/motor/DJImotor/dji_motor.c#L10-L12)

## DJI 电机：用“任务恒定高频 + 实例分频 + 分组群发”控制总线占用

`DJIMotorControl()` 每次运行时会遍历所有已注册 DJI 电机。对每个电机，函数先递增自己的 `tick_counter[i]`，再根据 `control_freq` 查 `FREQ_PERIOD_MS`。只有到达对应周期时才执行 `DJIMotorCompute()` 重算 PID，并把结果写回 `control_cache`；其他周期直接复用缓存值。这里的关键不是“跳过发送”，而是 **跳过重算**。Sources: [dji_motor.c](Modules/motor/DJImotor/dji_motor.c#L366-L398)

随后，函数会把每个电机的输出值按 `sender_group` 和 `message_num` 填入 `sender_assignment[group].tx_buff` 的两个字节槽位中。也就是说，多个电机并不是各自立刻发 CAN 帧，而是先把控制量汇聚到分组报文里，最后再统一发送。Sources: [dji_motor.c](Modules/motor/DJImotor/dji_motor.c#L398-L418)

这种设计之所以成立，是因为 DJI 电机协议天然支持“**四个电机共享一帧控制报文**”。代码中对 BxCAN 预建了 6 个发送实例：`CAN1/2 × {0x1ff, 0x200, 0x2ff}`；注释进一步说明了 C610/C620 与 GM6020 在发送 ID 和反馈 ID 上的分组规则。换句话说，控制层不是“一个电机一帧”，而是“**一个分组一帧**”。Sources: [dji_motor.c](Modules/motor/DJImotor/dji_motor.c#L29-L48)

分组逻辑在 `MotorSenderGrouping()` 中完成。对 M2006/M3508，发送分组由电机拨码 ID 范围决定，对应反馈 ID 为 `0x200 + id`；对 GM6020，反馈 ID 为 `0x204 + id`，发送分组又是另一套映射。函数还会在发现同总线 `rx_id` 冲突时直接报错死循环，因此总线负载之外，**ID 规划本身也是时序可靠性的前提条件**。Sources: [dji_motor.c](Modules/motor/DJImotor/dji_motor.c#L58-L151)

在发送阶段，`DJIMotorControl()` 只对启用的发送组调用 `CANTransmitTry()`，而不是阻塞等待邮箱空闲的 `CANTransmit()`。这意味着 DJI 电机的集中式控制路径优先保证 **任务周期不被 CAN 发送阻塞**；如果当下邮箱或 FIFO 没空，发送会直接失败返回，而不是卡住控制任务。Sources: [dji_motor.c](Modules/motor/DJImotor/dji_motor.c#L408-L418), [bsp_can.c](BSP/can/bsp_can.c#L617-L623)

这种策略直接对应头文件中的提示：如果一条总线上挂载过多 DJI 电机，建议把每个电机反馈频率降为 **500Hz**，并同步降低 `DJIMotorControl()` 任务频率。虽然本页不延伸到具体参数整定，但这条注释已经明确给出了一个经验边界：**过多节点会同时压缩反馈与控制链路的可用带宽**。Sources: [dji_motor.h](Modules/motor/DJImotor/dji_motor.h#L70-L85)

## HT 电机：协议“收到即回传”，因此不能照搬集中群发模型

`motor_task.c` 中对 HT 电机的注释已经说得非常直白：HT04 的反馈方式是“接收到一帧消息后立刻回传”，如果在统一任务里连续发送多个设备的控制帧，可能造成 **总线拥塞**；因此推荐改用 `HTMotorControlInit()` 提供的任务式接口。注释还明确写道，如果把所有 CAN 设备集中在一处发送，最高反馈频率仅能达到 **500Hz**，为了更好的控制效果，应使用新的初始化接口。Sources: [motor_task.c](Modules/motor/motor_task.c#L18-L24)

HT 电机的实现确实体现了这种分离思路。`HTMotorControlInit()` 会为每个已注册 HT 电机创建一个独立线程；线程入口 `HTMotorTask()` 在无限循环中完成 PID 计算、写报文、调用 `CANTransmit()` 发送，然后 `osDelay(1)`，即按 **1ms 周期**重复执行。这里不是“统一任务遍历多个电机”，而是“**每电机一个任务**”。Sources: [HT04.c](Modules/motor/HTmotor/HT04.c#L155-L215), [HT04.c](Modules/motor/HTmotor/HT04.c#L235-L255)

更关键的是，HT 任务使用的是 **阻塞式发送**：`CANTransmit(motor_can, 0.5)`。这与 DJI 路径的 `CANTransmitTry()` 形成鲜明对比。前者会等待邮箱空闲直到超时，后者则直接尝试发送。也就是说，HT 方案在这里接受“线程内部可能短暂等待”，换取每个电机单独控制、避免统一群发瞬时堆积。Sources: [HT04.c](Modules/motor/HTmotor/HT04.c#L205-L214), [bsp_can.c](BSP/can/bsp_can.c#L274-L305), [bsp_can.c](BSP/can/bsp_can.c#L617-L623)

HT 初始化阶段还额外插入了多处延时：进入电机模式后 `DWT_Delay(0.05f)`，编码器校准后再次 `DWT_Delay(0.05f)`，并明确写出“保证下一个电机发送时 CAN 是空闲的”。这说明该驱动不仅运行时敏感，**初始化报文序列本身也在显式避让总线占用**。Sources: [HT04.c](Modules/motor/HTmotor/HT04.c#L141-L147)

此外，HT 的模式切换函数 `HTMotorSetMode()` 直接构造 8 字节命令帧并调用 `CANTransmit(..., 1)`；校零过程 `HTMotorCalibEncoder()` 又会发送控制帧、延时、发送模式命令、再延时。这些实现细节都说明该协议交互不是单向持续下发，而是带有明确的命令-反馈节奏，因此更依赖发送节拍控制。Sources: [HT04.c](Modules/motor/HTmotor/HT04.c#L16-L28), [HT04.c](Modules/motor/HTmotor/HT04.c#L90-L115)

## CAN 层如何影响控制任务：阻塞与非阻塞的取舍

CAN 抽象层同时提供了 `CANTransmit()` 和 `CANTransmitTry()` 两种发送接口。`CANTransmit()` 会在邮箱或 Tx FIFO 满时循环等待，直到超时或发送成功；头文件特别提醒，**超时时间不应该超过调用该函数的任务周期，否则会导致任务阻塞**。这不是一般性建议，而是本工程发送 API 的直接使用约束。Sources: [bsp_can.h](BSP/can/bsp_can.h#L117-L126), [bsp_can.c](BSP/can/bsp_can.c#L274-L305)

与之对应，`CANTransmitTry()` 在 BxCAN 下先检查空邮箱，在 FDCAN 下先检查 Tx FIFO 空闲；若当前不能发，就立即返回 0，不等待。这使它更适合运行在 **统一周期任务** 中，因为它不会拖慢整个任务的调度节拍。Sources: [bsp_can.c](BSP/can/bsp_can.c#L563-L569), [bsp_can.c](BSP/can/bsp_can.c#L617-L623)

因此，从代码已经实现的模式看，选择标准非常清晰：如果是像 DJI 这样由一个公共任务集中处理多个电机，就更倾向于 **非阻塞发送保周期**；如果是像 HT 这样每个设备有独立任务、且协议交互更“黏”，则可以在每个任务内部使用 **带短超时的阻塞发送**。Sources: [dji_motor.c](Modules/motor/DJImotor/dji_motor.c#L408-L418), [HT04.c](Modules/motor/HTmotor/HT04.c#L205-L214), [bsp_can.c](BSP/can/bsp_can.c#L274-L305), [bsp_can.c](BSP/can/bsp_can.c#L617-L623)

## 总线负载不仅来自发包数量，还来自接收路径与过滤器分流

在 BxCAN 模式下，过滤器配置会根据发送 ID 的奇偶把模块分配到 `FIFO0` 或 `FIFO1`；注释明确写出这是为了初始化时按奇偶分散接收负载。对应地，CAN 服务初始化时也会同时开启 `FIFO0` 和 `FIFO1` 的接收中断。也就是说，仓库在接收侧已经有一层 **FIFO 负载均衡**。Sources: [bsp_can.c](BSP/can/bsp_can.c#L36-L47), [bsp_can.c](BSP/can/bsp_can.c#L112-L124), [bsp_can.c](BSP/can/bsp_can.c#L178-L185)

在 FDCAN 模式下，初始化则为多个 FDCAN 控制器配置 FIFO overwrite、全局过滤器拒绝所有非指定 ID，并分别启动通知。这里的重点不是 FDCAN 细节，而是：无论底层是 BxCAN 还是 FDCAN，工程都在尽量缩小无关报文进入软件处理路径的概率，以减少接收处理对实时性的额外消耗。Sources: [bsp_can.c](BSP/can/bsp_can.c#L128-L185)

CAN 注册上限也直接被注释为“这个数量取决于 CAN 总线的负载”，默认 `CAN_MX_REGISTER_CNT` 为 16；`CANRegister()` 在超出上限时会直接报错死循环，并提示“consider balance the load of CAN bus”。这说明本工程没有把“可注册实例数”视为纯内存问题，而是明确把它和 **总线承载能力** 绑定。Sources: [bsp_can.h](BSP/can/bsp_can.h#L43-L57), [bsp_can.c](BSP/can/bsp_can.c#L202-L215)

## 三种典型时序模式对比

下表总结的是当前仓库里已经存在、且与本页主题直接相关的三种模式。Sources: [motor_task.h](Modules/motor/motor_task.h#L15-L22), [motor_task.c](Modules/motor/motor_task.c#L8-L24), [dji_motor.c](Modules/motor/DJImotor/dji_motor.c#L366-L420), [HT04.c](Modules/motor/HTmotor/HT04.c#L155-L215), [bsp_can.c](BSP/can/bsp_can.c#L274-L305), [bsp_can.c](BSP/can/bsp_can.c#L617-L623)

| 模式 | 代表实现 | 调度粒度 | 发送方式 | 对总线负载的处理 |
|---|---|---|---|---|
| 统一高频任务 + 实例分频 | DJI 电机 | 单个公共任务 | `CANTransmitTry()` | 分组报文、非阻塞发送 |
| 每设备独立任务 | HT 电机 | 每电机一个线程 | `CANTransmit()` | 发送节奏分散，避免集中拥塞 |
| 统一任务直连调用 | `MotorControlTask()` 外层 | 子系统级 | 由子模块决定 | 用统一入口组织，不等于统一发送策略 |

这个对比反映的不是“哪种更先进”，而是 **协议和负载模型不同，时序组织就必须不同**。在当前代码里，HT 之所以被拆出专门任务，并不是控制算法不同，而是其反馈机制会放大集中发送的拥塞风险。Sources: [motor_task.c](Modules/motor/motor_task.c#L18-L24), [dji_motor.c](Modules/motor/DJImotor/dji_motor.c#L366-L420), [HT04.c](Modules/motor/HTmotor/HT04.c#L155-L215)

## 实际阅读代码时应抓住的判断标准

如果你在阅读某个电机驱动，想快速判断它的时序风险，应优先看四个点：**任务入口频率、是否实例分频、使用阻塞还是非阻塞发送、协议是否会触发立即反馈**。这四个点在本仓库里分别对应 `MotorControlTask()` 的 1kHz基线、`control_freq`/`control_cache`、`CANTransmit()`/`CANTransmitTry()` 的差异，以及 `motor_task.c` 对 HT 反馈行为的注释。Sources: [motor_task.h](Modules/motor/motor_task.h#L15-L22), [motor_def.h](Modules/motor/motor_def.h#L96-L116), [motor_task.c](Modules/motor/motor_task.c#L18-L24), [bsp_can.h](BSP/can/bsp_can.h#L117-L132)

换句话说，本页真正想建立的不是某个电机型号的知识，而是一个阅读框架：**先看控制周期，再看发包组织，最后看协议反馈是否会把理论周期变成总线瓶颈**。按这个框架继续阅读时，下一步最适合衔接的是 [电机适配层如何屏蔽 DJI/DM 等不同执行器差异](21-dian-ji-gua-pei-ceng-ru-he-ping-bi-dji-dm-deng-bu-tong-zhi-xing-qi-chai-yi) 与 [BSP 初始化原则与外设注册式封装](23-bsp-chu-shi-hua-yuan-ze-yu-wai-she-zhu-ce-shi-feng-zhuang)。Sources: [motor_task.c](Modules/motor/motor_task.c#L8-L24), [dji_motor.h](Modules/motor/DJImotor/dji_motor.h#L70-L85), [bsp_can.c](BSP/can/bsp_can.c#L202-L259)