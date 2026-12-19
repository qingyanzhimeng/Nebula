
# Nebula — Software Architecture Document

[English](./SAD.md) | [简体中文](./SAD_CN.md)

---

## Document Information

| Item | Description |
| --- | --- |
| Project | Nebula |
| Document | Software Architecture Document |
| Abbreviation | SAD |
| Document ID | NEBULA-SAD-001 |
| Version | 1.0-draft |
| Status | Draft |
| Related Document | [Software Requirements Specification](../requirements/SRS.md) |

## 1. Introduction

### 1.1 Purpose

This document describes the proposed software architecture of Nebula.

It defines the system structure, module responsibilities,
communication mechanisms, concurrency model, data architecture,
deployment strategy, and architectural evolution.

### 1.2 Design Philosophy

Nebula follows a problem-driven engineering approach.

Engineering problems shall be identified before technical
solutions are selected.

Architectural decisions shall be evaluated through experiments,
implementation, testing, and performance measurements.

### 1.3 Architecture Objectives

- High performance.
- Clear module boundaries.
- Explicit resource ownership.
- Thread safety.
- Reliability and fault isolation.
- Scalability.
- Maintainability and testability.
- Incremental architectural evolution.

## 2. Architecture Principles

1. Single responsibility.
2. High cohesion and low coupling.
3. Dependency inversion.
4. Explicit resource ownership.
5. Explicit thread ownership.
6. Bounded resource consumption.
7. Failure isolation.
8. Observability.
9. Incremental development.
10. Experimental validation.

## 3. Logical Architecture

```mermaid
flowchart TD
    subgraph ClientLayer[Client Layer]
        CLI[CLI Client]
        GUI[Future GUI Client]
    end

    subgraph AccessLayer[Access Layer]
        Gateway[Connection Gateway]
        Auth[Authentication]
    end

    subgraph ApplicationLayer[Application Layer]
        User[User Service]
        Message[Message Service]
        Group[Group Service]
        File[File Service]
    end

    subgraph DataLayer[Data and Storage Layer]
        DB[(Database)]
        Cache[(Session Store)]
        Storage[Distributed Storage]
    end

    subgraph Infrastructure[Shared Infrastructure]
        RPC[RPC Framework]
        Protocol[Protocol Codec]
        Network[Network Library]
        Base[Concurrency and Logging]
    end

    Linux[Linux Operating System]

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

### 3.1 Layer Responsibilities

| Layer | Responsibility |
| --- | --- |
| Client | User interaction and request generation |
| Access | Connection management, authentication and routing |
| Application | Business logic and service coordination |
| Data and Storage | Data persistence and file management |
| Infrastructure | Networking, RPC, concurrency and logging |
| Operating System | System resources and kernel interfaces |

## 4. Architectural Evolution

Nebula shall evolve through incremental releases.

| Version | Architecture |
| --- | --- |
| v0.1.0 | Basic TCP client and server |
| v0.2.0 | Concurrent network library |
| v0.3.0 | Protocol codec and supporting infrastructure |
| v1.0.0 | Modular standalone messaging system |
| v2.0.0 | Distributed messaging services |
| v3.0.0 | Distributed communication and storage |

The initial system shall use a simple architecture.

Distributed components shall be introduced when their engineering
requirements and benefits are understood.

## 5. Network Infrastructure

### 5.1 Objectives

The network library shall provide reusable abstractions for
network communication without depending on application-specific
business logic.

Related requirements:

- FR-NET-001 through FR-NET-010.
- NFR-PERF-001 through NFR-PERF-004.
- NFR-SCAL-001.
- NFR-REL-001.

### 5.2 Proposed Components

| Component | Responsibility |
| --- | --- |
| Socket | RAII-based socket resource management |
| InetAddress | Network address abstraction |
| Channel | File descriptor event registration and callbacks |
| Poller | I/O multiplexing abstraction |
| EpollPoller | Linux epoll implementation |
| EventLoop | Event dispatch and task execution |
| Acceptor | Incoming connection acceptance |
| TcpConnection | TCP connection lifecycle and data transfer |
| TcpServer | Server-side connection coordination |
| Buffer | Network send and receive buffering |
| EventLoopThread | Event loop thread management |
| EventLoopThreadPool | I/O thread management |
| ThreadPool | Independent business task execution |
| TimerQueue | Timeout and scheduled task management |
| AsyncLogger | Asynchronous logging |

### 5.3 Component Relationships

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

This diagram describes proposed component relationships rather
than finalized C++ ownership or inheritance relationships.

### 5.4 Concurrency Model

The target concurrency model is a candidate Main-Sub Reactor
architecture with non-blocking I/O and an independent worker pool.

```mermaid
flowchart TD
    Clients[Multiple Clients]
    Main[Main Reactor - Acceptor]
    IO1[Sub Reactor 1]
    IO2[Sub Reactor 2]
    IO3[Sub Reactor N]
    Workers[Business Worker Pool]

    Clients --> Main
    Main --> IO1
    Main --> IO2
    Main --> IO3
    IO1 <--> Workers
    IO2 <--> Workers
    IO3 <--> Workers
