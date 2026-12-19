
# Nebula — 系统总体架构设计说明书

[English](./SAD.md) | [简体中文](./SAD_CN.md)

---

## 文档信息

| 项目 | 内容 |
| --- | --- |
| 项目名称 | Nebula |
| 文档名称 | 系统总体架构设计说明书 |
| 英文缩写 | SAD |
| 文档编号 | NEBULA-SAD-001 |
| 文档版本 | 1.0-draft |
| 文档状态 | 初稿 |
| 关联文档 | [软件需求规格说明书](../requirements/SRS_CN.md) |

## 1. 引言

### 1.1 编写目的

本文档用于描述 Nebula 系统的候选软件架构。

主要定义系统总体结构、模块职责、通信机制、并发模型、
数据架构、部署策略以及架构演进方式。

### 1.2 设计理念

Nebula 采用以工程问题为驱动的开发方式。

首先明确系统面临的工程问题，然后研究并选择相应的技术方案。

通过实验、代码实现、功能测试和性能测量验证架构决策。

### 1.3 架构设计目标

- 高性能。
- 清晰的模块边界。
- 明确的资源所有权。
- 线程安全。
- 可靠性与故障隔离。
- 可扩展性。
- 可维护性与可测试性。
- 渐进式架构演进。

## 2. 架构设计原则

1. 单一职责。
2. 高内聚、低耦合。
3. 依赖倒置。
4. 明确资源所有权。
5. 明确线程归属。
6. 有界资源消耗。
7. 故障隔离。
8. 可观测性。
9. 渐进式开发。
10. 实验验证。

## 3. 系统总体逻辑架构

```mermaid
flowchart TD
    subgraph ClientLayer[客户端层]
        CLI[命令行客户端]
        GUI[未来图形化客户端]
    end

    subgraph AccessLayer[接入层]
        Gateway[连接网关]
        Auth[身份认证]
    end

    subgraph ApplicationLayer[应用层]
        User[用户服务]
        Message[消息服务]
        Group[群组服务]
        File[文件服务]
    end

    subgraph DataLayer[数据与存储层]
        DB[(数据库)]
        Cache[(会话存储)]
        Storage[分布式存储]
    end

    subgraph Infrastructure[公共基础设施层]
        RPC[RPC 框架]
        Protocol[协议编解码]
        Network[网络库]
        Base[并发与日志组件]
    end

    Linux[Linux 操作系统]

    CLI --> Gateway
    GUI --> Gateway
    Gateway --> Auth
    Gateway --> User
    Gateway --> Message
    Gateway --> Group
    Gateway --> File

    User --> DB
    Message --> DB
    Message --> Cache
    Group --> DB
    File --> Storage

    AccessLayer -.-> Infrastructure
    ApplicationLayer -.-> Infrastructure
    Storage -.-> Infrastructure
    Infrastructure --> Linux
```

### 3.1 各层职责

| 架构层 | 核心职责 |
| --- | --- |
| 客户端层 | 用户交互与请求生成 |
| 接入层 | 连接管理、身份认证与路由 |
| 应用层 | 业务逻辑与服务协调 |
| 数据与存储层 | 数据持久化与文件管理 |
| 公共基础设施层 | 网络通信、RPC、并发与日志 |
| 操作系统层 | 系统资源与内核接口 |

## 4. 架构演进

Nebula 采用渐进式版本迭代方式。

| 版本 | 架构目标 |
| --- | --- |
| v0.1.0 | 基础 TCP 客户端与服务端 |
| v0.2.0 | 并发网络库 |
| v0.3.0 | 协议编解码与公共基础设施 |
| v1.0.0 | 模块化单机即时通讯系统 |
| v2.0.0 | 分布式即时通讯服务 |
| v3.0.0 | 分布式通信与存储系统 |

初期系统应采用简单架构。

只有在明确分布式组件所解决的工程问题及其收益之后，
才逐步引入对应组件。

## 5. 网络基础设施架构

### 5.1 设计目标

网络库应提供可复用的网络通信抽象，
并且不依赖具体应用层业务逻辑。

关联需求：

