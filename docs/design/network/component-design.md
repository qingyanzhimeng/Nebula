# Nebula Network Component Design

| Field | Value |
|---|---|
| Document ID | NDD-CD-001 |
| Version | 1.0 / Revision 06 |
| Status | Component boundaries reviewed; implementation details pending |
| Platform | Linux / C++17 / epoll / eventfd |
| Related | ADR-002, NDD, SAD, SRS |
| Path | docs/design/network/component-design.md |

## 1. Purpose and Scope

The network layer provides generic TCP byte-stream communication. This document defines responsibilities, dependencies, ownership and thread contracts, not final APIs or algorithms.

## 2. Architecture Decisions

Use one Main Reactor, multiple IO Reactors and One Loop Per Thread. The application owns WorkerPool independently. Future multiple-Acceptor scaling may use SO_REUSEPORT, subject to benchmarks.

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

Logical relationships, not final ownership UML.

## 3. Component Catalog



| Component | Responsibility | Implementation |
|---|---|---|
| Socket | RAII FD ownership | New |
| Buffer | Dynamic byte buffer and capacity | New |
| Channel | Event interests and callbacks; no FD ownership | Refactor |
| EpollPoller | epoll add, modify, delete, wait | Refactor |
| EventLoop | Event loop, task queue, wakeup, safe points | Refactor |
| EventLoopThread | Thread startup, loop publication, exit/join | New |
| EventLoopThreadPool | Manage IO threads, not TCP contexts | New |
| EventLoopMetrics | Generic loop metrics | New |
| Acceptor | Listen and accept, no IO selection | Extract |
| ConnectionDispatcher | Select target and hand off | New |
| DispatchStrategy | Replaceable selection policy | New |
| TcpIoContext | Per-IO TCP state and metrics | New |
| ConnectionRegistry | Local ownership, identity lookup, deferred cleanup | New |
| TcpConnection | Nonblocking TCP IO, lifecycle and callbacks | Extract |
| TcpServer | Network composition, startup/shutdown and callbacks | Refactor |
| ThreadPool (base) | Bounded task queue and workers | Refactor |
| TimerQueue | Monotonic timers | Later |
| TcpClient | Outbound connection lifecycle | Later |

## 4. Ownership and Thread Affinity

Acceptor owns listen Socket and Channel. TcpServer coordinates IO threads and TcpIoContext. EventLoopThread creates, runs and cleans its EventLoop on the owner thread. EventLoop owns Poller and wakeup resources. Each IO registry owns TcpConnection, which directly contains Socket, Channel and buffers. Application manages Session; exact ownership is open, with connection affinity by default. Socket is move-only, invalid FD is -1, moves are noexcept. Channel and TcpConnection are noncopyable and nonmovable for stable epoll data.ptr. Deregister before close; defer physical destruction until a safe point.

## 5. Component Dependencies

base has no upward dependencies; net and protocol are independent; rpc uses net/protocol; im uses net/protocol/storage; storage does not depend on im. TcpServer does not depend on WorkerPool, Executor or concrete Session types. Callbacks are runtime collaboration, not reverse compile-time dependencies.

## 6. Connection Admission and Handoff

Acceptor uses accept4(NONBLOCK/CLOEXEC) and notifies TcpServer via NewConnectionCallback. Dispatcher selects an IO target, posts a Socket-owning handoff task and wakes it via eventfd. Target IO creates the connection, installs callbacks, inserts it into Registry and registers Channel. FD ownership moves from temporary Socket to task to connection; failure must release it exactly once. C++17 std::function cannot directly store move-only closures; task representation remains open.

## 7. Callbacks and Business Scheduling

Register MessageCallback before startup and treat it as immutable during operation. Per-connection copies are the initial candidate; shared immutable configuration is a later option. Capturing this does not extend application lifetime. ReadCallback, handle_read, MessageCallback and on_message execute synchronously on owner IO. Application parses complete requests and submits independent tasks; workers execute and post results back to owner IO. Never capture mutable Buffer references or raw connection pointers. Multiple IO threads may invoke the application concurrently; synchronize shared state. WriteComplete means output buffer drained, not peer receipt.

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

