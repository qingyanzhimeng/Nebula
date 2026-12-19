# ADR-002: Reactor Network Model

Version: 1.0.0 | Status: Accepted

[中文](ADR-002-reactor-network-model_CN.md)

## 1. Status

Accepted for Stage 1; implementation and performance validation are pending.

## 2. Context

The existing C++17 Linux prototype uses a single Reactor, epoll ET, Channel, EventLoop, eventfd, pending callbacks and a business thread pool. TcpServer combines acceptance, connection state and application logic. Static review identified thread initialization, thread affinity and callback lifetime risks.

## 3. Decision drivers

Correctness, reuse of existing code, independent scaling of acceptance, IO and computation, bounded resource consumption, testability and incremental delivery.

## 4. Alternatives

| Model | Benefit | Cost |
|---|---|---|
| Single Reactor + workers | Simple ownership | One IO loop limits parallelism |
| Main-Sub Reactor + workers | Parallel IO, clear ownership | Cross-thread handoff |
| Multiple acceptors + IO reactors | Independent ingress scaling | More queues and contention |
| SO_REUSEPORT combined accept/IO | Fewer handoffs | Less independent scaling |

## 5. Decision

Stage 1 uses one Main Reactor for acceptance, N Sub Reactors for established connections, and M business workers. Each EventLoop belongs to one thread; each connection belongs to one IO loop throughout its lifetime. Cross-thread work is queued and signaled via eventfd. Round-robin and ET are initial implementation choices subject to validation. Worker threads must not mutate connection internals.

```mermaid
flowchart TD
    C[Clients] --> A[Main Reactor / Acceptor]
    A --> D[Dispatcher]
    D --> I1[IO Reactor 1]
    D --> I2[IO Reactor N]
    I1 <--> W[Worker Pool]
    I2 <--> W
```

## 6. Rationale and consequences

Separating IO from acceptance enables parallel processing on multiple cores without sharing mutable connection state. eventfd wakes blocked epoll_wait; a mutex or equivalent synchronization protects the queue, not eventfd itself. Costs include scheduling overhead, ownership transfer, shutdown coordination and potential load imbalance. A single acceptor is not necessarily a bottleneck because TCP handshakes occur in the kernel.

## 7. Future evolution

Stage 2 investigates multiple independent listening sockets using SO_REUSEPORT, shared listening sockets with EPOLLEXCLUSIVE where applicable, and combined accept/IO loops. Keep Acceptor and Dispatcher independent; support multiple producers and bounded admission. Select a model only after measuring connection churn, accept queue pressure, CPU saturation and handoff overhead. No Stage 2 implementation is required now.

## 8. Validation and review

Compare single and Main-Sub Reactor under identical workloads. Measure connections/s, messages/s, p50/p99 latency, CPU, RSS, context switches and failures. Require lifecycle, partial IO, overload and shutdown tests; run ASan/UBSan and separate TSan builds. No throughput target is claimed before baseline measurements. Revisit this ADR when evidence shows ingress or dispatch saturation.


