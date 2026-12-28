#ifndef NEBULA_EVENT_TYPES_H
#define NEBULA_EVENT_TYPES_H

#include <cstddef>
#include <cstdint>
namespace nebula::net
{
class Channel;//向前声明式依赖
//公共类型
//设置的触发状态的类型,设置Channel时常用这个类型
enum class TriggerMode
{
    LevelTriggered, //LT
    EdgeTriggered  //ET
};
//表示Channel的注册状态,将Channel注册到epollpoller中的时候需要关注的状态
enum class RegistrationState
{
    New,//表示应用层没有注册,内核也没有注册
    Added,//表示应用层已经注册,内核也进行了注册
    Deleted//表示应用层已经注册,内核没有注册
};

//epoll_ctl更新状态之后的结果
enum class UpdateStatus
{
    Success,//更新操作成功
    NoChange,//当前状态已满足要求，无需执行更新
    InvalidState,//Channel 状态或操作不合法
    SystemError//epoll_ctl 执行失败
};
//epoll_ctl更新状态之后的返回值
struct UpdateResult
{
    UpdateStatus status_;
    int error_code;
};
//poll当前的状态
enum class PollStatus
{
    Ready,//存在就绪事件
    Timeout,//等待超时
    Interrupted,//epoll_wait 被信号中断
    Failed//epoll_wait 发生其他错误
};
//poll返回的结果
struct PollResult
{
    PollStatus status_;
    std::size_t event_count;
    int error_code;
};
//就绪事件快照,返回活跃的事件以及对应的Channel
struct ActiveEvent
{
    Channel* channel;
    std::uint32_t revents;
};
}
#endif