```

The main reactor accepts and distributes connections.

Sub-reactors manage network events and connection state.

Worker threads execute potentially expensive business operations.

Blocking database operations shall not execute directly inside
network event loops.

### 5.5 Thread Ownership

Each TCP connection shall have an owning I/O event loop.

Operations that modify connection state shall execute within
the owning event loop.

Cross-thread operations shall use task submission and event
notification mechanisms.

Candidate Linux mechanisms include:

- epoll.
- eventfd.
- timerfd.
- Non-blocking sockets.

### 5.6 Resource Management

System resources shall have explicit ownership.

RAII shall be used where appropriate for:

- File descriptors.
- Socket resources.
- Locks.
- Memory.
- Thread lifecycle management.

Network buffers and task queues shall have defined limits.

## 6. Communication Protocol

TCP provides an ordered byte stream rather than application
message boundaries.

Nebula shall define an application-level framing protocol.

### 6.1 Proposed Frame Format

| Field | Size |
| --- | --- |
| Magic | 4 bytes |
| Version | 2 bytes |
| Message Type | 2 bytes |
| Body Length | 4 bytes |
| Request ID | 8 bytes |
| Message Body | Variable |

The proposed fixed header size is 20 bytes.

### 6.2 Protocol Requirements

- Explicit byte order.
- Message boundary detection.
- Partial read and write handling.
- Message length validation.
- Protocol version validation.
- Request and response correlation.
- Maximum frame size enforcement.

The final protocol format and serialization mechanism shall be
defined in a separate protocol design document.

## 7. Instant Messaging Architecture

### 7.1 Application Components

| Component | Responsibility |
| --- | --- |
| UserManager | User information management |
| AuthService | User authentication |
| SessionManager | User session and connection management |
| MessageService | Message processing and delivery |
| GroupService | Group management |
| MessageRepository | Persistent message access |
| UserRepository | Persistent user data access |
| PresenceManager | Online status management |
| MessageRouter | Local and remote message routing |

### 7.2 Message Delivery

```mermaid
sequenceDiagram
    participant A as Sender
    participant S as Message Service
    participant DB as Repository
    participant B as Receiver

    A->>S: Send message
    S->>S: Authenticate and validate
    S->>DB: Persist message
    DB-->>S: Commit success
    S-->>A: Server acceptance ACK
    S->>B: Attempt delivery
    B-->>S: Delivery ACK
    S->>DB: Update delivery state
```

If the receiver is offline, the message shall remain available
for subsequent synchronization.

Server acceptance and receiver delivery acknowledgments shall
have distinct semantics.

### 7.3 Message Reliability

Candidate mechanisms include:

- Unique message identifiers.
- Persistent message storage.
- Acknowledgment mechanisms.
- Retry policies.
- Idempotent message processing.
- Duplicate message detection.
- Reconnection synchronization.

The initial design shall target at-least-once delivery attempts
with deduplication rather than claiming exactly-once delivery.

## 8. Distributed Service Architecture

### 8.1 Service Structure

```mermaid
flowchart TD
    C1[Client A]
    C2[Client B]
    G1[Gateway A]
    G2[Gateway B]
    RPC[RPC and Routing]
    U[User Service]
    M[Message Service]
    G[Group Service]
    F[File Service]
    Registry[Service Registry]
    Sessions[(Session Directory)]
    DB[(Database)]
    Storage[Storage Cluster]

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

