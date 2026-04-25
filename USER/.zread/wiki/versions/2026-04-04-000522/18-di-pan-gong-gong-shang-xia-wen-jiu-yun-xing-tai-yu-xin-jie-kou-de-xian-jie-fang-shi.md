这一页只解释**底盘公共上下文 `ChassisContext_t` 如何作为“新接口视图”包住原有 `chassis_parameter` 运行态，并通过同步、提交、角色隔离三类机制完成衔接**。它不展开双任务频率设计、多车型运动学细节或电机适配实现本身；这些内容分别属于 [500Hz 里程计任务与 200Hz 控制任务的双任务模型](19-500hz-li-cheng-ji-ren-wu-yu-200hz-kong-zhi-ren-wu-de-shuang-ren-wu-mo-xing)、[多车型统一抽象：麦轮、三全向、差速与舵轮](20-duo-che-xing-tong-chou-xiang-mai-lun-san-quan-xiang-chai-su-yu-duo-lun) 与 [电机适配层如何屏蔽 DJI/DM 等不同执行器差异](21-dian-ji-gua-pei-ceng-ru-he-ping-bi-dji-dm-deng-bu-tong-zhi-xing-qi-chai-yi)。Sources: [chassis.h](APP/chassis/chassis.h#L246-L325) [chassis.c](APP/chassis/chassis.c#L54-L118) [chassis_task.c](APP/chassis/chassis_task.c#L153-L218)

## 先看结论：它不是“替换旧结构体”，而是“在旧运行态之上建立统一语义层”

代码里的核心事实是：全局仍然保留 `chassis_parameter_struct chassis_parameter` 作为 legacy 运行态，而新的公共入口通过静态单例 `s_chassis_ctx` 暴露 `ChassisContextGet()`。`ChassisContextInit()` 在初始化时明确把 `ctx->legacy_runtime` 指向 `chassis_parameter`，把 `ctx->legacy_wheel_group` 指向 `chassis_parameter.Wheel_Group`，并将几何参数、车型 ID、ops 选择等基础字段灌入上下文。这说明新接口并没有切断旧数据面，而是在其上增加了一层统一的、可被多车型复用的上下文抽象。Sources: [chassis.c](APP/chassis/chassis.c#L27-L30) [chassis.c](APP/chassis/chassis.c#L59-L94) [chassis.h](APP/chassis/chassis.h#L258-L285)

## 公共上下文到底统一了什么

`ChassisContext_t` 把 legacy 代码中原本分散的几类信息收敛到一个结构里：几何参数 `geometry`、控制命令 `command`、IMU 状态 `imu`、机体系与地图系 odom、逐轮状态 `wheel_state`、执行器目标 `actuator_target`、电机适配运行时 `motor_adapter`，以及 writer/consumer 相关标志位。与之对应，legacy 结构 `chassis_parameter_struct` 仍保留 `structure`、`Chassis_Set`、`Chassis_Feedback`、`FK`、`Chassis_Output`、`Wheel_Group`、`IMU` 等旧字段。新旧两边字段命名并不完全一致，因此衔接不是“直接别名”，而是“显式同步映射”。Sources: [chassis.h](APP/chassis/chassis.h#L154-L168) [chassis.h](APP/chassis/chassis.h#L205-L285)

下图可以把这种关系看成：**旧运行态是兼容存量实现的数据底座，新上下文是统一控制语义和扩展接口的门面层**。Sources: [chassis.c](APP/chassis/chassis.c#L69-L94) [chassis.c](APP/chassis/chassis.c#L101-L166)

```mermaid
flowchart LR
    A[chassis_parameter<br/>legacy 运行态] <-->|同步/提交| B[ChassisContext_t<br/>公共上下文]
    B --> C[统一控制步骤<br/>速度规划/命令解析/偏航控制]
    B --> D[车型 ops<br/>sample_feedback / compute_body_odom / inverse_kinematics / apply_targets]
    D --> E[legacy 或 native 车型实现]
    F[500Hz odom writer] --> B
    G[200Hz 主控制循环] --> B
```

## 三个关键接口，构成新旧衔接的最小闭环

衔接的核心不是某一个函数，而是三个函数的配合。`ChassisContextSyncInputsFromLegacy()` 只同步输入侧字段，例如几何参数、命令、IMU、目标速度与 IMU ready 状态；`ChassisContextSyncFromLegacy()` 在此基础上继续同步轮组状态、执行器输出、body/map odom 等完整运行态；`ChassisContextCommitToLegacy()` 则把上下文中的关键结果回写到 `chassis_parameter`。这种分层意味着代码明确区分了“只拿命令和传感器输入”与“全量镜像旧态”两种需求。Sources: [chassis.c](APP/chassis/chassis.c#L96-L118) [chassis.c](APP/chassis/chassis.c#L120-L166) [chassis.c](APP/chassis/chassis.c#L168-L228)

其中最值得注意的是字段补桥逻辑。`SyncInputsFromLegacy()` 会把 legacy 命令字段 `Linear_velocity_X / Y` 和 `Angular_velocity` 复制到新命令字段 `linear_x_mps / linear_y_mps / yaw_rate_degps`，还把 `feedback_flag` 映射到 `feedback_enable`；`CommitToLegacy()` 再做一次反向赋值，把新字段写回旧字段。这表明新接口并不是要求调用方立刻改用全新的命名体系，而是通过双向镜像维持新旧 API 的并存期。Sources: [chassis.c](APP/chassis/chassis.c#L109-L117) [chassis.c](APP/chassis/chassis.c#L182-L189) [chassis.h](APP/chassis/chassis.h#L77-L97)

## 新旧字段的衔接重点

下面这张表概括了当前代码里能被直接验证的几类关键映射。Sources: [chassis.c](APP/chassis/chassis.c#L108-L117) [chassis.c](APP/chassis/chassis.c#L136-L165) [chassis.c](APP/chassis/chassis.c#L182-L227)

| 语义 | legacy 字段 | context 字段 | 方向 |
|---|---|---|---|
| 几何参数 | `structure` | `geometry` | 双向 |
| 控制命令总包 | `Chassis_Set` | `command` | 双向 |
| 新命名的线速度 X/Y | `Chassis_Set.Linear_velocity_X/Y` | `command.linear_x_mps / linear_y_mps` | 双向补桥 |
| 新命名的角速度 | `Chassis_Set.Angular_velocity` | `command.yaw_rate_degps` | 双向补桥 |
| 反馈开关 | `Chassis_Set.feedback_flag` | `command.feedback_enable` | 双向补桥 |
| IMU | `IMU` | `imu` | 双向 |
| 目标速度 | `Target_speed` | `target_speed_mps` | 双向 |
| 轮组状态 | `Wheel_Group[]` | `wheel_state[]` | legacy → context，提交时再回写 |
| 轮毂目标输出 | `Chassis_Output.wheel_rpm[]` | `actuator_target.hub_rpm[]` | 双向 |
| 机体系 odom | `Chassis_Feedback.*` | `body_odom_latest` | 双向，但受写回角色约束 |
| 地图系 odom | `FK.*` | `map_odom_latest` | 双向，但受写回角色约束 |

## 旧运行态为什么还要保留

从调用路径上看，保留 legacy 运行态有两个直接原因。第一，车型 ops 中仍有大量 `legacy-backed` 封装，尤其是 omni3、swerve、differential 等车型，其 `compute_body_odom`、`inverse_kinematics`、`apply_targets` 仍调用旧的正逆解与输出函数，然后再 `ChassisContextSyncFromLegacy(ctx)` 把结果重新吸回上下文。第二，外围兼容函数如 `chassis_Velocity_decomposition()`、`chassis_PID()`、`Chassis_Speed_Control()` 也是围绕“同步 → 新逻辑 → 提交”的桥接方式实现的。也就是说，legacy 仍是当前多车型共存阶段的可执行后端。Sources: [chassis_ops.c](APP/chassis/chassis_ops.c#L584-L607) [chassis_ops.c](APP/chassis/chassis_ops.c#L643-L794) [chassis.c](APP/chassis/chassis.c#L850-L879)

`ChassisSelectOps()` 进一步证明了这一点。它根据车型选择 ops，并在注释中明确说明“mecanum O/X 优先 native，其余沿用 legacy-backed”。因此，这套衔接方式的真实目标不是一次性消灭旧代码，而是让新入口能够在 native 和 legacy 两种实现后端之间提供统一外观。Sources: [chassis_ops.c](APP/chassis/chassis_ops.c#L843-L865)

## 控制面如何接入新接口

命令进入底盘控制的入口之一是 `chassis_control()`。这个函数先写 legacy 字段 `Target_speed`、`Move_direction_rad`、`feedback_flag`，然后立刻通过 `ChassisContextInit()` 和 `ChassisContextSyncFromLegacy()` 拿到上下文视图，再把目标速度、运动方向、速度参考系等输入喂给 `ChassisResolveYawRateCmd()`、`ChassisResolveMotionCommand()`、`ChassisUpdateYawPidOutput()`，最后通过 `ChassisContextCommitToLegacy()` 写回。它体现的是一种**以 context 作为计算面，以 legacy 作为兼容存储面**的工作方式。Sources: [chassis.c](APP/chassis/chassis.c#L776-L792)

上位机控制回调 `ChassisCtrlCallback()` 也没有直接操作底盘运动学，而是先把协议字段从整数缩放量恢复成物理量，再调用 `chassis_control()`。这说明新接口承担了“统一命令语义入口”的角色，旧协议输入不会直接散落到车型实现中。Sources: [robot_interface.h](APP/robot_interface.h#L41-L53) [data_def.h](APP/data_def.h#L47-L55) [chassis.c](APP/chassis/chassis.c#L794-L821)

## 主控制循环中的衔接顺序

`Chassis()` 是 200Hz 控制面的总入口。初始化阶段它会做默认参数装配、选择 ops、调用 ops 的 `init` 与 `register_motors`，并把 `init_flag` 置位。进入常规循环后，它先更新 IMU 到 legacy 与上下文，再把当前上下文标记为 `CHASSIS_ODOM_WRITE_ROLE_CONSUMER`，随后执行 `ChassisContextSyncFromLegacy()`；如果 500Hz writer 已经发布了 snapshot，则优先用 `ChassisGetOdomSnapshotPair()` 取到 body/map odom 覆盖本地上下文，然后再做速度规划、运动命令解析、偏航 PID、逆解、目标下发，最后统一 `CommitToLegacy()`。Sources: [chassis.c](APP/chassis/chassis.c#L430-L473) [chassis.c](APP/chassis/chassis.c#L882-L931)

这条链路的重点不是“每一步做了什么算法”，而是它把**新接口的计算阶段**与**旧结构体的兼容写回阶段**严格串起来：先同步、再算、再按角色提交。这样，无论下游是新实现还是旧实现，外围观察到的 `chassis_parameter` 仍保持可读。Sources: [chassis.c](APP/chassis/chassis.c#L904-L929)

下图概括了常规控制周期里的衔接流程。Sources: [chassis.c](APP/chassis/chassis.c#L904-L930)

```mermaid
flowchart TD
    A[ChassisUpdateImuStateLegacy] --> B[ChassisContextInit]
    B --> C[设为 CONSUMER]
    C --> D[ChassisContextSyncFromLegacy]
    D --> E{是否有 odom snapshot}
    E -- 有 --> F[用 snapshot 覆盖 body/map odom]
    E -- 无 --> G[保留当前同步态]
    F --> H[ChassisSpeedPlannerStep]
    G --> H
    H --> I[ChassisResolveMotionCommand]
    I --> J[ChassisUpdateYawPidOutput]
    J --> K[ops.inverse_kinematics]
    K --> L[ops.apply_targets]
    L --> M[ChassisContextCommitToLegacy]
```

## odom 写回为什么需要“角色隔离”

真正体现“旧运行态与新接口衔接方式”成熟度的，是 odom 写回控制。`ChassisContext_t` 中定义了 `odom_write_role`，枚举值包括 `WRITER`、`CONSUMER`、`FALLBACK`；而 `ChassisContextLegacyWritebackAllowed()` 明确规定：**当角色是 WRITER 时，不允许把 odom 再写回 legacy**。Sources: [chassis.h](APP/chassis/chassis.h#L221-L285) [chassis.c](APP/chassis/chassis.c#L246-L275)

这条规则直接落在 `ChassisContextCommitToLegacy()` 里。函数前半段总会回写结构、命令、IMU、轮组状态和轮速目标，但 body odom 对应的 `Chassis_Feedback` 与 map odom 对应的 `FK` 只有在 `ChassisContextLegacyWritebackAllowed(ctx) != 0U` 时才会更新。换句话说，**并不是所有上下文都能回写旧 odom 字段**，而是只有消费侧或回退侧可以这么做。Sources: [chassis.c](APP/chassis/chassis.c#L182-L227)

## writer 与 consumer 如何协同而不互相踩数据

500Hz 的 `ChassisOdomTask()` 内部维护一个独立的 `s_odom_ctx`，每周期调用 `chassis_odom_step()`。这个步骤会先把当前上下文角色设为 `WRITER`，且在首次运行时通过 `ChassisContextSyncFromLegacy(ctx)` 对齐 legacy 的 map/base；后续周期则只调用 `ChassisContextSyncInputsFromLegacy(ctx)`，注释明确写着“周期内只同步输入，不覆盖 writer 持有的 map odom 状态”。完成采样、机体系 odom 计算和 body→map 变换后，它不是回写 legacy，而是发布到 snapshot 双缓冲。Sources: [chassis_task.c](APP/chassis/chassis_task.c#L158-L218) [chassis_task.c](APP/chassis/chassis_task.c#L227-L238)

对应地，主控制循环作为 consumer，通过 `ChassisGetOdomSnapshotPair()` 取同一稳定版本的 body/map odom，并把它们装入自己的 `ctx->body_odom_latest` 与 `ctx->map_odom_latest`。这就形成了一个清晰边界：**writer 负责生产 odom 快照，consumer 负责在控制侧消费快照并在兼容需要时写回 legacy 展示面**。Sources: [chassis_task.c](APP/chassis/chassis_task.c#L240-L312) [chassis.c](APP/chassis/chassis.c#L909-L913)

这种设计的直接收益是：旧字段 `Chassis_Feedback`、`FK` 仍可被存量代码或上位机反馈路径使用，但新 odom 连续积分的“权威状态”并不依赖这些 legacy 字段反复往返，从而避免 writer 和 consumer 在共享旧结构上互相覆盖。Sources: [chassis_task.c](APP/chassis/chassis_task.c#L179-L189) [chassis.c](APP/chassis/chassis.c#L207-L227) [chassis_task.c](APP/chassis/chassis_task.c#L246-L296)

## IMU 衔接体现了同样的思路

IMU 路径也采用“先落到 legacy，再同步进 context”的桥接方式。`ChassisUpdateImuStateLegacy()` 从 `g_saber_instance` 读取加速度、陀螺仪和欧拉角，完成 yaw 连续化处理后把结果写入 `chassis_parameter.IMU`，同时更新 `s_chassis_ctx.imu` 与 `s_chassis_ctx.imu_ready`。因此，IMU 并没有绕过旧结构体直接只写新上下文，而是同时维护两边一致性。Sources: [chassis.c](APP/chassis/chassis.c#L277-L335)

这条路径与命令、odom 的桥接方式一致：**legacy 保持兼容可见性，context 保持统一语义可计算性**。对于阅读代码的人，这意味着如果你在查“当前控制逻辑实际使用的 IMU 值”，需要同时看 `chassis_parameter.IMU` 与 `ctx->imu`，但它们在常规路径下是被同步维护的。Sources: [chassis.c](APP/chassis/chassis.c#L115-L117) [chassis.c](APP/chassis/chassis.c#L189-L189) [chassis.c](APP/chassis/chassis.c#L332-L334)

## 旧接口包装函数，实际上都在向新接口收口

仓库里还保留了若干旧风格函数名，例如 `chassis_Velocity_decomposition()`、`chassis_PID()`、`Chassis_Speed_Control()`。但这些函数内部都已经改造成相同模式：先 `ChassisContextInit()`，再 `ChassisContextSyncFromLegacy()`，执行新接口步骤，最后 `ChassisContextCommitToLegacy()`。这说明项目并没有要求调用者一次性迁移所有 API，而是在函数实现内部把旧接口包装成新上下文流程。Sources: [chassis.c](APP/chassis/chassis.c#L850-L879)

从架构角度看，这是一种**内部迁移优先、外部接口稳定**的衔接策略：外部模块还能继续调用熟悉的 legacy 风格函数，但底盘内部的统一控制语义已经逐步集中到 `ChassisContext_t + ChassisOps_t` 这套新接口上。Sources: [chassis.h](APP/chassis/chassis.h#L291-L324) [chassis.c](APP/chassis/chassis.c#L850-L879)

## 可以据此把“衔接方式”总结成一个可验证模式

如果只用一句话概括，这套衔接方式就是：**以 `ChassisContext_t` 作为统一计算与抽象边界，以 `chassis_parameter` 作为兼容运行态底座，通过“输入同步 / 全量同步 / 条件提交”三段式桥接，在不打断 legacy 车型实现的前提下逐步收口新接口。**这个结论不是推测，而是由全局单例、双向字段映射、ops 选择、旧函数包装和 odom 写回角色控制共同支撑的。Sources: [chassis.c](APP/chassis/chassis.c#L59-L94) [chassis.c](APP/chassis/chassis.c#L101-L228) [chassis_ops.c](APP/chassis/chassis_ops.c#L843-L865) [chassis_task.c](APP/chassis/chassis_task.c#L158-L218)

## 衔接机制速查表

为了在维护时快速判断某段代码该读哪一层，可以按下面的规则定位。Sources: [chassis.c](APP/chassis/chassis.c#L101-L228) [chassis.c](APP/chassis/chassis.c#L882-L931) [chassis_task.c](APP/chassis/chassis_task.c#L158-L218)

| 你想确认的问题 | 先看哪里 | 原因 |
|---|---|---|
| 当前命令语义最终落到哪些统一字段 | `ChassisContextSyncInputsFromLegacy()` / `ChassisResolveYawRateCmd()` / `ChassisResolveMotionCommand()` | 命令桥接在这里完成 |
| 某个旧字段为什么还会变化 | `ChassisContextCommitToLegacy()` | 所有兼容回写集中在这里 |
| body/map odom 为何有时不回写 legacy | `ChassisContextLegacyWritebackAllowed()` | writer 角色会禁止 odom 回写 |
| 500Hz 与 200Hz 如何共享 odom | `ChassisOdomPublishSnapshot()` / `ChassisGetOdomSnapshotPair()` | 通过 snapshot 双缓冲而不是直接共享旧字段 |
| 某车型为什么仍依赖旧运动学函数 | `ChassisSelectOps()` 与对应 `legacy-backed` ops | 部分车型仍走旧实现后端 |
| 为什么旧接口函数还可继续调用 | `chassis_Velocity_decomposition()` 等包装函数 | 它们内部已转向 context 流程 |

## 下一步建议阅读

如果你已经理解了“为什么要有公共上下文、为什么不能直接删掉旧运行态”，下一步最自然的阅读顺序是先看 [500Hz 里程计任务与 200Hz 控制任务的双任务模型](19-500hz-li-cheng-ji-ren-wu-yu-200hz-kong-zhi-ren-wu-de-shuang-ren-wu-mo-xing)，再看 [多车型统一抽象：麦轮、三全向、差速与舵轮](20-duo-che-xing-tong-chou-xiang-mai-lun-san-quan-xiang-chai-su-yu-duo-lun)，最后看 [电机适配层如何屏蔽 DJI/DM 等不同执行器差异](21-dian-ji-gua-pei-ceng-ru-he-ping-bi-dji-dm-deng-bu-tong-zhi-xing-qi-chai-yi)。这三个页面分别对应本页留下的三个未展开边界：任务协作、车型 ops、执行器适配。Sources: [chassis_task.h](APP/chassis/chassis_task.h#L1-L14) [chassis_ops.h](APP/chassis/chassis_ops.h#L1-L17) [chassis.h](APP/chassis/chassis.h#L213-L285)