- FR-NET-001 至 FR-NET-010。
- NFR-PERF-001 至 NFR-PERF-004。
- NFR-SCAL-001。
- NFR-REL-001。

### 5.2 候选核心组件

| 组件 | 核心职责 |
| --- | --- |
| Socket | 基于 RAII 的套接字资源管理 |
| InetAddress | 网络地址抽象 |
| Channel | 文件描述符事件注册与回调 |
| Poller | IO 多路复用抽象 |
| EpollPoller | Linux epoll 实现 |
| EventLoop | 事件分发与任务执行 |
| Acceptor | 接收新的客户端连接 |
| TcpConnection | TCP 连接生命周期与数据传输 |
| TcpServer | 服务端连接协调管理 |
| Buffer | 网络收发缓冲区管理 |
| EventLoopThread | 事件循环线程管理 |
| EventLoopThreadPool | IO 线程管理 |
| ThreadPool | 独立业务任务执行 |
| TimerQueue | 超时与定时任务管理 |
| AsyncLogger | 异步日志记录 |

### 5.3 组件关系

```mermaid
flowchart TD
    Server[TcpServer]
    Acceptor[Acceptor]
    Pool[EventLoopThreadPool]
    Connection[TcpConnection]
    Loop[EventLoop]
    Channel[Channel]
    Poller[Poller]
    Epoll[EpollPoller]
    Socket[Socket]
    Buffer[Buffer]

    Server --> Acceptor
    Server --> Pool
    Server --> Connection
    Pool --> Loop
    Acceptor --> Socket
    Acceptor --> Channel
    Connection --> Socket
    Connection --> Buffer
    Connection --> Channel
    Connection --> Loop
    Loop --> Poller
    Poller -.-> Epoll
    Loop --> Channel
```

上述关系为候选组件协作关系，
并非最终确定的 C++ 所有权或继承关系。

### 5.4 网络并发模型

目标并发模型初步采用主从 Reactor 架构、
非阻塞 IO 与独立业务线程池。

```mermaid
flowchart TD
    Clients[多个客户端]
    Main[主 Reactor - 接收连接]
    IO1[子 Reactor 1]
    IO2[子 Reactor 2]
    IO3[子 Reactor N]
    Workers[业务线程池]

    Clients --> Main
    Main --> IO1
    Main --> IO2
    Main --> IO3
    IO1 <--> Workers
    IO2 <--> Workers
    IO3 <--> Workers
```

主 Reactor 负责接收与分配连接。

子 Reactor 负责网络事件与连接状态管理。

业务线程负责执行可能耗时的业务任务。

阻塞式数据库操作不应直接在网络事件循环中执行。

### 5.5 线程归属

每个 TCP 连接应具有明确所属的 IO 事件循环。

修改连接状态的操作应在其所属事件循环中执行。

跨线程操作通过任务投递和事件通知机制完成。

候选 Linux 技术包括：

- epoll。
- eventfd。
- timerfd。
- 非阻塞 Socket。

### 5.6 资源管理

系统资源必须具有明确的所有权。

适当使用 RAII 管理以下资源：

- 文件描述符。
- Socket 资源。
- 锁资源。
- 内存资源。
- 线程生命周期。

网络缓冲区与任务队列必须具有明确的容量限制。

## 6. 应用层通信协议

TCP 提供可靠、有序的字节流，
但不提供应用层消息边界。

因此 Nebula 需要定义应用层消息帧协议。

### 6.1 候选协议格式

| 字段 | 长度 |
| --- | --- |
| Magic | 4 字节 |
| Version | 2 字节 |
| Message Type | 2 字节 |
| Body Length | 4 字节 |
| Request ID | 8 字节 |
| Message Body | 可变长度 |

候选固定协议头长度为 20 字节。

### 6.2 协议设计要求

- 明确网络字节序。
- 支持消息边界识别。
- 支持部分读写处理。
- 支持消息长度校验。
- 支持协议版本校验。
- 支持请求与响应关联。
- 限制最大消息帧长度。

最终协议格式与序列化方式将在独立的通信协议设计文档中确定。

## 7. 即时通讯架构

### 7.1 应用层组件