### 8.2 RPC Framework

Proposed components:

| Component | Responsibility |
| --- | --- |
| RpcClient | Remote request initiation |
| RpcServer | Remote request processing |
| RpcCodec | RPC message encoding and decoding |
| ServiceRegistry | Service registration |
| ServiceDiscovery | Service instance discovery |
| LoadBalancer | Service instance selection |
| ConnectionPool | Connection reuse |
| TimeoutManager | Request timeout management |
| RequestContext | Request correlation and context |

### 8.3 Distributed Failure Handling

The architecture shall account for:

- Network failures.
- Service crashes.
- Request timeouts.
- Duplicate requests.
- Stale service discovery information.
- Partial operation failures.

A timeout shall not be interpreted as proof that a remote
operation was never executed.

Retry policies must consider operation idempotency.

## 9. Distributed Storage Architecture

### 9.1 Storage Structure

```mermaid
flowchart TD
    Client[Storage Client]
    Meta[Metadata Server]
    D1[DataNode A]
    D2[DataNode B]
    D3[DataNode C]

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

The metadata server manages the control plane.

Storage nodes manage the data plane.

### 9.2 Metadata Server

Responsibilities:

- File namespace management.
- File metadata persistence.
- Block location management.
- Replica state management.
- Storage node health monitoring.
- Data placement and recovery coordination.

### 9.3 Storage Nodes

Responsibilities:

- File block storage.
- File block reading and writing.
- Data integrity verification.
- Replica transfer.
- Heartbeat reporting.
- Storage capacity reporting.

### 9.4 File Upload

```mermaid
sequenceDiagram
    participant C as Client
    participant M as Metadata Server
    participant D1 as Primary DataNode
    participant D2 as Replica DataNode

    C->>M: Request upload
    M-->>C: Upload ID and block locations
    C->>D1: Upload block
    D1->>D2: Replicate block
    D2-->>D1: Durable write ACK
    D1-->>C: Block ACK
    C->>M: Request commit
    M->>D1: Verify block and replica state
    D1-->>M: Replica status
    M-->>C: File committed
```

Metadata shall be committed durably before reporting successful
file completion.

### 9.5 Storage Consistency

The initial distributed storage design proposes immutable
committed files.

Updates may create new file versions.

Replica placement, replication guarantees, incomplete upload
cleanup, and metadata recovery require separate detailed designs.

## 10. Data Architecture

| Data Category | Candidate Storage |
| --- | --- |
| User information | Relational database |
| Chat messages | Relational database |
| Group information | Relational database |
| User sessions | Memory or Redis |
| Service registry | Static configuration or registry service |
| File metadata | Relational or dedicated metadata storage |
| File blocks | Linux filesystem |
| System logs | Local log files |
| Runtime metrics | In-memory statistics or monitoring system |

Business modules shall access persistent data through clearly
defined repository interfaces.

Database selection remains subject to technical evaluation.

## 11. Development Architecture

### 11.1 Repository Structure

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

Directories shall be introduced when corresponding components
are implemented.

### 11.2 Module Dependencies

```mermaid
flowchart TD
    Apps[Applications]
    IM[nebula_im]
    Storage[nebula_storage]
    RPC[nebula_rpc]
    Protocol[nebula_protocol]
    Net[nebula_net]
    Base[nebula_base]
    Linux[Linux and Standard Library]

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

Lower-level infrastructure shall not depend on higher-level
business modules.

The diagram represents proposed dependencies for the target
architecture, not mandatory dependencies for early releases.

### 11.3 Build System

CMake is the proposed build system.

Candidate build targets:

- nebula_base
- nebula_net
- nebula_protocol
- nebula_rpc
- nebula_im
- nebula_storage
- nebula_server
- nebula_client

## 12. Deployment Architecture

### 12.1 Standalone Deployment

The initial system shall run on a single Linux development machine.

