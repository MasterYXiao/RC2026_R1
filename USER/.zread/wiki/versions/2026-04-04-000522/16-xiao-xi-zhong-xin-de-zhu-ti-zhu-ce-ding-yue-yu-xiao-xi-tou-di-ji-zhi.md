本页只解释 `Modules/message_center` 这一套**伪发布-订阅机制**本身：它如何登记主题、如何把订阅者挂到主题上，以及发布消息后如何被逐个投递到订阅者队列。其定位不是通用消息总线，而是为 APP 层“并行应用之间通信隔离”服务的轻量中转层；这也是为什么上层文档反复强调应用之间不要直接包含彼此，而应通过 `message_center` 交换消息。Sources: [message_center.h](Modules/message_center/message_center.h#L1-L85), [application.md](APP/application.md#L25-L33), [APP层应用编写指引.md](APP/APP层应用编写指引.md#L5-L15)

## 先从第一性原理看：它解决的不是“消息系统通用性”，而是“应用解耦”

从实现与上层说明一起看，`message_center` 的核心目标非常明确：让 APP 层的多个应用保持**平行关系**，不用互相 `#include`，也不用共享全局变量，而是围绕“话题名 + 数据长度”这一最小接口交换数据。代码注释直接把它定义为“fake pubsub”，说明它追求的是足够简单、足够可控，而不是完整消息中间件语义。Sources: [message_center.h](Modules/message_center/message_center.h#L1-L19), [APP层应用编写指引.md](APP/APP层应用编写指引.md#L5-L15), [application.md](APP/application.md#L29-L33)

为了理解后续实现，先抓住三个基本对象：**主题由发布者结点表示**，**每个主题下面串接多个订阅者结点**，**每个订阅者自己持有一个小型 FIFO 队列**。因此它的结构不是“中心缓存一份消息给所有人读”，而是“发布时把数据复制到每个订阅者自己的队列里”。这决定了它的投递语义是**按订阅者复制**，而不是共享引用。Sources: [message_center.h](Modules/message_center/message_center.h#L21-L48), [message_center.c](Modules/message_center/message_center.c#L96-L115)

## 总体结构：一个主题链表，主题下再挂订阅者链表

`message_center.c` 中存在一个静态的 `message_center` 结点，注释明确说明它是 **fake head node / dumb head**，也就是哑元头结点。这样做的直接效果是：主题链表的插入与遍历都不需要专门处理“链表头为空”的特殊分支，注册逻辑统一从这个假头结点开始扫描。Sources: [message_center.c](Modules/message_center/message_center.c#L6-L10), [message_center.c](Modules/message_center/message_center.c#L32-L45)

下面这张图对应当前实现的真实结构。要点是：**主题是单链表**，**同一主题下的订阅者也是单链表**，而每个订阅者内部又有一个固定长度的环形队列。Sources: [message_center.h](Modules/message_center/message_center.h#L21-L48), [message_center.c](Modules/message_center/message_center.c#L55-L80)

```mermaid
graph TD
    MC["message_center<br/>fake head node"] --> P1["Publisher(topic A)"]
    P1 --> P2["Publisher(topic B)"]

    P1 --> S1["Subscriber A1"]
    S1 --> S2["Subscriber A2"]
    S2 --> S3["Subscriber A3"]

    S1 --> Q1["queue[QUEUE_SIZE]"]
    S2 --> Q2["queue[QUEUE_SIZE]"]
    S3 --> Q3["queue[QUEUE_SIZE]"]
```

从数据定义看，`Publisher_t` 保存 `topic_name`、`data_len`、首个订阅者指针 `first_subs`、下一个主题结点 `next_topic_node`，以及 `pub_registered_flag`；`Subscriber_t` 保存队列数组 `queue`、数据长度 `data_len`、环形队列头尾索引 `front_idx/back_idx`、当前队列长度 `temp_size`，以及指向下一个订阅者的 `next_subs_queue`。这意味着主题管理与消息缓存职责是分离的：主题对象负责“找到谁”，订阅者对象负责“存什么”。Sources: [message_center.h](Modules/message_center/message_center.h#L21-L48)

## 主题注册：`PubRegister` 的真实行为

`PubRegister(char *name, uint8_t data_len)` 的行为可以概括为两步：先检查主题名长度，再遍历主题链表查重；如果发现已有同名主题，就校验长度是否一致并直接返回已有结点；如果没有找到，就在链表尾部 `malloc` 一个新的 `Publisher_t` 结点并初始化。这里的“主题”与“发布者实例”在当前实现里是同一个结构体对象。Sources: [message_center.c](Modules/message_center/message_center.c#L12-L20), [message_center.c](Modules/message_center/message_center.c#L32-L53)

这里有一个很关键的约束：**同名主题必须使用相同的数据长度**。这一点由 `CheckLen` 保证；如果长度不一致，代码会记录错误日志并直接进入死循环。因此在这个系统里，主题的身份不是只有名字，实际上是“**名字 + 固定消息长度**”共同定义的。Sources: [message_center.c](Modules/message_center/message_center.c#L22-L30), [message_center.c](Modules/message_center/message_center.c#L39-L43)

此外，主题名长度也被严格限制在 `MAX_TOPIC_NAME_LEN` 之内，头文件将其定义为 32。`CheckName` 使用 `strnlen(name, MAX_TOPIC_NAME_LEN + 1)` 检查；若超过限制，同样记录错误并进入死循环。也就是说，当前机制把“非法主题定义”视为**初始化阶段不可恢复错误**，而不是运行时可忽略异常。Sources: [message_center.h](Modules/message_center/message_center.h#L17-L20), [message_center.c](Modules/message_center/message_center.c#L12-L20)

## 订阅注册：`SubRegister` 如何把订阅者挂到主题下

`SubRegister(char *name, uint8_t data_len)` 并不独立创建主题，而是**先调用 `PubRegister`**。这意味着只要有人订阅某个主题，这个主题就会被查找或自动创建出来；换句话说，订阅操作天然具备“确保主题存在”的效果。Sources: [message_center.c](Modules/message_center/message_center.c#L55-L57)

随后，函数为订阅者 `malloc` 一个 `Subscriber_t` 结构体，并用 `memset` 清零；然后为其内部 `queue[QUEUE_SIZE]` 中的每个槽位再分别 `malloc(data_len)` 一块存储空间。代码注释明确指出，队列里保存的实际是**数据指针**，这样才能兼容不同主题拥有不同消息长度。Sources: [message_center.c](Modules/message_center/message_center.c#L58-L67)

当主题下还没有任何订阅者时，新订阅者会直接写入 `pub->first_subs`；如果已经存在订阅者，则从 `first_subs` 开始沿 `next_subs_queue` 遍历到链表末尾，再把新结点挂上去。因此，同一主题的订阅关系在实现上就是一个**按注册顺序追加的单链表**。Sources: [message_center.c](Modules/message_center/message_center.c#L67-L80)

## 消息投递：不是广播引用，而是逐订阅者复制

`PubPushMessage(Publisher_t *pub, void *data_ptr)` 的执行入口非常直接：从 `pub->first_subs` 开始，用一个迭代指针依次访问所有订阅了该主题的订阅者。只要主题下挂了多少个订阅者，发布函数就会对它们执行多少次复制。Sources: [message_center.c](Modules/message_center/message_center.c#L96-L115)

如果某个订阅者的队列已满，即 `temp_size == QUEUE_SIZE`，实现会先把 `front_idx` 前移一格，再将 `temp_size` 减一，相当于**丢弃最老消息**；随后再把新数据复制到 `back_idx` 指向的位置，并推进 `back_idx` 与 `temp_size`。因此当前投递策略不是“阻塞等待消费者取走旧消息”，也不是“拒绝新消息”，而是**覆盖式保留最新消息**。Sources: [message_center.c](Modules/message_center/message_center.c#L101-L112)

由于头文件把 `QUEUE_SIZE` 定义为 1，这个“覆盖最老消息”的策略在当前仓库里会退化成更强的语义：**每个订阅者对每个主题最多只保留一份最新消息**。发布者连续多次推送而订阅者没有及时读取时，中间值不会排队保留，只会留下最后一次写入的数据。Sources: [message_center.h](Modules/message_center/message_center.h#L17-L20), [message_center.c](Modules/message_center/message_center.c#L101-L112)

下面这张流程图对应当前代码中的实际投递路径。Sources: [message_center.c](Modules/message_center/message_center.c#L96-L115)

```mermaid
flowchart TD
    A["PubPushMessage(pub, data_ptr)"] --> B["iter = pub->first_subs"]
    B --> C{"iter 是否为空"}
    C -- 是 --> H["结束并返回 1"]
    C -- 否 --> D{"iter->temp_size == QUEUE_SIZE"}
    D -- 是 --> E["front_idx 前移<br/>temp_size--"]
    D -- 否 --> F["直接写入"]
    E --> F
    F --> G["memcpy 到 queue[back_idx]<br/>back_idx 前移<br/>temp_size++"]
    G --> I["iter = iter->next_subs_queue"]
    I --> C
```

## 消息读取：`SubGetMessage` 的消费语义

订阅者读取消息使用 `SubGetMessage(Subscriber_t *sub, void *data_ptr)`。如果 `temp_size == 0`，函数立即返回 0，表示当前没有新消息；否则就从 `queue[front_idx]` 把一份 `sub->data_len` 字节的数据复制到调用者提供的缓冲区，然后把队列头前移并将 `temp_size--`，最后返回 1。也就是说，读取接口提供的是一种非常明确的“**有/无新消息**”二值结果，而不是阻塞等待。Sources: [message_center.h](Modules/message_center/message_center.h#L67-L83), [message_center.c](Modules/message_center/message_center.c#L83-L94)

从接口形态上看，消息中心并不管理用户态变量本身；它只负责把发布数据复制进订阅者队列，再在读取时复制出来。调用者必须自己持有一个目标结构体缓冲区，并确保其长度与注册时的 `data_len` 一致，因为这个一致性契约只在注册阶段用 `CheckLen` 对“同名主题”做了验证。Sources: [message_center.h](Modules/message_center/message_center.h#L51-L83), [message_center.c](Modules/message_center/message_center.c#L22-L30), [message_center.c](Modules/message_center/message_center.c#L84-L94)

## API 语义汇总

下表把 4 个公开 API 的职责压缩成可核对的接口视图。Sources: [message_center.h](Modules/message_center/message_center.h#L50-L83), [message_center.c](Modules/message_center/message_center.c#L32-L117)

| API | 输入 | 返回 | 核心作用 | 关键语义 |
|---|---|---|---|---|
| `PubRegister` | 主题名、数据长度 | `Publisher_t*` | 查找或创建主题结点 | 同名主题长度必须一致 |
| `SubRegister` | 主题名、数据长度 | `Subscriber_t*` | 创建订阅者并挂到主题下 | 内部会先确保主题存在 |
| `PubPushMessage` | 发布者指针、数据指针 | `uint8_t` | 向该主题所有订阅者推送消息 | 逐订阅者复制，满队列时丢最老 |
| `SubGetMessage` | 订阅者指针、输出缓冲区 | `uint8_t` | 从订阅者队列取一条消息 | 0=无消息，1=取到消息 |

进一步看，这 4 个接口构成了一套非常收敛的使用闭环：先注册主题，再注册订阅者，发布时按主题查订阅链，读取时按订阅者各自消费。这种 API 设计没有提供取消订阅、释放资源、主题删除、消息过滤等能力，因此它呈现的是一种**面向静态系统拓扑**的简化方案，非常契合嵌入式应用初始化后长期运行的场景。Sources: [message_center.h](Modules/message_center/message_center.h#L50-L83), [message_center.c](Modules/message_center/message_center.c#L32-L117)

## 当前实现的可验证约束与边界

从头文件常量与实现逻辑可直接确认，当前消息中心有四个很强的边界条件：主题名最大 32 字符；全局最多支持 12 个主题的设计意图由 `MAX_TOPIC_COUNT` 表达；每个订阅者队列长度当前固定为 1；消息类型长度以 `uint8_t` 保存，因此单条消息长度以 255 字节范围表达。需要注意的是，`MAX_TOPIC_COUNT` 目前只在头文件中定义，现有 `.c` 实现中没有看到对应的计数与限制逻辑。Sources: [message_center.h](Modules/message_center/message_center.h#L17-L20), [message_center.h](Modules/message_center/message_center.h#L21-L48), [message_center.c](Modules/message_center/message_center.c#L32-L117)

错误处理策略也很“硬”：主题名过长或同名主题长度不一致时，都会先记录 `LOGERROR`，随后进入 `while (1)`。这说明该模块把这两类错误当作**配置/编程错误**，默认应在开发阶段被发现，而不是在运行时继续容错。Sources: [message_center.c](Modules/message_center/message_center.c#L12-L30)

另一个同样重要、且可从代码直接验证的事实是：本模块内部使用了 `malloc` 为主题结点、订阅者结点和订阅者队列槽位分配内存，但公开接口里没有对应的注销或释放函数。因此它的资源生命周期事实上与系统初始化后长期运行的模式绑定：注册发生后，这些对象会持续存在。Sources: [message_center.c](Modules/message_center/message_center.c#L47-L52), [message_center.c](Modules/message_center/message_center.c#L58-L67), [message_center.h](Modules/message_center/message_center.h#L50-L83)

## 把注册、订阅、投递连起来看

如果把三段逻辑串起来，完整机制就是：**主题以发布者结点形式注册到全局主题链表**，**订阅者通过订阅接口被追加到该主题的订阅者链表**，**发布时把消息复制到每个订阅者自己的环形队列里**，**消费时由订阅者主动轮询取走**。这也是一个典型的“注册期建拓扑、运行期做复制”的设计。Sources: [message_center.c](Modules/message_center/message_center.c#L32-L80), [message_center.c](Modules/message_center/message_center.c#L83-L117)

下面这张关系图把这套机制压缩成一个运行期视图。Sources: [message_center.h](Modules/message_center/message_center.h#L21-L48), [message_center.c](Modules/message_center/message_center.c#L32-L117)

```mermaid
sequenceDiagram
    participant AppPub as 发布应用
    participant MC as message_center
    participant Topic as Publisher_t(主题)
    participant Sub1 as Subscriber_t #1
    participant Sub2 as Subscriber_t #2

    AppPub->>MC: PubRegister(name, len)
    MC->>Topic: 查找或创建主题

    Sub1->>MC: SubRegister(name, len)
    MC->>Topic: 挂接到 first_subs 链表

    Sub2->>MC: SubRegister(name, len)
    MC->>Topic: 追加到 next_subs_queue 链表

    AppPub->>Topic: PubPushMessage(data)
    Topic->>Sub1: memcpy 到 Sub1.queue
    Topic->>Sub2: memcpy 到 Sub2.queue

    Sub1->>Sub1: SubGetMessage()
    Sub2->>Sub2: SubGetMessage()
```

## 对上层开发者而言，这套机制意味着什么

对高级开发者来说，最关键的不是记住 4 个函数名，而是理解它的**语义偏向**：这是一套服务于 APP 层解耦的轻量消息转发器，而非完整事件框架。因此你在设计主题时，需要把它当作“固定长度、最新值优先、由消费者主动读取”的共享通道来使用，而不是“无限缓冲、可回放、带复杂路由”的消息系统。这个结论完全来自其数据结构、队列长度和覆盖式投递逻辑。Sources: [message_center.h](Modules/message_center/message_center.h#L17-L20), [message_center.h](Modules/message_center/message_center.h#L21-L48), [message_center.c](Modules/message_center/message_center.c#L96-L115)

如果你接下来要继续理解“消息里到底传什么结构体”和“新增主题时如何定义共享数据”，应继续阅读 [跨应用共享数据的定义规范与打包约束](17-kua-ying-yong-gong-xiang-shu-ju-de-ding-yi-gui-fan-yu-da-bao-yue-shu)；如果你要把这个机制真正用于接入新应用或新增话题，则下一步更适合看 [新增应用、主题或传输通道的扩展步骤](30-xin-zeng-ying-yong-zhu-ti-huo-chuan-shu-tong-dao-de-kuo-zhan-bu-zou)。Sources: [APP层应用编写指引.md](APP/APP层应用编写指引.md#L21-L35), [message_center.h](Modules/message_center/message_center.h#L50-L83)