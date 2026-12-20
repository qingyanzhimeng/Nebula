# Nebula Network Detailed Design — Event Dispatching

**NDD-ED-001 · V1.0 · Linux / C++17**

## 1. Purpose and scope

NDD-ED-001 V1.0, design reviewed, implementation pending. Linux/C++17; one Main Reactor and multiple IO Reactors, each with a fixed owner thread. External threads post through EventLoopHandle. Scope is Reactor Core, not complete TCP or application protocols.

## 2. Component responsibilities

UniqueFd exclusively owns descriptors; Channel is non-owning and maintains interests and callbacks; EpollPoller owns epoll, non-owning registry and registration commits; EventLoop enforces affinity, scheduling and safe points. Socket composes UniqueFd. Resource owners interpret IO errors.

## 3. UniqueFd ownership

FD zero is valid; -1 is invalid. Noncopyable, noexcept movable. Move construction invalidates source; assignment closes previous destination resource and adopts source; self-move preserves ownership. get borrows; release returns descriptor and invalidates wrapper without closing; reset closes old FD and adopts new FD; reset(get()) is a no-op. Destructor does not throw. Do not blindly retry Linux close failures. No external close of borrowed descriptors or unmanaged dup. RAII does not replace deregistration.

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

## 4. Channel and event records

Channel is noncopyable and nonmovable, preserving data.ptr address stability. Store owner_loop, fd, trigger_mode, events, registration_state, registration_epoch, removed, pending_continuations and read/write/error/hangup callbacks. ActiveEvent stores pointer, returned mask and epoch. All state access follows owner-thread affinity.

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

## 5. Registration state machine

New is untracked; Added is registered and tracked; Deleted is deregistered but tracked. removed is independent and terminal. Successful remove erases tracking. unordered_map<int, Channel*> is non-owning and validates duplicate FDs and ownership.

| Current | Candidate | Operation | Success |
|---|---|---|---|
| New | 0 | None | New |
| New | nonzero | ADD | Added |
| Added | unchanged | None | Added |
| Added | changed, nonzero | MOD | Added |
| Added | 0 | DEL | Deleted |
| Deleted | nonzero | ADD | Added |
| Deleted | 0 | None | Deleted |

## 6. Candidate state commit

Channel computes candidate mask without mutating committed state. Enable write: events | EPOLLOUT; disable: events & ~EPOLLOUT. EventLoop validates ownership; Poller builds UpdatePlan (mask, state, operation, epoch change). Unchanged masks are no-ops. Prepare map entry before New ADD and roll back on failure; reuse entry for Deleted ADD. Commit without throwing through friend access after syscall success. Preserve old fields on failure and report. Do not auto-switch operations on EEXIST/ENOENT. Cancel continuations only after successful interest change.

## 7. Registration epochs

Increment epoch on successful ADD, not MOD. Snapshot epoch during extraction. Before dispatch and after callbacks validate lifetime, removed, Added, epoch and current interests. DEL/re-ADD invalidates old events. Epoch checks cannot protect dangling pointers; safe points and owner-only poll/ctl are required.

## 8. EpollPoller and results

Use epoll_create1(EPOLL_CLOEXEC) and UniqueFd. Double full event vector up to configurable cap; 64/4096 are examples. maxevents does not limit total registrations. Proposed: reserve ActiveEvent capacity before poll to avoid allocation failure after consuming ET events; grow after extraction and retain old buffer on failure. Return Interrupted for EINTR; other failures return Failed, not endless retries. Save errno immediately.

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

## 9. ET/LT and IO

TCP listeners/connections use ET, eventfd LT, timerfd provisionally LT. EPOLLET is separate from interests. Nonblocking accept4 uses NONBLOCK/CLOEXEC; retry EINTR within budget, wait for kernel on EAGAIN. send uses MSG_NOSIGNAL, handles partial writes and disables OUT when empty. Nonzero-length recv returning zero confirms EOF; disable IN/RDHUP without automatically closing write direction.

## 10. Dispatch order

Error → Read → Hangup → Write. Resource callback interprets ERR; sockets inspect SO_ERROR. IN|RDHUP merge into one read callback; RDHUP is not generic default. HUP does not imply immediate destruction; allow residual data processing. Do not lose terminal hints when reads are paused or merged; TCP policy remains open. OUT requires current interest. ERR/HUP bypass ordinary mask filtering. Stop old dispatch after removal or epoch change.

