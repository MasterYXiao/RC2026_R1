本页只解释 **BSP 层为什么只做最小初始化、为什么大量外设采用“注册即启用”的封装方式，以及这种方式在 USART、CAN、PWM 中是如何落地的**。它不展开整机启动链路、任务调度策略或上层业务协议，只聚焦当前目录页 **[BSP 初始化原则与外设注册式封装](23-bsp-chu-shi-hua-yuan-ze-yu-wai-she-zhu-ce-shi-feng-zhuang)** 对应的架构原则与代码证据。Sources: [bsp_init.c](BSP/bsp_init.c#L8-L18), [bsp.md](BSP/bsp.md#L8-L14)

## 先从第一原则看：BSP 只负责“片上外设抽象”，不负责板载功能拼装

仓库中的 BSP 文档明确把 BSP 定义为 **对 MCU 片上外设的封装层**，并特别强调开发板 PCB 上集成的蜂鸣器、加热电阻、WiFi 等，不应直接归入 BSP，而应放在 Modules 层。这说明 BSP 的职责边界不是“和硬件有关的都放这里”，而是更严格的 **“只抽象芯片内部外设能力”**。Sources: [bsp.md](BSP/bsp.md#L8-L14)

这一边界在代码中有直接例子：蜂鸣器功能本身位于 `Modules/alarm/buzzer.c`，而它并没有在 BSP 中实现告警逻辑，而是仅通过 `PWMRegister()` 向 BSP 申请一个 PWM 实例，然后在模块层继续完成音阶、响度和任务轮询逻辑。也就是说，**BSP 提供外设能力，Modules 组合成设备功能**。Sources: [buzzer.c](Modules/alarm/buzzer.c#L37-L59), [buzzer.c](Modules/alarm/buzzer.c#L109-L196)

## BSPInit 的设计意图：统一入口，但只初始化“必须先有”的基础能力

`BSPInit()` 的注释写得非常直接：它是 BSP 层统一入口，但 **这里只初始化必须的 BSP 组件，其他组件在各自模块中初始化**；并且它要求在实时系统启动前调用。当前实现中，`BSPInit()` 只做了两件事：`DWT_Init(168)` 和 `BSPLogInit()`。这说明它并不是“大而全的硬件启动总表”，而是一个 **最小公共基座初始化点**。Sources: [bsp_init.c](BSP/bsp_init.c#L7-L18), [bsp_init.h](BSP/bsp_init.h#L13-L20)

从调用位置看，`RobotInit()` 在关闭中断后调用 `BSPInit()`，随后才继续 LED、IMU、信号量、故障检测、底盘与任务初始化，最后再重新开启中断。这进一步证明：**BSPInit 处于系统初始化的最前段，但它自身保持极简，只保证后续初始化所依赖的计时与日志能力先可用**。Sources: [robot.c](APP/robot.c#L58-L75), [robot.c](APP/robot.c#L101-L118)

`DWT_Init()` 的职责是打开 Cortex-M DWT 计数器、清零 `CYCCNT`、设置 CPU 频率相关参数，并建立后续时间轴计算所需的基础状态；`BSPLogInit()` 则初始化 RTT、配置多个日志通道并写入初始日志。这两者都属于 **“别的初始化过程也会依赖”的公共底层设施**，因此被放进 `BSPInit()`，而不是等待某个具体模块注册时再懒加载。Sources: [bsp_dwt.c](BSP/dwt/bsp_dwt.c#L61-L89), [bsp_log.c](BSP/log/bsp_log.c#L159-L177)

## “不注册，不初始化”是这一页最核心的封装原则

`bsp_init.c` 的注释明确指出：**其他实例型外设如 CAN 和串口，会在注册实例的时候自动初始化，不注册不初始化**。这句话实际上定义了本仓库 BSP 的主导模式：与其在系统启动时统一打开所有外设，不如把外设的启用时机绑定到“有模块真正声明要使用它”的那一刻。Sources: [bsp_init.c](BSP/bsp_init.c#L8-L18), [bsp_init.h](BSP/bsp_init.h#L13-L20)

BSP 总说明文档也与这一点完全一致。它要求 BSP 提供的初始化接口通常命名为 `XXXRegister()`，并指出模块对象内部应持有相应 BSP 实例；同时，BSP 还需要提供收发接口以及接收/发送完成后的回调接口。换句话说，这里的“初始化”不是一次性静态配置，而是 **围绕实例对象、回调绑定和运行接口展开的服务注册**。Sources: [bsp.md](BSP/bsp.md#L11-L14)

## 概念关系图：最小公共初始化 + 按实例注册的外设服务

下面这张图先给出当前页面最重要的关系：`BSPInit()` 只负责底座，而 USART、CAN、PWM 等实例型外设由模块在需要时通过 `Register` 接口向 BSP 申请并激活。Sources: [bsp_init.c](BSP/bsp_init.c#L8-L18), [bsp.md](BSP/bsp.md#L11-L14), [bsp_usart.c](BSP/usart/bsp_usart.c#L52-L87), [bsp_can.c](BSP/can/bsp_can.c#L202-L259), [bsp_pwm.c](BSP/pwm/bsp_pwm.c#L27-L48)

```mermaid
flowchart TD
    A[RobotInit] --> B[BSPInit]
    B --> C[DWT_Init]
    B --> D[BSPLogInit]

    A --> E[各模块初始化]
    E --> F[USARTRegister]
    E --> G[CANRegister]
    E --> H[PWMRegister]

    F --> I[创建 USARTInstance]
    F --> J[启动 DMA/Idle 接收]

    G --> K[首次注册时启动 CAN Service]
    G --> L[为实例添加接收过滤器]

    H --> M[创建 PWMInstance]
    H --> N[启动 PWM 并设置周期/占空比]
```

## 外设注册式封装，到底封装了什么

从头文件定义可以看出，USART、CAN、PWM 都采用了相同的抽象骨架：一类 `Init_Config` 结构体负责提供初始化参数；一类 `Instance` 结构体保存运行期上下文；一个 `Register()` 函数分配实例、写入参数并启动底层服务；其后再通过 `Send`、`Transmit`、`SetDutyRatio` 等运行接口访问硬件。**这不是简单把 HAL 包一层，而是把 HAL 的“句柄式硬件调用”提升为“实例式服务调用”**。Sources: [bsp_usart.h](BSP/usart/bsp_usart.h#L34-L63), [bsp_can.h](BSP/can/bsp_can.h#L59-L97), [bsp_pwm.h](BSP/pwm/bsp_pwm.h#L19-L41)

这种设计还有两个直接效果。第一，模块只需要保存自己的 BSP 实例指针，不必关心全局扫描、过滤器索引、接收重启等底层细节。第二，BSP 可以在统一的中断回调里，根据实例表把硬件事件路由回正确的模块回调。也就是 **模块只声明“我需要哪个外设、收到数据后调用谁”，剩余的资源管理和分发都由 BSP 接管**。Sources: [bsp_usart.c](BSP/usart/bsp_usart.c#L26-L29), [bsp_usart.c](BSP/usart/bsp_usart.c#L155-L179), [bsp_can.c](BSP/can/bsp_can.c#L23-L30), [bsp_pwm.c](BSP/pwm/bsp_pwm.c#L5-L25)

## 三类典型 BSP 注册模式对比

| 外设 | 注册入口 | 注册时做的事 | 运行期事件回路 | 模块侧拿到的对象 |
|---|---|---|---|---|
| USART | `USARTRegister()` | 分配实例、记录句柄/缓冲区/模块回调、立即启动 `ReceiveToIdle DMA` | `HAL_UARTEx_RxEventCallback()` 按句柄查找实例，调用模块回调，再重启接收 | `USARTInstance *` |
| CAN | `CANRegister()` | 首次注册时启动 CAN 服务；为实例配置发送头、写入收发 ID、添加过滤器并登记实例表 | 接收中断中按总线与 ID 匹配实例，再进入模块回调 | `CANInstance *` |
| PWM | `PWMRegister()` | 分配实例、记录定时器/通道/周期/占空比/回调、立即启动 PWM 并写入参数 | `HAL_TIM_PWM_PulseFinishedCallback()` 按定时器与通道定位实例并触发回调 | `PWMInstance *` |

上表反映的是统一模式下的三个变体：**USART 偏“接收服务注册”，CAN 偏“总线过滤与报文服务注册”，PWM 偏“定时输出通道注册”**。三者共同点是都用实例表保存上下文、都在注册时完成必要底层动作、都允许用回调把中断事件送回模块。Sources: [bsp_usart.c](BSP/usart/bsp_usart.c#L41-L49), [bsp_usart.c](BSP/usart/bsp_usart.c#L60-L87), [bsp_usart.c](BSP/usart/bsp_usart.c#L155-L179), [bsp_can.c](BSP/can/bsp_can.c#L147-L187), [bsp_can.c](BSP/can/bsp_can.c#L202-L259), [bsp_pwm.c](BSP/pwm/bsp_pwm.c#L14-L25), [bsp_pwm.c](BSP/pwm/bsp_pwm.c#L27-L48)

## USART：把“串口 + DMA 接收 + 协议回调”注册成一个服务实例

`USARTInstance` 中同时保存了接收缓冲区、缓冲区长度、UART 句柄、模块回调以及模块实例参数；`USART_Init_Config_s` 则要求模块在注册前提供这些信息。于是，模块注册 USART 时不再只是传一个 `UART_HandleTypeDef *`，而是把 **接收策略和协议入口** 一并声明进去。Sources: [bsp_usart.h](BSP/usart/bsp_usart.h#L34-L63)

`USARTRegister()` 的流程很清楚：先检查实例数是否超限，再检查句柄是否重复注册，然后 `malloc` 一个 `USARTInstance`，写入句柄、接收长度、回调和回调参数，最后放入实例表并调用 `USARTServiceInit()`。而 `USARTServiceInit()` 会立即启动 `HAL_UARTEx_ReceiveToIdle_DMA()`，并关闭 DMA 半传输中断，以避免 HAL 回调重复进入。也就是说，**串口服务的真正启用，就发生在注册成功这一刻**。Sources: [bsp_usart.c](BSP/usart/bsp_usart.c#L32-L49), [bsp_usart.c](BSP/usart/bsp_usart.c#L60-L87)

运行期的关键点在 `HAL_UARTEx_RxEventCallback()`：它遍历所有已注册实例，按 `huart` 找到对应实例，若模块回调存在则将 `module_callback_param`、接收缓冲区和本次长度交给模块，然后清空已接收区域并重新启动 `ReceiveToIdle DMA`。因此，BSP 在这里承担的是 **统一收包、统一回调分发、统一重启接收链路**。Sources: [bsp_usart.c](BSP/usart/bsp_usart.c#L145-L179)

IMU 模块是一个标准用例。`SaberRegister()` 中先分配 `SaberInstance`，再构造 `USART_Init_Config_s`，将串口句柄、接收长度、回调函数 `Saber_RxCallback` 和模块实例指针一起传给 `USARTRegister()`，返回的 `USARTInstance *` 保存在模块内部。这里可以直接看到 **模块把协议解析回调“挂接”到 BSP 串口实例上** 的方式。Sources: [IMU.c](Modules/imu/IMU.c#L138-L156)

## CAN：把“报文上下文 + 过滤规则 + 总线服务”注册成实例

`CANInstance` 除了保存 `can_handle`、`txconf`、`tx_buff`、`rx_buff`、`tx_id`、`rx_id` 外，还保存了 `can_module_callback` 和一个 `id` 指针，用于把收到报文后的处理回到所属模块。相比 USART，CAN 的实例中额外固化了 **发送头和 ID 对应关系**。Sources: [bsp_can.h](BSP/can/bsp_can.h#L59-L80)

`CANRegister()` 的行为比 USART 更明显地体现“按需启动”。当 `idx == 0` 时，它会先调用 `CANServiceInit()`，也就是 **只有第一个 CAN 用户出现时，才真正启动 CAN 外设和接收通知**。之后它检查实例数上限与重复 `rx_id`，分配实例，配置发送头，写入回调、收发 ID 与所有者指针，调用 `CANAddFilter()` 为该实例加入接收过滤器，最后把实例放进全局表。Sources: [bsp_can.c](BSP/can/bsp_can.c#L202-L259)

`CANServiceInit()` 负责总线级硬件启动与中断使能，而 `CANAddFilter()` 负责实例级过滤器分配。对 BxCAN，它按总线将过滤器分配给 `CAN1` 或 `CAN2`，并根据 `tx_id` 奇偶把实例映射到不同 FIFO；对 FDCAN，则为不同控制器维护各自过滤器索引。这个分层说明 CAN 的注册不是单纯“记录一个指针”，而是 **同时建立实例与底层接收路径之间的过滤关联**。Sources: [bsp_can.c](BSP/can/bsp_can.c#L35-L63), [bsp_can.c](BSP/can/bsp_can.c#L66-L124), [bsp_can.c](BSP/can/bsp_can.c#L128-L187)

运行时，模块只需面向 `CANInstance` 使用 `CANSetDLC()`、`CANTransmit()` 或 `CANTransmitTry()` 等接口，而不需要自己处理邮箱空闲等待、超时统计或 HAL 发送头填写。这里体现出的封装重点是：**模块负责写业务数据，BSP 负责把业务数据投递到正确总线与正确报文配置中**。Sources: [bsp_can.h](BSP/can/bsp_can.h#L104-L132), [bsp_can.c](BSP/can/bsp_can.c#L261-L306), [bsp_can.c](BSP/can/bsp_can.c#L308-L330)

## PWM：把“定时器通道”注册为可配置输出实例

`PWMInstance` 保存了定时器句柄、通道、时钟频率、周期、占空比、回调和实例 ID；`PWM_Init_Config_s` 则提供注册时所需的初始参数。与 USART、CAN 相比，PWM 的模型更简单，但结构仍然一致：**配置结构体进，实例对象出**。Sources: [bsp_pwm.h](BSP/pwm/bsp_pwm.h#L19-L41)

`PWMRegister()` 在实例数检查后分配并清零对象，写入 `htim`、`channel`、`period`、`dutyratio`、`callback`、`id`，接着调用 `PWMSelectTclk()` 计算时钟频率，然后立刻 `HAL_TIM_PWM_Start()`，再设置周期与占空比，最后登记到全局实例表。这说明 PWM 也采用相同哲学：**注册不是“留档”，而是“创建后立即进入可用状态”**。Sources: [bsp_pwm.c](BSP/pwm/bsp_pwm.c#L27-L48), [bsp_pwm.c](BSP/pwm/bsp_pwm.c#L109-L136)

蜂鸣器模块再次体现了这一点：`BuzzerInit()` 只构造一个 `PWM_Init_Config_s`，指定 `htim12`、`TIM_CHANNEL_2`、默认周期与占空比，然后交给 `PWMRegister()`；后续任务里通过 `PWMSetDutyRatio()` 和 `PWMSetPeriod()` 控制响度与频率。模块不需要直接接触定时器寄存器，也不需要自己重新组织初始化逻辑。Sources: [buzzer.c](Modules/alarm/buzzer.c#L37-L59), [buzzer.c](Modules/alarm/buzzer.c#L117-L196), [bsp_pwm.c](BSP/pwm/bsp_pwm.c#L68-L81)

## 交互图：模块如何通过 Register 接口接入 BSP

下面这张图更适合从“对象关系”视角理解本页主题。重点不是任务调度，而是 **模块实例如何拥有 BSP 实例，BSP 又如何在中断中把事件送回模块回调**。Sources: [bsp_usart.h](BSP/usart/bsp_usart.h#L46-L63), [bsp_can.h](BSP/can/bsp_can.h#L61-L97), [bsp_pwm.h](BSP/pwm/bsp_pwm.h#L21-L41), [IMU.c](Modules/imu/IMU.c#L142-L156), [buzzer.c](Modules/alarm/buzzer.c#L44-L59)

```mermaid
classDiagram
    class SaberInstance {
        +USARTInstance* usart_instance
        +rx_buff
        +euler_data
    }

    class USART_Init_Config_s {
        +UART_HandleTypeDef* usart_handle
        +uint8_t recv_buff_size
        +usart_module_callback module_callback
        +void* moduleinstance
    }

    class USARTInstance {
        +recv_buff
        +recv_buff_size
        +UART_HandleTypeDef* usart_handle
        +module_callback
        +module_callback_param
    }

    class BuzzerModule {
        +PWMInstance* buzzer
    }

    class PWM_Init_Config_s {
        +TIM_HandleTypeDef* htim
        +uint32_t channel
        +float period
        +float dutyratio
        +callback
    }

    class PWMInstance {
        +TIM_HandleTypeDef* htim
        +uint32_t channel
        +float period
        +float dutyratio
        +callback
    }

    SaberInstance --> USARTInstance : 持有
    USART_Init_Config_s --> USARTInstance : Register创建
    BuzzerModule --> PWMInstance : 持有
    PWM_Init_Config_s --> PWMInstance : Register创建
```

## 这种封装方式解决了什么问题

第一，它避免了系统启动阶段的“全量外设初始化”。`BSPInit()` 只保留 DWT 与日志这类基础设施，而 USART、CAN、PWM 等只有在实际模块注册时才启用。对仓库当前实现而言，这是一种明确的 **延迟初始化/按需启用** 策略，而不是把所有外设都预先拉起。Sources: [bsp_init.c](BSP/bsp_init.c#L8-L18), [bsp_can.c](BSP/can/bsp_can.c#L202-L208), [bsp_usart.c](BSP/usart/bsp_usart.c#L83-L86), [bsp_pwm.c](BSP/pwm/bsp_pwm.c#L41-L47)

第二，它把“硬件中断入口”和“模块协议处理入口”分离开了。以 USART 为例，HAL 回调统一进入 BSP，再由 BSP 根据实例表定位模块回调；CAN 和 PWM 也都保留了类似的全局实例表。于是业务模块不需要自己接管底层中断分发，只需要提供回调函数和实例上下文即可。Sources: [bsp_usart.c](BSP/usart/bsp_usart.c#L155-L179), [bsp_can.c](BSP/can/bsp_can.c#L23-L30), [bsp_pwm.c](BSP/pwm/bsp_pwm.c#L14-L25)

第三，它形成了稳定的扩展模板。无论是 IMU、视觉串口、舵机还是蜂鸣器，接入动作都近似为：**构造配置结构体 → 调用 Register → 保存返回实例 → 后续通过实例 API 运行**。这让新增外设接入的心智模型保持一致，即便底层分别是 DMA 串口、CAN 过滤器或定时器输出。Sources: [IMU.c](Modules/imu/IMU.c#L142-L156), [master_process.c](Modules/master_machine/master_process.c#L76-L90), [servo_motor.c](Modules/motor/servo_motor/servo_motor.c#L14-L39), [buzzer.c](Modules/alarm/buzzer.c#L44-L59)

## 需要把握的边界与约束

本仓库文档已经给出一个重要边界：BSP 应提供初始化/注册接口、必要功能接口，以及回调接口；它不是上层模块逻辑的承载地。因此，当某个功能需要解释“告警级别如何映射音阶”“视觉协议如何解码”“电机控制状态如何组织”时，那已经超出本页主题，属于 Modules 或 APP 层问题，而不属于 BSP 初始化原则本身。Sources: [bsp.md](BSP/bsp.md#L8-L14)

从现有实现还能直接观察到一个工程约束：这些 Register 接口普遍使用静态实例表加 `malloc` 分配，并且会检查最大实例数或重复注册。一旦超过上限或出现冲突，代码会停在错误循环中。因此，这种注册式封装虽然统一了接入方式，但也要求调用方 **在系统初始化期完成一次性、无冲突的实例登记**。Sources: [bsp_usart.c](BSP/usart/bsp_usart.c#L26-L29), [bsp_usart.c](BSP/usart/bsp_usart.c#L62-L75), [bsp_can.c](BSP/can/bsp_can.c#L209-L230), [bsp_pwm.c](BSP/pwm/bsp_pwm.c#L27-L33)

## 如何阅读这一页之后的相关内容

如果你已经理解了本页的核心结论——**BSPInit 只做最小公共初始化，实例型外设通过 Register 接口按需启用，并通过实例表与回调完成模块解耦**——下一步最合适的延伸阅读是查看具体基础设施如何影响运行时行为：总线与控制周期关系见 [电机控制任务的时序要求与总线负载考量](24-dian-ji-kong-zhi-ren-wu-de-shi-xu-yao-qiu-yu-zong-xian-fu-zai-kao-liang)，模块协作落地见 [IMU、LED、蜂鸣器与守护模块的协作方式](25-imu-led-feng-ming-qi-yu-shou-hu-mo-kuai-de-xie-zuo-fang-shi)，而更宏观的职责边界则可回看 [三层架构全景：APP、BSP 与 Modules 的职责边界](13-san-ceng-jia-gou-quan-jing-app-bsp-yu-modules-de-zhi-ze-bian-jie)。Sources: [bsp.md](BSP/bsp.md#L8-L14), [bsp_init.c](BSP/bsp_init.c#L8-L18)