## 8. Load-aware Dispatch

Dispatcher handles handoff and admission; DispatchStrategy selects targets. RoundRobin is a baseline and candidate fallback, LeastConnections a comparator, LoadAware the target. P0: active connections, pending registrations, pending tasks, busy ratio; P1: loop delay, event rate, byte rate, pending output bytes; P2: task type and duration. Generic metrics belong to EventLoopMetrics and TCP metrics to TcpIoContext. Safely publish timestamped snapshots; exclude epoll waiting from busy ratio. Release registration reservations exactly once. Normalize scores; weights require measurement. Hard admission limits are independent. No connection migration in Stage 1.

## 9. Protocol and Business Ordering

TCP preserves byte-stream order only. Parsing, execution, completion and response ordering are distinct. Multi-worker FIFO guarantees dequeue order, not start or completion order; mutexes guarantee exclusion, not specified order. Session owns request sequence, expected response sequence and pending responses as required. Request-ID protocols may allow unordered responses. Strict ordering requires a terminal path for each sequence, including success, error, timeout or closure; bound in-flight requests and buffered bytes, and do not advance sequence on rejected send. Synchronize actual shared resources rather than only sessions. Keyed serialization requires all relevant operations to use the same scheduler. Cross-key transactions and distributed consistency are outside network scope.

## 10. Thread and Reliability Contracts

Safely publish loop identity and startup readiness. Cross-thread queues use eventfd; critical control tasks need admission guarantees. try_submit does not wait for queue capacity, but need not be lock-free. Mutexes protect queues and stop state; condition variables provide waiting and notification. Handles protect connection identity and target loop lifetime, rejecting stale tasks; try_send acceptance is not delivery. ET handles EINTR, EAGAIN, EOF and partial sends; budget exhaustion requires explicit continuation. Enable EPOLLOUT only for pending output. Use MSG_NOSIGNAL against SIGPIPE. Bound input, output, task and reorder queues with backpressure.

## 11. Alternatives and Trade-offs

Reject TcpServer-owned or EventLoop-owned WorkerPool to avoid coupling. Injecting a pool reference retains type and scheduling dependency, so it is not the default. Select application ownership with callbacks, at the cost of lifecycle coordination. Reject a global mutable registry as primary storage; a separate safe routing index is possible. Prefer direct-member Channel over separate heap allocation. Session, not TcpConnection, owns business sequences.

## 12. Shutdown Principles

Stop accepting → stop new business submissions and synchronize → keep IO alive for admitted work and results → stop and join workers → drain with deadline or close connections → stop and join IO → destroy callback targets. C++17 cannot safely force-stop noncooperative blocking tasks; timeout policy remains open.

## 13. Implementation and Verification

Public headers: include/nebula/net/; sources: src/net/; tests: tests/net/. ThreadPool belongs to base. Build core IO, thread wrappers, TCP context, admission/dispatch, connection IO and an application test service. Verify failed FD handoffs, startup publication, wakeups, callback affinity, FD reuse, deferred destruction, ET partial IO, half-close, full queues, slow clients, dispatch load, response order and concurrent shutdown. Measure throughput, latency and resource usage; no measured results yet.

## 14. Open Issues and Next Designs

Next: Threading Model, Event Dispatching, Connection Lifecycle, Acceptor & Dispatcher, Buffer Design, Task Scheduling, Shutdown Design, API Design and Integration Design. Session ownership, handles, move-only tasks, control admission, metric weights, half-close, timeout and shutdown synchronization remain open. Serial Executor, Keyed Scheduler and ResponseReorderBuffer are application candidates, not immediate requirements. ADR-002 and NDD require consistency review of dispatch and WorkerPool ownership; earlier documents are unchanged. No implementation, Git commit or tests performed.

