
# Nebula（星云）

**基于 C++ 和 Linux 的高性能分布式通信与存储系统**

[English](README.md) | [简体中文](README_CN.md)

![Language](https://img.shields.io/badge/Language-C%2B%2B17-blue)
![Platform](https://img.shields.io/badge/Platform-Linux-orange)
![Build](https://img.shields.io/badge/Build-CMake-green)
![Version](https://img.shields.io/badge/Version-v0.0.1-blue)
![Status](https://img.shields.io/badge/Status-Planning-yellow)

## 1. 项目简介

Nebula 是一个面向 Linux 平台、采用现代 C++
开发的高性能分布式通信与存储系统。

项目旨在通过模块化、可扩展的系统架构，实现实时消息通信、
可靠文件传输、分布式文件存储以及可水平扩展的通信服务。

Nebula 同时也是一个长期的软件工程实践与技术学习项目，
主要围绕 Linux 系统编程、网络编程、并发编程、
分布式系统以及高性能服务端开发等领域展开，
深入研究相关技术的基本原理、设计思想和工程实现。

项目不会在开发初期盲目引入复杂技术，
而是采用渐进式开发方式，通过发现、分析和解决实际工程问题，
不断推动系统架构演进。

## 2. 项目设计目标

### 高性能（High Performance）

- 高效的网络通信。
- 高并发连接管理。
- 低延迟消息处理。
- 高效利用系统资源。

### 高可靠性（Reliability）

- 可靠的消息投递机制。
- 数据持久化存储。
- 故障检测与恢复。
- 数据完整性校验。

### 可扩展性（Scalability）

- 服务水平扩展。
- 分布式服务通信。
- 负载均衡与服务发现。

### 可维护性（Maintainability）

- 模块化系统架构。
- 清晰的模块接口定义。
- 完善的项目开发文档。
- 自动化测试与持续改进。

## 3. 系统规划功能

### 3.1 网络基础设施

- TCP 客户端与服务端。
- 非阻塞网络 IO。
- IO 多路复用。
- 多线程 Reactor 网络模型。
- 网络连接生命周期管理。
- 动态网络缓冲区。
- 线程池与任务调度。
- 定时器与心跳检测机制。
- 异步日志系统。
- 背压控制与优雅停机。

### 3.2 即时通讯系统

- 用户注册与身份认证。
- 用户单聊。
- 用户群聊。
- 用户在线状态管理。
- 离线消息存储。
- 消息确认与重试。
- 消息去重。
- 历史消息查询与同步。
- 断线自动重连。

### 3.3 分布式通信系统

- 自定义 RPC 框架。
- 协议序列化与反序列化。
- 服务注册与发现。
- 跨节点消息路由。
- 负载均衡。
- 超时控制与故障处理。
- 分布式服务监控。

### 3.4 分布式文件存储系统

- 文件上传与下载。
- 文件分块与流式传输。
- 文件断点续传。
- 文件完整性校验。
- 分布式元数据管理。
- 多副本存储机制。
- 存储节点健康状态监控。
- 副本恢复与数据再平衡。

## 4. 系统总体架构

以下为 Nebula 规划中的逻辑架构。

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

系统架构将随着项目开发逐步演进，
而不是在项目初期一次性实现所有模块。

## 5. 候选技术栈

| 技术领域 | 候选技术 |
| --- | --- |
| 编程语言 | C++17 / C++20 |
| 操作系统 | Linux |
| 构建系统 | CMake |
| 网络编程 | TCP/IP、Socket、epoll |
| 网络架构 | Reactor |
| 并发编程 | 线程池、Mutex、Atomic |
| 系统编程 | POSIX、eventfd、timerfd、mmap |
| 序列化 | Protocol Buffers |
| 数据库 | MySQL |
| 缓存 | Redis |
| 软件测试 | GoogleTest、Sanitizers |
| 程序调试 | GDB、Valgrind |
| 性能分析 | perf、FlameGraph |
| 系统部署 | Docker |
| 版本管理 | Git、GitHub |

以上技术均为初步候选方案，
具体技术选型将根据实际工程需求进行分析和确定。

## 6. 规划项目目录结构

```text
Nebula/
├── apps/                 # 应用程序
│   ├── client/           # 客户端
│   └── server/           # 服务端
├── include/
│   └── nebula/           # 公共头文件
├── src/
│   ├── base/             # 基础公共组件
│   ├── net/              # 网络通信库
│   ├── protocol/         # 通信协议
│   ├── rpc/              # RPC 框架
│   ├── im/               # 即时通讯模块
│   └── storage/          # 分布式存储模块
├── tests/                # 测试代码
├── benchmarks/           # 性能测试
├── examples/             # 使用示例
├── configs/              # 配置文件
├── scripts/              # 自动化脚本
├── docs/                 # 项目开发文档
├── CMakeLists.txt        # CMake 构建配置
├── README.md             # 英文项目说明
├── README_CN.md          # 中文项目说明
├── LICENSE               # 项目许可证
└── .gitignore            # Git 忽略规则
```

以上目录结构为初步规划，
将在实际开发过程中逐步建立和完善。

## 7. 项目开发路线

| 版本 | 开发里程碑 | 状态 |
| --- | --- | --- |
| v0.0.1 | 项目初始化与总体规划 | 进行中 |
| v0.1.0 | 基础 TCP 网络通信 | 待开发 |
| v0.2.0 | 高性能网络通信库 | 待开发 |
| v1.0.0 | 单体即时通讯系统 | 待开发 |
| v2.0.0 | RPC 与分布式即时通讯 | 待开发 |
| v3.0.0 | 分布式通信与存储系统 | 待开发 |

## 8. 项目开发方法论

Nebula 采用以实际工程问题为驱动的开发方式。

```text
需求分析
   |
发现工程问题
   |
技术原理分析
   |
解决方案对比
   |
系统架构设计
   |
编码实现
   |
测试与性能分析
   |
技术复盘与优化
```

针对每一个工程问题，项目开发过程中需要明确：

- 为什么会出现这个问题？
- 有哪些可行的解决方案？
- 不同方案的优缺点是什么？
- 为什么选择当前的技术方案？
- 如何验证方案的正确性与性能？

项目的目标不仅仅是使用先进技术，
更重要的是理解这些技术解决了什么问题，
以及它们在工程实践中带来的设计取舍。

## 9. 项目工程文档

项目开发过程中将持续维护以下文档：

- 项目总体设计纲要。
- 软件需求规格说明书。
- 系统总体架构设计。
- 模块详细设计与接口说明。
- 应用层通信协议设计。
- 项目开发路线与里程碑。
- 软件测试与性能测试报告。
- 架构设计决策记录。
- 工程技术难题与学习笔记。

## 10. 编译与运行

Nebula 目前处于项目立项与初始化阶段。

相关编译方式、部署流程以及使用示例，
将在对应功能模块开发完成后逐步补充。

## 11. 参考项目

项目开发过程中将学习以下优秀开源项目的设计思想：

- [Muduo](https://github.com/chenshuo/muduo)
- [brpc](https://github.com/apache/brpc)
- [Redis](https://github.com/redis/redis)
- [RocksDB](https://github.com/facebook/rocksdb)
- [etcd](https://github.com/etcd-io/etcd)
- [Ceph](https://github.com/ceph/ceph)

以上项目作为技术学习与架构设计的参考，
并不代表 Nebula 将直接采用其实现。

## 12. 开源许可证

有关项目许可证的详细信息，请参阅 [LICENSE](LICENSE)。

---

**立足底层原理，深入工程实践，持续迭代演进。**
