这一页只解释**底盘如何定义“前后左右”**、**控制输入到底按车体还是按世界方向解释**、以及**偏航角控制何时锁角、何时自旋、何时放开**。它不展开底盘双任务调度、车型抽象总览或电机适配层细节；那些内容分别属于[500Hz 里程计任务与 200Hz 控制任务的双任务模型](19-500hz-li-cheng-ji-ren-wu-yu-200hz-kong-zhi-ren-wu-de-shuang-ren-wu-mo-xing)、[多车型统一抽象：麦轮、三全向、差速与舵轮](20-duo-che-xing-tong-chou-xiang-mai-lun-san-quan-xiang-chai-su-yu-duo-lun)和[电机适配层如何屏蔽 DJI/DM 等不同执行器差异](21-dian-ji-gua-pei-ceng-ru-he-ping-bi-dji-dm-deng-bu-tong-zhi-xing-qi-chai-yi)。Sources: [chassis.h](APP/chassis/chassis.h#L35-L55), [chassis.c](APP/chassis/chassis.c#L353-L403), [chassis_task.c](APP/chassis/chassis_task.c#L153-L218)

## 先看结论：这一页的三个核心对象

在当前实现里，**坐标系**解决“速度和位移量在什么轴上表达”，**速度参考系**解决“控制输入里的移动方向是相对车头还是相对地图”，**姿态控制模式**解决“偏航控制是锁定角度、按角速度旋转，还是不主动管”。三者在代码中分别落到 `body/map odom`、`velocity_frame` 和 `yaw_mode` 三组字段上。Sources: [chassis.h](APP/chassis/chassis.h#L77-L97), [chassis.h](APP/chassis/chassis.h#L170-L188), [chassis.c](APP/chassis/chassis.c#L653-L707)

```mermaid
flowchart LR
    A[上位机控制指令<br/>v, dir, heading, yaw_rate] --> B[速度参考系解析<br/>BODY / WORLD]
    B --> C[机体系目标速度<br/>body_vx body_vy]
    A --> D[姿态模式解析<br/>HOLD / SPIN / FREE]
    D --> E[输出偏航角速度<br/>yaw_rate_output]
    C --> F[各车型逆运动学]
    E --> F
    G[各车型反馈采样与正解] --> H[body odom]
    H --> I[body -> map 变换<br/>使用 IMU yaw/pitch/roll]
    I --> J[map odom]
```

这张图对应真实运行链路：控制命令先被解析为**机体系速度目标**和**偏航控制目标**，再进入车型逆解；反馈侧则先由各车型生成 `body odom`，再统一经过 `ChassisBodyToMapTransformStep()` 变换成 `map odom`。Sources: [chassis.c](APP/chassis/chassis.c#L653-L792), [chassis_task.c](APP/chassis/chassis_task.c#L197-L218)

## 1. 车体坐标系：所有车型统一采用 `+x 前、+y 左、+z 上`

当前文档化最明确的统一约定是：**车体坐标系以车头前方为 `+x`，车体左侧为 `+y`，车体上方为 `+z`**。这一约定在 O 型麦轮、X 型麦轮、三全向、差速和舵轮说明中都保持一致，因此它不是某个车型自己的习惯，而是整个底盘控制层共享的公共语义。Sources: [O型麦轮底盘说明.md](APP/chassis/docs/O型麦轮底盘说明.md#L3-L10), [X型麦轮底盘说明.md](APP/chassis/docs/X型麦轮底盘说明.md#L3-L8), [三全向底盘说明.md](APP/chassis/docs/三全向底盘说明.md#L3-L8), [差速底盘说明.md](APP/chassis/docs/差速底盘说明.md#L3-L8), [舵轮底盘说明.md](APP/chassis/docs/舵轮底盘说明.md#L3-L15)

这意味着 `Linear_velocity_X` / `linear_x_mps` 表示**向前的线速度**，`Linear_velocity_Y` / `linear_y_mps` 表示**向左的线速度**；对应的 `body_odom_latest.vx_mps`、`body_odom_latest.vy_mps`、`dx_m`、`dy_m` 也都在这个机体系里解释。代码里的 body odom 与 map odom 结构体就是按这组语义拆开的。Sources: [chassis.h](APP/chassis/chassis.h#L79-L97), [chassis.h](APP/chassis/chassis.h#L170-L188), [chassis.c](APP/chassis/chassis.c#L732-L755)

## 2. map 坐标系不是各车型自己算的，而是公共层统一从 body 旋转得到

各车型实现只负责给出**机体系**下的速度与位移估计，例如麦轮给出 `vx/vy` 与 `dx/dy`，差速给出 `vx/wz/dx/d_yaw`，舵轮给出向量平均后的 `vx/vy/dx/dy`。真正把这些量变成地图系结果的步骤，不在车型文件内部，而统一放在 `ChassisBodyToMapTransformStep()` 中完成。Sources: [O型麦轮底盘说明.md](APP/chassis/docs/O型麦轮底盘说明.md#L42-L50), [X型麦轮底盘说明.md](APP/chassis/docs/X型麦轮底盘说明.md#L36-L44), [三全向底盘说明.md](APP/chassis/docs/三全向底盘说明.md#L39-L45), [差速底盘说明.md](APP/chassis/docs/差速底盘说明.md#L41-L47), [舵轮底盘说明.md](APP/chassis/docs/舵轮底盘说明.md#L67-L71)

`ChassisOdomTask()` 的执行顺序也印证了这一点：先 `compute_body_odom(ctx)`，再把 `ctx->body_odom_latest` 交给 `ChassisBodyToMapTransformStep()`，最后发布 snapshot。因此，**body 是各车型原生输出，map 是公共层统一投影后的结果**。Sources: [chassis_task.c](APP/chassis/chassis_task.c#L197-L218)

## 3. body → map 的变换依赖 IMU 的 yaw / pitch / roll

`ChassisBodyToMapTransformStep()` 会把 body 速度 `(body_vx, body_vy, body_vz)` 和 body 位移增量 `(body_dx, body_dy, body_dz)` 分别送入 `rotation_of_coordinate_system()`，并传入 `ctx->imu.yaw`、`ctx->imu.pitch`、`ctx->imu.roll`，`sign` 固定为 `-1`。随后，变换后的 `delta_world_x`、`delta_world_y` 被累加到 `map_odom_latest.x_m/y_m`，而 `map_odom_latest.yaw_rad` 直接取 `DEG_TO_RAD(ctx->imu.yaw)`。Sources: [chassis.c](APP/chassis/chassis.c#L720-L755), [coordinate_system.h](Modules/algorithm/coordinate_system/coordinate_system.h#L31-L37), [coordinate_system.c](Modules/algorithm/coordinate_system/coordinate_system.c#L36-L96)

因此当前 map odom 的姿态来源非常明确：**平移分量来自“机体系位移经过 IMU 姿态旋转后的结果”，map yaw 则直接等于 IMU yaw 的弧度值**。这也是为什么差速车型文档会明确指出“map yaw 在 transform 层最终取 IMU yaw”。Sources: [chassis.c](APP/chassis/chassis.c#L745-L755), [差速底盘说明.md](APP/chassis/docs/差速底盘说明.md#L53-L58)

## 4. 速度参考系：`WORLD` 与 `BODY` 只影响“命令如何解释”，不改变 odom 的定义

速度参考系枚举只有两个值：`CHASSIS_VELOCITY_FRAME_WORLD` 和 `CHASSIS_VELOCITY_FRAME_BODY`。默认初始化时，底盘把 `velocity_frame` 设成 `WORLD`；运行时则通过 `RobotSwitchCallback()` 根据 `CHASSIS_SWITCH_FRAME_BODY_MASK` 在 `BODY` 和 `WORLD` 之间切换。Sources: [chassis.h](APP/chassis/chassis.h#L35-L39), [chassis.c](APP/chassis/chassis.c#L430-L443), [chassis.c](APP/chassis/chassis.c#L823-L848), [chassis_def.h](APP/chassis/chassis_def.h#L136-L139)

这个字段只参与**控制输入解析**。`chassis_control()` 在收到 `v`、`v_angle`、`heading_angle`、`w` 后，会把当前 `velocity_frame` 带入 `ChassisResolveMotionCommand()`；后者再调用 `chassis_resolve_velocity_command()` 生成机体系的 `Linear_velocity_X/Y`。换句话说，**控制端可以按 world 或 body 发命令，但车型逆解始终吃的是机体系目标速度**。Sources: [chassis.c](APP/chassis/chassis.c#L653-L671), [chassis.c](APP/chassis/chassis.c#L776-L792), [底盘使用与配置.md](APP/chassis/docs/底盘使用与配置.md#L61-L75)

## 5. `WORLD` 参考系的实际含义：移动方向相对地图保持不变

`chassis_resolve_velocity_command()` 的逻辑很直接：当参考系是 `BODY` 时，`body_dir_rad = move_dir_rad`；当参考系是 `WORLD` 时，`body_dir_rad = move_dir_rad - DEG_TO_RAD(imu_yaw_deg)`。随后再用 `cosf/sinf` 分解成 `body_vx/body_vy`。Sources: [chassis.c](APP/chassis/chassis.c#L353-L376)

这组公式说明，在 `WORLD` 模式下，外部给的移动方向是**地图系方向**；底盘会减去当前 IMU yaw，把它转成**当前车体应该执行的 body 方向**。所以车头转了，但操作者若继续给同一个 world 方向，车辆会自动修正到新的 body 速度分量上。Sources: [chassis.c](APP/chassis/chassis.c#L364-L375)

## 6. `BODY` 参考系的实际含义：移动方向始终相对车头解释

当参考系切成 `BODY` 时，`move_dir_rad` 不再经过 yaw 抵消，而是直接作为 `body_dir_rad` 使用。最终 `body_vx = speed * cos(body_dir_rad)`，`body_vy = speed * sin(body_dir_rad)`。这表示“前进、左移、斜向”等指令都直接相对当前车头定义。Sources: [chassis.c](APP/chassis/chassis.c#L353-L376)

对中级开发者来说，可以把两种模式理解为：**BODY 更像传统遥控车模式，WORLD 更像云台/地图对齐模式**。但从实现上看，二者差别只在这一句减不减 `imu_yaw`；后续速度规划、偏航控制、逆运动学和目标下发路径并没有分叉。Sources: [chassis.c](APP/chassis/chassis.c#L370-L375), [chassis.c](APP/chassis/chassis.c#L653-L707)

## 7. 控制输入的数据语义：速度大小、移动方向、角速度、目标航向角分开传

上位机侧的 `chassisCtrl_t` 定义了四个字段：`v_mps` 是速度大小，`d_rad` 是移动方向，`w` 是旋转速度，`heading_angle` 是方位角。回调 `ChassisCtrlCallback()` 会把它们从协议单位换算成底盘内部单位后，统一传入 `chassis_control(v, dir, heading, yaw_rate)`。Sources: [data_def.h](APP/data_def.h#L47-L54), [chassis.c](APP/chassis/chassis.c#L794-L820), [底盘使用与配置.md](APP/chassis/docs/底盘使用与配置.md#L61-L69)

这里要特别注意，`heading_angle` 和 `d_rad` 在语义上不是一回事：前者用于**姿态控制目标**，后者用于**平移方向**。代码中它们也走了两条独立解析链：`Move_direction_rad` 进入速度分解，`heading_angle` 则进入 `ChassisResolveYawRateCmd()`。Sources: [chassis.c](APP/chassis/chassis.c#L482-L498), [chassis.c](APP/chassis/chassis.c#L653-L671), [chassis.c](APP/chassis/chassis.c#L776-L792)

## 8. 姿态控制模式只有三种：`HOLD`、`SPIN`、`FREE`

偏航模式枚举定义为三类：`CHASSIS_YAW_MODE_HOLD`、`CHASSIS_YAW_MODE_SPIN`、`CHASSIS_YAW_MODE_FREE`。它们并不是外部直接下发的离散命令，而是由 `ChassisResolveYawRateCmd()` 内部调用 `chassis_resolve_yaw_control()` 自动推导出来的。Sources: [chassis.h](APP/chassis/chassis.h#L41-L46), [chassis.c](APP/chassis/chassis.c#L378-L403), [chassis.c](APP/chassis/chassis.c#L482-L498)

具体判定顺序是：**先看 `yaw_rate_cmd_degps` 是否非零**；只要大于阈值 `CHASSIS_YAW_RATE_EPS_DEG`，就进入 `SPIN`。如果角速度命令接近零，再看 `heading_cmd_deg` 是否接近零；若接近零，则进入 `FREE`，否则进入 `HOLD`。Sources: [chassis.c](APP/chassis/chassis.c#L378-L403), [chassis_def.h](APP/chassis/chassis_def.h#L136-L139)

## 9. `SPIN`：显式按角速度旋转

在 `SPIN` 模式下，`yaw_target_deg` 会被设置成当前 yaw，但这个目标值不会用于锁角输出；真正生效的是 `ChassisUpdateYawPidOutput()` 中的直接透传：`ctx->yaw_rate_output_degps = ctx->yaw_rate_cmd_degps`。因此，`SPIN` 的控制本质是**按命令角速度旋转**，而不是试图收敛到某个固定航向。Sources: [chassis.c](APP/chassis/chassis.c#L386-L390), [chassis.c](APP/chassis/chassis.c#L685-L707)

这也解释了为什么“给非零 `w`”会覆盖“给 `heading_angle`”的意义：因为模式选择先检查角速度命令，一旦满足阈值，控制就优先解释为主动自旋。Sources: [chassis.c](APP/chassis/chassis.c#L386-L391)

## 10. `FREE`：不主动输出偏航角速度

当 `yaw_rate` 约等于零，且 `heading_angle` 也约等于零时，系统进入 `FREE`。此时 `yaw_target_deg` 会设置成当前 yaw，但 `ChassisUpdateYawPidOutput()` 在 `FREE` 分支中直接把 `yaw_rate_output_degps` 置零。Sources: [chassis.c](APP/chassis/chassis.c#L393-L397), [chassis.c](APP/chassis/chassis.c#L696-L703)

所以 `FREE` 不是“保持当前朝向”，而是**不额外施加偏航控制输出**。如果底盘此时因为外界扰动或底层差异发生轻微转向，公共层不会通过 yaw PID 把它拉回。Sources: [chassis.c](APP/chassis/chassis.c#L678-L707)

## 11. `HOLD`：锁定目标航向角

当 `yaw_rate` 约等于零，但 `heading_angle` 不为零时，系统进入 `HOLD`，并把 `yaw_target_deg` 设为 `heading_cmd_deg`。随后 `ChassisUpdateYawPidOutput()` 会在 IMU 就绪时调用 `chassis_yaw_pid_control(target, current)`，将角度误差先归一化到 `[-180, 180]`，再通过 `PID_Heading_angle` 输出偏航角速度命令。Sources: [chassis.c](APP/chassis/chassis.c#L398-L402), [chassis.c](APP/chassis/chassis.c#L337-L351), [chassis.c](APP/chassis/chassis.c#L685-L694)

如果 IMU 尚未准备好，`HOLD` 模式下的输出会被强制置零，而不是盲目使用旧姿态值继续锁角。这是当前实现对姿态闭环安全边界的最直接保护。Sources: [chassis.c](APP/chassis/chassis.c#L685-L693), [chassis.c](APP/chassis/chassis.c#L282-L335)

## 12. IMU yaw 的一个关键实现细节：底盘内部使用“连续 yaw”

`ChassisUpdateImuStateLegacy()` 并不直接使用 IMU 的原始 `euler_data.yaw`，而是先计算相邻两次测量的差值，跨越 `±180°` 时做回绕修正，再累加成 `continuous_yaw_deg`。最终写入 `chassis_parameter.IMU.yaw` 和上下文 `ctx->imu.yaw` 的，是这个连续偏航角。Sources: [chassis.c](APP/chassis/chassis.c#L282-L335)

这对当前页面的三块内容都重要：**WORLD 速度参考系**用它来消去车体当前朝向，**HOLD 锁角**用它做目标角误差计算，**body→map 变换**也用它作为旋转输入与 map yaw 输出来源。Sources: [chassis.c](APP/chassis/chassis.c#L353-L376), [chassis.c](APP/chassis/chassis.c#L337-L351), [chassis.c](APP/chassis/chassis.c#L739-L755)

## 13. 各车型在 body odom 上一致，但 `wz` 与 `d_yaw` 的来源并不完全相同

不同车型都把 `body_odom_latest` 作为统一输出接口，但字段来源存在差异。麦轮与舵轮文档都写明：`wz_radps` 取 `IMU.GYRO_Z`，而 `d_yaw_rad` 当前实现写入 `deg2rad(IMU.yaw)`；三全向则由三轮正解同时给出 `vx/vy/wz` 与 `dx/dy/d_yaw`；差速则由差速正解给出 `vx/wz/dx/d_yaw`，且 `vy/dy` 固定为 0。Sources: [O型麦轮底盘说明.md](APP/chassis/docs/O型麦轮底盘说明.md#L42-L49), [X型麦轮底盘说明.md](APP/chassis/docs/X型麦轮底盘说明.md#L36-L43), [三全向底盘说明.md](APP/chassis/docs/三全向底盘说明.md#L39-L44), [差速底盘说明.md](APP/chassis/docs/差速底盘说明.md#L41-L46), [舵轮底盘说明.md](APP/chassis/docs/舵轮底盘说明.md#L56-L70)

| 车型 | body `vx/vy` 来源 | body `wz` 来源 | body `d_yaw` 来源 | 侧向能力 |
|---|---|---|---|---|
| Mecanum O | 四轮速度正解 | IMU.GYRO_Z | IMU.yaw 转弧度 | 有 |
| Mecanum X | 四轮速度正解 | IMU.GYRO_Z | IMU.yaw 转弧度 | 有 |
| Omni3 | 三轮速度正解 | 三轮速度正解 | 三轮里程差分正解 | 有 |
| Differential | 左右轮速度正解 | 左右轮速度正解 | 左右轮里程差分正解 | 无，`vy/dy=0` |
| Swerve | 模块速度向量平均 | IMU.GYRO_Z | IMU.yaw 转弧度 | 有 |

上表的意义不是比较谁“更先进”，而是指出一个实现事实：**公共层统一消费 body odom，但某些字段是纯运动学正解得到，某些字段则直接取自 IMU**。因此，阅读日志或调试 odom 时，不能假设所有车型的 `d_yaw_rad` 都代表“本周期角增量”。Sources: [O型麦轮底盘说明.md](APP/chassis/docs/O型麦轮底盘说明.md#L42-L49), [X型麦轮底盘说明.md](APP/chassis/docs/X型麦轮底盘说明.md#L36-L43), [三全向底盘说明.md](APP/chassis/docs/三全向底盘说明.md#L39-L44), [差速底盘说明.md](APP/chassis/docs/差速底盘说明.md#L41-L46), [舵轮底盘说明.md](APP/chassis/docs/舵轮底盘说明.md#L56-L70)

## 14. 一个必须知道的命名现实：`d_yaw_rad` 在部分车型里更像“姿态值”而不是“增量值”

O 型麦轮、X 型麦轮和舵轮说明都明确写了同一个事实：`d_yaw_rad` 当前实现写入的是 IMU 绝对 yaw 的弧度值，语义更像“姿态值”，与字段名中的“delta/增量”含义不完全一致。Sources: [O型麦轮底盘说明.md](APP/chassis/docs/O型麦轮底盘说明.md#L62-L66), [X型麦轮底盘说明.md](APP/chassis/docs/X型麦轮底盘说明.md#L51-L55), [舵轮底盘说明.md](APP/chassis/docs/舵轮底盘说明.md#L79-L84)

这不会改变 `map_odom_latest.yaw_rad` 的最终来源，因为 transform 层本来就直接使用 `ctx->imu.yaw`；但它会影响你对 `body_odom_latest.d_yaw_rad` 字段的阅读方式，尤其是在跨车型调试或做统一上位机显示时。Sources: [chassis.c](APP/chassis/chassis.c#L745-L755), [chassis.h](APP/chassis/chassis.h#L170-L188)

## 15. 从使用者角度看，最容易混淆的三组概念

很多问题都来自把三个概念混成一个：**`Move_direction_rad` 是平移方向，`heading_angle` 是目标朝向，`w` 是角速度命令**。代码和协议都把它们分开建模；其中只有平移方向受 `velocity_frame` 影响，目标朝向和角速度命令属于姿态控制链。Sources: [data_def.h](APP/data_def.h#L47-L54), [chassis.c](APP/chassis/chassis.c#L353-L403), [chassis.c](APP/chassis/chassis.c#L776-L820)

如果你看到“同样的摇杆方向，车头转了以后车还往场地固定方向走”，那通常是 `WORLD` 参考系在生效；如果看到“给了 `heading_angle` 但车没锁角”，要先确认有没有同时给了非零 `w`，因为那会让模式切到 `SPIN`；如果看到 odom 的 `yaw` 和 `d_yaw` 理解不一致，要先区分自己读的是 `map_odom_latest.yaw_rad` 还是 `body_odom_latest.d_yaw_rad`。Sources: [chassis.c](APP/chassis/chassis.c#L364-L375), [chassis.c](APP/chassis/chassis.c#L386-L403), [chassis.c](APP/chassis/chassis.c#L720-L755)

## 16. 阅读这页之后，下一步该看什么

如果你想继续追踪**这些坐标和模式在任务时序里何时被计算、何时被消费**，下一页建议看[500Hz 里程计任务与 200Hz 控制任务的双任务模型](19-500hz-li-cheng-ji-ren-wu-yu-200hz-kong-zhi-ren-wu-de-shuang-ren-wu-mo-xing)。如果你想进一步看**不同车型为什么会给出不同 body odom 字段来源**，下一页建议看[多车型统一抽象：麦轮、三全向、差速与舵轮](20-duo-che-xing-tong-chou-xiang-mai-lun-san-quan-xiang-chai-su-yu-duo-lun)。如果你要排查**上位机发什么量会触发哪种模式**，可回看[命令中枢如何抽象整车控制输入](15-ming-ling-zhong-shu-ru-he-chou-xiang-zheng-che-kong-zhi-shu-ru)。Sources: [chassis_task.c](APP/chassis/chassis_task.c#L153-L218), [chassis.c](APP/chassis/chassis.c#L353-L403), [data_def.h](APP/data_def.h#L47-L54)