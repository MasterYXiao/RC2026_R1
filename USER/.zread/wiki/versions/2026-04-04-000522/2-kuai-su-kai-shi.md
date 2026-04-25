这页的目标不是带你一次读懂整个仓库，而是帮你在**最短路径**内建立“先改哪里、先看哪里、怎样确认工程已经进入正常启动流程”的基本心智模型。对初学者来说，当前仓库的最小入口可以概括为三件事：**选板型、改机器人参数、在系统启动前调用 `RobotInit()`**；随后由整机入口统一完成 BSP、传感器、任务与通信接口的装配。Sources: [APP/robot.h](APP/robot.h#L6-L16) [APP/application.md](APP/application.md#L9-L18) [APP/robot.c](APP/robot.c#L58-L118)

如果你现在正处于“第一次拿到工程，不知道从哪里下手”的阶段，建议本页读完后按这个顺序继续：先看 [仓库整体分层与阅读顺序](3-cang-ku-zheng-ti-fen-ceng-yu-yue-du-shun-xu)，再看 [单板、底盘板与云台板的编译配置](4-dan-ban-di-pan-ban-yu-yun-tai-ban-de-bian-yi-pei-zhi)，然后进入 [机器人参数与结构体配置方法](5-ji-qi-ren-can-shu-yu-jie-gou-ti-pei-zhi)，最后再去读 [从 main 到整机初始化的启动链路](6-cong-main-dao-zheng-ji-chu-shi-hua-de-qi-dong-lian-lu) 和 [FreeRTOS 任务创建与推荐运行频率](7-freertos-ren-wu-chuang-jian-yu-tui-jian-yun-xing-pin-lu)。Sources: [APP/application.md](APP/application.md#L9-L18) [APP/robot.c](APP/robot.c#L58-L118) [APP/robot_task.h](APP/robot_task.h#L48-L60)

## 先建立一张最小地图

从当前仓库可直接验证的结构来看，工程被分成三类内容：**APP** 负责整机应用组织与机器人入口，**BSP** 负责 MCU 片上外设封装，**Modules** 负责可复用功能模块；其中 `APP/robot.c` 与 `APP/robot.h` 提供整机启动入口，`BSPInit()` 负责底层初始化，通信、守护、IMU、底盘等功能则由各模块或应用继续接入。这意味着新手第一次上手时，不应从单个驱动文件钻进去，而应先从整机装配关系入手。Sources: [APP/robot.c](APP/robot.c#L73-L118) [BSP/bsp.md](BSP/bsp.md#L8-L14) [APP/application.md](APP/application.md#L25-L37)

```mermaid
flowchart TD
    A[main 中调用 RobotInit] --> B[BSPInit 底层初始化]
    B --> C[LED / IMU / Semaphore / DebugFault 初始化]
    C --> D[按板型决定是否初始化底盘等应用]
    D --> E[OSTaskInit 创建任务]
    E --> F[RobotInterfaceInit 初始化通信接口]
    F --> G[进入 FreeRTOS 周期任务运行]
```

这张图对应的是当前代码中可以直接看到的真实启动骨架：`RobotInit()` 会先完成底层与关键模块初始化，再创建任务并初始化机器人通信接口，最后开启中断并标记初始化完成。Sources: [APP/robot.c](APP/robot.c#L58-L118)

## 你第一次只需要关注哪些目录

对“快速开始”而言，最值得先看的不是所有目录，而是下面这几个直接影响“能不能先跑起来”的入口位置。Sources: [APP/robot.c](APP/robot.c#L58-L118) [APP/robot_def.h](APP/robot_def.h#L20-L48) [APP/robot_task.h](APP/robot_task.h#L48-L60)

```text
USER/
├── APP/                    ← 整机应用层，先看这里
│   ├── robot.c             ← RobotInit / RobotTask 入口
│   ├── robot.h             ← main 侧只需包含的核心头文件
│   ├── robot_def.h         ← 板型宏与机器人参数配置
│   ├── robot_task.h        ← FreeRTOS 任务创建与周期入口
│   ├── application.md      ← 应用层总体说明
│   └── chassis/            ← 当前已接入的底盘应用入口
├── BSP/                    ← 片上外设封装
│   ├── bsp_init.c/h        ← BSPInit 入口
│   └── *.md                ← 外设说明
└── Modules/                ← 可复用模块
    ├── imu/                ← IMU 相关说明
    ├── daemon/             ← 守护与离线检测
    ├── motor/              ← 电机控制任务
    ├── message_center/     ← 应用间发布-订阅
    └── comm_manager/       ← 通信管理器
```

上面的结构并不是完整仓库说明，而是本页视角下的“第一次启动相关地图”：如果你只想尽快跑通，优先查看 `APP/robot.c`、`APP/robot_def.h`、`APP/robot_task.h` 这三个文件即可。Sources: [APP/robot.c](APP/robot.c#L58-L118) [APP/robot.h](APP/robot.h#L6-L16) [APP/robot_task.h](APP/robot_task.h#L62-L172) [APP](APP) [Modules](Modules)

## 快速开始的三步法

### 第一步：确定你是哪种板型

`robot_def.h` 明确规定开发板类型通过宏定义选择，而且**只能存在一个定义**。当前文件中默认启用了 `#define ONE_BOARD`，同时给出了 `CHASSIS_BOARD` 和 `GIMBAL_BOARD` 作为备选；若出现多个宏同时定义，预处理会直接报错。Sources: [APP/robot_def.h](APP/robot_def.h#L20-L46)

| 板型宏 | 含义 | 适合何时使用 | 当前代码中的直接影响 |
|---|---|---|---|
| `ONE_BOARD` | 单板控制整车 | 初次验证、功能集中在一块板上 | 同时允许单板路径下的应用初始化分支参与编译 |
| `CHASSIS_BOARD` | 底盘板 | 双板系统中的底盘控制板 | 会启用底盘相关编译分支 |
| `GIMBAL_BOARD` | 云台板 | 双板系统中的云台/上层控制板 | 会启用云台侧相关编译分支 |

这个表不是设计推测，而是直接来自条件编译分支的可见行为：`robot.c` 中底盘初始化受 `ONE_BOARD` 或 `CHASSIS_BOARD` 控制，而 `robot_def.h` 则负责保证板型宏不冲突。Sources: [APP/robot_def.h](APP/robot_def.h#L20-L46) [APP/robot.c](APP/robot.c#L26-L34) [APP/robot.c](APP/robot.c#L96-L99)

### 第二步：先改参数，再谈运行

`robot_def.h` 不只是板型开关，它还是机器人参数配置文件。当前文件中已经列出了云台对齐编码器值、俯仰角限制、云台中心偏移、陀螺仪方向等关键参数；应用层文档也明确说明，这些参数必须针对具体机器人修改，否则会产生严重错误。Sources: [APP/robot_def.h](APP/robot_def.h#L25-L39) [APP/application.md](APP/application.md#L18-L24) [APP/APP层应用编写指引.md](APP/APP层应用编写指引.md#L17-L35)

| 配置位置 | 你要关注什么 | 为什么要先改 |
|---|---|---|
| `APP/robot_def.h` | 板型宏 | 决定编译路径与应用启用方式 |
| `APP/robot_def.h` | 机械与姿态参数 | 直接影响控制和姿态换算 |
| `APP/robot_def.h` | 应用间共享结构体 | 文档要求通信结构体用 `#pragma pack(1)` 包裹 |

如果你此时还不知道具体参数怎么量、共享结构体怎么定义，不要在本页展开，下一步应直接去看 [机器人参数与结构体配置方法](5-ji-qi-ren-can-shu-yu-jie-gou-ti-pei-zhi-fang-fa)。Sources: [APP/APP层应用编写指引.md](APP/APP层应用编写指引.md#L17-L35) [APP/robot_def.h](APP/robot_def.h#L48-L199)

### 第三步：在系统启动前只做一件事——调用 `RobotInit()`

`robot.h` 的注释已经明确写出：`RobotInit()` 是机器人初始化函数，**请在开启 RTOS 之前调用**，而且它是“唯一需要放入 main 函数的函数”；`application.md` 也重复强调，应在初始化实时系统之前，在 `main()` 中调用 `RobotInit()` 完成整车初始化。Sources: [APP/robot.h](APP/robot.h#L6-L16) [APP/application.md](APP/application.md#L9-L14)

| 推荐做法 | 不推荐做法 | 依据 |
|---|---|---|
| `main` 中包含 `robot.h`，启动 RTOS 前调用 `RobotInit()` | 把底盘、通信、传感器初始化分散到多个地方手工拼接 | 当前整机入口已经集中封装 |
| 让 `RobotInit()` 统一触发 `BSPInit()`、任务创建、通信初始化 | 绕开 `RobotInit()` 直接局部初始化某几个模块 | 会破坏当前启动顺序 |
| 先确认入口跑通，再深入单个模块 | 一开始就从某个驱动文件逆向整仓库 | 不利于建立启动链路认知 |

“只做一件事”的含义不是系统里只有一个函数，而是**主入口只需要显式接入一个函数**；它内部已经继续调用 `BSPInit()`、`SemaphoreInit()`、`Chassis()`、`OSTaskInit()` 和 `RobotInterfaceInit()`。Sources: [APP/robot.c](APP/robot.c#L73-L118) [APP/robot.h](APP/robot.h#L6-L16)

## 一个面向新手的最小启动流程

```mermaid
flowchart TD
    A[打开 APP/robot_def.h] --> B[只保留一个板型宏]
    B --> C[修改机器人关键参数]
    C --> D[在 main 中包含 robot.h]
    D --> E[启动 RTOS 前调用 RobotInit]
    E --> F[由 RobotInit 完成 BSP/模块/任务/通信初始化]
    F --> G[观察系统是否进入周期任务运行]
```

这个流程是“快速开始”层面的最短路径，因为它只覆盖当前代码已经明确实现的启动动作，不展开具体底盘模型、消息中心主题、控制算法和通信协议细节。Sources: [APP/robot_def.h](APP/robot_def.h#L20-L39) [APP/robot.h](APP/robot.h#L6-L16) [APP/robot.c](APP/robot.c#L58-L118)

## 当前代码里，启动后会发生什么

从 `RobotInit()` 的实际实现可以直接看到，系统在防重入检查后会先关闭中断，再依次完成 `BSPInit()`、LED 状态初始化、IMU 相关初始化、通信信号量初始化、故障调试初始化；在单板或底盘板配置下，还会执行底盘入口 `Chassis()`；之后通过 `OSTaskInit()` 创建任务，调用 `RobotInterfaceInit()` 初始化通信接口，最后重新开启中断。Sources: [APP/robot.c](APP/robot.c#L58-L118)

对初学者更重要的是理解“谁负责调度”：不是 `main` 手工循环调用每个模块，而是 `OSTaskInit()` 创建 FreeRTOS 任务后，由各任务按固定周期驱动整机运行。Sources: [APP/robot.c](APP/robot.c#L101-L118) [APP/robot_task.h](APP/robot_task.h#L48-L60)

## 先知道这些任务名就够了

`robot_task.h` 中已经给出了当前系统最关键的任务入口和周期。对新手来说，你不必一开始理解每个任务的全部细节，但至少要知道系统运行并不是单线程顺序执行，而是多个周期任务并行工作。Sources: [APP/robot_task.h](APP/robot_task.h#L62-L172)

| 任务 | 作用 | 当前代码中的典型周期 |
|---|---|---|
| `StartMOTORTASK` | 执行电机控制逻辑 | 1ms，约 1kHz |
| `StartDAEMONTASK` | 守护、蜂鸣器、状态灯刷新 | 10ms，约 100Hz |
| `StartROBOTTASK` | 机器人核心控制逻辑 | 5ms，约 200Hz |
| `StartRobotCommTask` | 机器人通信处理 | 事件驱动，超时轮询 5ms |
| `StartChassisOdomTask` | 底盘里程计任务 | 底盘文档标注为 500Hz |
| `ChassisTask` | 底盘运动控制任务 | 5ms，约 200Hz |

这里有一个对新手很有价值的认识：应用层旧文档给出的是“推荐运行频率”，而当前代码中的 `robot_task.h` 则给出了**当前实现实际使用的任务体与周期**；快速开始阶段，优先以当前代码实现为准。Sources: [APP/application.md](APP/application.md#L15-L18) [APP/robot_task.h](APP/robot_task.h#L62-L199) [APP/chassis/README.md](APP/chassis/README.md#L47-L55)

## 你现在不用立刻深入，但要知道系统是如何解耦的

应用层文档反复强调，不同应用之间不应互相包含，而应通过 `message_center` 采用**发布-订阅**方式并行工作；例如 `robot_cmd` 负责把遥控器、上位机等输入转成定量控制信息，再发布给底盘、云台、发射等应用。对快速开始来说，你只需要先记住：**应用之间不是直接硬连，而是通过消息中心交换数据**。Sources: [APP/application.md](APP/application.md#L27-L34) [APP/APP层应用编写指引.md](APP/APP层应用编写指引.md#L5-L15) [APP/cmd/robot_cmd.md](APP/cmd/robot_cmd.md#L6-L13)

这一点的意义在于，当你第一次看代码时，不要期待在 `robot_cmd` 里直接 `#include` 底盘或云台实现；当前框架故意避免这种包含关系，以降低耦合。Sources: [APP/APP层应用编写指引.md](APP/APP层应用编写指引.md#L5-L15) [APP/application.md](APP/application.md#L29-L33)

## 新手最常改的文件清单

如果你只想知道“现在我该打开哪些文件”，下面这个顺序最实用。Sources: [APP/robot.c](APP/robot.c#L58-L118) [APP/robot_def.h](APP/robot_def.h#L20-L39) [APP/application.md](APP/application.md#L9-L18)

| 顺序 | 文件 | 你在这里做什么 |
|---|---|---|
| 1 | `APP/robot_def.h` | 选择板型宏，修改机器人关键参数 |
| 2 | `APP/robot.h` | 确认主入口只需要 `RobotInit()` 与 `RobotTask()` |
| 3 | `APP/robot.c` | 查看整机初始化真实顺序 |
| 4 | `APP/robot_task.h` | 了解系统有哪些任务、周期多快 |
| 5 | `APP/application.md` | 建立应用层整体认知 |
| 6 | `BSP/bsp.md` | 知道 BSP 只负责片上外设封装 |
| 7 | `APP/chassis/README.md` | 如果你当前关心底盘，确认底盘入口和任务分层 |

这个清单刻意避开了算法和车型细节，因为“快速开始”的目标是先跑通入口，而不是立即理解所有控制实现。Sources: [APP/chassis/README.md](APP/chassis/README.md#L34-L55) [BSP/bsp.md](BSP/bsp.md#L8-L14)

## 最小代码接入对照

下面这张表不是在复述完整 `main.c`，而是在说明当前仓库文档要求的**入口级最小接入方式**。Sources: [APP/robot.h](APP/robot.h#L6-L16) [APP/application.md](APP/application.md#L9-L14)

| 场景 | 代码形态 | 说明 |
|---|---|---|
| 接入前 | `main` 中没有包含 `robot.h`，也没有统一整机初始化入口 | 系统不会按当前架构自动完成整机装配 |
| 接入后 | `#include "robot.h"`，并在启动 RTOS 前调用 `RobotInit();` | 这是当前代码注释明确规定的推荐入口 |

如果你下一步想真正查看从 `main` 进入 `RobotInit()` 再到各模块初始化的完整链路，请继续阅读 [从 main 到整机初始化的启动链路](6-cong-main-dao-zheng-ji-chu-shi-hua-de-qi-dong-lian-lu)。Sources: [APP/robot.h](APP/robot.h#L6-L16) [APP/robot.c](APP/robot.c#L58-L118)

## 如何判断“至少已经启动起来了”

从当前代码可验证的信号来看，若 `RobotInterfaceInit()` 失败会直接进入 `Error_Handler()`；而在初始化全部完成后，系统会调用 `LedStatusSetHealthy(LED_STATUS_BOOT, 1U)` 设置启动状态灯为健康状态。同时，守护任务还会周期性更新电机、底盘和通信健康状态灯。Sources: [APP/robot.c](APP/robot.c#L104-L118) [APP/robot_task.h](APP/robot_task.h#L121-L143)

这意味着“快速开始”的第一目标并不是让所有功能都工作，而是先确认：**整机初始化成功、任务开始调度、健康状态能够被刷新**。更深入的故障定位与日志体系应放到 [调试、日志、故障检测与健康状态指示](31-diao-shi-ri-zhi-gu-zhang-jian-ce-yu-jian-kang-zhuang-tai-zhi-shi) 再系统阅读。Sources: [APP/robot.c](APP/robot.c#L104-L118) [APP/robot_task.h](APP/robot_task.h#L113-L145)

## 常见起步问题

| 问题现象 | 先检查什么 | 依据 |
|---|---|---|
| 编译时报板型冲突 | `robot_def.h` 是否同时定义了多个板型宏 | 文件内有冲突检查宏 |
| 初始化后没有进入正常流程 | 是否在 RTOS 启动前调用了 `RobotInit()` | `robot.h` 与应用文档都这样要求 |
| 某些应用没参与初始化 | 当前板型宏是否包含对应编译分支 | `robot.c` 中应用初始化受条件编译控制 |
| 通信状态异常 | `RobotInterfaceInit()` 是否成功，通信任务是否运行 | 初始化失败会进 `Error_Handler()` |
| 守护误判离线 | 守护任务频率与喂狗逻辑是否匹配 | `daemon.md` 明确说明 `DaemonTask()` 以 100Hz 运行 |

这个排查表只覆盖本页范围内的“起步问题”，更细的任务频率、离线机制和通信链路请分别阅读 [FreeRTOS 任务创建与推荐运行频率](7-freertos-ren-wu-chuang-jian-yu-tui-jian-yun-xing-pin-lu)、[调试、日志、故障检测与健康状态指示](31-diao-shi-ri-zhi-gu-zhang-jian-ce-yu-jian-kang-zhuang-tai-zhi-shi) 与 [PC/上位机通信链路的最小联调](10-pc-shang-wei-ji-tong-xin-lian-lu-de-zui-xiao-lian-diao)。Sources: [APP/robot_def.h](APP/robot_def.h#L20-L46) [APP/robot.h](APP/robot.h#L6-L16) [APP/robot.c](APP/robot.c#L89-L109) [Modules/daemon/daemon.md](Modules/daemon/daemon.md#L22-L28)

## 本页之后你该去哪里

如果你已经完成了“选板型 + 改参数 + 调 `RobotInit()`”这三步，下一阶段最合理的路径是：先用 [仓库整体分层与阅读顺序](3-cang-ku-zheng-ti-fen-ceng-yu-yue-du-shun-xu) 建立阅读地图，再去 [单板、底盘板与云台板的编译配置](4-dan-ban-di-pan-ban-yu-yun-tai-ban-de-bian-yi-pei-zhi) 和 [机器人参数与结构体配置方法](5-ji-qi-ren-can-shu-yu-jie-gou-ti-pei-zhi-fang-fa) 完成配置，最后通过 [从 main 到整机初始化的启动链路](6-cong-main-dao-zheng-ji-chu-shi-hua-de-qi-dong-lian-lu) 以及 [FreeRTOS 任务创建与推荐运行频率](7-freertos-ren-wu-chuang-jian-yu-tui-jian-yun-xing-pin-lu) 把“能启动”升级为“知道为什么能启动”。Sources: [APP/robot.c](APP/robot.c#L58-L118) [APP/robot_task.h](APP/robot_task.h#L91-L199) [APP/robot_def.h](APP/robot_def.h#L20-L39)