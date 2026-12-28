#ifndef NEBULA_EPOLL_POLLER_H
#define NEBULA_EPOLL_POLLER_H
//头文件说明

//包含的头文件
#include <cstddef>
#include <cstdint>
#include "nebula/base/unique_fd/unique_fd.h"
#include "nebula/net/channel/channel.h"
#include "nebula/net/event_types/event_types.h"
#include <vector>
#include <sys/epoll.h>
#include <unordered_map>

#define EVENTS_MINNUM 1024 //默认设置的事件缓冲区大小
#define EVENTS_MAXNUM 4096 //事件缓冲区大小的上限

namespace nebula::net
{
class EventLoop;
class EpollPoller
{
friend class EventLoop;
private:
using Channel=nebula::net::Channel;
using UniqueFd=nebula::base::UniqueFd;
public:
explicit EpollPoller(EventLoop* owner_loop);//构造函数,构造的时候就要显式的传入EventLoop,表示其所属的Eventloop
EpollPoller(const EpollPoller&)=delete;
EpollPoller(EpollPoller&&)=delete;
EpollPoller& operator=(const EpollPoller&)=delete;
EpollPoller& operator=(EpollPoller&&)=delete;
~EpollPoller() noexcept;//析构函数
PollResult poll(int timeout,std::vector<ActiveEvent>& active_events) ;//获得就绪的事件,调用epoll_wait,通过传入的timeout决定本次是否是阻塞式以及等待多长时间就返回,输出std::vector<ActiveEvent>
UpdateResult update_channel(Channel* channel,std::uint32_t new_events);//传入Channel 如果状态为New就可以完成第一次的注册,否则可以根据目前的状态来进行updata
UpdateResult remove_channel(Channel* channel);//移除Channel的注册关系,不再监视对应的fd及其事件
bool  has_channel(const Channel* channel) const noexcept;//判断是否跟踪指定的Channel
std::size_t event_buffer_size()const noexcept;//返回当前epollpoller中的事件容器的大小,便于eventLoop对active_fd容器进行内存分配
private:
UpdateResult poller_ctl(int op,Channel * channel,std::uint32_t  new_events);//调用epoll_ctl来对fd进行EPOLLADD,EPOLLCTL,EPOLLDEL等操作
void get_active_events(int events_num,std::vector<ActiveEvent>& active_events);//根据events_num的大小提取events_中的事件的数量,填入到active_events中
void events_expansion(int new_size);//这个表示对events_扩容的函数
private:
EventLoop* const owner_loop_;//表示这个poller实例存在于哪个EventLoop中
UniqueFd epoll_fd_;//表示EpollPoller中的epoll实例
std::vector<epoll_event> events_;//这个是传入epoll_wait中的一个容器
std::unordered_map<int,Channel*> channels_;//表示已经注册到EpollPoller中的fd及其事件以及对应的Channel*
};
}
#endif