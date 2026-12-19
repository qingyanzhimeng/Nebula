# Nebula 网络模块总体设计说明书

版本：0.1.0 | 状态：草案

[English](NDD.md)

## 1. 目的与范围

为 IM、RPC 和存储提供可复用 TCP 传输层。初始基线为 Linux、C++17、非阻塞 Socket 和 epoll。应用认证、持久化、复制及线协议语义不属于传输层。参见 SAD、SRS 和 ADR-002。

## 2. 总体架构

第一阶段分离接入、IO 和业务执行；第二阶段可独立扩展接入层。下图展示逻辑职责而非固定线程数。

```mermaid
flowchart TD
    C[Clients] --> A[Main Reactor / Acceptor]
    A --> D[Dispatcher]
    D --> I1[IO Reactor 1]
    D --> I2[IO Reactor N]
    I1 <--> W[Worker Pool]
    I2 <--> W
```

## 3. 组件职责

| 组件 | 职责 |
|---|---|
| TcpServer | 启动、接入和停机协调 |
| Acceptor | 持有监听 Socket；accept4 |
| Dispatcher | 选择目标循环并转移 FD |
| EventLoopThread / Pool | 启动、发布、停止和 join 循环 |
| EventLoop | 等待、分发、执行队列任务 |
| EpollPoller | epoll 注册和等待 |
| Channel | 非拥有型 FD 事件回调 |
| TcpConnection | 持有连接 Socket、缓冲区和状态 |
| Socket / Buffer | RAII FD 和有界字节存储 |
| WorkerPool | 有界业务任务 |
| TimerQueue | 截止时间及空闲检测，后续迭代 |

## 4. 线程模型与所有权

一个线程一个循环。在归属线程中构造循环，通过启动同步屏障发布。仅归属线程可修改 Channel、Poller 注册、连接状态和缓冲区。服务器拥有循环线程并在销毁前 join。每个 IO 循环拥有连接注册表；外部句柄采用弱引用或带代际标识的 ID。Worker 任务携带不可变请求数据，而非裸连接指针。

## 5. 事件分发

使用非阻塞 CLOEXEC Socket 和 epoll。ET 接入/读/写处理持续至 EAGAIN；适当重试 EINTR。若公平性预算中断处理，显式调度续处理而非等待新边沿。仅有未发送数据时启用 EPOLLOUT。通过 SO_ERROR 处理 EPOLLERR，并处理 EOF 和 EPOLLRDHUP；不得仅因 HUP 丢弃可读数据。延迟销毁 Channel，直至活跃事件批次不再引用它。

## 6. 跨线程任务

每个循环使用互斥锁保护的多生产者队列及非阻塞 eventfd。先入队后通知；读取 eventfd 计数，在锁内交换待执行任务至本地批次，锁外执行。重试 EINTR；eventfd 写入 EAGAIN 表示计数饱和且已有待处理唤醒。其他错误需进入生命周期/错误处理。执行期间新增任务必须触发下一轮处理。为关闭/停止保留控制容量；停止后拒绝普通任务。IO 回调不得同步等待其他循环。

## 7. 连接接入

Acceptor 使用 SOCK_NONBLOCK|SOCK_CLOEXEC 循环调用 accept4。Dispatcher 初始在运行中的循环间轮询。通过拥有 FD 的 RAII 封装转移连接；投递失败时仅关闭一次。目标循环创建 TcpConnection、注册 Channel，初始化成功后才发布连接。EMFILE/ENFILE 采用限流及明确的恢复策略。

```mermaid
sequenceDiagram
    participant A as Acceptor
    participant Q as Target Task Queue
    participant E as Target EventLoop
    participant W as Worker
    A->>Q: Transfer owned FD
    A->>E: eventfd wakeup
    E->>Q: Drain pending tasks
    E->>E: Create connection and register Channel
    E->>W: Submit immutable request
    W->>Q: Post result with connection identity
    W->>E: eventfd wakeup
    E->>E: Validate identity and send or buffer
    E->>E: Remove Channel and close on shutdown
```

## 8. 连接生命周期

状态：Connecting → Connected → Draining → Closed；初始化失败或致命错误可直接进入 Closed。对端 EOF 停止读取，并按协议策略允许有限时间内排空响应。关闭必须幂等：禁用/移除 Channel、取消定时器、使注册身份失效、仅关闭 FD 一次，待活跃回调结束再回收对象。通过弱句柄或代际检查丢弃迟到的 Worker 结果。

