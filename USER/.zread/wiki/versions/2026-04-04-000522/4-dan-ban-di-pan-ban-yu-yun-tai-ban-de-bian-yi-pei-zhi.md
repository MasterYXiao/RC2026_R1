这页只解决一个入门阶段最容易卡住的问题：**同一份代码，到底该编译成“单板整车版”、“双板中的底盘板版”，还是“双板中的云台板版”**；以及当你已经启用底盘功能后，**底盘内部又该编译成麦轮、三全向、舵轮还是差速**。在当前仓库里，这两层配置分别由两组宏控制：**板级角色宏**在 `APP/robot_def.h`，**底盘车型宏**在 `APP/chassis/chassis_def.h`。Sources: [robot_def.h](APP/robot_def.h#L20-L46), [chassis_def.h](APP/chassis/chassis_def.h#L28-L76)

对初学者来说，可以把它理解成两道开关：**第一道开关决定“这块板负责哪些应用”**，**第二道开关决定“如果这块板负责底盘，那么底盘按哪种车型编译”**。这页只讲这两道开关本身，不展开到底盘控制链、任务频率、消息通信和机器人参数细化，它们分别属于后续页面。[从 main 到整机初始化的启动链路](6-cong-main-dao-zheng-ji-chu-shi-hua-de-qi-dong-lian-lu)、[FreeRTOS 任务创建与推荐运行频率](7-freertos-ren-wu-chuang-jian-yu-tui-jian-yun-xing-pin-lu)、[机器人参数与结构体配置方法](5-ji-qi-ren-can-shu-yu-jie-gou-ti-pei-zhi-fang-fa)。Sources: [robot.c](APP/robot.c#L58-L118), [robot_task.h](APP/robot_task.h#L62-L89), [application.md](APP/application.md#L9-L23)

## 先建立整体心智模型

当前仓库里，`robot.c` 在编译阶段直接使用 `#if defined(ONE_BOARD) || defined(CHASSIS_BOARD)` 和 `#if defined(ONE_BOARD) || defined(GIMBAL_BOARD)` 进行条件编译：前者决定是否包含并初始化底盘，后者决定是否保留云台相关入口。也就是说，**板型不是运行时选择，而是编译时裁剪**。改了宏以后，必须重新编译。Sources: [robot.c](APP/robot.c#L26-L34), [robot.c](APP/robot.c#L89-L99), [robot.c](APP/robot.c#L121-L135)

```mermaid
flowchart TD
    A[选择板级角色宏<br/>ONE_BOARD / CHASSIS_BOARD / GIMBAL_BOARD]
    B[robot.c 条件编译]
    C[是否编译底盘相关入口]
    D[是否编译云台相关入口]
    E[若启用底盘<br/>再选择 CHASSIS_SELECTED_MODEL]
    F[底盘内部派生轮数/是否带转向/索引等配置]

    A --> B
    B --> C
    B --> D
    C --> E
    E --> F
```

上图可以这样读：**先决定“这块板是谁”**，再决定**“这块板上的底盘长什么样”**。如果你编译的是 `GIMBAL_BOARD`，那底盘入口不会被纳入当前板的编译路径；如果你编译的是 `CHASSIS_BOARD` 或 `ONE_BOARD`，才需要继续关心 `CHASSIS_SELECTED_MODEL`。Sources: [robot.c](APP/robot.c#L26-L34), [robot.c](APP/robot.c#L89-L99), [chassis_def.h](APP/chassis/chassis_def.h#L37-L76)

## 你真正要改的两个文件

从仓库结构看，这一页涉及的关键文件非常集中：`APP/robot_def.h` 负责板型宏，`APP/chassis/chassis_def.h` 负责底盘车型宏，而 `APP/robot.c` 是这些宏实际生效的地方。初学时只要先看懂这三个文件，就足够完成“编译成什么版本”的第一轮配置。Sources: [robot_def.h](APP/robot_def.h#L20-L46), [robot.c](APP/robot.c#L26-L34), [chassis_def.h](APP/chassis/chassis_def.h#L37-L76)

```text
USER/
├── APP/
│   ├── robot_def.h          ← 板级角色宏：ONE_BOARD / CHASSIS_BOARD / GIMBAL_BOARD
│   ├── robot.c              ← 条件编译实际生效处
│   └── chassis/
│       └── chassis_def.h    ← 底盘车型宏：CHASSIS_SELECTED_MODEL
```

上面的结构图说明了配置入口与生效位置的关系：**不是到处改**，而是先改“定义处”，再由 `robot.c` 和底盘模块自动使用这些定义。Sources: [robot_def.h](APP/robot_def.h#L20-L46), [robot.c](APP/robot.c#L58-L99), [chassis_def.h](APP/chassis/chassis_def.h#L37-L76)

## 第一层配置：单板、底盘板、云台板怎么选

`APP/robot_def.h` 里已经给出了板级角色宏，并明确写着“**只能存在一个定义**”。当前文件默认启用的是 `#define ONE_BOARD`，而 `CHASSIS_BOARD`、`GIMBAL_BOARD` 处于注释状态；同时文件底部还有冲突检查，如果你把多个板型同时打开，会直接触发 `#error`。这意味着**三选一**是当前代码的硬约束，不是建议。Sources: [robot_def.h](APP/robot_def.h#L20-L24), [robot_def.h](APP/robot_def.h#L41-L46)

### 三种板型的含义

| 宏名 | 适用场景 | 当前代码中的直接效果 |
|---|---|---|
| `ONE_BOARD` | 单个开发板控制整车 | 同时满足底盘与云台相关条件编译分支 |
| `CHASSIS_BOARD` | 双板方案中的底盘板 | 编译底盘相关入口 |
| `GIMBAL_BOARD` | 双板方案中的云台板 | 编译云台相关入口 |
| 多个同时定义 | 不允许 | 预处理阶段报错 |

这张表不是经验总结，而是直接来自 `robot_def.h` 的定义和冲突检查，以及 `robot.c` 中的条件编译分支。Sources: [robot_def.h](APP/robot_def.h#L20-L24), [robot_def.h](APP/robot_def.h#L41-L46), [robot.c](APP/robot.c#L26-L34), [robot.c](APP/robot.c#L89-L99)

### 为什么说它是“编译配置”，不是“运行配置”

`robot.c` 在文件头部就根据板型宏决定是否 `#include "chassis.h"`，并在 `RobotInit()` 与 `RobotTask()` 中继续用同样的宏包住相关初始化与任务入口。因此，**板型切换会影响源文件中哪些代码被编译进去**，而不是程序启动后再决定。改宏后如果不重新全量编译，旧结果不会自动失效。Sources: [robot.c](APP/robot.c#L26-L34), [robot.c](APP/robot.c#L58-L99), [robot.c](APP/robot.c#L121-L135)

## 第二层配置：底盘车型怎么选

当你的板型是 `ONE_BOARD` 或 `CHASSIS_BOARD` 时，底盘代码会参与编译；此时还需要决定底盘内部采用哪种车型。当前仓库推荐的唯一主入口是 `CHASSIS_SELECTED_MODEL`，默认项目级值在 `APP/chassis/chassis_def.h` 中通过 `CHASSIS_PROJECT_SELECTED_MODEL` 给出，当前默认是 `CHASSIS_MODEL_MECANUM_O`。Sources: [chassis_def.h](APP/chassis/chassis_def.h#L28-L39), [底盘使用与配置.md](APP/chassis/docs/底盘使用与配置.md#L123-L141)

`chassis_def.h` 还做了兼容层处理：如果没有直接定义 `CHASSIS_SELECTED_MODEL`，就会尝试兼容历史宏 `CHASSIS_MODEL`、`SELECTED_CHASSIS`；如果这些都没有，才回退到 `CHASSIS_PROJECT_SELECTED_MODEL`。对新手最重要的结论是：**新代码只改 `CHASSIS_SELECTED_MODEL` 或 `CHASSIS_PROJECT_SELECTED_MODEL`，不要混用多个历史入口**。Sources: [chassis_def.h](APP/chassis/chassis_def.h#L37-L57), [底盘使用与配置.md](APP/chassis/docs/底盘使用与配置.md#L170-L190)

### 当前支持的底盘车型

| 车型宏 | 含义 | 自动派生结果 |
|---|---|---|
| `CHASSIS_MODEL_MECANUM_O` | O 型麦轮 | `CHASSIS_WHEEL_COUNT=4`，`CHASSIS_HAS_STEER=0` |
| `CHASSIS_MODEL_MECANUM_X` | X 型麦轮 | `CHASSIS_WHEEL_COUNT=4`，`CHASSIS_HAS_STEER=0` |
| `CHASSIS_MODEL_OMNI3` | 三全向 | `CHASSIS_WHEEL_COUNT=3`，`CHASSIS_HAS_STEER=0` |
| `CHASSIS_MODEL_SWERVE` | 舵轮 | `CHASSIS_WHEEL_COUNT=4`，`CHASSIS_HAS_STEER=1` |
| `CHASSIS_MODEL_DIFFERENTIAL` | 差速 | `CHASSIS_WHEEL_COUNT=2`，`CHASSIS_HAS_STEER=0` |

这张表直接对应 `chassis_def.h` 的预处理分支。你不需要手工再去改轮数宏，当前实现会根据车型自动派生。Sources: [chassis_def.h](APP/chassis/chassis_def.h#L28-L32), [chassis_def.h](APP/chassis/chassis_def.h#L59-L76)

## 两层配置之间的关系

很多初学者会把“底盘板”和“底盘车型”混成一件事，但在当前代码里它们是两层完全不同的问题。**`CHASSIS_BOARD` 解决的是“这块板负责不负责底盘应用”**；**`CHASSIS_SELECTED_MODEL` 解决的是“如果负责底盘，这个底盘是哪一种运动学模型”**。一个是板级角色，一个是应用内部模型。Sources: [robot_def.h](APP/robot_def.h#L20-L24), [robot.c](APP/robot.c#L26-L34), [chassis_def.h](APP/chassis/chassis_def.h#L37-L76)

| 配置层级 | 代表宏 | 决定什么 | 所在文件 |
|---|---|---|---|
| 板级角色 | `ONE_BOARD` / `CHASSIS_BOARD` / `GIMBAL_BOARD` | 哪些应用会被编译进当前板 | `APP/robot_def.h` |
| 底盘车型 | `CHASSIS_SELECTED_MODEL` | 底盘内部按哪种车型生成配置 | `APP/chassis/chassis_def.h` |

如果你只改了底盘车型，却把板型设成 `GIMBAL_BOARD`，那底盘入口本身就不会被纳入当前板编译路径；相反，如果你启用了 `CHASSIS_BOARD`，却没确认车型，就会使用默认的 `CHASSIS_MODEL_MECANUM_O`。Sources: [robot.c](APP/robot.c#L26-L34), [robot.c](APP/robot.c#L96-L99), [chassis_def.h](APP/chassis/chassis_def.h#L37-L48)

## 最常见的三种配置写法

### 方案一：单板控制整车

如果你现在只是想**最快跑通整车主流程**，当前仓库的默认写法已经是单板模式：`robot_def.h` 中启用 `ONE_BOARD`。这时 `robot.c` 会同时满足底盘和云台的条件编译分支。对于第一次上手，这是最省心的起点。Sources: [robot_def.h](APP/robot_def.h#L20-L24), [robot.c](APP/robot.c#L26-L34), [robot.c](APP/robot.c#L89-L99)

| 修改前 | 修改后 |
|---|---|
| `#define ONE_BOARD` | `#define ONE_BOARD` |
| `// #define CHASSIS_BOARD` | `// #define CHASSIS_BOARD` |
| `// #define GIMBAL_BOARD` | `// #define GIMBAL_BOARD` |

这不是“示例状态”，而是当前仓库中已经存在的默认状态。Sources: [robot_def.h](APP/robot_def.h#L20-L24)

### 方案二：双板中的底盘板

如果你要把系统拆成双板，并且当前这块板负责底盘，那么应当关闭 `ONE_BOARD`，打开 `CHASSIS_BOARD`。这样 `robot.c` 会保留底盘分支，而不走云台分支。Sources: [robot_def.h](APP/robot_def.h#L20-L24), [robot.c](APP/robot.c#L26-L34), [robot.c](APP/robot.c#L89-L99)

| 修改前 | 修改后 |
|---|---|
| `#define ONE_BOARD` | `// #define ONE_BOARD` |
| `// #define CHASSIS_BOARD` | `#define CHASSIS_BOARD` |
| `// #define GIMBAL_BOARD` | `// #define GIMBAL_BOARD` |

双板场景下，`application.md` 还特别提醒：当前板间通信通过 CAN 完成，因此两块板在同一总线上时，需要注意**ID 冲突**和**总线负载**。这属于编译配置后的系统联调注意事项。Sources: [robot_def.h](APP/robot_def.h#L20-L24), [application.md](APP/application.md#L18-L23)

### 方案三：双板中的云台板

如果当前这块板负责云台，那么应当关闭 `ONE_BOARD`，打开 `GIMBAL_BOARD`。这样 `robot.c` 中云台相关条件分支会保留，而底盘分支不会进入当前板的有效编译路径。Sources: [robot_def.h](APP/robot_def.h#L20-L24), [robot.c](APP/robot.c#L26-L34), [robot.c](APP/robot.c#L89-L99)

| 修改前 | 修改后 |
|---|---|
| `#define ONE_BOARD` | `// #define ONE_BOARD` |
| `// #define CHASSIS_BOARD` | `// #define CHASSIS_BOARD` |
| `// #define GIMBAL_BOARD` | `#define GIMBAL_BOARD` |

需要注意的是，当前 `robot.c` 里的云台初始化调用仍然是注释状态，因此这里能确认的是**编译分支设计已经预留**，而不是本页去展开完整云台启动链。Sources: [robot.c](APP/robot.c#L30-L34), [robot.c](APP/robot.c#L89-L94), [robot.c](APP/robot.c#L123-L128)

## 配置步骤：从零开始应该怎么做

下面这张流程图适合第一次配置时照着走。它只覆盖“编译成哪种板、底盘按哪种车型”的最小闭环。Sources: [robot_def.h](APP/robot_def.h#L20-L46), [robot.c](APP/robot.c#L26-L34), [chassis_def.h](APP/chassis/chassis_def.h#L37-L76)

```mermaid
flowchart TD
    A[打开 APP/robot_def.h]
    B{当前板是哪种角色?}
    C[定义 ONE_BOARD]
    D[定义 CHASSIS_BOARD]
    E[定义 GIMBAL_BOARD]
    F[确认只保留一个板型宏]
    G{是否需要编译底盘?}
    H[打开 APP/chassis/chassis_def.h]
    I[设置 CHASSIS_PROJECT_SELECTED_MODEL<br/>或通过编译宏覆盖 CHASSIS_SELECTED_MODEL]
    J[重新完整编译]
    K[检查是否出现板型冲突或车型错误]

    A --> B
    B -->|单板整车| C
    B -->|双板底盘| D
    B -->|双板云台| E
    C --> F
    D --> F
    E --> F
    F --> G
    G -->|是| H
    H --> I
    I --> J
    G -->|否| J
    J --> K
```

### 步骤 1：在 `robot_def.h` 里选板型

第一步只做一件事：在 `APP/robot_def.h` 中，三选一保留 `ONE_BOARD`、`CHASSIS_BOARD`、`GIMBAL_BOARD` 中的一个。文件本身已经带有冲突检查，所以你不用猜是否允许并存，答案就是**不允许**。Sources: [robot_def.h](APP/robot_def.h#L20-L24), [robot_def.h](APP/robot_def.h#L41-L46)

### 步骤 2：如果当前板要跑底盘，再去选车型

只有当你当前板会编译底盘时，才需要打开 `APP/chassis/chassis_def.h`。如果不做额外修改，默认车型会是 `CHASSIS_MODEL_MECANUM_O`；如果你要切成舵轮、差速或其他车型，就改 `CHASSIS_PROJECT_SELECTED_MODEL`，或者由构建系统传入 `CHASSIS_SELECTED_MODEL`。Sources: [chassis_def.h](APP/chassis/chassis_def.h#L37-L48), [底盘使用与配置.md](APP/chassis/docs/底盘使用与配置.md#L131-L141), [底盘使用与配置.md](APP/chassis/docs/底盘使用与配置.md#L162-L190)

### 步骤 3：重新编译，不要只看编辑器提示

由于这里全部是预处理宏控制，真正的结果取决于重新编译后的目标文件，而不是头文件是否“看起来改对了”。尤其是板型切换会改变 `robot.c` 中是否包含底盘头文件、是否执行底盘初始化分支，因此应按“修改宏 → 完整重编译”的方式验证。Sources: [robot.c](APP/robot.c#L26-L34), [robot.c](APP/robot.c#L58-L99)

## 两种底盘车型切换方式

当前仓库同时支持**改头文件默认值**和**通过编译宏覆盖**两种方式。对初学者来说，前者更直观；对维护多车型共用代码的项目来说，后者更适合自动化构建。Sources: [chassis_def.h](APP/chassis/chassis_def.h#L37-L48), [底盘使用与配置.md](APP/chassis/docs/底盘使用与配置.md#L162-L190)

### 方式 A：直接改默认值

如果你只维护一个机器人，最简单的方法就是直接改 `APP/chassis/chassis_def.h` 里的 `CHASSIS_PROJECT_SELECTED_MODEL`。例如，要切成舵轮，就把默认值改为 `CHASSIS_MODEL_SWERVE`。Sources: [chassis_def.h](APP/chassis/chassis_def.h#L37-L39), [底盘使用与配置.md](APP/chassis/docs/底盘使用与配置.md#L162-L168)

| 修改前 | 修改后 |
|---|---|
| `#define CHASSIS_PROJECT_SELECTED_MODEL CHASSIS_MODEL_MECANUM_O` | `#define CHASSIS_PROJECT_SELECTED_MODEL CHASSIS_MODEL_SWERVE` |

这种方式优点是直接、显眼，缺点是同仓库支持多个车型时容易频繁改文件。Sources: [chassis_def.h](APP/chassis/chassis_def.h#L37-L39), [底盘使用与配置.md](APP/chassis/docs/底盘使用与配置.md#L162-L168)

### 方式 B：用编译宏覆盖

如果你希望一份源码给多个底盘共用，文档推荐在构建系统里传入 `-DCHASSIS_SELECTED_MODEL=...`，例如 `CHASSIS_MODEL_SWERVE` 或 `CHASSIS_MODEL_DIFFERENTIAL`。这种方式不会改动源码默认值，更适合多人协作或 CI。Sources: [底盘使用与配置.md](APP/chassis/docs/底盘使用与配置.md#L170-L182), [chassis_def.h](APP/chassis/chassis_def.h#L41-L48)

| 场景 | 推荐写法 |
|---|---|
| 舵轮底盘 | `-DCHASSIS_SELECTED_MODEL=CHASSIS_MODEL_SWERVE` |
| 差速底盘 | `-DCHASSIS_SELECTED_MODEL=CHASSIS_MODEL_DIFFERENTIAL` |

当前文档还明确提醒：**新代码不要再同时混用 `CHASSIS_MODEL`、`SELECTED_CHASSIS`、`CHASSIS_SELECTED_MODEL` 多个入口**。Sources: [底盘使用与配置.md](APP/chassis/docs/底盘使用与配置.md#L184-L190), [chassis_def.h](APP/chassis/chassis_def.h#L41-L57)

## 你改完以后，代码里到底会发生什么

当板型为 `ONE_BOARD` 或 `CHASSIS_BOARD` 时，`robot.c` 在 `RobotInit()` 中会调用 `Chassis()` 完成底盘模块初始化；在 `RobotTask()` 中也保留了底盘任务入口位置。也就是说，**底盘是否被纳入整机启动链，第一关就取决于板型宏**。Sources: [robot.c](APP/robot.c#L96-L99), [robot.c](APP/robot.c#L121-L135)

当底盘被编译进来之后，`chassis_def.h` 会依据 `CHASSIS_SELECTED_MODEL` 自动派生 `CHASSIS_WHEEL_COUNT` 和 `CHASSIS_HAS_STEER`，并进一步影响索引定义、轮向定义、几何参数和后续车型实现文件中的编译路径。例如 4 轮车型与 3 轮、2 轮车型，索引宏就完全不同。Sources: [chassis_def.h](APP/chassis/chassis_def.h#L59-L76), [chassis_def.h](APP/chassis/chassis_def.h#L78-L108)

## 新手最容易犯的 5 个错误

| 现象 | 直接原因 | 应该检查哪里 |
|---|---|---|
| 编译时报板型冲突 | 同时定义了多个板型宏 | `APP/robot_def.h` |
| 明明改了底盘车型，但当前板没跑底盘 | 板型被设成了 `GIMBAL_BOARD` | `APP/robot_def.h` + `APP/robot.c` |
| 车型没改却跑成默认麦轮 | 没有覆盖 `CHASSIS_SELECTED_MODEL`，会回退到项目默认值 | `APP/chassis/chassis_def.h` |
| 同时混用了多个车型入口宏 | 历史兼容宏和新宏一起定义 | `APP/chassis/chassis_def.h` |
| 双板联调后通信异常 | 两板共用 CAN 时出现 ID 冲突或负载问题 | `APP/application.md` |

这些问题都能在当前仓库中找到直接证据，不需要依赖外部约定。Sources: [robot_def.h](APP/robot_def.h#L20-L46), [robot.c](APP/robot.c#L26-L34), [chassis_def.h](APP/chassis/chassis_def.h#L37-L57), [application.md](APP/application.md#L18-L23)

## 推荐的入门选择

如果你现在的目标只是**先把工程编过、跑起、理解结构**，推荐顺序是：先保持 `ONE_BOARD` 默认配置不动，再确认底盘车型是否与手上机器人一致；如果还不确定车型，先接受当前默认的 `CHASSIS_MODEL_MECANUM_O`，等你进入底盘专题页面后再做细化。这样最符合当前仓库已经给出的默认路径。Sources: [robot_def.h](APP/robot_def.h#L20-L24), [chassis_def.h](APP/chassis/chassis_def.h#L37-L39), [底盘使用与配置.md](APP/chassis/docs/底盘使用与配置.md#L123-L141)

## 下一步读什么

完成这一页后，建议按下面顺序继续读，这样学习成本最低：先看 [机器人参数与结构体配置方法](5-ji-qi-ren-can-shu-yu-jie-gou-ti-pei-zhi-fang-fa)，把和机器人实体有关的参数改对；再看 [从 main 到整机初始化的启动链路](6-cong-main-dao-zheng-ji-chu-shi-hua-de-qi-dong-lian-lu)，理解这些宏如何进入初始化过程；如果你关心底盘后续如何真正运行，再进入 [底盘子系统的最小运行示例](9-di-pan-zi-xi-tong-de-zui-xiao-yun-xing-shi-li)。Sources: [robot_def.h](APP/robot_def.h#L25-L40), [robot.c](APP/robot.c#L58-L118), [底盘使用与配置.md](APP/chassis/docs/底盘使用与配置.md#L76-L97)