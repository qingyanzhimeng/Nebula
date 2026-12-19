# Nebula 网络层组件详细设计

| 项目 | 内容 |
|---|---|
| Document ID | NDD-CD-001 |
| Version | 1.0 / Revision 06 |
| Status | 组件边界已审查，实施细节待设计 |
| Platform | Linux / C++17 / epoll / eventfd |
| Related | ADR-002, NDD, SAD, SRS |
| Path | docs/design/network/component-design_CN.md |

## 1. 目的与范围

网络层提供通用 TCP 字节流通信。本文确定组件职责、依赖、所有权和线程契约，不冻结具体 API 或算法。

## 2. 架构决策

采用单 Main Reactor + 多 IO Reactor，One Loop Per Thread。上层独立持有 WorkerPool。未来支持多 Acceptor 独立扩展，SO_REUSEPORT 为候选；是否实施依据基准测试。

```mermaid
flowchart TD
    App[Service Runtime] --> Server[TcpServer]
    App --> Session
    App --> WorkerPool
    Session --> Protocol
    Session --> Scheduler --> WorkerPool
    Server --> Acceptor
    Server --> Dispatcher --> DispatchStrategy
    Server --> EventLoopThreadPool --> EventLoopThread --> EventLoop
    EventLoop --> EpollPoller
    EventLoop --> EventLoopMetrics
    Server --> TcpIoContext --> ConnectionRegistry --> TcpConnection
    TcpConnection --> Channel
    TcpConnection --> Socket
    TcpConnection --> Buffer
    TcpConnection -. MessageCallback .-> Session
    Session -. Send API .-> TcpConnection
```

图为逻辑关系，不是最终所有权图。

## 3. 组件目录



| 组件 | 职责 | 实施方向 |
|---|---|---|
| Socket | RAII FD 管理 | 新建 |
| Buffer | 动态字节缓冲及容量控制 | 新建 |
| Channel | 事件兴趣与回调；不拥有 FD | 重构 |
| EpollPoller | epoll 注册、修改、删除、等待 | 重构 |
| EventLoop | 事件循环、任务队列、唤醒、安全点 | 重构 |
| EventLoopThread | 线程启动、发布 Loop、退出 join | 新建 |
| EventLoopThreadPool | 管理 IO 线程，不持有 TCP 上下文 | 新建 |
| EventLoopMetrics | 通用循环指标 | 新建 |
| Acceptor | 监听与接纳，不选择目标 IO | 提取 |
| ConnectionDispatcher | 选择目标并交接 | 新建 |
| DispatchStrategy | 可替换选择策略 | 新建 |
| TcpIoContext | 每 IO TCP 状态和指标 | 新建 |
| ConnectionRegistry | 本地连接所有权、身份查找与延迟清理 | 新建 |
| TcpConnection | 非阻塞 TCP 读写、生命周期及回调 | 提取 |
| TcpServer | 网络组件组合、启动停止与回调配置 | 重构 |
| ThreadPool (base) | 有界任务队列与 Worker 管理 | 重构 |
| TimerQueue | 单调时钟定时任务 | 后续 |
| TcpClient | 主动连接与客户端生命周期 | 后续 |

## 4. 所有权与线程归属

Acceptor 持有监听 Socket 和 Channel；TcpServer 协调管理 IO 线程池和 TcpIoContext；EventLoopThread 在所属线程创建、运行和清理 EventLoop；EventLoop 持有 Poller 和唤醒资源。每 IO 的 Registry 持有 TcpConnection，后者直接持有 Socket、Channel 和 Buffer。Session 由上层管理，具体所有权待定，默认与连接同线程。Socket move-only，失效 FD 为 -1，移动 noexcept；Channel、TcpConnection 不可复制或移动，保证 epoll data.ptr 稳定。先注销再关闭，逻辑关闭后在安全点物理销毁。

## 5. 组件依赖

base 不向上依赖；net 与 protocol 独立；rpc 使用 net/protocol；im 使用 net/protocol/storage；storage 不依赖 im。TcpServer 不依赖 WorkerPool、Executor 或具体 Session 类型。回调是运行时协作，不代表反向编译依赖。

## 6. 连接接纳与交接

Acceptor 使用 accept4(NONBLOCK/CLOEXEC)，通过 NewConnectionCallback 通知 TcpServer；Dispatcher 选择目标 IO，投递拥有 Socket 的交接任务并通过 eventfd 唤醒。目标 IO 创建连接、安装回调、加入 Registry 并注册 Channel。FD 所有权从临时 Socket 到任务再到连接，失败必须释放且不得重复关闭。C++17 std::function 不能直接容纳 move-only 闭包，任务表示待设计。

## 7. 回调与业务调度

