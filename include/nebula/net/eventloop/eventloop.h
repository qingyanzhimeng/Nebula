#ifndef EVENTLOOP_H
#define EVENTLOOP_H
#include "nebula/net/event_types/event_types.h"
#include "nebula/net/epoll_poller/epoll_poller.h"
#include "nebula/net/channel/channel.h"
#include <memory>

namespace nebula::net
{
class EventLoop
{
public:
EventLoop();
~EventLoop() noexcept;
UpdateResult update_channel(Channel* channel,std::uint32_t new_events);//对channel进行对应的更新
UpdateResult pending_removed(Channel* channel);//channel待移除
bool create_poller();//在eventloop中创建一个poller
private:
std::unique_ptr<EpollPoller> _poller;//一个事件循环对应一个poller用来监听事件
};
}
#endif