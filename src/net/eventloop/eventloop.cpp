#include "nebula/net/eventloop/eventloop.h"

namespace nebula::net
{
EventLoop::EventLoop()
{

}

EventLoop::~EventLoop() noexcept
{

}
bool EventLoop::create_poller()//在eventloop中创建一个poller
{
    try
    {
        _poller=std::make_unique<EpollPoller>(this);
    }
    catch(const std::exception& e)
    {
        throw;
    }
}
UpdateResult EventLoop::update_channel(Channel* channel,std::uint32_t new_events)//对channel进行对应的更新
{
    return _poller->update_channel(channel,new_events);
}
UpdateResult EventLoop::pending_removed(Channel* channel)//channel待移除
{

}
}