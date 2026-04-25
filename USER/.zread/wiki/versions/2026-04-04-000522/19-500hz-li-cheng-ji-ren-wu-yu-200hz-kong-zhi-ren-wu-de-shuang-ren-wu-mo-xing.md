本文只解释底盘子系统中**500Hz 里程计任务**与**200Hz 控制任务**的职责拆分、数据交接与并发隔离机制，不展开多车型运动学细节、电机适配细节或消息中心设计。核心结论是：代码将“高频反馈采样与 odom 积分”从“较低频控制求解与目标下发”中剥离，形成一个 **writer/consumer 双任务模型**，并通过双缓冲 snapshot 保证控制环读取到的是同一稳定周期的 body/map odom 数据。  
Sources: [README.md](APP/chassis/README.md#L47-L55), [chassis_task.c](APP/chassis/chassis_task.c#L222-L296), [chassis.c](APP/chassis/chassis.c#L882-L931)

## 为什么要拆成两个任务

从实现上看，底盘任务被显式拆成两个 FreeRTOS 线程：`StartChassisOdomTask()` 调用 `ChassisOdomTask()`，`ChassisTask()` 则周期性调用 `Chassis()`。其中 odom 线程的周期是 `2ms`，即 **500Hz**；控制线程使用 `vTaskDelayUntil(..., 5ms)`，即 **200Hz**。此外，odom 线程优先级为 `osPriorityAboveNormal`，控制线程为 `osPriorityNormal`，这说明系统把状态估计链路视为更高实时性的路径。  
Sources: [robot_task.h](APP/robot_task.h#L62-L88), [robot_task.h](APP/robot_task.h#L219-L267), [chassis_task.c](APP/chassis/chassis_task.c#L22-L25), [README.md](APP/chassis/README.md#L47-L55)

这种拆分不是抽象层面的说明，而是被 `chassis.c` 与 `chassis_task.c` 的职责边界直接落实：`chassis_task.c` 文件头注释写明其功能是“**底盘 500Hz odom 任务与双缓冲 snapshot 发布**”，并强调 odom task **仅负责 snapshot 写入，不直接回写 legacy 反馈/FK**；与之对应，`chassis.c` 文件头注释写明其职责是“**200Hz 主控制循环**”，也就是消费 odom 结果、执行控制链、逆解并下发目标。  
Sources: [chassis_task.c](APP/chassis/chassis_task.c#L6-L12), [chassis.c](APP/chassis/chassis.c#L6-L12)

## 整体关系图

下面这张图描述的是**任务级别的数据流**。阅读前提是：`body odom` 表示机体系速度/位移增量，`map odom` 表示经过姿态变换后的全局系位姿与速度；双任务之间不直接共享“计算过程”，只共享**稳定发布后的 snapshot**。  
Sources: [chassis.h](APP/chassis/chassis.h#L170-L188), [chassis_task.c](APP/chassis/chassis_task.c#L158-L218), [chassis.c](APP/chassis/chassis.c#L904-L931)

```mermaid
flowchart LR
    A[500Hz ChassisOdomTask] --> B[采样反馈 sample_feedback]
    B --> C[计算 body odom compute_body_odom]
    C --> D[body->map 变换 ChassisBodyToMapTransformStep]
    D --> E[双缓冲发布 ChassisOdomPublishSnapshot]

    E --> F[200Hz Chassis]
    F --> G[读取稳定 snapshot]
    G --> H[速度规划 ChassisSpeedPlannerStep]
    H --> I[命令解析 ChassisResolveMotionCommand]
    I --> J[航向控制 ChassisUpdateYawPidOutput]
    J --> K[逆运动学 inverse_kinematics]
    K --> L[目标下发 apply_targets]
    L --> M[回写 legacy + publish feedback]
```

## 任务创建与调度参数

从 `OSTaskInit()` 可以直接看到两个线程的创建参数。`chassisOdomTaskHandle` 名称为 `chassisodomtask`，优先级 `osPriorityAboveNormal`，栈大小 `256*4`；`chassisTaskHandle` 名称为 `chassistask`，优先级 `osPriorityNormal`，栈大小同样是 `256*4`。这说明架构的区分重点不在栈深，而在**执行频率和调度优先级**。  
Sources: [robot_task.h](APP/robot_task.h#L219-L267)

| 任务 | 入口函数 | 周期 | 优先级 | 直接职责 |
|---|---|---:|---|---|
| 里程计任务 | `StartChassisOdomTask -> ChassisOdomTask` | 2ms / 500Hz | `osPriorityAboveNormal` | 采样反馈、body odom 计算、map 变换、snapshot 发布 |
| 控制任务 | `ChassisTask -> Chassis()` | 5ms / 200Hz | `osPriorityNormal` | 消费 snapshot、速度规划、姿态控制、逆解、下发目标、发布反馈 |

Sources: [robot_task.h](APP/robot_task.h#L62-L88), [robot_task.h](APP/robot_task.h#L219-L267), [README.md](APP/chassis/README.md#L47-L55)

`ChassisOdomTask()` 自身使用 `vTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(2))` 保证固定节拍；`ChassisTask()` 也使用 `vTaskDelayUntil(..., 5ms)`。这意味着两个任务都采用**相对严格的周期调度**，而不是简单的 `osDelay()` 轮询。对 advanced 读者而言，这一点很关键：它避免了执行时间抖动直接累加到下一周期。  
Sources: [chassis_task.c](APP/chassis/chassis_task.c#L227-L237), [robot_task.h](APP/robot_task.h#L75-L88)

## 500Hz 里程计任务的执行链

`chassis_odom_step()` 是 500Hz 任务的核心步骤。它先初始化上下文并把当前上下文以及公共 legacy gate context 的 odom 写角色都设置成 `CHASSIS_ODOM_WRITE_ROLE_WRITER`；随后，如果底盘尚未初始化完成，则直接返回；首次运行时调用 `ChassisContextSyncFromLegacy()` 对齐 legacy 的 map/base，后续周期则只调用 `ChassisContextSyncInputsFromLegacy()`，即**同步输入而不覆盖 writer 持有的 map odom 连续积分状态**。这段逻辑精确体现了 writer 任务对 odom 状态的长期持有。  
Sources: [chassis_task.c](APP/chassis/chassis_task.c#L158-L189), [chassis.c](APP/chassis/chassis.c#L96-L166), [chassis.h](APP/chassis/chassis.h#L258-L285)

在输入同步完成后，500Hz 链路继续按固定顺序执行：若车型 ops 存在，则先调用 `sample_feedback()`；然后再次同步输入；接着调用 `compute_body_odom()` 计算机体系 odom；再次同步输入后，把 `body_odom_latest` 送入 `ChassisBodyToMapTransformStep()` 得到 `map_odom_latest`；最后调用 `ChassisOdomPublishSnapshot()` 发布双缓冲快照。也就是说，**500Hz 线程只负责“从反馈到 odom”的前向状态估计链，不做控制输出**。  
Sources: [chassis_task.c](APP/chassis/chassis_task.c#L191-L218), [chassis.h](APP/chassis/chassis.h#L246-L305)

下面这张流程图对应的是 500Hz writer 的单周期动作。  
Sources: [chassis_task.c](APP/chassis/chassis_task.c#L152-L218), [chassis_task.c](APP/chassis/chassis_task.c#L227-L237)

```mermaid
flowchart TD
    A[周期开始 2ms] --> B[ChassisContextInit]
    B --> C[设置 odom role = WRITER]
    C --> D{init_flag == 1?}
    D -- 否 --> E[返回等待下一周期]
    D -- 是 --> F{是否首次 seed map/base}
    F -- 是 --> G[ChassisContextSyncFromLegacy]
    F -- 否 --> H[ChassisContextSyncInputsFromLegacy]
    G --> I[sample_feedback]
    H --> I
    I --> J[compute_body_odom]
    J --> K[ChassisBodyToMapTransformStep]
    K --> L[ChassisOdomPublishSnapshot]
    L --> M[等待到下一个 2ms 周期]
```

## 200Hz 控制任务的执行链

控制任务的主体是 `Chassis()`。当 `chassis_parameter.init_flag == 0` 时，它只做默认参数填充、车型 ops 初始化和电机注册，然后将 `init_flag` 置为 1 并返回；因此双任务真正并行工作的前提，是底盘初始化已完成。  
Sources: [chassis.c](APP/chassis/chassis.c#L882-L902), [chassis.c](APP/chassis/chassis.c#L430-L470)

初始化完成后，`Chassis()` 每个 200Hz 周期都先更新 IMU 到 legacy，再初始化公共上下文，接着显式把 odom 写角色设为 `CHASSIS_ODOM_WRITE_ROLE_CONSUMER`，并执行 `ChassisContextSyncFromLegacy()`。然后它尝试调用 `ChassisGetOdomSnapshotPair(&body, &map, NULL)` 读取一组稳定 snapshot；若读取成功，就把 `ctx->body_odom_latest` 和 `ctx->map_odom_latest` 覆盖为 snapshot 中的值。之后才进入速度规划、命令解析、航向 PID、逆运动学和目标下发。  
Sources: [chassis.c](APP/chassis/chassis.c#L904-L927), [chassis_task.c](APP/chassis/chassis_task.c#L298-L312)

这条链路的关键不是“读 odom”，而是**先读 snapshot，再做控制决策**。因此 200Hz 任务并不自己重新做高频反馈积分，而是把 500Hz writer 产出的 odom 结果作为控制输入。代码上这一点体现得非常直接：控制链的 `ChassisSpeedPlannerStep()`、`ChassisResolveMotionCommand()`、`ChassisUpdateYawPidOutput()` 都发生在 snapshot 读取之后。  
Sources: [chassis.c](APP/chassis/chassis.c#L909-L918)

## 双缓冲 snapshot 如何保证一致性

snapshot 存储由两个槽位组成，数量宏定义为 `CHASSIS_ODOM_SNAPSHOT_SLOT_COUNT = 2`。系统维护 `s_odom_snapshot_active_idx`、`s_odom_snapshot_ready` 与 `s_odom_snapshot_publish_seq`，并使用 `sample_seq` 的奇偶变化配合内存屏障宏 `CHASSIS_ODOM_SNAPSHOT_BARRIER()` 实现一种**轻量级稳定读取协议**。  
Sources: [chassis_task.c](APP/chassis/chassis_task.c#L22-L30), [chassis_task.c](APP/chassis/chassis_task.c#L33-L50)

写入时，`ChassisOdomPublishSnapshot()` 总是先选择非活动槽位 `inactive_idx = active_idx ^ 1`；先把 `sample_seq` 写成奇数 `writing_seq` 表示“正在写”，再写入 body/map 数据与 `publish_tick`；完成后再把 `sample_seq` 改为偶数 `stable_seq`，随后切换 `active_idx` 并置 `ready=1`。因此读侧只要拿到一个**偶数且前后不变**的 `sample_seq`，就知道读到的是完整一致的一帧。  
Sources: [chassis_task.c](APP/chassis/chassis_task.c#L240-L296)

读取时，`chassis_odom_snapshot_read_consistent()` 最多重试 4 次。它会在读取前后分别检查 `active_idx`、`sample_seq` 和 `publish_tick` 是否保持一致，并校验 body/map 是否有效；只有三者都稳定时才返回成功。这意味着 200Hz 控制任务不会看到“body 来自上一帧而 map 来自下一帧”的混合状态。  
Sources: [chassis_task.c](APP/chassis/chassis_task.c#L53-L137), [chassis_task.c](APP/chassis/chassis_task.c#L298-L312)

| 机制 | 写侧行为 | 读侧校验 | 作用 |
|---|---|---|---|
| 双槽位缓冲 | 始终写 inactive 槽 | 始终读 active 槽 | 避免边写边读同一块数据 |
| 奇偶序号 | 奇数表示写入中，偶数表示稳定 | 拒绝奇数序号 | 识别半写入状态 |
| 前后两次比对 | 写完后切换 active idx | 校验 `seq/publish_tick/active_idx` 前后一致 | 保证同一稳定版本 |
| 有效位 | `body_valid/map_valid` 分别记录 | 按需要求有效数据 | 支持 body/map 独立读取接口 |

Sources: [chassis_task.c](APP/chassis/chassis_task.c#L53-L137), [chassis_task.c](APP/chassis/chassis_task.c#L240-L296)

## writer/consumer 角色如何避免相互覆盖

双任务模型真正成立的关键，不只是“一个写一个读”，而是**禁止 writer 直接回写 legacy 的反馈/FK 字段**。这套限制通过 `ChassisOdomWriteRole_e` 和 `ChassisContextLegacyWritebackAllowed()` 实现：角色有 `WRITER`、`CONSUMER`、`FALLBACK` 三种；当上下文角色是 `WRITER` 时，`ChassisContextLegacyWritebackAllowed()` 返回 0。  
Sources: [chassis.h](APP/chassis/chassis.h#L221-L285), [chassis.c](APP/chassis/chassis.c#L246-L275)

`ChassisContextCommitToLegacy()` 会无条件回写几何参数、命令、IMU、轮状态和目标转速，但只有在 `ChassisContextLegacyWritebackAllowed(ctx) != 0` 时，才会把 `body_odom_latest` 写回 `chassis_parameter.Chassis_Feedback`，并把 `map_odom_latest` 写回 `chassis_parameter.FK`。由于 500Hz 任务把自身角色设为 `WRITER`，它即便调用提交函数，也不会覆盖 legacy 的反馈/FK；而 200Hz 控制任务作为 `CONSUMER`，则负责把自己消费后的稳定 odom 回写给 legacy 接口和上位机发布链路。  
Sources: [chassis.c](APP/chassis/chassis.c#L173-L228), [chassis.c](APP/chassis/chassis.c#L252-L275), [chassis_task.c](APP/chassis/chassis_task.c#L168-L172)

这种设计把“**高频估计内部状态**”与“**系统对外可见运行态**”区分开了：writer 持有连续积分上下文，consumer 决定何时对 legacy 公开最新稳定结果。这也是 `chassis_task.c` 注释中“仅负责 snapshot 写入，不直接回写 legacy 反馈/FK”的落地实现。  
Sources: [chassis_task.c](APP/chassis/chassis_task.c#L10-L12), [chassis.c](APP/chassis/chassis.c#L207-L227)

## 上下文与数据结构：双任务共享什么，不共享什么

两个任务都基于 `ChassisContext_t` 运作，但并不是共享同一个任务私有上下文。500Hz 任务在 `ChassisOdomTask()` 内部维护一个静态 `s_odom_ctx`；200Hz 控制任务则通过 `ChassisContextGet()` 使用公共 `s_chassis_ctx`。二者共享的不是完整上下文，而是通过 snapshot 暴露出的 `ChassisBodyOdom_t` 与 `ChassisMapOdom_t`。  
Sources: [chassis_task.c](APP/chassis/chassis_task.c#L227-L237), [chassis.c](APP/chassis/chassis.c#L54-L62), [chassis.h](APP/chassis/chassis.h#L170-L188), [chassis.h](APP/chassis/chassis.h#L258-L285)

从结构体定义看，`ChassisBodyOdom_t` 保存 `vx/vy/wz` 和 `dx/dy/d_yaw`，强调的是**机体系瞬时速度与增量位移**；`ChassisMapOdom_t` 保存 `x/y/yaw` 及 `vx/vy/wz`，强调的是**地图系位姿与速度**。双任务之间共享的是这两类 odom 结果，而不是各车型专属反馈采样细节或控制器内部中间量。  
Sources: [chassis.h](APP/chassis/chassis.h#L170-L188)

| 数据 | 所在结构 | 由谁生产 | 谁消费 |
|---|---|---|---|
| body odom | `ChassisBodyOdom_t` | 500Hz writer | 200Hz control |
| map odom | `ChassisMapOdom_t` | 500Hz writer | 200Hz control |
| 电机反馈原始采样 | `wheel_state[]` 等上下文字段 | 500Hz `sample_feedback()` | 500Hz 自身后续计算，部分状态最终由 200Hz 提交 |
| 控制目标 | `actuator_target` | 200Hz control | `apply_targets()` 执行器层 |

Sources: [chassis.h](APP/chassis/chassis.h#L190-L285), [chassis_task.c](APP/chassis/chassis_task.c#L191-L218), [chassis.c](APP/chassis/chassis.c#L915-L927)

## 双任务边界下的“成功读取”与“未读取到 snapshot”

控制任务读取 snapshot 时使用的是条件覆盖：`if (ChassisGetOdomSnapshotPair(...) != 0U)` 才会更新 `ctx->body_odom_latest` 和 `ctx->map_odom_latest`。这说明控制任务具备“**仅在 snapshot 可用时采用新 odom**”的行为；代码没有在这里加入额外报错或阻塞，而是继续执行后续控制链。  
Sources: [chassis.c](APP/chassis/chassis.c#L909-L918)

同时，系统提供了 `ChassisGetOdomWriterState()` 与 `ChassisOdomWriterIsActive()` 两个接口，用于查询 odom writer 是否已启动以及是否曾成功发布过 snapshot。就本页主题而言，这说明架构已经把“writer 是否活跃”建模成可查询状态，而不是隐含假设。  
Sources: [chassis_task.h](APP/chassis/chassis_task.h#L6-L13), [chassis_task.c](APP/chassis/chassis_task.c#L314-L352), [chassis.h](APP/chassis/chassis.h#L228-L234)

## 这个模型实际解决了什么问题

就代码证据而言，这个双任务模型至少解决了三个明确问题。第一，500Hz 高频反馈采样与积分不再受 200Hz 控制链耗时影响；第二，200Hz 控制链读取的是**同一稳定周期**的 body/map 结果，而不是零散字段；第三，writer 不直接回写 legacy 反馈/FK，避免了高频估计过程与对外可见运行态相互覆盖。  
Sources: [robot_task.h](APP/robot_task.h#L62-L88), [chassis_task.c](APP/chassis/chassis_task.c#L53-L137), [chassis.c](APP/chassis/chassis.c#L207-L227), [chassis_task.c](APP/chassis/chassis_task.c#L240-L296)

从阅读顺序上，如果你接下来想理解这个双任务模型中的**共享上下文为什么能同时兼容旧字段和新接口**，应继续看[底盘公共上下文、旧运行态与新接口的衔接方式](18-di-pan-gong-gong-shang-xia-wen-jiu-yun-xing-tai-yu-xin-jie-kou-de-xian-jie-fang-shi)；如果你想理解 500Hz/200Hz 链路内部调用的 `sample_feedback`、`compute_body_odom`、`inverse_kinematics` 如何随车型变化，应继续看[多车型统一抽象：麦轮、三全向、差速与舵轮](20-duo-che-xing-tong-chou-xiang-mai-lun-san-quan-xiang-chai-su-yu-duo-lun)；如果你关注控制任务最终如何把目标发到不同类型执行器，请看[电机适配层如何屏蔽 DJI/DM 等不同执行器差异](21-dian-ji-gua-pei-ceng-ru-he-ping-bi-dji-dm-deng-bu-tong-zhi-xing-qi-chai-yi)。