## 9. 缓冲区与协议

TCP 是字节流。每连接维护带读写索引及可配置硬上限的输入/输出缓冲区。增量解析完整帧，保留不完整帧，分配内存前拒绝超长帧。部分发送和 EAGAIN 时保留未发送字节。通过 MSG_NOSIGNAL 或明确的进程策略抑制 SIGPIPE。应用帧格式通过 Codec/回调边界提供。

## 10. 业务调度

不可变请求投递至有界 Worker 队列，不阻塞 IO。结果通过任务队列返回原归属循环。仅在协议要求时保持连接内响应顺序；采用序号及有界重排缓冲区，或串行执行有依赖的请求。明确拒绝、超时及取消语义；异常不得逃出 Worker 入口。

## 11. 背压与过载

限制连接数、待交接连接、普通循环任务、Worker 任务、输入输出字节及在途请求。达到高水位暂停读取或拒绝任务；低于低水位恢复，ET 模式显式重试读取。达到硬上限按协议策略拒绝或关闭。IO 不得阻塞等待队列空间。记录拒绝及慢客户端指标。具体阈值待测量。

## 12. 定时器与错误处理

后续迭代采用单调时钟截止时间及 timerfd 驱动的定时器队列或等效方案。心跳属于协议策略，空闲检测属于传输层。关闭时取消定时器，回调验证身份。日志记录系统调用、errno、连接 ID 和循环 ID；避免敏感载荷及阻塞日志。区分暂态、连接局部及致命错误。

## 13. 优雅停机

停止接入并拒绝新业务任务。保持 IO 循环运行，使已接受的 Worker 任务完成并排空结果。采用截止时间及协作取消；安全丢弃迟到结果。在归属循环关闭连接，销毁循环目标前停止并 join Worker，再停止并 join 循环。C++ 无法安全强杀不协作的 Worker；需明确升级处置策略。信号处理函数不得直接调用基于互斥锁的接口；采用 signalfd 或安全通知机制。

## 14. 接口契约草案

EventLoop：run()、request_stop()、try_post(task)、is_owner_thread()。Dispatcher：try_dispatch(owned_fd)。TcpConnection：try_send(bytes)、shutdown()、force_close()。跨线程公开方法投递任务并报告是否接纳，而非是否送达。仅归属线程使用的内部方法断言线程归属。最终签名及仅移动任务表示需详细设计；C++17 std::function 无法直接保存仅移动捕获。

## 15. 配置与可观测性

初始实验：在此前讨论的 2 vCPU 服务器上使用 1 Acceptor、2 IO 循环、2 Worker；并非性能最优配置。配置 backlog、连接及队列上限、帧大小、水位及截止时间。第一阶段拒绝非 1 的 Acceptor 数量。输出队列深度、活跃连接、接纳/拒绝任务、字节数、延迟及错误指标。

## 16. 测试与验收

单元测试：缓冲区边界、队列唤醒、线程归属、FD 所有权。集成测试：拆包/粘包、部分写入、半关闭、复位、FD 复用、并发投递、慢客户端、过载及停机。压力测试重复启动/停止和连接频繁建立关闭。运行 ASan/UBSan 及独立 TSan 构建。相同负载比较基线与第一阶段，记录吞吐量、p99、RSS、CPU 及上下文切换。验收要求测试场景无已知竞争、泄漏、挂起或无界队列；数值性能目标待定。

## 17. 迁移路线

1. 保留原型并建立 CMake/CTest 基线。
2. 修复 ThreadPool 容器初始化及 EventLoop 启动发布问题，验证停机。
3. 引入 RAII Socket、Channel 生命周期规则及 TcpConnection，保持单 Reactor。
4. 抽离 Acceptor 和协议回调。
5. 完善 eventfd 队列，实现 EventLoopThread 及线程池。
6. 加入 Dispatcher 和主从 Reactor，测试所有权转移。
7. 发布前完成有界队列、缓冲区、停机及过载测试。
8. 增加定时器、心跳和基准测试；仅依据证据评估第二阶段。

每次增量合并前必须编译并通过回归测试。