启动前注册 MessageCallback，运行期间默认不可变。第一版候选为每连接复制回调，后续可共享不可变配置。捕获 this 不延长上层对象生命周期。Channel 的 ReadCallback、TcpConnection::handle_read、MessageCallback 和 on_message 都在 owner IO 同步执行。上层解析完整请求并提交独立任务；Worker 执行任务并将结果投递回 owner IO。不得捕获可变 Buffer 引用或裸连接指针。多个 IO 可同时调用上层对象，共享状态需同步。WriteComplete 表示输出缓冲排空，不代表对端收到。

```mermaid
sequenceDiagram
    participant A as Application
    participant S as TcpServer
    participant C as Acceptor
    participant D as Dispatcher
    participant E as Owner IO
    participant T as TcpConnection
    participant W as WorkerPool
    A->>S: Register MessageCallback
    S->>C: Register NewConnectionCallback
    C->>S: Accepted Socket
    S->>D: Socket and callback configuration
    D->>E: Handoff and eventfd
    E->>T: Create and register
    E->>T: Read event via Channel
    T->>A: MessageCallback
    A->>W: Submit owned task
    A-->>T: Return
    W->>E: Post result and eventfd
    E->>A: Validate and deliver result
    A->>T: Send bytes
```

## 8. 负载分发

Dispatcher 负责交接与接纳，DispatchStrategy 负责选择。RoundRobin 为基线及候选降级策略，LeastConnections 为比较方案，LoadAware 为目标方向。P0：活跃连接、待注册连接、待执行任务、忙碌比例；P1：循环延迟、事件率、字节率、待发送字节；P2：任务类型与耗时。通用指标归 EventLoopMetrics，TCP 指标归 TcpIoContext。快照安全发布并带单调时间戳；忙碌比例排除 epoll 等待。待注册容量预留须恰好释放一次。评分归一化，权重待测；硬接纳上限独立于评分。第一阶段不迁移连接。

## 9. 协议与业务有序性

TCP 只保证字节流顺序。请求解析、执行、完成、响应顺序相互独立。FIFO 多 Worker 只保证出队顺序，不保证开始或完成顺序；Mutex 保证互斥而非指定顺序。Session 按协议维护请求序号、期望响应序号及待重排序响应；带请求 ID 的协议可允许乱序。严格按序时每个序号必须有正常、错误、超时或关闭等终结路径；限制在途数量及积压字节，发送拒绝不得推进序号。共享资源按实际资源同步，而非仅按 Session；同 Key 串行要求所有相关操作经过同一调度器。跨 Key 事务及分布式一致性不属于网络层。

## 10. 线程与可靠性契约

EventLoop 安全发布线程身份和启动状态；跨线程队列与 eventfd 配合，关键控制任务需要独立接纳保障。try_submit 队列满时不等待容量，但不保证无锁；Mutex 保护队列和停止状态，条件变量负责等待通知。连接句柄必须保护连接身份和目标 Loop 生命周期，拒绝过期任务；try_send 接纳不等于送达。ET 处理 EINTR、EAGAIN、EOF、部分发送；预算耗尽须显式继续。EPOLLOUT 仅在有待发送数据时启用。MSG_NOSIGNAL 防止 SIGPIPE。输入、输出、任务和重排序队列均需有界及背压。

## 11. 备选方案与取舍

拒绝 TcpServer 或 EventLoop 持有 WorkerPool，避免网络与业务耦合；上层注入 WorkerPool 引用仍有类型及调度依赖，故不作为默认。采用上层持有并注册回调，代价是生命周期协调。拒绝全局可变连接表作为主要注册表，允许独立安全路由索引。Channel 采用直接成员而非独立堆分配。Session 维护业务序号而非 TcpConnection。

## 12. 停机原则

停止接纳连接 → 停止新业务提交并同步 → 保持 IO 存活处理已接纳任务及结果 → Worker 停止并 join → 限时排空或关闭连接 → 停止并 join IO → 销毁回调目标。C++17 无法安全强制终止非协作阻塞任务；具体超时策略待设计。

## 13. 实施与验证计划

公开头文件 include/nebula/net/，实现 src/net/，测试 tests/net/；ThreadPool 归 base。先实现基础 IO，再实现线程包装、TCP 上下文、接纳分发、连接读写及上层测试服务。验证 FD 转移失败、启动发布、跨线程唤醒、回调线程、FD 复用、延迟销毁、ET 部分读写、半关闭、队列满、慢客户端、分发负载、响应顺序和并发停机。记录吞吐、延迟和资源消耗；尚无实测结果。

## 14. 待决事项与后续设计

后续依次完成 Threading Model、Event Dispatching、Connection Lifecycle、Acceptor & Dispatcher、Buffer Design、Task Scheduling、Shutdown Design、API Design、Integration Design。Session 所有权、连接句柄、move-only 任务、控制任务接纳、指标权重、半关闭、超时与停机同步仍待确定。Serial Executor、Keyed Scheduler、ResponseReorderBuffer 为上层候选，不要求立即实现。ADR-002 与 NDD 的分发策略及 WorkerPool 归属需一致性审查，未修改旧文档。本文未编码、未提交 Git、未测试。

