# Nebula 网络详细设计：事件分发机制

**NDD-ED-001 · V1.0 · Linux / C++17**

## 1. 目标与范围

本文为 NDD-ED-001 V1.0，设计审查通过，实施待验证。Linux/C++17；单 Main Reactor、多 IO Reactor，每个 EventLoop 固定 owner thread。业务线程只通过 EventLoopHandle 投递。本文指导 Reactor Core，不定义完整 TCP 或业务协议。

## 2. 组件职责

UniqueFd 独占 FD；Channel 非拥有、维护关注状态与回调；EpollPoller 管理 epoll 实例、非拥有注册表及状态提交；EventLoop 管理线程检查、调度和安全点。Socket 组合 UniqueFd。资源拥有者解释具体 IO 错误。

## 3. UniqueFd 所有权

FD 0 合法，-1 无效。禁止复制，支持 noexcept 移动。移动构造使源失效；移动赋值关闭目标旧资源后接管源，自移动保持不变。get 仅借用；release 返回原 FD 并置 -1，不关闭；reset 关闭旧 FD 并接管新 FD，reset(get()) 无操作。析构不抛异常；Linux close 失败不得盲目重试。禁止外部关闭借用 FD 或未经管理的 dup。RAII 不替代 epoll 注销。

```cpp
class UniqueFd {
public:
    UniqueFd() noexcept = default;
    explicit UniqueFd(int fd) noexcept;
    ~UniqueFd() noexcept;
    UniqueFd(const UniqueFd&) = delete;
    UniqueFd& operator=(const UniqueFd&) = delete;
    UniqueFd(UniqueFd&&) noexcept;
    UniqueFd& operator=(UniqueFd&&) noexcept;
    [[nodiscard]] int get() const noexcept;
    [[nodiscard]] bool valid() const noexcept;
    [[nodiscard]] int release() noexcept;
    void reset(int fd = -1) noexcept;
private:
    int fd_ = -1;
};
```

## 4. Channel 与事件记录

Channel 禁止复制移动，data.ptr 地址稳定。保存 owner_loop、fd、trigger_mode、events、registration_state、registration_epoch、removed、pending_continuations 及读写错误挂断回调。ActiveEvent 保存 channel 指针、revents、epoch，不在 Channel 保存返回掩码。所有状态访问遵循 owner-thread 契约。

```cpp
enum class TriggerMode { LevelTriggered, EdgeTriggered };
enum class RegistrationState { New, Added, Deleted };
enum class IoResult { NoContinuation, NeedContinuation };
struct ActiveEvent {
    Channel* channel;
    uint32_t revents;
    uint64_t registration_epoch;
};
using IoCallback = std::function<IoResult()>;
using EventCallback = std::function<void()>;
```

## 5. 注册状态机

New 未跟踪；Added 内核注册且用户态跟踪；Deleted 已注销但仍跟踪。removed 独立且终止，不允许重新注册。remove 成功清除跟踪。unordered_map<int, Channel*> 不拥有对象，检查重复 FD 与归属。

| Current | Candidate | Operation | Success |
|---|---|---|---|
| New | 0 | None | New |
| New | nonzero | ADD | Added |
| Added | unchanged | None | Added |
| Added | changed, nonzero | MOD | Added |
| Added | 0 | DEL | Deleted |
| Deleted | nonzero | ADD | Added |
| Deleted | 0 | None | Deleted |

## 6. 候选状态提交

Channel 计算候选掩码，不直接修改已提交状态。enable_writing: events | EPOLLOUT；disable_writing: events & ~EPOLLOUT。EventLoop 检查归属；Poller 生成 UpdatePlan（掩码、状态、操作、代际更新）。相同掩码剪枝。New ADD 前准备 map 记录，失败撤销；Deleted ADD 复用记录。系统调用成功后通过 friend 权限无异常提交；失败保留旧状态并报告。EEXIST/ENOENT 不自动切换操作。取消关注成功后才取消延续。

## 7. 注册代际

成功 ADD 增加 epoch，MOD 不变。Poller 提取事件时保存代际。分发前及每次回调后检查对象存活、removed、Added、epoch 和当前关注。DEL 后 ADD 不执行旧事件。代际检查不能保护悬空指针；依赖安全点和单线程 poll/ctl。

## 8. EpollPoller 与错误返回

epoll_create1(EPOLL_CLOEXEC)，UniqueFd 持有。事件 vector 满时倍增至配置上限；64/4096 仅示例。maxevents 不限制注册总数。建议 poll 前预留 ActiveEvent 空间，避免取出 ET 事件后分配失败；提取后扩容，失败保留旧缓冲区。EINTR 返回 Interrupted 由 Loop 重新调度；其他错误 Failed，不无限重试。立即保存 errno。

```cpp
enum class PollStatus { Ready, Timeout, Interrupted, Failed };
struct PollResult { PollStatus status; int event_count; int error_code; };
enum class UpdateStatus { Success, NoChange, InvalidState, SystemError };
struct UpdateResult { UpdateStatus status; int error_code; };
// Candidate EpollPoller methods:
PollResult poll(int timeout, std::vector<ActiveEvent>& output);
UpdateResult update_channel(Channel*, uint32_t new_events);
UpdateResult remove_channel(Channel*);
bool has_channel(const Channel*) const noexcept;
```

## 9. ET/LT 与 IO