| 组件 | 核心职责 |
| --- | --- |
| UserManager | 用户信息管理 |
| AuthService | 用户身份认证 |
| SessionManager | 用户会话与连接管理 |
| MessageService | 消息处理与投递 |
| GroupService | 群组管理 |
| MessageRepository | 消息持久化访问 |
| UserRepository | 用户数据持久化访问 |
| PresenceManager | 在线状态管理 |
| MessageRouter | 本地与远程消息路由 |

### 7.2 消息投递流程

```mermaid
sequenceDiagram
    participant A as 发送方
    participant S as 消息服务
    participant DB as 持久化存储
    participant B as 接收方

    A->>S: 发送消息
    S->>S: 身份认证与数据校验
    S->>DB: 持久化消息
    DB-->>S: 提交成功
    S-->>A: 服务端接收确认
    S->>B: 尝试投递消息
    B-->>S: 消息投递确认
    S->>DB: 更新投递状态
```

如果接收方处于离线状态，
消息应保留以便后续同步。

服务端接收确认与接收方投递确认必须具有不同的语义。

### 7.3 消息可靠性

候选技术机制包括：

- 唯一消息标识。
- 消息持久化。
- ACK 确认机制。
- 消息重试策略。
- 幂等性处理。
- 重复消息检测。
- 断线重连后的消息同步。

初期设计以至少一次投递尝试配合消息去重为目标，
而不是直接宣称实现严格的恰好一次投递。

## 8. 分布式服务架构

### 8.1 服务结构

```mermaid
flowchart TD
    C1[客户端 A]
    C2[客户端 B]
    G1[网关 A]
    G2[网关 B]
    RPC[RPC 与路由]
    U[用户服务]
    M[消息服务]
    G[群组服务]
    F[文件服务]
    Registry[服务注册中心]
    Sessions[(会话目录)]
    DB[(数据库)]
    Storage[存储集群]

    C1 --> G1
    C2 --> G2
    G1 --> RPC
    G2 --> RPC
    RPC --> U
    RPC --> M
    RPC --> G
    RPC --> F
    RPC -.-> Registry
    M --> Sessions
    U --> DB
    M --> DB
    G --> DB
    F --> Storage
```

### 8.2 RPC 框架

候选核心组件：

| 组件 | 核心职责 |
| --- | --- |
| RpcClient | 发起远程请求 |
| RpcServer | 处理远程请求 |
| RpcCodec | RPC 消息编解码 |
| ServiceRegistry | 服务注册 |
| ServiceDiscovery | 服务实例发现 |
| LoadBalancer | 服务实例选择 |
| ConnectionPool | 连接复用 |
| TimeoutManager | 请求超时管理 |
| RequestContext | 请求关联与上下文管理 |

### 8.3 分布式异常处理

架构需要考虑以下问题：

- 网络故障。
- 服务进程崩溃。
- 请求超时。
- 重复请求。
- 服务发现信息过期。
- 操作部分失败。

请求超时不能被解释为远程操作一定没有执行。

重试策略必须考虑操作的幂等性。

## 9. 分布式存储架构

### 9.1 存储结构

```mermaid
flowchart TD
    Client[存储客户端]
    Meta[元数据服务器]
    D1[存储节点 A]
    D2[存储节点 B]
    D3[存储节点 C]

    Client -.-> Meta
    Meta -.-> D1
    Meta -.-> D2
    Meta -.-> D3

    Client --> D1
    Client --> D2
    Client --> D3

    D1 <--> D2
    D2 <--> D3
```

元数据服务器负责控制平面。

存储节点负责数据平面。

### 9.2 元数据服务器

主要职责：

- 文件命名空间管理。
- 文件元数据持久化。
- 数据块位置管理。
- 副本状态管理。
- 存储节点健康监控。
- 数据放置与恢复协调。

### 9.3 存储节点

主要职责：

- 文件数据块存储。
- 文件数据块读写。
- 数据完整性校验。
- 副本数据传输。
- 心跳状态上报。
- 存储容量上报。

### 9.4 文件上传流程