## 11. IO continuation

Owner-only deque stores Channel* and Read/Write; accept is Read. One pending flag per direction, set after insertion, clear on pop, validate, requeue unfinished work at tail. Merge same-direction kernel events but process other directions and ERR/HUP. Cancel matching entries by traversal; remove cancels all. NoContinuation means EAGAIN, EOF, empty output, pause or close; NeedContinuation means budget exhausted with probing required. Explicitly schedule Read on ET resume. Never silently lose work on allocation failure. Proposed phase limit: initial queue length plus count/time budgets.

## 12. Scheduling and fairness

Five work types: ActiveEvent batch/cursor, IO continuations, shared pending_tasks, local_tasks and deferred cleanup. Per-channel and phase budgets combine bytes/count/monotonic time. Never discard or overwrite unfinished batches; poll only after completion. Block only when idle; otherwise timeout=0. Check stop before blocking. Ordinary tasks retain MPSC vector/mutex/swap, total outstanding quota and independent stop wakeup. Budgets are not hard real-time guarantees; callbacks must not block.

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

## 13. Lifetime and safe points

Logical removal marks removed, deregisters, cancels continuations, revokes lookup and transfers unique_ptr to owner-local retired storage. Physical destruction requires confirmed deregistration, no executing callback and no outstanding event/continuation references. Initially wait conservatively for whole batch completion. A removing B or a task removing D still in batch cannot destroy immediately. Cleanup bypasses bounded ordinary queue. Retain ownership on retirement allocation failure. On DEL failure retain object and FD; fatal reclamation ordering awaits component review.

## 14. Exceptions and stopping

L0 EAGAIN/EOF normal; L1 EINTR retry/reschedule; L2 isolate connection errors; L3 report/throttle resource pressure; L4 fail reactor and notify upper layer on registration inconsistency or invalid poller. Isolate callback exceptions only when invariants hold. Normal stop closes admission, wakes, drains accepted tasks and cleanup, deregisters wakeup Channel, closes endpoint under shared mutex, destroys Loop on owner. Fatal exit may cancel tasks but releases quotas/resources. Service shutdown is separate.

## 15. Implementation and open issues

Review and implement UniqueFd, Channel/EpollPoller, EventLoop, EventLoopThread/Pool, Metrics and integration tests in order. Design→review→implement→test→revise. Open: move-only Task/TaskPermit, startup cancellation, fatal wakeup, failure propagation, RDHUP signature, allocation error mapping, lossless retirement, HUP/backpressure, exit conditions. Preallocation and continuation phase limits are proposed safety refinements requiring review. Synchronize earlier Component Design/Threading Model batch, safe point, Handle and UniqueFd descriptions; earlier files are not edited.

## 16. Verification checklist

All tests are pending. Use eventfd, nonblocking socketpair and loopback TCP; inject ADD/MOD/DEL, allocation and poll failures. Use CTest, ASan/UBSan and separate TSan builds. Record environment, configuration and assertions; avoid sleep-only synchronization.

- [ ] ED-T01: Destructor closes FD
- [ ] ED-T02: Move construction and assignment
- [ ] ED-T03: release/reset
- [ ] ED-T04: FD zero and self-move
- [ ] ED-T05: Interest masks
- [ ] ED-T06: Combined event order
- [ ] ED-T07: Callback logical removal
- [ ] ED-T08: Cancel write interest
- [ ] ED-T09: Noncopyable/nonmovable
- [ ] ED-T10: ADD/MOD/DEL
- [ ] ED-T11: Duplicate registration
- [ ] ED-T12: Failure rollback
- [ ] ED-T13: EINTR
- [ ] ED-T14: Buffer growth
- [ ] ED-T15: Stale epoch filtering
- [ ] ED-T16: Complete ET reads
- [ ] ED-T17: Mixed LT/ET
- [ ] ED-T18: Budget continuation
- [ ] ED-T19: Deduplication and rotation
- [ ] ED-T20: Cancel continuation
- [ ] ED-T21: No EAGAIN spin
- [ ] ED-T22: Preserve batch
- [ ] ED-T23: Deferred destruction
- [ ] ED-T24: Task fairness
- [ ] ED-T25: Fault propagation
- [ ] ED-T26: TCP half-close

Interfaces are drafts; no compilation, testing or Git commit has been performed.
