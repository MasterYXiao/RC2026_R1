本页解释底盘层如何在**同一套公共上下文与统一操作表**之上，承载 O 型麦轮、X 型麦轮、三轮全向、两轮差速与四轮舵轮五类车型。核心不是“把所有车型写成一样”，而是把**共性的控制生命周期**固定下来，把**运动学差异**收敛到车型专属 `ChassisOps_t` 实现里：初始化、注册电机、采样反馈、机体系里程计、逆运动学、目标下发这六个阶段保持一致，而轮数、轮序、几何参数、转向能力与目标格式则由车型文件各自决定。Sources: [chassis.h](APP/chassis/chassis.h#L246-L285), [chassis_ops.h](APP/chassis/chassis_ops.h#L6-L16), [chassis_ops.c](APP/chassis/chassis_ops.c#L842-L865)

## 统一抽象的第一原则：固定生命周期，开放车型实现

代码层的统一抽象入口是 `ChassisOps_t`。这个结构体用 `model_id`、`model_name` 标识车型，并规定六个函数槽位：`init`、`register_motors`、`sample_feedback`、`compute_body_odom`、`inverse_kinematics`、`apply_targets`。因此，控制框架并不直接关心“当前是麦轮还是舵轮”，它只要求当前车型能完成这六个动作。`ChassisContext_t` 则承担统一数据面，内部同时持有几何参数、控制命令、IMU 状态、轮状态、执行器目标、电机适配器运行态和最新里程计。Sources: [chassis.h](APP/chassis/chassis.h#L205-L285)

在运行时，`ChassisSelectOps()` 根据车型编号选择对应实现：O 型麦轮返回 `g_chassis_mecanum_o_ops`，X 型麦轮返回 `g_chassis_mecanum_x_ops`，三全向返回 `g_chassis_omni3_ops`，舵轮返回 `g_chassis_swerve_ops`，差速返回 `g_chassis_differential_ops`。这意味着“多车型统一抽象”的真正载体并不是一个巨大 `switch-case` 控制函数，而是**按车型分文件定义的行为表**。Sources: [chassis_ops.c](APP/chassis/chassis_ops.c#L848-L865), [chassis_ops.h](APP/chassis/chassis_ops.h#L6-L16)

```mermaid
flowchart LR
    A[ChassisContext_t 统一数据面] --> B[ChassisOps_t 统一行为面]
    B --> C1[O型麦轮]
    B --> C2[X型麦轮]
    B --> C3[三全向]
    B --> C4[差速]
    B --> C5[舵轮]

    C1 --> D[init/register/sample/odom/IK/apply]
    C2 --> D
    C3 --> D
    C4 --> D
    C5 --> D
```

上图的阅读方式是：`ChassisContext_t` 提供共享状态容器，`ChassisOps_t` 提供统一接口规范，而每个车型文件只需实现相同的六阶段生命周期，即可接入同一套控制主线。Sources: [chassis.h](APP/chassis/chassis.h#L246-L285), [chassis_ops.c](APP/chassis/chassis_ops.c#L848-L865)

## 统一控制主线：框架先调用，再由车型分化

在 odom 任务里，公共框架会先设置 writer 角色，再根据 `ctx->ops` 顺序调用 `sample_feedback()`、`compute_body_odom()`，随后统一执行 `ChassisBodyToMapTransformStep()`，把车型只负责的**机体系 odom**继续变换为地图系 odom，最后发布 snapshot。这里最关键的边界是：**车型层只算 body odom，公共层统一做 body→map transform**。因此，多车型抽象不仅统一了接口，还统一了职责分界。Sources: [chassis_task.c](APP/chassis/chassis_task.c#L153-L218), [chassis_ops.c](APP/chassis/chassis_ops.c#L10-L12)

这条主线天然适合多车型共存，因为不同车型在“如何从轮反馈恢复车体速度”“如何从车体命令分解到车轮/舵向目标”上差异很大，但在“采样→正解→变换→发布”这个时序上没有本质差异。框架层只维持流程稳定，车型层只替换运动学和执行器映射。Sources: [chassis_task.c](APP/chassis/chassis_task.c#L197-L217), [chassis.h](APP/chassis/chassis.h#L248-L256)

```mermaid
flowchart TD
    A[统一任务框架] --> B[sample_feedback]
    B --> C[compute_body_odom]
    C --> D[ChassisBodyToMapTransformStep]
    D --> E[publish snapshot]

    C --> F[不同车型的运动学实现]
    F --> F1[麦轮正解]
    F --> F2[三全向正解]
    F --> F3[差速正解]
    F --> F4[舵轮正解]
```

该图强调的不是调度细节，而是抽象边界：**统一流程在上，车型运动学在下**。Sources: [chassis_task.c](APP/chassis/chassis_task.c#L153-L218), [chassis.h](APP/chassis/chassis.h#L248-L256)

## 编译期车型选择：轮数与是否带转向先被静态确定

`chassis_def.h` 在编译期先定义车型编号，再由 `CHASSIS_SELECTED_MODEL` 推导 `CHASSIS_WHEEL_COUNT` 与 `CHASSIS_HAS_STEER`。这一步非常关键，因为后续 `ChassisContext_t` 中的数组维度、轮位索引宏、很多车型文件中的 `#if CHASSIS_WHEEL_COUNT == ...` 条件编译，都建立在这里。换言之，这套统一抽象并不是“运行时动态多态到任意维度数组”，而是“**统一接口 + 编译期静态裁剪**”。Sources: [chassis_def.h](APP/chassis/chassis_def.h#L28-L76), [chassis.h](APP/chassis/chassis.h#L203-L219)

| 车型 | 模型宏 | 轮数 | 是否带转向 | 主要运动自由度表达 |
|---|---|---:|---:|---|
| O 型麦轮 | `CHASSIS_MODEL_MECANUM_O` | 4 | 0 | `vx + vy + yaw` |
| X 型麦轮 | `CHASSIS_MODEL_MECANUM_X` | 4 | 0 | `vx + vy + yaw` |
| 三全向 | `CHASSIS_MODEL_OMNI3` | 3 | 0 | `vx + vy + yaw` |
| 差速 | `CHASSIS_MODEL_DIFFERENTIAL` | 2 | 0 | `vx + yaw` |
| 舵轮 | `CHASSIS_MODEL_SWERVE` | 4 | 1 | 每模块 `速度 + 转向角` |

表中的轮数和转向能力来自编译期宏，最后一列则来自各车型逆运动学函数对命令的使用方式：差速不生成横移目标，而舵轮会同时生成驱动与转向两类执行器目标。Sources: [chassis_def.h](APP/chassis/chassis_def.h#L59-L76), [chassis_differential.c](APP/chassis/chassis_differential.c#L122-L135), [chassis_swerve.c](APP/chassis/chassis_swerve.c#L1050-L1088)

## 统一数据面：同一套上下文容纳不同车型复杂度

`ChassisContext_t` 的设计允许“简单车型”和“复杂车型”共用同一份结构。所有车型都会使用 `geometry`、`command`、`imu`、`body_odom_latest`、`map_odom_latest`、`wheel_state[]`、`actuator_target` 与 `motor_adapter`；但具体填充方式不同。比如麦轮、三全向、差速只写 `hub_rpm/hub_aps`，同时把 `steer_enable[]` 清零；舵轮则同时写驱动轮目标和 `steer_target_tick[]`。Sources: [chassis.h](APP/chassis/chassis.h#L205-L219), [chassis_mecanum_o.c](APP/chassis/chassis_mecanum_o.c#L204-L237), [chassis_omni3.c](APP/chassis/chassis_omni3.c#L232-L260), [chassis_differential.c](APP/chassis/chassis_differential.c#L223-L259), [chassis_swerve.c](APP/chassis/chassis_swerve.c#L1050-L1088)

这种统一数据面的价值在于：上层逻辑可以始终围绕“轮状态”“执行器目标”“里程计快照”编程，而不用区分车型内部实现细节。真正的差异被压缩到数组长度、索引规则和是否启用转向电机这几个维度。Sources: [chassis.h](APP/chassis/chassis.h#L190-L219), [chassis_def.h](APP/chassis/chassis_def.h#L91-L103)

## 麦轮统一抽象：同构四轮，不同在侧向符号

O 型麦轮与 X 型麦轮在抽象层几乎完全同构：两者都拥有四个驱动轮、无独立转向电机、相同的轮方向表来源、相同的目标写回方式，以及相同的 `ChassisOps_t` 生命周期。它们真正的区别集中在正逆运动学中**侧向分量的符号组合**。O 型正解里 `vy = (v_fl - v_fr - v_rl + v_rr) * 0.25`，而 X 型正解里 `vy = (-v_fl + v_fr + v_rl - v_rr) * 0.25`；逆解的四轮线速度组合也对应发生变化。Sources: [chassis_mecanum_o.c](APP/chassis/chassis_mecanum_o.c#L95-L137), [chassis_mecanum_x.c](APP/chassis/chassis_mecanum_x.c#L95-L137)

这说明仓库并没有试图把 O/X 麦轮塞进一套带参数的统一公式中，而是选择了**同接口、分实现**的方式保留可读性。对于高级开发者来说，这种写法的好处是：轮序和符号错误更容易在单文件内定位，不会被高度参数化后的矩阵模板掩盖。Sources: [chassis_mecanum_o.c](APP/chassis/chassis_mecanum_o.c#L101-L137), [chassis_mecanum_x.c](APP/chassis/chassis_mecanum_x.c#L101-L137)

| 维度 | O 型麦轮 | X 型麦轮 |
|---|---|---|
| 轮数 | 4 | 4 |
| 是否转向 | 否 | 否 |
| 正解 `vx` | 四轮平均 | 四轮平均 |
| 正解 `vy` | `+ - - +` 组合 | `- + + -` 组合 |
| 逆解特点 | `vx + vy ± w_term` | `vx - vy ± w_term` |
| 目标输出 | 仅驱动轮 rpm/aps | 仅驱动轮 rpm/aps |

表中差异全部可在两个车型文件的正逆运动学公式与目标同步函数中直接验证。Sources: [chassis_mecanum_o.c](APP/chassis/chassis_mecanum_o.c#L101-L137), [chassis_mecanum_o.c](APP/chassis/chassis_mecanum_o.c#L204-L237), [chassis_mecanum_x.c](APP/chassis/chassis_mecanum_x.c#L101-L137), [chassis_mecanum_x.c](APP/chassis/chassis_mecanum_x.c#L198-L236)

## 三全向抽象：保留全向能力，但几何中心半径进入公式

三全向车型仍属于“无转向机构的全向底盘”，因此它和麦轮一样，仍落在“采三轮反馈→机体系正解→逆解得到三轮线速度→只下发驱动目标”的统一模式里。不同之处在于，三全向的正逆运动学显式使用**轮心到车体中心距离** `radius_m`。该半径优先从 `ctx->geometry.Radius` 读取，未配置时退回 `WHEEL_TO_CORE_DISTANCE` 默认值。Sources: [chassis_omni3.c](APP/chassis/chassis_omni3.c#L69-L94), [chassis_omni3.c](APP/chassis/chassis_omni3.c#L115-L172)

这让三全向抽象体现出一个重要模式：统一框架并不要求所有车型共享同一组几何参数含义，只要求每个车型把自己需要的几何量从 `ChassisContext_t.geometry` 中解释出来。对三全向而言，关键几何量是半径；对差速而言，关键几何量是半轮距；对麦轮与舵轮，则更依赖 `Rx/Ry` 一类车体半尺寸。Sources: [chassis_omni3.c](APP/chassis/chassis_omni3.c#L75-L94), [chassis_differential.c](APP/chassis/chassis_differential.c#L137-L161), [chassis_def.h](APP/chassis/chassis_def.h#L78-L85)

## 差速抽象：统一接口最小化到 `vx + yaw`

差速车型是这套统一抽象中自由度最少的一类。它的逆运动学只消费前向线速度 `vx_mps` 和偏航角速度 `yaw_rate_degps`，不会使用 `linear_y_mps`；正运动学则从左右轮恢复 `vx` 与 `wz`。几何上，它通过 `wheeltrack` 计算 `half_track_m`，若上下文未提供有效值，则回退到默认 `Rx`。Sources: [chassis_differential.c](APP/chassis/chassis_differential.c#L87-L135), [chassis_differential.c](APP/chassis/chassis_differential.c#L137-L161)

这表明统一抽象并不意味着每个字段都必须被每个车型消费。`Chassis_Set_t` 中保留了 `linear_x_mps`、`linear_y_mps`、`yaw_rate_degps` 等统一命令形式，但差速车型只读取其中一部分；抽象层允许“命令表示更通用，车型使用更具体”。Sources: [chassis.h](APP/chassis/chassis.h#L77-L98), [chassis_differential.c](APP/chassis/chassis_differential.c#L515-L535)

## 舵轮抽象：同一接口下承载最高复杂度车型

舵轮车型也实现相同的 `ChassisOps_t` 六阶段接口，但内部复杂度显著高于其他车型。其 `inverse_kinematics()` 不只是把 `vx/vy/yaw` 映射到四个轮速，而是先对每个模块计算局部速度矢量 `vix/viy`，再求原始目标角与速度；随后执行目标角包角、就近等效角选择、速度翻转、角度误差限速、翻转缓冲、零速起步限制和整体速度 ramp，最终同时生成**驱动轮速度目标**与**舵向角目标**。Sources: [chassis_swerve.c](APP/chassis/chassis_swerve.c#L904-L1096)

舵轮的统一抽象之所以成立，不是因为它被简化成和麦轮一样，而是因为接口足够抽象：`actuator_target` 同时提供 `hub_rpm/hub_aps` 与 `steer_target_tick/steer_enable`，`motor_adapter` 同时持有 `hub_ops` 与 `steer_ops`。于是，框架看到的仍是“逆解并写入目标”，只是舵轮把这个目标空间扩展成双执行器通道。Sources: [chassis.h](APP/chassis/chassis.h#L205-L219), [chassis_swerve.c](APP/chassis/chassis_swerve.c#L1104-L1146)

```mermaid
flowchart TD
    A[车体命令 vx vy yaw] --> B[按模块计算 vix/viy]
    B --> C[求 raw_target_deg / raw_speed_mps]
    C --> D[包角与最近等效角]
    D --> E[必要时速度翻转]
    E --> F[按角误差限速与缓冲]
    F --> G[生成 hub_rpm]
    F --> H[生成 steer_target_tick]
```

这个流程图反映了舵轮抽象的本质：统一接口下，舵轮车型把单一“轮速分配”扩展成“**轮速 + 舵向协调控制**”。Sources: [chassis_swerve.c](APP/chassis/chassis_swerve.c#L919-L1096)

## 轮序、方向与零位：统一抽象下的车型画像

每个车型文件都会在初始化阶段把本车型的**轮序方向表**和**位置零位表**写入 `ctx->wheel_state[]`，必要时同步到 legacy 轮组结构。O 型麦轮和 X 型麦轮都采用四轮方向表 `FL/FR/RL/RR = +1/-1/+1/-1`；三全向和差速在各自实现中把方向表定义为全正；舵轮则额外区分“模块索引”“驱动轮索引”“转向安装方向”“零位偏置”。这说明统一抽象并不消除轮序差异，而是让每个车型在自己的初始化阶段声明它。Sources: [chassis_mecanum_o.c](APP/chassis/chassis_mecanum_o.c#L31-L50), [chassis_mecanum_o.c](APP/chassis/chassis_mecanum_o.c#L146-L166), [chassis_omni3.c](APP/chassis/chassis_omni3.c#L30-L44), [chassis_omni3.c](APP/chassis/chassis_omni3.c#L180-L200), [chassis_differential.c](APP/chassis/chassis_differential.c#L29-L42), [chassis_differential.c](APP/chassis/chassis_differential.c#L169-L189), [chassis_swerve.c](APP/chassis/chassis_swerve.c#L78-L125)

| 车型 | 轮序/模块索引 | 方向表特征 | 零位/偏置特征 |
|---|---|---|---|
| O 型麦轮 | `FL/FR/RL/RR` | `+ - + -` | 四轮零位表 |
| X 型麦轮 | `FL/FR/RL/RR` | `+ - + -` | 四轮零位表 |
| 三全向 | `F/RL/RR` | 全正 | 三轮零位表 |
| 差速 | `L/R` | 全正 | 两轮零位表 |
| 舵轮 | 模块 `FL/FR/RL/RR`，驱动通道另有映射 | 驱动方向与模块方向分开定义 | 额外有转向安装方向和 GM6020 零偏 |

表中“舵轮驱动通道另有映射”来自 `s_swerve_module_to_hub_idx`，这也是舵轮与其他车型最显著的设备映射差异。Sources: [chassis_swerve.c](APP/chassis/chassis_swerve.c#L78-L117)

## 反馈采样与 odom 恢复：统一读取，不同恢复模型

所有车型的 `sample_feedback()` 都遵循同一模式：从 `motor_adapter` 拉取电机反馈，优先使用速度、距离、角度等有效字段；若距离无效，则用 `speed_mps * CTRL_DT` 估算里程；最后回写到 `wheel_state[]`，并在存在 legacy 运行态时同步过去。这个模式在 O 型麦轮、X 型麦轮、三全向、差速和舵轮实现中都保持一致。Sources: [chassis_mecanum_o.c](APP/chassis/chassis_mecanum_o.c#L430-L473), [chassis_mecanum_x.c](APP/chassis/chassis_mecanum_x.c#L430-L473), [chassis_omni3.c](APP/chassis/chassis_omni3.c#L433-L503), [chassis_differential.c](APP/chassis/chassis_differential.c#L433-L486), [chassis_swerve.c](APP/chassis/chassis_swerve.c#L850-L875)

但 `compute_body_odom()` 的恢复方式按车型明显分化。麦轮通过四轮速度/位移组合恢复 `body_vx/body_vy`；三全向通过三轮分解同时恢复 `vx/vy/wz`；差速只恢复 `vx/wz`；舵轮则把每个模块的速度沿测得舵角投影到 `x/y`，并直接使用 IMU 的 `GYRO_Z` 作为 `wz`。因此，统一抽象下真正被标准化的是“输出到 `body_odom_latest`”，而不是“内部如何推导”。Sources: [chassis_mecanum_o.c](APP/chassis/chassis_mecanum_o.c#L239-L260), [chassis_omni3.c](APP/chassis/chassis_omni3.c#L507-L555), [chassis_differential.c](APP/chassis/chassis_differential.c#L261-L280), [chassis_differential.c](APP/chassis/chassis_differential.c#L494-L506), [chassis_swerve.c](APP/chassis/chassis_swerve.c#L317-L360), [chassis_swerve.c](APP/chassis/chassis_swerve.c#L883-L895)

## 目标输出统一为 actuator target，再按车型落到执行器

无论是哪种车型，逆运动学的直接产物都不是立刻写 CAN，而是先写入 `ctx->actuator_target`。麦轮、三全向、差速会把每个轮子的线速度换算成 `hub_rpm` 与 `hub_aps`，并关闭 `steer_enable[]`；舵轮则同时生成 `hub_rpm/hub_aps` 与 `steer_target_tick`。之后再由 `apply_targets()` 通过电机适配器的 `set_ref()` 完成真正下发。Sources: [chassis_mecanum_o.c](APP/chassis/chassis_mecanum_o.c#L204-L237), [chassis_omni3.c](APP/chassis/chassis_omni3.c#L232-L260), [chassis_differential.c](APP/chassis/chassis_differential.c#L223-L259), [chassis_swerve.c](APP/chassis/chassis_swerve.c#L1050-L1146)

这种两阶段设计非常关键。它意味着运动学层负责“**算出想要什么**”，而执行层负责“**把目标送给什么电机**”。因此，多车型统一抽象可以在车型层与执行器适配层之间形成清晰边界：前者关心轮速/舵角，后者关心具体电机实例。Sources: [chassis.h](APP/chassis/chassis.h#L205-L219), [chassis_mecanum_o.c](APP/chassis/chassis_mecanum_o.c#L531-L560), [chassis_differential.c](APP/chassis/chassis_differential.c#L538-L573), [chassis_swerve.c](APP/chassis/chassis_swerve.c#L1098-L1146)

## native 主路径已经覆盖所有当前车型

虽然 `chassis_ops.c` 中仍保留了一组 `*_legacy` 风格的行为表定义，但 `ChassisSelectOps()` 当前实际返回的是五个 native 车型实现：`g_chassis_mecanum_o_ops`、`g_chassis_mecanum_x_ops`、`g_chassis_omni3_ops`、`g_chassis_swerve_ops` 和 `g_chassis_differential_ops`。因此，本仓库当前的“多车型统一抽象”已经不是简单的 legacy 包装，而是**统一接口之上的分车型原生实现**。Sources: [chassis_ops.c](APP/chassis/chassis_ops.c#L797-L839), [chassis_ops.c](APP/chassis/chassis_ops.c#L848-L865)

这也解释了为什么各车型文件都带有完整的 `init/register_motors/sample_feedback/compute_body_odom/inverse_kinematics/apply_targets` 实现：抽象层已经稳定，差异化逻辑被正式沉淀到各自 native model 文件，而不是继续隐藏在旧接口桥接之后。Sources: [chassis_mecanum_o.c](APP/chassis/chassis_mecanum_o.c#L563-L576), [chassis_mecanum_x.c](APP/chassis/chassis_mecanum_x.c#L563-L576), [chassis_omni3.c](APP/chassis/chassis_omni3.c#L595-L608), [chassis_differential.c](APP/chassis/chassis_differential.c#L576-L589), [chassis_swerve.c](APP/chassis/chassis_swerve.c#L1148-L1162)

## 结论：统一的是控制契约，不统一的是物理实现

从代码事实看，这套设计统一了三层契约：**统一命令入口**、**统一上下文容器**、**统一生命周期接口**。在此之上，麦轮、三全向、差速与舵轮各自保留自己的轮数、几何解释、正逆运动学、轮序映射、目标组织和反馈恢复逻辑。也就是说，这里的“统一抽象”不是追求一套万能运动学公式，而是建立一条稳定的控制主干，让每种车型都能在相同骨架内各自发挥。Sources: [chassis.h](APP/chassis/chassis.h#L246-L285), [chassis_task.c](APP/chassis/chassis_task.c#L153-L218), [chassis_ops.c](APP/chassis/chassis_ops.c#L848-L865)

如果你接下来希望继续沿着这条抽象链往下读，最自然的下一页是 [电机适配层如何屏蔽 DJI/DM 等不同执行器差异](21-dian-ji-gua-pei-ceng-ru-he-ping-bi-dji-dm-deng-bu-tong-zhi-xing-qi-chai-yi)，因为本页已经多次出现 `motor_adapter`、`hub_ops` 与 `steer_ops`；如果你希望转向命令语义与坐标系解释，则应继续阅读 [底盘坐标系、速度参考系与姿态控制模式](22-di-pan-zuo-biao-xi-su-du-can-kao-xi-yu-zi-tai-kong-zhi-mo-shi)。Sources: [chassis.h](APP/chassis/chassis.h#L213-L219), [chassis_swerve.c](APP/chassis/chassis_swerve.c#L1104-L1146)