```mermaid
sequenceDiagram
    participant C as 客户端
    participant M as 元数据服务器
    participant D1 as 主存储节点
    participant D2 as 副本存储节点

    C->>M: 请求上传文件
    M-->>C: 上传标识与数据块位置
    C->>D1: 上传数据块
    D1->>D2: 复制数据块
    D2-->>D1: 持久化写入确认
    D1-->>C: 数据块确认
    C->>M: 请求提交文件
    M->>D1: 验证数据块与副本状态
    D1-->>M: 副本状态
    M-->>C: 文件提交成功
```

在返回文件提交成功之前，
必须可靠地持久化文件元数据。

### 9.5 存储一致性

初期分布式存储设计建议采用提交后不可变的文件语义。

文件更新可以通过创建新版本实现。

副本放置、复制保证、未完成上传清理、
元数据恢复等问题需要独立的详细设计。

## 10. 数据架构

| 数据类型 | 候选存储方案 |
| --- | --- |
| 用户信息 | 关系型数据库 |
| 聊天消息 | 关系型数据库 |
| 群组信息 | 关系型数据库 |
| 用户会话 | 内存或 Redis |
| 服务注册信息 | 静态配置或注册中心 |
| 文件元数据 | 关系型或专用元数据存储 |
| 文件数据块 | Linux 文件系统 |
| 系统日志 | 本地日志文件 |
| 运行指标 | 内存统计或监控系统 |

业务模块应通过明确的 Repository 接口访问持久化数据。

具体数据库选型需要经过技术评估。

## 11. 项目开发架构

### 11.1 项目目录结构

```text
Nebula/
├── apps/
│   ├── client/
│   ├── server/
│   ├── gateway/
│   ├── metadata_server/
│   └── storage_node/
├── include/
│   └── nebula/
│       ├── base/
│       ├── net/
│       ├── protocol/
│       ├── rpc/
│       ├── im/
│       └── storage/
├── src/
│   ├── base/
│   ├── net/
│   ├── protocol/
│   ├── rpc/
│   ├── im/
│   └── storage/
├── tests/
│   ├── unit/
│   ├── integration/
│   └── system/
├── benchmarks/
├── examples/
├── configs/
├── scripts/
├── third_party/
├── docs/
│   ├── requirements/
│   ├── architecture/
│   ├── design/
│   ├── protocol/
│   ├── adr/
│   ├── research/
│   ├── testing/
│   └── roadmap/
├── .github/
│   └── workflows/
├── CMakeLists.txt
├── README.md
├── README_CN.md
├── LICENSE
└── .gitignore
```

各目录将在对应组件开始开发时逐步建立。

### 11.2 模块依赖关系

```mermaid
flowchart TD
    Apps[应用程序]
    IM[nebula_im]
    Storage[nebula_storage]
    RPC[nebula_rpc]
    Protocol[nebula_protocol]
    Net[nebula_net]
    Base[nebula_base]
    Linux[Linux 与标准库]

    Apps --> IM
    Apps --> Storage
    IM --> RPC
    IM --> Protocol
    Storage --> RPC
    RPC --> Protocol
    RPC --> Net
    Protocol --> Base
    Net --> Base
    Base --> Linux
```

底层基础设施不应反向依赖上层业务模块。

上述关系为目标架构的候选依赖关系，
并不要求早期版本引入全部依赖。

### 11.3 构建系统

初步采用 CMake 作为项目构建系统。

候选构建目标：

- nebula_base
- nebula_net
- nebula_protocol
- nebula_rpc
- nebula_im
- nebula_storage
- nebula_server
- nebula_client

## 12. 系统部署架构

### 12.1 单机部署

初期系统运行在单台 Linux 开发机器上。

```mermaid
flowchart TD
    subgraph Host[Linux 主机]
        C1[客户端 A]
        C2[客户端 B]
        S[Nebula 服务端]
        DB[(数据库)]
        FS[(本地文件系统)]

        C1 --> S
        C2 --> S
        S --> DB
        S --> FS
    end
```

### 12.2 分布式部署

后续版本支持多个服务节点与存储节点。

开发阶段可以通过多进程、容器和虚拟机模拟分布式环境。

物理主机级故障容忍能力需要在独立故障域中进行验证。

