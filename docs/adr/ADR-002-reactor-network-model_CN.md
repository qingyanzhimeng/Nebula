# ADR-002：Reactor 网络模型

版本：1.0.0 | 状态：已接受

[English](ADR-002-reactor-network-model.md)

## 1. 状态

已接受第一阶段架构决策；实现与性能验证尚未完成。

## 2. 背景

现有 Linux C++17 原型采用单 Reactor、epoll ET、Channel、EventLoop、eventfd、待执行回调及业务线程池。TcpServer 集中承担接入、连接状态和应用逻辑。静态审查发现线程初始化、线程归属及回调生命周期风险。

## 3. 决策因素

正确性、复用已有代码、接入/IO/计算独立扩展、资源有界、可测试性和渐进式交付。

## 4. 候选方案

| 模型 | 优点 | 代价 |
|---|---|---|
| 单 Reactor + Worker | 所有权简单 | 单 IO 循环限制并行性 |
| 主从 Reactor + Worker | IO 并行、归属明确 | 跨线程交接 |
| 多 Acceptor + IO Reactor | 接入独立扩展 | 更多队列和竞争 |
| SO_REUSEPORT 接入与 IO 融合 | 减少交接 | 独立扩展能力较弱 |

## 5. 决策

第一阶段采用一个 Main Reactor 接入、N 个 Sub Reactor 管理已建立连接、M 个 Worker 执行业务。每个 EventLoop 固定归属一个线程，每个连接在生命周期内固定归属一个 IO 循环。跨线程任务通过队列和 eventfd 通知。轮询分配与 ET 为待验证的初始实现选择。Worker 不得修改连接内部状态。

```mermaid
flowchart TD
    C[Clients] --> A[Main Reactor / Acceptor]
    A --> D[Dispatcher]
    D --> I1[IO Reactor 1]
    D --> I2[IO Reactor N]
    I1 <--> W[Worker Pool]
    I2 <--> W
```

## 6. 理由与影响

分离接入与 IO 可利用多核并行处理，同时避免共享可变连接状态。eventfd 唤醒阻塞的 epoll_wait；队列由互斥锁或等效同步机制保护，而非 eventfd 本身。代价包括调度开销、所有权转移、停机协调及负载不均。TCP 握手由内核处理，单 Acceptor 不一定是瓶颈。

## 7. 未来演进

第二阶段研究 SO_REUSEPORT 独立监听 Socket、适用条件下使用 EPOLLEXCLUSIVE 的共享监听 Socket，以及接入与 IO 融合模型。Acceptor 与 Dispatcher 保持独立，支持多生产者及有界接入。依据连接建立与关闭速率、接入队列压力、CPU 饱和度及交接开销选择模型。当前不要求实现第二阶段。

## 8. 验证与复审

在相同负载下比较单 Reactor 与主从 Reactor。测量连接建立速率、消息吞吐量、p50/p99 延迟、CPU、RSS、上下文切换和失败率。要求通过生命周期、部分读写、过载和停机测试；运行 ASan/UBSan 及独立 TSan 构建。基线测量前不承诺吞吐量。出现接入或分发饱和证据时复审本 ADR。