```mermaid
flowchart TD
    subgraph Host[Linux Host]
        C1[Client A]
        C2[Client B]
        S[Nebula Server]
        DB[(Database)]
        FS[(Local Filesystem)]

        C1 --> S
        C2 --> S
        S --> DB
        S --> FS
    end
```

### 12.2 Distributed Deployment

Later releases shall support multiple service and storage nodes.

Processes, containers, and virtual machines may be used to
simulate distributed environments.

Physical host failure tolerance requires testing across
independent failure domains.

## 13. Security Architecture

The system shall address:

- Authentication and authorization.
- Secure password hashing.
- Protocol input validation.
- Maximum request and buffer limits.
- File access control.
- Sensitive configuration management.
- Transport encryption before public deployment.

Detailed threat models and security mechanisms shall be defined
for each subsystem.

## 14. Observability and Testing

The system shall support:

- Structured logging.
- Connection statistics.
- Request latency measurement.
- Throughput measurement.
- Memory and CPU usage monitoring.
- Unit and integration testing.
- Concurrent workload testing.
- Fault injection testing.
- Resource leak detection.

Candidate development tools include:

- GDB.
- AddressSanitizer.
- UndefinedBehaviorSanitizer.
- ThreadSanitizer.
- Valgrind.
- perf.
- strace.

## 15. Architecture Decision Records

Important technical decisions shall be documented using ADRs.

| ADR | Decision Topic | Status |
| --- | --- | --- |
| ADR-001 | C++ language standard | Proposed |
| ADR-002 | I/O multiplexing model | Proposed |
| ADR-003 | Network concurrency model | Proposed |
| ADR-004 | Network buffer design | Proposed |
| ADR-005 | Timer implementation | Proposed |
| ADR-006 | Logging architecture | Proposed |
| ADR-007 | Message framing protocol | Proposed |
| ADR-008 | Serialization mechanism | Proposed |
| ADR-009 | Message reliability | Proposed |
| ADR-010 | Database selection | Proposed |
| ADR-011 | Service discovery | Proposed |
| ADR-012 | Load balancing | Proposed |
| ADR-013 | Data placement | Proposed |
| ADR-014 | Data replication | Proposed |
| ADR-015 | Metadata high availability | Proposed |

Each ADR shall record the engineering context, alternatives,
experiments, selected solution, and consequences.

## 16. Requirements Traceability

| Requirement | Architecture Component |
| --- | --- |
| FR-NET-001 | Socket, Acceptor, TcpConnection |
| FR-NET-002 | Poller, EventLoop |
| FR-NET-004 | Protocol Codec |
| FR-NET-006 | TimerQueue |
| FR-NET-009 | Buffer and bounded task queues |
| FR-IM-003 | MessageRepository |
| FR-IM-005 | MessageService |
| FR-IM-008 | MessageRouter |
| FR-DIST-002 | RPC Framework |
| FR-DIST-003 | ServiceDiscovery |
| FR-STORAGE-002 | MetadataServer |
| FR-STORAGE-003 | ReplicaManager |
| NFR-REL-001 | RAII and resource management |
| NFR-SCAL-001 | Concurrent network architecture |

This table provides initial traceability and shall be expanded
during detailed design.

## 17. Architectural Risks

| Risk | Mitigation |
| --- | --- |
| Excessive project complexity | Incremental development |
| Premature optimization | Establish measurable baselines |
| Resource leaks | RAII and sanitizer testing |
| Data races | Explicit thread ownership |
| Unbounded memory growth | Resource limits and backpressure |
| Duplicate remote operations | Idempotency and request identifiers |
| Metadata single point of failure | Recovery mechanisms and future HA |
| Unverified performance claims | Reproducible benchmarks |

## 18. Architecture Validation

Architectural decisions shall be validated through:

1. Problem analysis.
2. Alternative solution research.
3. Prototype implementation.
4. Correctness testing.
5. Performance measurement.
6. Trade-off evaluation.
7. Architecture decision recording.

No candidate architecture shall be considered validated solely
because it appears in this document.

## 19. Revision History

| Version | Description |
| --- | --- |
| 1.0-draft | Initial software architecture design |

---

Nebula — Understand the problem, evaluate the technology,
and build the system incrementally.
