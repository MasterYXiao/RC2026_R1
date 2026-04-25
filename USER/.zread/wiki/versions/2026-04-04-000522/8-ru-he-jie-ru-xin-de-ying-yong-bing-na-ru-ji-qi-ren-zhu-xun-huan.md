本页只回答一个问题：**在当前仓库里，新增一个 APP 层应用后，应该改哪些接入点，才能让它完成初始化、进入周期执行，并与现有机器人主循环保持一致。**从已存在代码看，接入路径并不是“随便新建一个 `.c` 文件”这么简单，而是要同时经过 **编译配置入口、整机初始化入口、任务调度入口，以及应用间通信入口** 四个位置；其中 `robot.c` 负责整机初始化与核心轮询入口，`robot_task.h` 负责 FreeRTOS 任务创建，应用之间的协作规范则由 APP 层文档明确要求采用 `message_center` 的发布订阅机制。Sources: [robot.c](APP/robot.c#L1-L136) [robot_task.h](APP/robot_task.h#L1-L273) [APP层应用编写指引.md](APP/APP层应用编写指引.md#L5-L15) [application.md](APP/application.md#L25-L59)

## 先建立正确心智模型：新应用接入的四个落点

从第一性原理看，一个“被纳入机器人主循环”的应用，至少要满足四件事：**能被编译进当前板型、能在系统启动时初始化、能被周期调度、能与其他应用交换数据**。在本仓库里，这四件事分别对应 `robot_def.h` 的板型宏、`RobotInit()` 的初始化阶段、`RobotTask()` 或 `OSTaskInit()` 的运行阶段，以及 `message_center` 的发布/订阅接口。也就是说，新增应用不是单点修改，而是一条完整接入链。Sources: [robot_def.h](APP/robot_def.h#L20-L46) [robot.c](APP/robot.c#L58-L119) [robot.c](APP/robot.c#L121-L135) [robot_task.h](APP/robot_task.h#L219-L273) [message_center.h](Modules/message_center/message_center.h#L50-L84)

```mermaid
flowchart TD
    A[新增一个 APP 应用] --> B[确认板型宏是否允许编译进入]
    B --> C[在 RobotInit 中加入初始化调用]
    C --> D{运行方式选择}
    D -->|轻量轮询| E[在 RobotTask 中调用应用任务]
    D -->|独立实时需求| F[在 OSTaskInit 中创建专属 FreeRTOS 任务]
    E --> G[通过 message_center 与其他应用交换消息]
    F --> G
```
Sources: [robot_def.h](APP/robot_def.h#L20-L46) [robot.c](APP/robot.c#L58-L119) [robot.c](APP/robot.c#L121-L135) [robot_task.h](APP/robot_task.h#L147-L273) [message_center.h](Modules/message_center/message_center.h#L57-L84)

## 当前仓库里可直接复用的接入骨架

当前 APP 层已经给出了明确骨架：`RobotInit()` 先做板级初始化、LED、IMU、信号量、故障模块，再按板型条件进入具体应用初始化，随后统一执行 `OSTaskInit()` 创建持续运行的任务，最后初始化 `RobotInterface`；而 `RobotTask()` 作为机器人核心控制轮询入口，预留了 CMD/云台/射击/底盘等应用的调用槽位。虽然其中部分槽位目前被注释掉，但这些注释本身就是仓库已经保留好的**标准扩展点**。Sources: [robot.c](APP/robot.c#L58-L119) [robot.c](APP/robot.c#L121-L135)

当前已经真实接入主循环的例子是底盘：`RobotInit()` 在底盘板或单板模式下直接调用 `Chassis()`，而 `OSTaskInit()` 又额外创建了 `chassisodomtask` 和 `chassistask` 两个独立任务，其中 `ChassisTask` 以 5ms 周期持续调用 `Chassis()`。这说明仓库当前同时存在两种纳入主循环的方式：**一类是挂在 `RobotTask()` 的统一轮询型应用，另一类是像底盘这样因实时性要求而采用独立任务型接入**。Sources: [robot.c](APP/robot.c#L96-L103) [robot_task.h](APP/robot_task.h#L62-L88) [robot_task.h](APP/robot_task.h#L219-L267)

## 项目中的相关入口位置

下面这几个文件，是新增应用时最需要同时打开查看的地方。它们分别决定“编不编进来、何时初始化、在哪个循环跑、怎么通信”。Sources: [robot_def.h](APP/robot_def.h#L20-L46) [robot.c](APP/robot.c#L58-L135) [robot_task.h](APP/robot_task.h#L147-L273) [message_center.h](Modules/message_center/message_center.h#L57-L84)

```text
APP/
├── robot_def.h         # 板型宏、跨应用共享结构体
├── robot.c             # RobotInit / RobotTask 主入口
├── robot_task.h        # OSTaskInit 与各 FreeRTOS 任务体
├── application.md      # application 层总说明
├── APP层应用编写指引.md # APP 层设计约束
└── <your_app>/         # 你的新应用源码目录（建议）
Modules/
└── message_center/
    ├── message_center.h
    └── message_center.c
```
Sources: [robot_def.h](APP/robot_def.h#L1-L46) [robot.c](APP/robot.c#L1-L136) [robot_task.h](APP/robot_task.h#L1-L273) [application.md](APP/application.md#L9-L59) [APP层应用编写指引.md](APP/APP层应用编写指引.md#L5-L15) [message_center.h](Modules/message_center/message_center.h#L1-L85)

## 接入步骤 1：先决定你的应用属于哪种调度模式

在当前仓库里，新增应用首先要做的不是写控制逻辑，而是判断它属于哪种调度模式。若你的应用只是跟随机器人核心循环做中低频处理，仓库为它预留的是 `RobotTask()` 中的统一轮询槽位；若你的应用像底盘那样存在清晰的固定频率需求，则应像 `chassistask`、`chassisodomtask` 一样，在 `OSTaskInit()` 中创建专属线程。这个判断直接决定你后面改 `robot.c` 还是 `robot_task.h`。Sources: [robot.c](APP/robot.c#L121-L135) [robot_task.h](APP/robot_task.h#L62-L88) [robot_task.h](APP/robot_task.h#L147-L273)

| 调度方式 | 接入位置 | 当前仓库证据 | 适用场景 |
|---|---|---|---|
| 核心轮询型 | `RobotTask()` | CMD/云台/射击的调用槽位已经保留在 `RobotTask()` 中 | 逻辑较轻、可接受随 robot core 频率运行 |
| 独立任务型 | `OSTaskInit()` + 专用任务函数 | 底盘已创建 `chassistask`、`chassisodomtask` | 有固定周期、实时性更强 |
| 通信驱动型 | 专门通信任务 | `robotCommTask` 独立运行并调用 `RobotInterfaceProcess()` | 收发驱动明显独立于控制闭环 |

Sources: [robot.c](APP/robot.c#L121-L135) [robot_task.h](APP/robot_task.h#L171-L216) [robot_task.h](APP/robot_task.h#L219-L267)

## 接入步骤 2：在 `robot_def.h` 处理板型与共享数据边界

如果你的应用只应该在某一类板上生效，就必须服从 `robot_def.h` 中的板型宏约束。仓库目前只允许 `ONE_BOARD`、`CHASSIS_BOARD`、`GIMBAL_BOARD` 三者之一成立，并通过条件编译决定哪些应用参与编译；因此新应用的头文件包含、初始化调用、任务调用，也应复用同样的条件编译策略。Sources: [robot_def.h](APP/robot_def.h#L20-L46) [robot.c](APP/robot.c#L26-L34) [robot.c](APP/robot.c#L89-L99) [robot.c](APP/robot.c#L123-L132)

如果你的新应用需要与其他应用共享控制量或反馈量，当前规范要求把 APP 层共用状态变量和通信结构体定义在 `robot_def.h`，并对会参与通信的结构体使用 `#pragma pack(1)` 包裹；文档还明确要求**不要用全局变量直接耦合应用**，而是通过消息中心传递。这里的重点不是“所有数据都必须放一个文件”，而是**跨应用共享的数据格式要有统一定义边界**。Sources: [APP层应用编写指引.md](APP/APP层应用编写指引.md#L17-L35) [robot_def.h](APP/robot_def.h#L48-L235)

## 接入步骤 3：在 `RobotInit()` 增加一次性初始化调用

`RobotInit()` 是整机初始化唯一公开入口，`robot.h` 也明确说明它应在开启 RTOS 之前调用。因此，一个新增应用若需要注册消息主题、初始化模块实例、绑定电机或传感器，就应该在这里加入一次性初始化调用，而不是散落到任意任务首次运行时再偷偷初始化。当前仓库中，底盘就是在 `RobotInit()` 阶段完成接入的。Sources: [robot.h](APP/robot.h#L6-L16) [robot.c](APP/robot.c#L58-L119)

下面的对比表只展示**当前仓库已有扩展点**与**新增应用时应落位的位置**。右列是接入模板，不代表仓库现状，而是基于现有入口的最小改动方式。Sources: [robot.c](APP/robot.c#L89-L99)

| 位置 | 当前代码片段 | 新应用接入模板 |
|---|---|---|
| `robot.c` 初始化区 | `#if defined(ONE_BOARD) || defined(CHASSIS_BOARD)` 下调用 `Chassis();` | 在对应板型分支里增加 `NewAppInit();` |
| `robot.c` 头文件区 | 已按板型条件包含 `chassis.h` | 增加你的应用头文件，并保持相同条件编译策略 |

Sources: [robot.c](APP/robot.c#L26-L34) [robot.c](APP/robot.c#L89-L99)

一个更贴近当前代码结构的流程如下：先完成 `BSPInit()`、LED、IMU、信号量、故障检测等公共基础设施，再初始化你的应用，最后统一调用 `OSTaskInit()` 创建持续任务。也就是说，**你的应用初始化应处在“公共基础设施已就绪、任务尚未启动”这个时间窗中**。Sources: [robot.c](APP/robot.c#L73-L105)

```mermaid
flowchart TD
    A[main 调用 RobotInit] --> B[BSPInit]
    B --> C[LED / IMU / Semaphore / DebugFault]
    C --> D[NewAppInit 放在这里]
    D --> E[OSTaskInit 创建持续任务]
    E --> F[RobotInterfaceInit]
    F --> G[开启中断并进入正常调度]
```
Sources: [robot.c](APP/robot.c#L58-L119)

## 接入步骤 4A：如果是轻量应用，就挂进 `RobotTask()`

`RobotTask()` 在当前仓库里承担“机器人核心控制逻辑的统一轮询入口”，`StartROBOTTASK` 会周期性调用它，并在执行前后做心跳与耗时监测。对一个新增的轻量应用来说，最直接的接入方式，就是像代码中预留的 `RobotCMDTask()`、`GimbalTask()`、`ShootTask()` 槽位那样，把你的 `NewAppTask()` 放进 `RobotTask()`。Sources: [robot.c](APP/robot.c#L121-L135) [robot_task.h](APP/robot_task.h#L147-L169)

| 接入点 | 当前仓库状态 | 新应用应做什么 |
|---|---|---|
| `StartROBOTTASK` | 每轮调用一次 `RobotTask()`，周期约 5ms | 无需改调度器主体 |
| `RobotTask()` | 保留了应用级调用槽位 | 在合适板型分支里插入 `NewAppTask()` |

Sources: [robot.c](APP/robot.c#L121-L135) [robot_task.h](APP/robot_task.h#L147-L169)

这种方式的优点是修改集中、接入成本低；它的前提是你的应用能接受与 robot core 相同的调度频率，并且不会显著拖慢 `RobotTask()` 的总耗时。仓库当前对 robot core 任务已经做了超时检测：当一轮执行超过 5ms 就会记录错误日志，所以这是一条可以直接观测的约束。Sources: [robot_task.h](APP/robot_task.h#L150-L167)

## 接入步骤 4B：如果有明确周期需求，就在 `OSTaskInit()` 创建独立任务

若你的应用需要固定频率、独立堆栈、独立优先级，那么当前仓库给出的标准做法是：仿照 `ChassisTask`、`StartRobotCommTask` 或 `StartDAEMONTASK`，单独定义一个任务函数，并在 `OSTaskInit()` 中用 `osThreadNew()` 创建它。底盘与通信都已经按这种方式接入，所以这是仓库里**已经被真实使用**的扩展模式。Sources: [robot_task.h](APP/robot_task.h#L74-L88) [robot_task.h](APP/robot_task.h#L113-L145) [robot_task.h](APP/robot_task.h#L171-L216) [robot_task.h](APP/robot_task.h#L219-L267)

下面这个“前后对比”描述的是 `OSTaskInit()` 的扩展方式。右列同样是模板，不是现有文件内容。Sources: [robot_task.h](APP/robot_task.h#L219-L267)

| 位置 | 当前代码 | 新应用接入模板 |
|---|---|---|
| 任务定义区 | 已有 `StartMOTORTASK`、`StartDAEMONTASK`、`StartROBOTTASK`、`StartRobotCommTask`、`ChassisTask` | 新增 `StartNewAppTask(void* argument)` |
| 任务创建区 | `osThreadNew(...);` 创建多个任务并保存句柄 | 在 `OSTaskInit()` 中增加 `newAppTaskHandle = osThreadNew(...);` |

Sources: [robot_task.h](APP/robot_task.h#L32-L47) [robot_task.h](APP/robot_task.h#L62-L88) [robot_task.h](APP/robot_task.h#L219-L267)

```mermaid
flowchart TD
    A[决定使用独立任务] --> B[编写 StartNewAppTask]
    B --> C[在任务体内循环调用 NewAppTask]
    C --> D[使用 osDelay 或 vTaskDelayUntil 固定周期]
    D --> E[在 OSTaskInit 中 osThreadNew 创建任务]
    E --> F[记录句柄并检查是否创建成功]
```
Sources: [robot_task.h](APP/robot_task.h#L74-L88) [robot_task.h](APP/robot_task.h#L92-L111) [robot_task.h](APP/robot_task.h#L219-L267)

## 接入步骤 5：应用之间不要互相包含，而要走 `message_center`

APP 层文档写得非常明确：**应用之间不应该有任何包含关系，它们必须是平行工作的。**当前框架要求不同应用通过 `message_center` 进行发布/订阅，而不是直接依赖彼此头文件、互调内部函数，或使用裸全局变量传值。因此，新增应用一旦要接入机器人主循环，也要同时决定它**发布什么话题、订阅什么话题**。Sources: [APP层应用编写指引.md](APP/APP层应用编写指引.md#L5-L15) [application.md](APP/application.md#L27-L33)

`message_center` 的接口非常直接：发布者通过 `PubRegister()` 注册话题，订阅者通过 `SubRegister()` 订阅话题，运行时用 `PubPushMessage()` 投递消息、`SubGetMessage()` 取消息。实现上每个话题维护发布者与订阅者链表，消息推送时复制到订阅者队列，因此新应用接入主循环时，**至少应该在初始化阶段完成主题注册，在任务阶段完成收发消息**。Sources: [message_center.h](Modules/message_center/message_center.h#L50-L84) [message_center.c](Modules/message_center/message_center.c#L32-L80) [message_center.c](Modules/message_center/message_center.c#L83-L117)

| 动作 | API | 何时做 |
|---|---|---|
| 注册发布话题 | `PubRegister` | 应用初始化阶段 |
| 注册订阅话题 | `SubRegister` | 应用初始化阶段 |
| 发布本应用输出 | `PubPushMessage` | 应用周期任务中 |
| 获取他人输出 | `SubGetMessage` | 应用周期任务中 |

Sources: [message_center.h](Modules/message_center/message_center.h#L57-L84) [message_center.c](Modules/message_center/message_center.c#L32-L117)

## 一个可执行的最小接入清单

如果你只想快速核对“还有哪一步没做”，可以直接按下面的顺序检查。这个顺序与仓库当前代码入口完全一致，能覆盖一个新应用进入主循环所需的最小改动面。Sources: [robot_def.h](APP/robot_def.h#L20-L46) [robot.c](APP/robot.c#L58-L135) [robot_task.h](APP/robot_task.h#L147-L273) [message_center.h](Modules/message_center/message_center.h#L57-L84)

1. 为新应用准备头文件与源文件，并确定它属于哪个板型宏分支。Sources: [robot_def.h](APP/robot_def.h#L20-L46)  
2. 若有跨应用共享的数据结构，在 `robot_def.h` 统一定义，通信结构体按要求使用 `#pragma pack(1)`。Sources: [APP层应用编写指引.md](APP/APP层应用编写指引.md#L17-L35) [robot_def.h](APP/robot_def.h#L48-L235)  
3. 在应用初始化函数中完成 `message_center` 的 `PubRegister` / `SubRegister`。Sources: [message_center.h](Modules/message_center/message_center.h#L57-L84) [message_center.c](Modules/message_center/message_center.c#L32-L80)  
4. 在 `RobotInit()` 中加入你的 `NewAppInit()`。Sources: [robot.c](APP/robot.c#L58-L119)  
5. 根据实时性选择：要么在 `RobotTask()` 中加入 `NewAppTask()`，要么在 `OSTaskInit()` 中创建独立线程。Sources: [robot.c](APP/robot.c#L121-L135) [robot_task.h](APP/robot_task.h#L147-L273)  
6. 若创建独立线程，补充句柄、优先级、栈大小与创建失败检查。Sources: [robot_task.h](APP/robot_task.h#L219-L267)  

## 常见接入问题排查

新增应用接入失败时，问题通常不会出在业务逻辑本身，而是出在“没挂进调度链”或者“挂进去了但通信没注册”。下面的排查表只列当前仓库已有机制能够验证的故障点。Sources: [robot.c](APP/robot.c#L58-L135) [robot_task.h](APP/robot_task.h#L147-L273) [message_center.c](Modules/message_center/message_center.c#L12-L29)

| 现象 | 优先检查点 | 依据 |
|---|---|---|
| 应用函数从未执行 | 是否在 `RobotTask()` 或 `OSTaskInit()` 中真正挂入 | 主循环入口只会调用这两条已接入路径 |
| 只初始化一次后再无动作 | 是否只写了 `NewAppInit()`，没写周期任务接入 | `RobotInit()` 只跑一次 |
| 编译后目标板没有该应用 | 条件编译宏是否落在正确板型分支 | `ONE_BOARD/CHASSIS_BOARD/GIMBAL_BOARD` 互斥 |
| 能运行但收不到其他应用数据 | 是否完成 `SubRegister()`，且话题名与长度一致 | `message_center` 会检查名称和长度一致性 |
| 发布后对方仍无数据 | 是否调用了 `PubPushMessage()`，订阅侧是否调用 `SubGetMessage()` | 消息中心不会自动消费队列 |
| 一接入就卡死 | 话题长度不一致或名称超长 | `message_center` 在这两种情况下会进入死循环错误路径 |

Sources: [robot_def.h](APP/robot_def.h#L20-L46) [robot.c](APP/robot.c#L58-L135) [message_center.c](Modules/message_center/message_center.c#L12-L29) [message_center.c](Modules/message_center/message_center.c#L83-L117)

## 推荐的阅读延伸

读完本页后，如果你下一步想把“接入”做完整，最自然的继续顺序是：先看 [FreeRTOS 任务创建与推荐运行频率](7-freertos-ren-wu-chuang-jian-yu-tui-jian-yun-xing-pin-lu) 理解任务频率与调度位置，再看 [系统设计哲学：并行应用 + 发布订阅解耦](12-xi-tong-she-ji-zhe-xue-bing-xing-ying-yong-fa-bu-ding-yue-jie-ou) 理解为什么新增应用必须保持并列关系，最后在需要定义共享数据或新增主题时继续看 [跨应用共享数据的定义规范与打包约束](17-kua-ying-yong-gong-xiang-shu-ju-de-ding-yi-gui-fan-yu-da-bao-yue-shu) 与 [新增应用、主题或传输通道的扩展步骤](30-xin-zeng-ying-yong-zhu-ti-huo-chuan-shu-tong-dao-de-kuo-zhan-bu-zou)。Sources: [application.md](APP/application.md#L9-L18) [APP层应用编写指引.md](APP/APP层应用编写指引.md#L5-L15) [APP层应用编写指引.md](APP/APP层应用编写指引.md#L17-L35)