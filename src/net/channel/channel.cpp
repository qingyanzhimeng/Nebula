#include "nebula/net/channel/channel.h"
#include "nebula/net/eventloop/eventloop.h"
#include <stdexcept>
#include <utility>
#include <sys/epoll.h>
namespace nebula::net
{

Channel::Channel(EventLoop* owner_loop,int fd,TriggerMode triggermode)//初始化owner_loop_,fd_,trigger_mode_
:owner_loop_(owner_loop)
,fd_(fd)
,trigger_mode_(triggermode)
{
}

Channel::~Channel() noexcept//析构函数
{
}
int Channel::fd()const noexcept//返回Channel所临时管理的fd
{
    return fd_;
}
std::uint32_t Channel::events() const noexcept//返回Channel目前interest events
{
    return events_;
}
bool Channel::is_reading() const noexcept//返回当前是否监视读事件
{
    return (events_&EPOLLIN);
}
bool Channel::is_writing() const noexcept//返回当前是否监视写事件
{
    return (events_&EPOLLOUT);
}
bool Channel::is_removed() const noexcept//判断当前是否已经被标记为remove
{
    return removed_;
}
RegistrationState Channel::registration_state() const noexcept//返回当前的注册状态
{
    return registration_state_;
}
TriggerMode Channel::trigger_mode() const noexcept//返回这个Channel设置的触发的类型
{
    return trigger_mode_;
}
/**
 * @brief 事件回调设置接口
 *
 * @note 使用契约（Callback Contract）：
 *
 * 1. 线程归属（Thread Affinity）
 *    所有回调的设置、修改和执行均应在 Channel
 *    所属的 EventLoop 线程中完成，不支持跨线程直接操作。
 *
 * 2. 前置条件（Preconditions）
 *    启用读写事件监听之前，必须设置对应的有效回调函数，
 *    否则启用操作将返回 UpdateStatus::InvalidState。
 *
 * 3. 状态一致性（State Consistency）
 *    对应的读写事件监听处于启用状态时，不允许清空其回调。
 *    回调执行期间，不允许替换或清空正在执行的回调自身。
 *
 * 4. 执行约束（Execution Constraints）
 *    回调在所属 EventLoop 线程中同步执行，
 *    应避免阻塞操作及耗时计算，以免影响其他事件的处理。
 *
 * 5. 生命周期（Lifetime）
 *    回调执行期间必须保证 Channel 及回调所依赖对象的有效性。
 *    允许请求逻辑移除 Channel，但不允许直接销毁 Channel。
 *
 * 6. 异常处理（Exception Handling）
 *    回调抛出的异常由 Channel 向上传播，
 *    交由 EventLoop 的异常处理边界统一处理。
 */
void Channel::set_read_callback(Callback read_callback)//设置读回调 通过设置值传递可以做到保留外部接口的能力,可以在内部进行移动
{
    read_callback_=std::move(read_callback);
}
void Channel::set_write_callback(Callback write_callback)//设置写方向事件回调。
{
    write_callback_=std::move(write_callback);
}
void Channel::set_error_callback(Callback error_callback)//设置 EPOLLERR 事件回调，由资源管理者决定错误处理策略。
{
    error_callback_=std::move(error_callback);
}
void Channel::set_close_callback(Callback close_callback)//设置 EPOLLHUP 事件回调，仅通知挂断，不直接关闭 FD。
{
    close_callback_=std::move(close_callback);
}
UpdateResult Channel::enable_reading()//给当前这个Channel设置读监听状态
{
    UpdateResult update_result;
     if(!read_callback_)
     {
        update_result={{UpdateStatus::InvalidState},};
        return update_result;
     }
    //获得原来的监听的事件标识
    std::uint32_t old_events=events_;
    update_result=update(old_events|EPOLLIN);
    return update_result;
}
UpdateResult Channel::enable_writing()//给当前合格Channel设置写监听状态
{
    UpdateResult update_result;
    if(!write_callback_)
    {
        update_result={{UpdateStatus::InvalidState},};
        return update_result;
    }
    std::uint32_t old_events=events_;
    update_result=update(old_events|EPOLLOUT);
    return update_result;
}
UpdateResult Channel::disable_reading()//取消当前的Channel的读监听状态
{
    std::uint32_t old_events=events_;
    UpdateResult update_result=update(old_events&(~EPOLLIN));
    return update_result;
}
UpdateResult Channel::disable_writing()//取消当前的Channel的写监听状态
{
    std::uint32_t old_events=events_;
    UpdateResult update_result=update(old_events&(~EPOLLOUT));
    return update_result;
}
UpdateResult Channel::disable_all()//取消当前的Channel所有的监听状态
{
    UpdateResult update_result=update(0);
    return update_result;
}
UpdateResult Channel::remove()//标记为removed
{
    //先标记移除,然后进行延迟删除,调用EventLoop的延迟删除策略,采用幂等操作
    bool remove_status=removed_;
    UpdateResult update_result;
    if(!remove_status)
    {
        update_result=owner_loop_->pending_removed(this);
        //判断提交延迟移除是否成功
        if(update_result.status_==UpdateStatus::Success)
            removed_=true;
    }
    else
    {
        //否则已经提交延迟删除操作,避免重复提交
        update_result={{UpdateStatus::NoChange},0};
    }
    return update_result;
}
void Channel::handle_event(std::uint32_t revents)//根据epollpoller返回的ActiveEvent可以知道有什么事件需要进行处理
{
    if(!can_dispatch())
    {
        //表示已经被标记移除,就不执行下面的写操作了
        return ;
    }
    //如果有错误标识
    if(revents&EPOLLERR)
    {
        if(error_callback_)
        {
            error_callback_();
            if(!can_dispatch())
                return;
        }
        else
        {
            throw std::logic_error("error_callback_ not registered!!!");
        }
    }
    if((revents&(EPOLLRDHUP|EPOLLIN))&&(events_&EPOLLIN))//对方关闭了发送通道,服务端可以先进行读,读到recv==0然后再close
    {
        if(read_callback_)
        {
            read_callback_();
            if(!can_dispatch())
                return;
        }
        else
        {
            throw std::logic_error("read_callback_ not registered!!!");
        }
    }
    if(revents&EPOLLHUP)
    {
        if(close_callback_)
        {
            close_callback_();
            if(!can_dispatch())
                return;
        }
        else
        {
            throw std::logic_error("close_callback_ not registered!!!");
        }
    }
    //否则执行写操作
    if((revents&EPOLLOUT)&&(events_&EPOLLOUT)&&can_dispatch())
    {
        if(write_callback_)
        {
            write_callback_();
        }
        else
        {
            throw std::logic_error("write_callback_ not registered!!!");
        }
    } 
}
bool Channel::can_dispatch() const noexcept//在处理handle_event的过程中,需要不断地回调,回调完要判断目前的状态是否可以继续往下面走
{
    return !((is_removed())||registration_state_!=RegistrationState::Added);
}
UpdateResult Channel::update(std::uint32_t new_events)//向Eventloop提交更新新的事件掩码
{
    if(is_removed())
    {
        return UpdateResult{{UpdateStatus::InvalidState},0};
    }
    return owner_loop_->update_channel(this,new_events);
}

}