## 13. 安全架构

系统需要考虑：

- 身份认证与授权。
- 安全密码哈希。
- 协议输入校验。
- 请求与缓冲区容量限制。
- 文件访问权限控制。
- 敏感配置信息管理。
- 公开部署前的传输加密。

各子系统的详细威胁模型与安全机制将在后续设计中确定。

## 14. 可观测性与测试

系统需要支持：

- 结构化日志。
- 网络连接统计。
- 请求延迟测量。
- 吞吐量测量。
- CPU 与内存资源监控。
- 单元测试与集成测试。
- 并发负载测试。
- 故障注入测试。
- 资源泄漏检测。

候选开发与调试工具包括：

- GDB。
- AddressSanitizer。
- UndefinedBehaviorSanitizer。
- ThreadSanitizer。
- Valgrind。
- perf。
- strace。

## 15. 架构决策记录

重要技术决策应通过 ADR 文档进行记录。

| ADR 编号 | 技术决策主题 | 状态 |
| --- | --- | --- |
| ADR-001 | C++ 语言标准 | 待决策 |
| ADR-002 | IO 多路复用模型 | 待决策 |
| ADR-003 | 网络并发模型 | 待决策 |
| ADR-004 | 网络缓冲区设计 | 待决策 |
| ADR-005 | 定时器实现 | 待决策 |
| ADR-006 | 日志系统架构 | 待决策 |
| ADR-007 | 消息帧协议 | 待决策 |
| ADR-008 | 序列化机制 | 待决策 |
| ADR-009 | 消息可靠性 | 待决策 |
| ADR-010 | 数据库选型 | 待决策 |
| ADR-011 | 服务发现 | 待决策 |
| ADR-012 | 负载均衡 | 待决策 |
| ADR-013 | 数据放置 | 待决策 |
| ADR-014 | 数据复制 | 待决策 |
| ADR-015 | 元数据高可用 | 待决策 |

每份 ADR 需要记录工程背景、候选方案、技术实验、
最终选择以及相应的收益和代价。

## 16. 需求与架构追踪

| 需求编号 | 对应架构组件 |
| --- | --- |
| FR-NET-001 | Socket、Acceptor、TcpConnection |
| FR-NET-002 | Poller、EventLoop |
| FR-NET-004 | Protocol Codec |
| FR-NET-006 | TimerQueue |
| FR-NET-009 | Buffer 与有界任务队列 |
| FR-IM-003 | MessageRepository |
| FR-IM-005 | MessageService |
| FR-IM-008 | MessageRouter |
| FR-DIST-002 | RPC Framework |
| FR-DIST-003 | ServiceDiscovery |
| FR-STORAGE-002 | MetadataServer |
| FR-STORAGE-003 | ReplicaManager |
| NFR-REL-001 | RAII 与资源管理 |
| NFR-SCAL-001 | 并发网络架构 |

上述表格为初步需求追踪关系，
将在模块详细设计阶段进一步完善。

## 17. 架构风险

| 风险 | 应对措施 |
| --- | --- |
| 项目复杂度过高 | 渐进式开发 |
| 过早进行性能优化 | 建立可测量的性能基线 |
| 系统资源泄漏 | RAII 与 Sanitizer 测试 |
| 多线程数据竞争 | 明确线程归属 |
| 内存无界增长 | 资源限制与背压机制 |
| 远程操作重复执行 | 幂等性与请求标识 |
| 元数据单点故障 | 恢复机制与后续高可用设计 |
| 性能结论未经验证 | 可复现的基准测试 |

## 18. 架构验证

架构决策需要通过以下过程进行验证：

1. 工程问题分析。
2. 候选技术方案研究。
3. 原型代码实现。
4. 正确性测试。
5. 性能测量。
6. 技术收益与代价评估。
7. 架构决策记录。

任何候选技术方案都不能仅因为被写入本文档，
就被认为已经得到验证。

## 19. 文档修订记录

| 版本 | 修订内容 |
| --- | --- |
| 1.0-draft | 初始系统总体架构设计 |

---

Nebula —— 理解工程问题，验证技术方案，逐步构建系统。