TCP listen/connected 使用 ET，eventfd LT，timerfd 暂定 LT。EPOLLET 独立于普通关注掩码。非阻塞 accept4 使用 NONBLOCK/CLOEXEC；recv/send/accept EINTR 在预算内重试，EAGAIN 等待内核。send 使用 MSG_NOSIGNAL，处理部分写，输出空取消 OUT。非零长度 recv 返回 0 确认 EOF，取消 IN/RDHUP，不自动关闭写方向。

## 10. 事件分发顺序

Error → Read → Hangup → Write。ERR 由资源回调解释，Socket 查询 SO_ERROR；IN|RDHUP 合并读回调，RDHUP 不默认用于通用 FD。HUP 不等于立即销毁，允许处理残留数据；暂停读取或合并延续时不能丢失终止提示，具体 TCP 策略待定。OUT 必须仍被关注。ERR/HUP 不受普通掩码过滤。回调逻辑删除或改变代际后停止旧事件分发。

## 11. IO Continuation

owner-only deque 保存 Channel* 与 Read/Write；accept 属于 Read。每方向一个 pending 标记，入队成功后置位，出队先清位，验证状态，未完成入队尾。相同方向内核事件合并，其他方向及 ERR/HUP 仍处理。取消关注遍历删除对应项；remove 取消全部。NoContinuation 表示 EAGAIN、EOF、输出空、暂停或关闭；NeedContinuation 表示预算耗尽仍需探测。ET 恢复读取主动安排 Read。分配失败不得静默丢弃。建议每阶段限制初始队列长度及数量/时间预算。

## 12. 调度与公平性

五类工作：ActiveEvent 批次及游标、IO 延续、共享 pending_tasks、local_tasks、Deferred Cleanup。每个 Channel 与各阶段均有预算，字节/次数/单调时间可组合。未消费批次不得覆盖或丢弃；完成后才 poll 新批次。无工作才阻塞，有工作 timeout=0。停止请求纳入阻塞前检查。普通任务沿用 MPSC vector+mutex+swap、总 outstanding 配额、独立 stop 唤醒。预算不保证硬实时，回调不可阻塞。

```text
while not can_exit:
    if no unconsumed active batch:
        poll(timeout = runnable_work ? 0 : -1)
        handle poll status
    dispatch active events within budget
    clear batch only when fully consumed
    try safe cleanup
    process continuations within budget
    try safe cleanup
    acquire local task batch if needed
    execute tasks within budget
    try safe cleanup
finalize loop
```

## 13. 生命周期与安全点

逻辑删除标记 removed、注销、取消延续、撤销查找入口，转移 unique_ptr 至 owner 私有 retired 容器。物理销毁要求注销确认、无执行回调、无未消费事件或延续引用。第一版保守等待整个批次清空。A 删除 B 或任务删除尚在批次中的 D 均不能立即销毁。清理不走普通有界任务队列。retired 分配失败须保留所有权。DEL 失败保留对象和 FD，不假设成功；故障回收顺序待组件审查。

## 14. 异常与停止

L0 EAGAIN/EOF 正常；L1 EINTR 重试/调度；L2 连接错误隔离；L3 内存/FD 压力报告限流；L4 注册不一致或 Poller 无效停止故障 Reactor 并通知上层。仅在不变量仍成立时隔离回调异常。正常停止关闭普通准入、唤醒、排空已接受任务和内部清理、注销唤醒 Channel、同锁关闭端点、owner 销毁 Loop。故障退出允许取消任务但释放配额与资源。服务级停机另行协调。

## 15. 实施与未决事项

依次审查并实现 UniqueFd、Channel/EpollPoller、EventLoop、EventLoopThread/Pool、Metrics 与集成测试。每步设计→审查→编码→测试→修订。待定：move-only Task/TaskPermit、启动取消、fatal wakeup、错误传播、RDHUP 配置签名、分配异常映射、无损退休、HUP/背压、退出条件。预分配与延续轮次限制属于新增安全细化建议，须组件审查。同步旧 Component Design/Threading Model 的事件批次、安全点、Handle 和 UniqueFd 描述；未修改旧文档。

## 16. 测试验收清单

以下均为待执行测试。使用 eventfd、非阻塞 socketpair、loopback TCP；故障注入覆盖 ADD/MOD/DEL、分配失败和 poll 故障。使用 CTest、ASan/UBSan 与独立 TSan 构建。记录环境、配置和断言，不以 sleep 作为唯一同步依据。

- [ ] ED-T01: 析构关闭
- [ ] ED-T02: 移动构造及赋值
- [ ] ED-T03: release/reset
- [ ] ED-T04: FD 0、自移动
- [ ] ED-T05: 事件掩码
- [ ] ED-T06: 组合事件顺序
- [ ] ED-T07: 回调逻辑删除
- [ ] ED-T08: 取消写关注
- [ ] ED-T09: 禁止复制移动
- [ ] ED-T10: ADD/MOD/DEL
- [ ] ED-T11: 重复注册
- [ ] ED-T12: 失败回滚
- [ ] ED-T13: EINTR
- [ ] ED-T14: 动态扩容
- [ ] ED-T15: 旧代际过滤
- [ ] ED-T16: ET 完整读取
- [ ] ED-T17: LT/ET 混合
- [ ] ED-T18: 预算延续
- [ ] ED-T19: 去重轮转
- [ ] ED-T20: 取消延续
- [ ] ED-T21: EAGAIN 不空转
- [ ] ED-T22: 批次保留
- [ ] ED-T23: 延迟销毁
- [ ] ED-T24: 任务公平
- [ ] ED-T25: 故障传播
- [ ] ED-T26: TCP 半关闭

本文接口为草案，尚未编译、测试或提交 Git。
