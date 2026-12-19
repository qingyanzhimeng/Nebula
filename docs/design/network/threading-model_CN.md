# Nebula 线程模型详细设计

**NDD-TM-001 · V1.0 · Revision 09**

状态：设计审查通过；实现待验证。关联 ADR-002、NDD、Component Design。

## 1. 目标与范围

Linux/C++17，独立 Acceptor Reactor、多 IO Reactor、上层 WorkerPool。主线程负责生命周期；线程数量独立配置。

## 2. 线程归属

每个 Reactor 固定一个线程，owner 创建、运行、销毁 EventLoop，构造时保存线程 ID。Channel、Poller、连接状态仅 owner 操作。

## 3. 所有权

EventLoopThread 管理线程；EventLoopThreadPool 管理多个线程，不负责负载均衡。EventLoop 与可复制 EventLoopHandle 共享 LoopPostingState，后者不拥有 EventLoop。旧 Handle 在端点关闭后安全拒绝投递。

## 4. 启动协议

Mutex + condition_variable 等待持久启动结果。完成 epoll、eventfd、唤醒 Channel 注册及接纳初始化后发布 Handle。失败保存异常并通知；启动取消也必须终结等待。wait 返回仍持锁。

## 5. 状态机

StartupResult: Pending→Succeeded/Failed，结果不可逆。ThreadState: Created→Starting→Running→Stopping→Stopped，故障可进入 Failed。Stopped 不等于 joined。PostingState: NotReady→Accepting→Draining→Closed。三者独立。

## 6. MPSC 队列

每个 Loop 独立 vector + mutex。状态检查、容量检查、入队、计数、唤醒采用同一同步协议。成功入队后计数增加。锁内 swap，锁外执行，禁止锁内调用用户任务或可能重入的析构。

## 7. eventfd

EFD_NONBLOCK | EFD_CLOEXEC，普通计数模式。先入队再写 uint64_t 1；计数不等于任务数。EINTR 重试，写 EAGAIN 表示已有可读通知。其他错误不得忽略。写入与关闭同锁，禁止锁外使用缓存 FD。owner 安全点注销 Channel 后关闭并失效 FD。

## 8. 执行语义

Handle::try_post 始终入队。EventLoop 的 run_in_loop 仅 owner 调用，可同步执行；queue_in_loop 延迟执行。禁止立即物理销毁导致重入悬空访问。

## 9. 公平性与容量

持久本地 vector 与游标，先完成旧批次再 swap。数量/时间混合预算，非抢占；128 个/2ms 仅示例。Outstanding=共享等待+本地未执行+正在执行。接纳加一，完成/失败/取消恰好减一，swap 不改变计数。RAII 管理额度；TaskEnvelope/TaskPermit 为候选。数量限制不等于字节限制。

## 10. 主循环

有可执行工作时 poll timeout=0，否则 -1（定时器接入 epoll 的前提下）。处理活跃事件、清理安全点、获取/继续批次、预算内执行、清理及退出检查。共享队列检查同步，eventfd 弥合检查到等待的竞争。

## 11. 异常与停止

普通可恢复异常隔离并归还额度，继续其他任务；内部不可恢复故障报告并安全退出。独立幂等 request_stop 不占普通额度，同锁关闭接纳并唤醒。Draining 拒绝新增普通任务，包括 owner；存量执行至终结，必要清理由 owner 私有机制完成。退出需无未完成任务、回调及清理。服务器级停机须先协调 Acceptor、WorkerPool、Session 与输出排空。

## 12. 线程池管理

串行启动，全部成功才发布池可用状态。部分失败停止并 join 已启动线程，清理失败线程并报告失败。先向全部线程请求停止，再逐个 join。request_stop 线程安全；start/join 管理线程独占，禁止 self-join 和并发 join。EventLoopThread 一次性生命周期。

## 13. 接口与待决问题

草案：EventLoopThread::start()->EventLoopHandle；request_stop()；join()。Handle::try_post(Task) 返回接纳结果；request_stop()。EventLoop::run/update_channel/remove_channel/run_in_loop/queue_in_loop 均 owner-only。move-only Task 封装、TaskPermit 实现、启动取消竞争、不可恢复唤醒错误、故障传播及预算参数尚待细化。接纳成功不代表业务成功。

## 14. 验证计划

| ID | Test |
|---|---|
| TM-T01 | 启动发布 |
| TM-T02 | 初始化失败与取消 |
| TM-T03 | 线程归属 |
| TM-T04 | MPSC 无丢失重复 |
| TM-T05 | 空闲唤醒 |
| TM-T06 | 批量交换 |
| TM-T07 | 递归投递 |
| TM-T08 | 容量限制 |
| TM-T09 | 异常取消额度归还 |
| TM-T10 | 执行预算 |
| TM-T11 | 满队列停止 |
| TM-T12 | Draining 拒绝 |
| TM-T13 | 旧 Handle |
| TM-T14 | 关闭与 FD 复用竞争 |
| TM-T15 | 启动回滚 |
| TM-T16 | 重复停止 |
| TM-T17 | 非法线程调用 |
| TM-T18 | 自我 join 防护 |

使用 CTest、独立 ASan/TSan 构建、UBSan、GDB、strace。尚未执行测试。下一阶段 Event Dispatching；需同步审查 Component Design 与 ADR/NDD，本文未修改原文件。
