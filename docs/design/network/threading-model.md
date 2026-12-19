# Nebula Threading Model Detailed Design

**NDD-TM-001 · V1.0 · Revision 09**

Status: design reviewed; implementation pending validation. Related: ADR-002, NDD, Component Design.

## 1. Scope

Linux/C++17; independent Acceptor Reactor, multiple IO Reactors, application-owned WorkerPool. Main thread coordinates lifecycle; counts are independently configurable.

## 2. Thread affinity

One fixed thread per Reactor. Owner constructs, runs and destroys EventLoop, recording thread ID at construction. Channel, Poller and connection state are owner-only.

## 3. Ownership

EventLoopThread manages a thread; EventLoopThreadPool manages threads, not load balancing. EventLoop and copyable EventLoopHandle share LoopPostingState, which does not own EventLoop. Old handles reject safely after closure.

## 4. Startup protocol

Mutex and condition_variable wait for persistent startup result. Publish handle after epoll, eventfd, wakeup Channel registration and admission initialization. Publish failures and notify; cancellation must resolve waiting. wait returns with lock held.

## 5. State machines

StartupResult: Pending→Succeeded/Failed, immutable once resolved. ThreadState: Created→Starting→Running→Stopping→Stopped, with Failed on faults. Stopped is not joined. PostingState: NotReady→Accepting→Draining→Closed. Three independent dimensions.

## 6. MPSC queue

Independent vector + mutex per loop. Admission, capacity, insertion, accounting and wakeup follow one synchronization protocol. Increment after successful insertion. Swap under lock; execute outside lock. Never invoke user tasks or potentially reentrant destructors under lock.

## 7. eventfd

EFD_NONBLOCK | EFD_CLOEXEC, normal counter mode. Enqueue before writing uint64_t 1; count is not task count. Retry EINTR; write EAGAIN indicates existing readability. Other errors require handling. Writes and closure share mutex; no cached FD use outside lock. Owner deregisters Channel at safe point before closing and invalidating FD.

## 8. Execution semantics

Handle::try_post always queues. EventLoop run_in_loop is owner-only and may execute inline; queue_in_loop defers. Prevent reentrant use-after-free from immediate destruction.

## 9. Fairness and capacity

Persistent local vector and cursor; finish old batch before swapping. Hybrid count/time budget, nonpreemptive; 128 tasks/2ms illustrative. Outstanding=shared pending+local unexecuted+running. Increment on admission; decrement exactly once on completion/failure/cancellation; swap does not change count. RAII permits; TaskEnvelope/TaskPermit are candidates. Count bounds are not byte bounds.

## 10. Main loop

Poll timeout=0 with runnable work, otherwise -1 assuming epoll-integrated timers. Dispatch active events, safe-point cleanup, acquire/resume batch, execute within budget, cleanup and exit check. Synchronize shared queue checks; eventfd bridges check-to-wait race.

## 11. Exceptions and shutdown

Isolate recoverable task exceptions and return permits; continue other tasks. Report fatal internal failures and exit safely. Independent idempotent request_stop consumes no normal capacity; close admission and wake under same lock. Draining rejects new normal tasks including owner submissions; finish accepted tasks, with owner-private cleanup. Exit requires no outstanding tasks, active callbacks or required cleanup. Server shutdown first coordinates Acceptor, WorkerPool, Session and output drain.

## 12. Thread pool management

Serial startup; publish pool readiness only after all succeed. Partial failure stops and joins started threads, cleans failed thread and reports failure. Request stop for all before joining individually. request_stop is thread-safe; start/join manager-only; prohibit self-join and concurrent join. EventLoopThread is single-use.

## 13. API and open issues

Draft: EventLoopThread::start()->EventLoopHandle; request_stop(); join(). Handle::try_post(Task) returns admission result; request_stop(). EventLoop::run/update_channel/remove_channel/run_in_loop/queue_in_loop are owner-only. Move-only Task wrapper, TaskPermit implementation, startup cancellation race, fatal wakeup errors, failure propagation and budget values remain open. Admission success is not business success.

## 14. Verification plan

| ID | Test |
|---|---|
| TM-T01 | Startup publication |
| TM-T02 | Initialization failure and cancellation |
| TM-T03 | Thread affinity |
| TM-T04 | MPSC no loss or duplication |
| TM-T05 | Idle wakeup |
| TM-T06 | Batch swap |
| TM-T07 | Nested posting |
| TM-T08 | Capacity limit |
| TM-T09 | Exception/cancellation permit return |
| TM-T10 | Execution budget |
| TM-T11 | Stop with full queue |
| TM-T12 | Draining rejection |
| TM-T13 | Stale handle |
| TM-T14 | Closure and FD reuse race |
| TM-T15 | Startup rollback |
| TM-T16 | Repeated stop |
| TM-T17 | Invalid thread calls |
| TM-T18 | Self-join prevention |

Use CTest, separate ASan/TSan builds, UBSan, GDB and strace. Tests not executed. Next: Event Dispatching. Review consistency with Component Design and ADR/NDD; original files are unchanged.
