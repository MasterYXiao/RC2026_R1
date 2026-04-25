本页只解释**底盘电机适配层**本身：它如何在底盘车型代码与底层电机驱动之间建立一层统一合同，使上层车型逻辑只依赖 `create / set_ref / sample_feedback / is_online` 四类行为，而不直接接触 `DJIMotorInstance`、`DMMotorInstance` 等厂商私有类型。适配层位于 `APP/chassis/motor_adapter/`，并被底盘公共上下文中的 `ChassisMotorAdapterRuntime_t` 持有。Sources: [README.md](APP/chassis/README.md#L29-L32) [chassis.h](APP/chassis/chassis.h#L213-L219) [底盘架构说明.md](APP/chassis/docs/底盘架构说明.md#L21-L28)

## 先从第一性原理看：它到底在屏蔽什么

这里被屏蔽的不是“电机是否能转”这种最低层差异，而是**上层底盘控制真正依赖的四类差异**：实例创建参数、目标写入接口、反馈字段语义、在线状态查询。`chassis_motor_adapter.h` 用 `MotorAdapterInit_t` 统一创建入参，用 `ChassisMotorFeedback_t` 统一反馈镜像，用 `MotorAdapterOps_t` 统一行为表；同时明确说明 `set_ref` 的物理语义**不保证跨厂商完全一致**，当前阶段只是提供统一调用入口，因此适配层的目标是“统一访问方式”，不是“强行抹平成完全相同的控制学含义”。Sources: [chassis_motor_adapter.h](APP/chassis/motor_adapter/chassis_motor_adapter.h#L34-L54) [chassis_motor_adapter.h](APP/chassis/motor_adapter/chassis_motor_adapter.h#L56-L76) [chassis_motor_adapter.h](APP/chassis/motor_adapter/chassis_motor_adapter.h#L78-L90)

```mermaid
flowchart LR
    A[车型代码 chassis_xxx.c] --> B[MotorAdapterOps_t]
    B --> C1[DJI drive ops]
    B --> C2[DJI steer ops]
    B --> C3[DM drive ops]

    C1 --> D1[DJIMotorInit / DJIMotorSetRef]
    C2 --> D1
    C3 --> D2[DMMotorInit / DMMotorSetRef]

    D1 --> E[统一反馈 ChassisMotorFeedback_t]
    D2 --> E
```

上图对应的架构关键点是：车型代码只保存 `ops` 指针和 `void*` 电机句柄数组，而不保存任何厂商类型；因此车型实现可以在不修改采样与目标下发主流程的前提下切换 DJI 或 DM adapter。Sources: [chassis.h](APP/chassis/chassis.h#L213-L219) [chassis_ops.c](APP/chassis/chassis_ops.c#L54-L77) [chassis_mecanum_x.c](APP/chassis/chassis_mecanum_x.c#L380-L393) [chassis_swerve.c](APP/chassis/chassis_swerve.c#L704-L717)

## 统一抽象面：Facade 合同如何设计

`MotorAdapterInit_t` 把底盘侧真正关心的电机建模信息统一成一份公共合同：是否是转向电机、轮位索引、电机类型、安装方向符号、总线句柄、发送 ID、零位偏置，以及闭环/反馈源/前馈/控制频率等控制配置。它刻意不暴露任何 `DJIMotorInstance` 或 `DMMotorInstance` 内部字段，因此底盘层不会与某个厂商驱动头文件的数据布局耦合。Sources: [chassis_motor_adapter.h](APP/chassis/motor_adapter/chassis_motor_adapter.h#L34-L54)

`ChassisMotorFeedback_t` 则把反馈统一成“速度、角度、里程、在线状态 + 有效位”的镜像合同。这里最关键的设计不是字段本身，而是 `validity_flags`：它允许某个 adapter 只承诺一部分反馈能力，例如某些驱动只能可靠提供速度和位置，但不承诺连续累计里程；上层据此做条件分支，而不是假设所有电机都能提供同样精度和语义的反馈。Sources: [chassis_motor_adapter.h](APP/chassis/motor_adapter/chassis_motor_adapter.h#L26-L32) [chassis_motor_adapter.h](APP/chassis/motor_adapter/chassis_motor_adapter.h#L56-L76)

## 行为表模式：为什么能做到“同一套车型逻辑”

`MotorAdapterOps_t` 的四个函数指针形成了典型的**行为表/策略对象**模式。车型代码在注册阶段拿到 `hub_ops`、`steer_ops`，之后只做三件事：调用 `create` 创建实例、调用 `sample_feedback` 采样反馈、调用 `set_ref` 下发目标，在线统计时调用 `is_online`。这意味着车型代码中的控制链路与厂商驱动解耦，真正变化的只是 `ops` 的实现。Sources: [chassis_motor_adapter.h](APP/chassis/motor_adapter/chassis_motor_adapter.h#L78-L90) [chassis.h](APP/chassis/chassis.h#L213-L219)

在选择层，`ChassisLegacySelectHubAdapterOps()` 通过编译宏 `CHASSIS_LEGACY_HUB_USE_DM_ADAPTER` 在 DJI drive 与 DM drive 之间切换；`ChassisLegacySelectSteerAdapterOps()` 当前则只在舵轮车型返回 DJI steer adapter，其余车型返回 `NULL`。这说明“屏蔽差异”的方式不是把全部厂商逻辑揉进车型代码，而是把差异收口到**选择器 + 行为表**。Sources: [chassis_ops.c](APP/chassis/chassis_ops.c#L33-L45) [chassis_ops.c](APP/chassis/chassis_ops.c#L48-L77)

## DJI 适配器如何映射到底层驱动

DJI adapter 的私有句柄 `ChassisDjiMotorHandle_t` 保存了底层 `DJIMotorInstance*`，同时缓存零位、安装方向、是否为转向电机。这样做的结果是：底盘 facade 层只看到 `void*`，但 adapter 内部仍可根据这些附加元数据修正反馈方向与零位，而这些信息无需扩散到车型代码。Sources: [chassis_motor_adapter_dji.c](APP/chassis/motor_adapter/chassis_motor_adapter_dji.c#L24-L30)

在创建阶段，DJI adapter 会根据 `is_steer_motor` 或强制转向模式，自动决定默认电机类型与默认闭环：驱动轮默认 `M3508 + SPEED_LOOP`，转向轮默认 `GM6020 + ANGLE_LOOP/ANGLE_AND_SPEED_LOOP`；同时写入 CAN 句柄、发送 ID、方向反转、反馈源、前馈，以及对应的默认 PID 参数。最后它调用 `DJIMotorInit()` 生成真实实例，并按驱动/转向默认频率设置为 `500Hz / 200Hz`。Sources: [chassis_motor_adapter_dji.c](APP/chassis/motor_adapter/chassis_motor_adapter_dji.c#L56-L92) [chassis_motor_adapter_dji.c](APP/chassis/motor_adapter/chassis_motor_adapter_dji.c#L94-L170)

在目标下发阶段，DJI adapter 并不额外转换目标值，而是直接把 `ref` 透传给 `DJIMotorSetRef()`。这与 facade 头文件中的说明一致：`ref` 的单位和物理语义由具体 adapter 与实例配置决定，统一的是调用入口，不是所有电机的控制意义完全一致。Sources: [chassis_motor_adapter_dji.c](APP/chassis/motor_adapter/chassis_motor_adapter_dji.c#L183-L192) [chassis_motor_adapter.h](APP/chassis/motor_adapter/chassis_motor_adapter.h#L82-L88)

在反馈采样阶段，DJI adapter 能提供更完整的连续反馈。若是转向电机，它把 `total_angle - zero_offset_deg` 映射为连续角度 `angle_rad`，并置位 `ANGLE_CONTINUOUS`；若是驱动轮，它进一步基于 `WHEEL_MOTOR_RATIO` 和 `WHEEL_RADIUS` 计算 `speed_mps`、`distance_m`、连续角度和连续里程，并置位 `DISTANCE_CONTINUOUS`。这意味着上层在使用 DJI drive adapter 时，可以直接依赖累计里程而不是退化为速度积分。Sources: [chassis_motor_adapter_dji.c](APP/chassis/motor_adapter/chassis_motor_adapter_dji.c#L205-L248)

## DM 适配器如何映射到底层驱动

DM adapter 也采用私有句柄封装方式，但其当前实现只提供 `drive_ops`，没有与 DJI 对应的独立 steer ops 导出；文件头注释也明确说明，DM 反馈字段目前只做“最小合理映射”，保留后续细化空间。Sources: [chassis_motor_adapter_dm.c](APP/chassis/motor_adapter/chassis_motor_adapter_dm.c#L6-L12) [chassis_motor_adapter_dm.c](APP/chassis/motor_adapter/chassis_motor_adapter_dm.c#L29-L35) [chassis_motor_adapter_dm.c](APP/chassis/motor_adapter/chassis_motor_adapter_dm.c#L183-L189)

在创建阶段，DM adapter 的默认电机类型是 `DM3519`，默认外环和闭环都设为 `OPEN_LOOP`，同样写入方向符号、反馈源、前馈、CAN 句柄与发送 ID，然后调用 `DMMotorInit()` 生成底层实例。与 DJI 版本相比，这里没有单独设置控制频率的调用，也没有像 `GM6020/M3508` 那样的默认 PID 填充逻辑。Sources: [chassis_motor_adapter_dm.c](APP/chassis/motor_adapter/chassis_motor_adapter_dm.c#L61-L118)

在反馈采样阶段，DM adapter 从 `DM_Motor_Measure_s` 读取 `velocity` 与 `position`，结合安装方向和零位偏置得到 `speed_rpm`、`angle_rad`，对于驱动轮还计算 `speed_mps`；但它明确把 `distance_m` 置为 `0.0f`，且只置位 `SPEED_VALID | ANGLE_VALID`，不置位连续角/连续里程相关标志。这是适配层屏蔽差异的关键证据：不是伪造 DJI 同等语义，而是通过有效位把“DM 当前仅保证哪些反馈”明确暴露给上层。Sources: [chassis_motor_adapter_dm.c](APP/chassis/motor_adapter/chassis_motor_adapter_dm.c#L143-L180)

## DJI 与 DM 被屏蔽后的“同”与保留下来的“异”

下表总结了适配层完成屏蔽后的统一点与仍然保留的差异边界。Sources: [chassis_motor_adapter.h](APP/chassis/motor_adapter/chassis_motor_adapter.h#L34-L90) [chassis_motor_adapter_dji.c](APP/chassis/motor_adapter/chassis_motor_adapter_dji.c#L94-L170) [chassis_motor_adapter_dji.c](APP/chassis/motor_adapter/chassis_motor_adapter_dji.c#L205-L248) [chassis_motor_adapter_dm.c](APP/chassis/motor_adapter/chassis_motor_adapter_dm.c#L61-L118) [chassis_motor_adapter_dm.c](APP/chassis/motor_adapter/chassis_motor_adapter_dm.c#L143-L180)

| 维度 | 统一后的对外形态 | DJI adapter 实现 | DM adapter 实现 |
|---|---|---|---|
| 实例类型 | `void*` 句柄 | 私有包装 `DJIMotorInstance*` | 私有包装 `DMMotorInstance*` |
| 创建入口 | `ops->create(cfg)` | `DJIMotorInit()` | `DMMotorInit()` |
| 目标下发 | `ops->set_ref(motor, ref)` | 透传到 `DJIMotorSetRef()` | 透传到 `DMMotorSetRef()` |
| 在线判断 | `ops->is_online()` | 查 `daemon` | 查 `motor_daemon` |
| 反馈容器 | `ChassisMotorFeedback_t` | 可提供连续角/连续里程 | 当前只保证速度/角度 |
| 默认电机 | 配置缺省时由 adapter 决定 | 驱动默认 M3508，转向默认 GM6020 | 默认 DM3519 |
| 默认闭环 | 配置缺省时由 adapter 决定 | 驱动速度环，转向角度+速度环 | 当前默认开环 |

真正被**保留下来**的差异主要有两类。第一类是**控制语义差异**：头文件已经声明 `set_ref` 不保证跨厂商语义一致，因此统一的是“调用方式”，不是“ref 一定表示同一个物理量”。第二类是**反馈能力差异**：DJI drive adapter 提供连续里程，DM drive adapter 当前不提供，这会影响上层里程计算是否能直接使用累计值。Sources: [chassis_motor_adapter.h](APP/chassis/motor_adapter/chassis_motor_adapter.h#L82-L88) [chassis_motor_adapter_dji.c](APP/chassis/motor_adapter/chassis_motor_adapter_dji.c#L230-L245) [chassis_motor_adapter_dm.c](APP/chassis/motor_adapter/chassis_motor_adapter_dm.c#L161-L180)

## 车型代码如何“无感”使用适配层

以 X 型麦轮为例，车型代码在 `fill_drive_init_cfg()` 中只负责填写统一的 `MotorAdapterInit_t`：轮位、方向符号、CAN 总线、发送 ID，以及是否采用默认的闭环与频率。真正使用 DJI 还是 DM，不在这个函数里决定。Sources: [chassis_mecanum_x.c](APP/chassis/chassis_mecanum_x.c#L168-L196)

注册阶段，X 型麦轮先通过 `ChassisLegacySelectHubAdapterOps()` 取到 `hub_ops`，然后对四个轮位统一调用 `hub_ops->create(&cfg)`；后续采样阶段统一调用 `hub_ops->sample_feedback()`，目标下发阶段统一调用 `hub_ops->set_ref()`。整条车型主流程没有任何 `DJIMotor...` 或 `DMMotor...` 分支，这正是适配层隔离厂商差异后的直接效果。Sources: [chassis_mecanum_x.c](APP/chassis/chassis_mecanum_x.c#L370-L393) [chassis_mecanum_x.c](APP/chassis/chassis_mecanum_x.c#L403-L467) [chassis_mecanum_x.c](APP/chassis/chassis_mecanum_x.c#L531-L559)

更关键的是，采样代码不是直接相信所有反馈都完整可用，而是检查 `validity_flags`：有 `SPEED_VALID` 才更新速度；有 `DISTANCE_VALID` 才使用 `distance_m`，否则退化为 `wheel->odometer_m += wheel->speed_mps * CTRL_DT`。这正是适配层合同设计发挥作用的地方——上层不需要知道“当前是 DJI 还是 DM”，只需要知道“这次反馈中哪些字段可靠”。Sources: [chassis_mecanum_x.c](APP/chassis/chassis_mecanum_x.c#L421-L456)

## 舵轮场景：同一底盘内并存不同 adapter

在舵轮车型中，`ctx->motor_adapter.hub_ops` 与 `ctx->motor_adapter.steer_ops` 分别独立选择。驱动轮通过 `chassis_model_swerve_fill_drive_init_cfg()` 统一填充为轮毂电机配置，而转向轮则显式填入 `GM6020`、角度外环、角度+速度闭环、零位偏置和 `200Hz` 控制频率。Sources: [chassis_swerve.c](APP/chassis/chassis_swerve.c#L408-L436) [chassis_swerve.c](APP/chassis/chassis_swerve.c#L678-L747)

这说明适配层不仅能在“整车换一种电机”时发挥作用，也能在**同一车型内部同时容纳多种执行器角色**：轮毂与转向分别挂接不同的 adapter ops，但车型后续的采样与目标下发模式仍然保持一致。Sources: [chassis_swerve.c](APP/chassis/chassis_swerve.c#L691-L747)

```mermaid
flowchart TD
    A[舵轮 register_motors] --> B[选择 hub_ops]
    A --> C[选择 steer_ops]
    B --> D[填充 drive MotorAdapterInit_t]
    C --> E[填充 steer MotorAdapterInit_t]
    D --> F[hub_ops.create]
    E --> G[steer_ops.create]
    F --> H[hub_motor[i]]
    G --> I[steer_motor[i]]
```

## 在线状态也被统一了

适配层连“在线”这一件事也做了统一封装。DJI 通过 `motor->daemon` 判断，DM 通过 `motor->motor_daemon` 判断；但在底盘公共层里，只需要遍历 `hub_ops->is_online` 和 `steer_ops->is_online` 即可完成 native adapter 路径的在线统计。Sources: [chassis_motor_adapter_dji.c](APP/chassis/motor_adapter/chassis_motor_adapter_dji.c#L194-L203) [chassis_motor_adapter_dm.c](APP/chassis/motor_adapter/chassis_motor_adapter_dm.c#L132-L141) [chassis_ops.c](APP/chassis/chassis_ops.c#L150-L177) [chassis_ops.c](APP/chassis/chassis_ops.c#L221-L240)

这种统一还有一个迁移价值：`ChassisAnyMotorOnline()` 和 `ChassisAllMotorsOnline()` 同时兼容旧的 legacy 实例表与新的 adapter runtime 路径，说明适配层并不是一次性重写，而是被设计成可以逐车型替换原有直接电机实例访问方式。Sources: [chassis_ops.c](APP/chassis/chassis_ops.c#L28-L31) [chassis_ops.c](APP/chassis/chassis_ops.c#L134-L179) [chassis_ops.c](APP/chassis/chassis_ops.c#L188-L240)

## 适配层真正带来的架构收益

从代码证据看，这一层的核心收益不是“减少几行 if-else”，而是把差异拆到三个稳定边界：**选择差异在 `chassis_ops.c`，厂商映射差异在 `motor_adapter/*.c`，车型控制逻辑保留在 `chassis_xxx.c`**。因此新增或切换执行器时，首先修改的是 adapter 或 adapter 选择器，而不是把厂商细节散落到每个车型的逆解、采样和控制代码中。Sources: [chassis_ops.c](APP/chassis/chassis_ops.c#L48-L77) [README.md](APP/chassis/README.md#L34-L45) [底盘使用与配置.md](APP/chassis/docs/底盘使用与配置.md#L281-L291) [底盘使用与配置.md](APP/chassis/docs/底盘使用与配置.md#L317-L329)

但这层抽象也刻意保留了现实边界：当前只有 DJI drive/steer 与 DM drive 被显式导出；DM 反馈不承诺连续里程；`set_ref` 跨厂商物理意义未被完全统一。所以它是一层**工程上可迁移、可演进的访问抽象**，而不是一个已经把所有执行器能力严格标准化的总线协议。Sources: [chassis_motor_adapter.h](APP/chassis/motor_adapter/chassis_motor_adapter.h#L82-L88) [chassis_motor_adapter.h](APP/chassis/motor_adapter/chassis_motor_adapter.h#L93-L98) [chassis_motor_adapter_dm.c](APP/chassis/motor_adapter/chassis_motor_adapter_dm.c#L161-L180)

## 你在这里之后，应该继续看什么

如果你想继续理解“适配后的电机反馈如何进入底盘姿态与里程控制链”，下一页应看[底盘坐标系、速度参考系与姿态控制模式](22-di-pan-zuo-biao-xi-su-du-can-kao-xi-yu-zi-tai-kong-zhi-mo-shi)。如果你想看“底层电机任务如何调度，以及频率与总线负载如何限制 adapter 的使用方式”，下一页应看[电机控制任务的时序要求与总线负载考量](24-dian-ji-kong-zhi-ren-wu-de-shi-xu-yao-qiu-yu-zong-xian-fu-zai-kao-liang)。Sources: [README.md](APP/chassis/README.md#L39-L54) [dji_motor.h](Modules/motor/DJImotor/dji_motor.h#L69-L77) [底盘使用与配置.md](APP/chassis/docs/底盘使用与配置.md#L293-L315)