# Nebula---A-high-performance-distributed-communication-and-storage-system-based-on-C++.
Nebula is a high-performance distributed communication and storage system built with C++ on Linux, designed to support real-time messaging, reliable file transfer, and distributed storage through a modular and scalable architecture.

# Nebula

**A High-Performance Distributed Communication and Storage System Based on C++ and Linux**

[English](README.md) | [简体中文](README_CN.md)

![Language](https://img.shields.io/badge/Language-C%2B%2B17-blue)
![Platform](https://img.shields.io/badge/Platform-Linux-orange)
![Build](https://img.shields.io/badge/Build-CMake-green)
![Version](https://img.shields.io/badge/Version-v0.0.1-blue)
![Status](https://img.shields.io/badge/Status-Planning-yellow)

## 1. Project Overview

Nebula is a high-performance distributed communication
and storage system designed for Linux and built with
modern C++.

The project aims to provide real-time messaging,
reliable file transfer, distributed file storage,
and scalable communication services through a
modular and extensible architecture.

Nebula is also a long-term engineering and learning
project focused on exploring the principles and
practical implementation of Linux system programming,
network programming, concurrent programming,
distributed systems, and high-performance
server-side development.

Rather than introducing complex technologies from
the beginning, Nebula follows an incremental
development approach, evolving its architecture
by identifying and solving real engineering problems.

## 2. Design Goals

- High Performance
  - Efficient network communication.
  - High-concurrency connection management.
  - Low-latency message processing.
  - Efficient utilization of system resources.

- Reliability
  - Reliable message delivery.
  - Persistent data storage.
  - Fault detection and recovery.
  - Data integrity verification.

- Scalability
  - Horizontal service expansion.
  - Distributed service communication.
  - Load balancing and service discovery.

- Maintainability
  - Modular architecture.
  - Clear interface definitions.
  - Comprehensive documentation.
  - Automated testing and continuous improvement.

## 3. Planned Features

### 3.1 Network Infrastructure

- TCP client and server.
- Non-blocking network I/O.
- I/O multiplexing.
- Multi-threaded Reactor architecture.
- Connection lifecycle management.
- Dynamic network buffers.
- Thread pool and task scheduling.
- Timer and heartbeat mechanisms.
- Asynchronous logging.
- Backpressure and graceful shutdown.

### 3.2 Instant Messaging

- User registration and authentication.
- Private messaging.
- Group messaging.
- Online presence management.
- Offline message storage.
- Message acknowledgement and retry.
- Message deduplication.
- Message history and synchronization.
- Automatic reconnection.

### 3.3 Distributed Communication

- Custom RPC framework.
- Protocol serialization and deserialization.
- Service registration and discovery.
- Cross-node message routing.
- Load balancing.
- Timeout and failure handling.
- Distributed service monitoring.

### 3.4 Distributed File Storage

- File upload and download.
- File chunking and streaming.
- Resumable file transfer.
- File integrity verification.
- Distributed metadata management.
- Multi-replica storage.
- Storage node health monitoring.
- Replica recovery and data rebalancing.

## 4. System Architecture

The following diagram represents the planned
logical architecture of Nebula.

```mermaid
flowchart TD
    Client[Client Applications]
    Gateway[Access Gateway]

    User[User Service]
    Message[Message Service]
    Group[Group Service]
    File[File Service]

    DB[(MySQL)]
    Cache[(Redis)]
    Storage[Distributed Storage Cluster]

    Infra[Shared Infrastructure]
    Network[High-Performance Network Library]
    Linux[Linux Operating System]

    Client --> Gateway
    Gateway --> User
    Gateway --> Message
    Gateway --> Group
    Gateway --> File

    User --> DB
    Message --> DB
    Message --> Cache
    Group --> DB
    File --> Storage

    Gateway -.-> Infra
    User -.-> Infra
    Message -.-> Infra
    Group -.-> Infra
    File -.-> Infra
    Storage -.-> Infra

    Infra --> Network
    Network --> Linux
```

The architecture will evolve gradually throughout
the development process.

## 5. Proposed Technology Stack

| Category | Technologies |
| --- | --- |
| Language | C++17 / C++20 |
| Operating System | Linux |
| Build System | CMake |
| Network Programming | TCP/IP, Socket, epoll |
| Network Architecture | Reactor |
| Concurrent Programming | Thread Pool, Mutex, Atomic |
| System Programming | POSIX, eventfd, timerfd, mmap |
| Serialization | Protocol Buffers |
| Database | MySQL |
| Cache | Redis |
| Testing | GoogleTest, Sanitizers |
| Debugging | GDB, Valgrind |
| Performance Analysis | perf, FlameGraph |
| Deployment | Docker |
| Version Control | Git, GitHub |

Technology choices are provisional and will be
evaluated according to actual engineering requirements.

## 6. Planned Project Structure

```text
Nebula/
├── apps/
│   ├── client/
│   └── server/
├── include/
│   └── nebula/
├── src/
│   ├── base/
│   ├── net/
│   ├── protocol/
│   ├── rpc/
│   ├── im/
│   └── storage/
├── tests/
├── benchmarks/
├── examples/
├── configs/
├── scripts/
├── docs/
├── CMakeLists.txt
├── README.md
├── README_CN.md
├── LICENSE
└── .gitignore
```

This directory structure is a proposed design
and will be introduced incrementally.

## 7. Development Roadmap

| Version | Milestone | Status |
| --- | --- | --- |
| v0.0.1 | Project initialization and planning | In Progress |
| v0.1.0 | Basic TCP communication | Planned |
| v0.2.0 | High-performance network library | Planned |
| v1.0.0 | Standalone instant messaging system | Planned |
| v2.0.0 | RPC and distributed messaging | Planned |
| v3.0.0 | Distributed communication and storage | Planned |

## 8. Engineering Methodology

Nebula follows a problem-driven development approach:

```text
Requirements
    |
Problem Identification
    |
Principle Analysis
    |
Solution Comparison
    |
Architecture Design
    |
Implementation
    |
Testing and Benchmarking
    |
Review and Optimization
```

For each engineering problem, the project aims
to understand:

- Why does the problem occur?
- What are the possible solutions?
- What are their advantages and limitations?
- Why is a particular solution selected?
- How can correctness and performance be verified?

The goal is not simply to use advanced technologies,
but to understand the problems they solve and
the trade-offs they introduce.

## 9. Engineering Documentation

The project will maintain documentation covering:

- Project overview.
- Software requirements specification.
- System architecture.
- Module and interface design.
- Communication protocol design.
- Development roadmap.
- Testing and performance reports.
- Architecture decision records.
- Engineering problems and technical notes.

## 10. Build and Usage

Nebula is currently in the project planning and
initialization stage.

Build instructions, deployment procedures, and
usage examples will be provided as the corresponding
modules become available.

## 11. References

The project will study the design principles of
established open-source systems, including:

- [Muduo](https://github.com/chenshuo/muduo)
- [brpc](https://github.com/apache/brpc)
- [Redis](https://github.com/redis/redis)
- [RocksDB](https://github.com/facebook/rocksdb)
- [etcd](https://github.com/etcd-io/etcd)
- [Ceph](https://github.com/ceph/ceph)

These projects serve as learning references rather
than a commitment to adopt their implementations.

## 12. License

See the [LICENSE](LICENSE) file for licensing details.

---

**Build from fundamentals. Learn through engineering.
Evolve through iteration.**
