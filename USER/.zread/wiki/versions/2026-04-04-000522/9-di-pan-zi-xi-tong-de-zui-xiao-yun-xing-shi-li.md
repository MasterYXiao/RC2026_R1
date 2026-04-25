这页只解决一个入门问题：**怎样让当前仓库里的底盘子系统以最小代价真正跑起来**。这里不展开底盘数学模型、消息中心设计或多车型深层抽象，只聚焦“启动、建任务、收命令、出目标”这条最短可运行链路。你现在所在的位置是[底盘子系统的最小运行示例](9-di-pan-zi-xi-tong-de-zui-xiao-yun-xing-shi-li)。  
Sources: [chassis.c](APP/chassis/chassis.c#L882-L931) [robot.c](APP/robot.c#L58-L119) [robot_task.h](APP/robot_task.h#L62-L88) [robot_interface.c](APP/robot_interface.c#L46-L61)

对初学者来说，可以先把底盘理解成三段：**初始化一次、两个任务持续运行、通过通信回调喂控制命令**。当前工程已经把这三段都接好了，所以“最小运行示例”并不是从零写底盘，而是确认你已经满足它的运行前提，并知道最短观察路径。  
Sources: [APP/chassis/README.md](APP/chassis/README.md#L34-L55) [APP/chassis/docs/底盘使用与配置.md](APP/chassis/docs/底盘使用与配置.md#L17-L31)

## 先抓住最小可运行链路

当前底盘启动时，`RobotInit()` 在底盘板或单板配置下会先调用一次 `Chassis()`；随后 `OSTaskInit()` 创建 `ChassisOdomTask` 和 `ChassisTask` 两个线程；通信接口初始化时再注册 `PID_CHASSIS_CTRL` 和 `PID_ROBOT_SWITCH` 对应的回调。也就是说，**只要初始化成功、RTOS 开始调度、电机任务和 IMU 正常工作，底盘链路就会自己转起来**。  
Sources: [robot.c](APP/robot.c#L58-L119) [robot_task.h](APP/robot_task.h#L219-L267) [robot_interface.c](APP/robot_interface.c#L46-L61)

下面这张图就是当前仓库里“最小跑通”所需的实际链路。阅读这张图时，只需要记住：**500Hz 任务负责里程计与反馈，200Hz 任务负责控制与目标下发**。  
Sources: [APP/chassis/README.md](APP/chassis/README.md#L47-L55) [chassis_task.c](APP/chassis/chassis_task.c#L222-L296) [chassis.c](APP/chassis/chassis.c#L882-L931)

```mermaid
flowchart TD
    A[main 调用 RobotInit] --> B[RobotInit 中调用一次 Chassis]
    B --> C[完成底盘一次性初始化<br/>默认参数/车型 init/注册电机]
    C --> D[OSTaskInit 创建两个底盘任务]
    D --> E[ChassisOdomTask 500Hz]
    D --> F[ChassisTask 200Hz]
    A --> G[RobotInterfaceInit 注册回调]
    G --> H[PID_CHASSIS_CTRL -> ChassisCtrlCallback]
    H --> I[chassis_control 写入目标命令]
    E --> J[采样反馈 -> 机体系 odom -> map 变换 -> 发布 snapshot]
    F --> K[读取 snapshot -> 速度规划 -> 偏航控制 -> 逆解 -> 下发目标]
```

Sources: [robot.c](APP/robot.c#L96-L105) [robot_task.h](APP/robot_task.h#L62-L88) [robot_task.h](APP/robot_task.h#L219-L267) [robot_interface.c](APP/robot_interface.c#L51-L58) [chassis_task.c](APP/chassis/chassis_task.c#L203-L217) [chassis.c](APP/chassis/chassis.c#L888-L929)

## 你最少要确认哪些文件

如果你只想快速定位底盘最小示例，优先看下面几个文件就够了。它们分别对应“入口、任务、底盘主体、通信接入、配置”。  
Sources: [APP/chassis/docs/底盘使用与配置.md](APP/chassis/docs/底盘使用与配置.md#L27-L33)

| 作用 | 文件 | 你要看什么 |
|---|---|---|
| 整机启动入口 | `APP/robot.c` | `RobotInit()` 是否调用了 `Chassis()` |
| 任务创建 | `APP/robot_task.h` | 是否创建 `ChassisOdomTask` 和 `ChassisTask` |
| 底盘主入口 | `APP/chassis/chassis.c` | `Chassis()` 初始化和主循环做了什么 |
| 里程计任务 | `APP/chassis/chassis_task.c` | 500Hz 如何发布 odom snapshot |
| 底盘配置 | `APP/chassis/chassis_def.h` | 当前车型、轮数、几何参数 |
| 上位机控制入口 | `APP/robot_interface.c` | 控制 PID 是否注册到回调 |

Sources: [robot.c](APP/robot.c#L96-L105) [robot_task.h](APP/robot_task.h#L62-L88) [robot_task.h](APP/robot_task.h#L219-L267) [chassis.c](APP/chassis/chassis.c#L882-L931) [chassis_task.c](APP/chassis/chassis_task.c#L222-L383) [chassis_def.h](APP/chassis/chassis_def.h#L28-L149) [robot_interface.c](APP/robot_interface.c#L51-L58)

再把目录缩到最小，你可以这样理解 `APP/chassis`：`chassis.c` 是公共入口，`chassis_task.c` 是双任务支撑，`chassis_ops.c` 负责车型选择和电机注册，不同 `chassis_xxx.c` 是具体车型实现。  
Sources: [APP/chassis/README.md](APP/chassis/README.md#L5-L18) [APP/chassis/README.md](APP/chassis/README.md#L34-L45)

```text
APP/chassis
├── chassis.c              # 底盘公共入口，200Hz 主控制链
├── chassis_task.c         # 500Hz odom 任务与 snapshot 发布
├── chassis_ops.c          # 车型 ops 选择、电机注册
├── chassis_def.h          # 车型和机械参数宏
├── chassis_mecanum_o.c    # O 型麦轮实现
├── chassis_mecanum_x.c    # X 型麦轮实现
├── chassis_omni3.c        # 三全向实现
├── chassis_differential.c # 差速实现
├── chassis_swerve.c       # 舵轮实现
└── motor_adapter/         # 电机适配层
```

Sources: [APP/chassis/README.md](APP/chassis/README.md#L5-L33)

## 最小运行前提清单

真正跑起来之前，先检查这 5 个前提。它们不是经验建议，而是当前代码路径明确依赖的条件。  
Sources: [APP/chassis/docs/底盘使用与配置.md](APP/chassis/docs/底盘使用与配置.md#L90-L109)

| 检查项 | 为什么必须满足 | 代码证据 |
|---|---|---|
| 定义了 `ONE_BOARD` 或 `CHASSIS_BOARD` | 否则 `RobotInit()` 不会调用底盘初始化 | `robot.c` 中条件编译 |
| `RobotInit()` 被执行 | 底盘第一次初始化在这里触发 | `RobotInit() -> Chassis()` |
| FreeRTOS 已启动 | 底盘依赖两个周期任务持续运行 | `OSTaskInit()` 创建底盘线程 |
| 电机任务正常运行 | 底盘只负责控制层，不替代底层电机控制 | `MotorControlTask()` 独立 1ms 运行 |
| IMU 数据链路可用 | `body -> map` 变换和姿态控制依赖 IMU | `ChassisUpdateImuStateLegacy()` 更新 yaw/gyro |

Sources: [robot.c](APP/robot.c#L58-L119) [robot_task.h](APP/robot_task.h#L91-L110) [robot_task.h](APP/robot_task.h#L219-L267) [APP/chassis/docs/底盘使用与配置.md](APP/chassis/docs/底盘使用与配置.md#L90-L121) [chassis.c](APP/chassis/chassis.c#L282-L335)

## 第一步：确认编译目标确实包含底盘

最小示例的第一步不是改底盘代码，而是确认当前编译目标会走到底盘路径。因为 `RobotInit()` 里只有在 `ONE_BOARD` 或 `CHASSIS_BOARD` 条件成立时，才会调用 `Chassis()`。如果这一步不成立，后面所有底盘任务虽然可能被编译进来，但你不会得到完整初始化。  
Sources: [robot.c](APP/robot.c#L89-L99) [APP/application.md](APP/application.md#L18-L21)

一个初学者最容易忽略的点是：**底盘不是在 `main()` 里单独初始化，而是跟着整机入口 `RobotInit()` 走**。所以你的目标不是“找一个底盘初始化函数去手动调”，而是“保证整机启动链已经覆盖底盘”。  
Sources: [robot.h](APP/robot.h#L6-L16) [robot.c](APP/robot.c#L58-L119)

## 第二步：确认底盘初始化只做一次

当前 `Chassis()` 函数同时承担了两种角色：**第一次被调用时做初始化，之后每次被调用时执行 200Hz 控制循环**。判断条件就是 `chassis_parameter.init_flag`。首次进入时，它会应用默认参数、调用车型 `init`、再调用车型 `register_motors` 完成电机注册，然后把 `init_flag` 置为 1 并直接返回。  
Sources: [chassis.c](APP/chassis/chassis.c#L882-L901)

这意味着最小运行示例里，**你不需要额外再写一个 `ChassisInit()`**。只要系统启动早期调用一次 `Chassis()`，后续的 `ChassisTask` 再周期调用同一个函数即可。  
Sources: [chassis.c](APP/chassis/chassis.c#L882-L901) [robot.c](APP/robot.c#L96-L99) [robot_task.h](APP/robot_task.h#L75-L88)

下面这个“前后对比”可以帮助你理解当前工程的正确接法。左边是没有真正接入整机的常见误区，右边是当前仓库已经采用的最小可运行方式。  
Sources: [robot.c](APP/robot.c#L96-L105) [robot_task.h](APP/robot_task.h#L75-L88) [chassis.c](APP/chassis/chassis.c#L888-L901)

| 场景 | 不推荐/常见误区 | 当前仓库的最小正确方式 |
|---|---|---|
| 初始化 | 自己额外造一个“底盘初始化函数”并手动拼接 | 直接在 `RobotInit()` 中调用一次 `Chassis()` |
| 控制循环 | 在某个自定义 while 循环里手调底盘 | 用 `ChassisTask` 以 5ms 周期调用 `Chassis()` |
| 里程计 | 把反馈采样塞进控制循环 | 单独用 `ChassisOdomTask` 以 2ms 周期运行 |
| 控制入口 | 在多个地方直接改底盘内部变量 | 经 `ChassisCtrlCallback()` 统一进 `chassis_control()` |

Sources: [robot.c](APP/robot.c#L96-L105) [robot_task.h](APP/robot_task.h#L62-L88) [robot_interface.c](APP/robot_interface.c#L55-L58) [chassis.c](APP/chassis/chassis.c#L794-L821)

## 第三步：确认两个底盘任务真的被创建

当前底盘不是单任务架构，而是**500Hz 的 odom 任务 + 200Hz 的控制任务**。`OSTaskInit()` 中明确创建了 `chassisodomtask` 和 `chassistask` 两个线程；其中 odom 线程优先级更高，为 `osPriorityAboveNormal`，控制线程为 `osPriorityNormal`。  
Sources: [robot_task.h](APP/robot_task.h#L219-L267)

对初学者来说，可以把它理解成“一个线程更勤快地读反馈算位姿，另一个线程稍慢一些地做控制和下发目标”。这样做的直接结果是：控制层不必每次自己重新采样反馈，而是优先消费最新 snapshot。  
Sources: [APP/chassis/README.md](APP/chassis/README.md#L47-L55) [chassis.c](APP/chassis/chassis.c#L904-L913) [chassis_task.c](APP/chassis/chassis_task.c#L246-L312)

下面是当前代码里的步骤流。  
Sources: [robot_task.h](APP/robot_task.h#L63-L88) [chassis_task.c](APP/chassis/chassis_task.c#L227-L312) [chassis.c](APP/chassis/chassis.c#L904-L929)

```mermaid
flowchart TD
    A[StartChassisOdomTask] --> B[进入 ChassisOdomTask]
    B --> C[每 2ms 执行一次 chassis_odom_step]
    C --> D[sample_feedback]
    D --> E[compute_body_odom]
    E --> F[ChassisBodyToMapTransformStep]
    F --> G[ChassisOdomPublishSnapshot]

    H[ChassisTask] --> I[每 5ms 调用一次 Chassis]
    I --> J[读取最新 snapshot]
    J --> K[ChassisSpeedPlannerStep]
    K --> L[ChassisResolveMotionCommand]
    L --> M[ChassisUpdateYawPidOutput]
    M --> N[inverse_kinematics]
    N --> O[apply_targets]
```

Sources: [robot_task.h](APP/robot_task.h#L63-L88) [chassis_task.c](APP/chassis/chassis_task.c#L158-L217) [chassis_task.c](APP/chassis/chassis_task.c#L227-L296) [chassis.c](APP/chassis/chassis.c#L904-L929)

## 第四步：给底盘一个最小控制输入

当前工程中，最稳妥的最小控制入口不是自己直接改 `chassis_parameter`，而是走 `robot_interface` 注册好的回调链：`PID_CHASSIS_CTRL -> ChassisCtrlCallback() -> chassis_control()`。  
Sources: [robot_interface.c](APP/robot_interface.c#L51-L58) [chassis.c](APP/chassis/chassis.c#L794-L821)

`ChassisCtrlCallback()` 做了一个对初学者很重要的工作：**协议单位转换**。它把上位机发来的毫单位数据换成底盘内部使用的 `m/s`、`rad`、`deg/s` 和 `deg`，然后统一送进 `chassis_control()`。这能避免你在多个地方重复处理单位。  
Sources: [chassis.c](APP/chassis/chassis.c#L796-L820) [APP/chassis/docs/底盘使用与配置.md](APP/chassis/docs/底盘使用与配置.md#L57-L75)

| 上位机字段 | 回调中的转换 | 底盘内部使用单位 |
|---|---|---|
| `v_mps` | `* 0.001f` | `m/s` |
| `d_rad` | `* 0.001f` | `rad` |
| `w` | 先 `* 0.001f` 再 `RAD_TO_DEG` | `deg/s` |
| `heading_angle` | 先 `* 0.001f` 再 `RAD_TO_DEG` | `deg` |

Sources: [chassis.c](APP/chassis/chassis.c#L807-L820)

如果你暂时没有上位机，也可以从理解角度把“最小输入”看成一次对 `chassis_control(v, dir, heading, yaw_rate)` 的调用。这个函数会写入目标速度和方向，随后在下一次 `Chassis()` 周期中被消费。  
Sources: [chassis.c](APP/chassis/chassis.c#L776-L792) [APP/chassis/docs/底盘使用与配置.md](APP/chassis/docs/底盘使用与配置.md#L61-L69)

## 第五步：理解一次完整控制周期到底发生了什么

当 `ChassisTask` 周期运行时，`Chassis()` 会先更新 IMU 状态，再把公共上下文设置为 consumer 角色，然后同步 legacy 运行态；如果拿到了 `ChassisOdomTask` 发布的 snapshot，就把 body/map odom 放进当前上下文；接着依次执行速度规划、运动命令解析、偏航 PID、车型逆解和目标下发，最后回写并发布反馈。  
Sources: [chassis.c](APP/chassis/chassis.c#L904-L931)

这段流程对“最小运行示例”的意义是：**你只要把任务和输入接好，底盘内部控制链已经是串起来的**。初学阶段不用先理解每个数学细节，只要先知道控制周期会自动完成这些步骤。  
Sources: [chassis.c](APP/chassis/chassis.c#L915-L931) [APP/chassis/docs/底盘使用与配置.md](APP/chassis/docs/底盘使用与配置.md#L41-L56)

## 最小配置项：先只看这几个宏

如果你只是想让底盘先动起来，最优先关心的是 `chassis_def.h` 中的车型选择和几何参数。当前默认车型是 `CHASSIS_MODEL_MECANUM_O`，轮数和是否带转向会由 `CHASSIS_SELECTED_MODEL` 自动派生。  
Sources: [chassis_def.h](APP/chassis/chassis_def.h#L28-L76)

对最小运行来说，最关键的是别把“车型”和“物理结构”配错。比如你改成差速后，轮数就会变成 2；改成舵轮则会打开转向能力。当前代码还在编译期对不一致配置进行限制。  
Sources: [chassis_def.h](APP/chassis/chassis_def.h#L59-L76) [APP/chassis/docs/底盘使用与配置.md](APP/chassis/docs/底盘使用与配置.md#L143-L190)

| 配置项 | 位置 | 最小示例里要做什么 |
|---|---|---|
| `CHASSIS_PROJECT_SELECTED_MODEL` | `APP/chassis/chassis_def.h` | 先确认车型是否正确 |
| `WHEELTRACK` | `APP/chassis/chassis_def.h` | 确认轮距 |
| `WHEELBASE` | `APP/chassis/chassis_def.h` | 确认轴距 |
| `WHEEL_RADIUS` / `WHEEL_PERIMETER_M` | `APP/chassis/chassis_def.h` | 确认轮径换算 |
| `MAX_LINEAR_VEL` / `MAX_YAW_RATE_DEG` | `APP/chassis/chassis_def.h` | 确认限幅不要离谱 |

Sources: [chassis_def.h](APP/chassis/chassis_def.h#L37-L49) [chassis_def.h](APP/chassis/chassis_def.h#L78-L90) [chassis_def.h](APP/chassis/chassis_def.h#L115-L139)

## 一个最小可用的“检查顺序”

如果你现在手上是一份刚拉下来的工程，建议按下面顺序检查，而不是一上来就读所有底盘源文件。  
Sources: [APP/chassis/docs/底盘使用与配置.md](APP/chassis/docs/底盘使用与配置.md#L76-L109) [robot.c](APP/robot.c#L58-L119) [robot_task.h](APP/robot_task.h#L219-L267)

1. 看 `APP/robot.c`，确认 `RobotInit()` 会进到底盘分支。  
Sources: [robot.c](APP/robot.c#L89-L99)

2. 看 `APP/robot_task.h`，确认两个底盘任务都会创建成功。  
Sources: [robot_task.h](APP/robot_task.h#L249-L267)

3. 看 `APP/chassis/chassis_def.h`，确认车型和几何参数基本正确。  
Sources: [chassis_def.h](APP/chassis/chassis_def.h#L28-L90)

4. 看 `APP/chassis/chassis.c`，确认首次 `Chassis()` 会完成初始化，后续周期会执行控制链。  
Sources: [chassis.c](APP/chassis/chassis.c#L882-L931)

5. 看 `APP/robot_interface.c` 与 `APP/chassis/chassis.c`，确认控制命令能进到 `ChassisCtrlCallback()`。  
Sources: [robot_interface.c](APP/robot_interface.c#L51-L58) [chassis.c](APP/chassis/chassis.c#L794-L821)

## 常见现象与排查

下面这些问题都能从当前代码直接对应到检查点。  
Sources: [robot.c](APP/robot.c#L96-L105) [robot_task.h](APP/robot_task.h#L249-L267) [chassis.c](APP/chassis/chassis.c#L888-L901) [chassis.c](APP/chassis/chassis.c#L904-L931)

| 现象 | 优先检查什么 | 代码依据 |
|---|---|---|
| 底盘完全不响应 | 是否定义了 `ONE_BOARD` 或 `CHASSIS_BOARD`；`RobotInit()` 是否调用 | `robot.c` 条件编译与 `Chassis()` 调用 |
| 只初始化一次后没继续动作 | `ChassisTask` 是否创建成功并持续运行 | `robot_task.h` 中 `ChassisTask` 创建 |
| 有控制命令但无速度输出 | `PID_CHASSIS_CTRL` 回调是否注册；命令是否进入 `chassis_control()` | `robot_interface.c` 注册；`chassis.c` 回调实现 |
| 位姿/姿态异常 | IMU 是否更新，`ChassisUpdateImuStateLegacy()` 是否能拿到数据 | `chassis.c` 中 IMU 更新逻辑 |
| 控制层在跑但轮子不动 | 电机控制任务是否运行，电机注册是否在首次 `Chassis()` 完成 | `robot_task.h` 的 `MotorControlTask()`；`chassis.c` 首次初始化注册电机 |

Sources: [robot.c](APP/robot.c#L96-L105) [robot_task.h](APP/robot_task.h#L75-L110) [robot_task.h](APP/robot_task.h#L249-L267) [robot_interface.c](APP/robot_interface.c#L51-L58) [chassis.c](APP/chassis/chassis.c#L282-L335) [chassis.c](APP/chassis/chassis.c#L888-L901)

## 最后，你应该形成的最小心智模型

把当前底盘系统压缩成一句话就是：**`RobotInit()` 先调用一次 `Chassis()` 完成初始化，之后由 `ChassisOdomTask` 持续产生 odom snapshot，再由 `ChassisTask` 周期读取 snapshot 并完成控制与目标下发，上位机命令通过 `ChassisCtrlCallback()` 进入这条链路。**  
Sources: [robot.c](APP/robot.c#L58-L119) [robot_task.h](APP/robot_task.h#L62-L88) [robot_interface.c](APP/robot_interface.c#L51-L58) [chassis_task.c](APP/chassis/chassis_task.c#L227-L312) [chassis.c](APP/chassis/chassis.c#L882-L931)

如果你已经看懂这页，下一步最自然的阅读顺序是先回到启动链，理解整个系统怎样把底盘带起来；再看任务频率；然后再看通信最小联调。推荐顺序是：[从 main 到整机初始化的启动链路](6-cong-main-dao-zheng-ji-chu-shi-hua-de-qi-dong-lian-lu) → [FreeRTOS 任务创建与推荐运行频率](7-freertos-ren-wu-chuang-jian-yu-tui-jian-yun-xing-pin-lu) → [PC/上位机通信链路的最小联调](10-pc-shang-wei-ji-tong-xin-lian-lu-de-zui-xiao-lian-diao)。