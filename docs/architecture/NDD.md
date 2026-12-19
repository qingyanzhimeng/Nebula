# Nebula Network Design Document

Version: 0.1.0 | Status: Draft

[中文](NDD_CN.md)

## 1. Purpose and scope

Provide a reusable TCP transport for IM, RPC and storage. Linux, C++17, nonblocking sockets and epoll are the initial baseline. Application authentication, persistence, replication and wire protocol semantics are outside the transport. See SAD, SRS and ADR-002.

## 2. Architecture

Stage 1 separates acceptance, IO and business execution. Stage 2 may scale acceptance independently. The following diagram shows logical roles, not fixed thread counts.

```mermaid
flowchart TD
    C[Clients] --> A[Main Reactor / Acceptor]
    A --> D[Dispatcher]
    D --> I1[IO Reactor 1]
    D --> I2[IO Reactor N]
    I1 <--> W[Worker Pool]
    I2 <--> W
```

## 3. Components

| Component | Responsibility |
|---|---|
| TcpServer | Startup, admission and shutdown coordination |
| Acceptor | Own listening socket; accept4 |
| Dispatcher | Select target loop and transfer FD |
| EventLoopThread / Pool | Start, publish, stop and join loops |
| EventLoop | Poll, dispatch, execute queued work |
| EpollPoller | epoll registration and wait |
| Channel | Non-owning FD event callbacks |
| TcpConnection | Own connected socket, buffers and state |
| Socket / Buffer | RAII FD and bounded byte storage |
| WorkerPool | Bounded business tasks |
| TimerQueue | Deadlines and idle detection, later iteration |

## 4. Threading and ownership

One loop per thread. Construct each loop in its owning thread and publish it using a startup barrier. Only that thread may change its channels, poller registrations, connection state and buffers. The server owns loop threads and joins them before destruction. Each IO loop owns a connection registry; external handles are weak references or generation-tagged IDs. Worker tasks carry immutable request data, not raw connection pointers.

## 5. Event dispatch

Use nonblocking CLOEXEC sockets and epoll. ET handlers drain accept/read/write until EAGAIN; retry EINTR where appropriate. If fairness budgets interrupt draining, explicitly schedule continuation without waiting for a new edge. Enable EPOLLOUT only when unsent data exists. Handle EPOLLERR via SO_ERROR, EOF and EPOLLRDHUP; do not discard readable data solely because HUP is present. Defer Channel destruction until the active event batch can no longer reference it.

## 6. Cross-thread tasks

Use a mutex-protected multi-producer queue and nonblocking eventfd per loop. Enqueue before notifying; read the eventfd counter and swap pending tasks into a local batch under lock, then execute outside the lock. Retry EINTR; eventfd write EAGAIN means a wakeup is already pending due to counter saturation. Other errors require lifecycle/error handling. Tasks added during execution must trigger another iteration. Reserve control capacity for close/stop; reject normal submissions after stopping. Never wait synchronously on another loop from an IO callback.

## 7. Connection admission

Acceptor drains accept4 with SOCK_NONBLOCK|SOCK_CLOEXEC. Dispatcher initially uses round-robin among running loops. Transfer the accepted FD via an owning RAII envelope; failed submission closes it exactly once. Target loop creates TcpConnection, registers Channel and publishes the connection only after successful initialization. Handle EMFILE/ENFILE with throttling and a documented recovery policy.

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

## 8. Connection lifecycle

States: Connecting → Connected → Draining → Closed; initialization failure or fatal error may transition directly to Closed. Peer EOF stops reads and permits bounded response draining according to protocol policy. Close is idempotent: disable/remove Channel, cancel timers, invalidate registry identity, close FD once, defer object reclamation until active callbacks finish. Late worker results are dropped using weak handles or generation checks.

## 9. Buffers and protocol

TCP is a byte stream. Keep per-connection input/output buffers with read/write indices and configurable hard limits. Parse complete frames incrementally; retain partial frames and reject oversized lengths before allocating. Handle partial send and EAGAIN by retaining unsent bytes. Suppress SIGPIPE using MSG_NOSIGNAL or an explicit process policy. Application framing is provided through a codec/callback boundary.

## 10. Worker scheduling

Submit immutable requests to a bounded worker queue without blocking IO. Return results to the originating loop through its task queue. Preserve per-connection response order only when required by protocol; use sequence numbers and a bounded reorder buffer, or serialize dependent requests. Define rejection, timeout and cancellation semantics; exceptions must not escape worker entry points.

## 11. Backpressure

Bound connection count, pending handoffs, normal loop tasks, worker tasks, input/output bytes and in-flight requests. At high water mark pause reads or reject work; resume below low water mark and explicitly retry reading in ET mode. At hard limit reject or close according to protocol policy. Never block IO waiting for queue space. Track rejection and slow-client metrics. Exact thresholds require measurement.

## 12. Timers and errors

Later iteration: use monotonic deadlines and a timerfd-driven timer queue or equivalent. Heartbeats belong to protocol policy; idle detection belongs to transport. Cancel timers on close and validate identity in callbacks. Log syscall, errno, connection ID and loop ID; avoid payload secrets and blocking logging. Distinguish transient, connection-local and fatal errors.

## 13. Shutdown

Stop accepting and reject new business work. Keep IO loops alive while accepted worker tasks finish and results drain. Use a deadline and cooperative cancellation; discard late results safely. Close connections on their owner loops, stop and join workers before destroying loop targets, then stop and join loops. A non-cooperative worker cannot be safely force-killed in C++; document escalation policy. Signal handlers must not invoke mutex-based APIs directly; use signalfd or a safe notification mechanism.

## 14. API contract draft

EventLoop: run(), request_stop(), try_post(task), is_owner_thread(). Dispatcher: try_dispatch(owned_fd). TcpConnection: try_send(bytes), shutdown(), force_close(). Public cross-thread methods enqueue work and report admission, not delivery. Owner-only internal methods assert affinity. Final signatures and move-only task representation require detailed design; C++17 std::function cannot directly store move-only captures.

## 15. Configuration and observability

Initial experiment: 1 acceptor, 2 IO loops, 2 workers on the previously discussed 2-vCPU server; not a performance optimum. Configure backlog, connection and queue limits, frame size, watermarks and deadlines. Stage 1 rejects acceptor count other than one. Export queue depth, active connections, accepted/rejected tasks, bytes, latency and errors.

## 16. Testing and acceptance

Unit tests: buffer boundaries, queue wakeups, thread affinity, FD ownership. Integration: fragmented/coalesced frames, partial writes, half-close, reset, FD reuse, concurrent posting, slow clients, overload and shutdown. Stress repeated startup/shutdown and connection churn. Run ASan/UBSan and separate TSan builds. Compare baseline and Stage 1 with identical workloads, record throughput, p99, RSS, CPU and context switches. Acceptance requires no known races, leaks, hangs or unbounded queues in tested scenarios; numerical performance targets remain TBD.

## 17. Migration roadmap

1. Preserve the original prototype and establish CMake/CTest baseline.
2. Fix ThreadPool vector initialization and EventLoop startup publication; verify shutdown.
3. Introduce RAII Socket, Channel lifetime rules and TcpConnection while retaining single Reactor.
4. Extract Acceptor and protocol callbacks.
5. Harden eventfd queue; implement EventLoopThread and pool.
6. Add dispatcher and Main-Sub Reactor; test ownership transfer.
7. Add bounded queues, buffers, shutdown and overload tests before release.
8. Add timers, heartbeat and benchmarks; evaluate Stage 2 only with evidence.

Each increment must compile and pass its regression tests before merging.


