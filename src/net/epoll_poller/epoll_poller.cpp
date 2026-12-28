#include "nebula/net/epoll_poller/epoll_poller.h"
#include <string>
#include <cassert>
#include <cstring>
#include <stdexcept>
#include <exception>
#include <utility>
#include <cerrno>

namespace nebula::net
{
EpollPoller::EpollPoller(EventLoop* owner_loop)//构造函数,构造的时候就要显式的传入EventLoop,表示其所属的Eventloop
:owner_loop_(owner_loop)
,epoll_fd_()
,events_()
,channels_()
{
    //创建epoll实例
    int epoll_fd=epoll_create1(EPOLL_CLOEXEC);
    if(epoll_fd==-1)
    {
        int epoll_create1_errno=errno;
        throw std::runtime_error(std::string("Failed to create epoll instance :")+std::strerror(epoll_create1_errno));
    }
    //创建成功,交给unique_fd进行保管
    epoll_fd_.reset(epoll_fd);
    //给事件缓冲区申请空间大小
    events_.resize(EVENTS_MINNUM);
}
EpollPoller::~EpollPoller() noexcept//析构函数
{}
PollResult EpollPoller::poll(int timeout,std::vector<ActiveEvent>& active_events) //获得就绪的事件,调用epoll_wait,通过传入的timeout决定本次是否是阻塞式以及等待多长时间就返回,输出std::vector<ActiveEvent>
{
    //对传入的active_events容器的大小进行一个判断
    assert(active_events.empty());
    assert(active_events.capacity()>=events_.size());
    //通过传入的timeout以及active_event来接收对应的active_fd
    int events_num=epoll_wait(epoll_fd_.get(),events_.data(),events_.size(),timeout);
    PollResult pollresult;//返回值
    if(events_num>0)
    {
        //获得获得一批有效的ActiveEvent
        get_active_events(events_num,active_events);
        pollresult={{PollStatus::Ready},static_cast<std::size_t>(events_num),0};
    }
    else if(events_num==0)
    {
        //超时
        pollresult={{PollStatus::Timeout},static_cast<std::size_t>(events_num),0};
    }
    else
    {
        //其他错误
        int epoll_wait_errno=errno;
        if(epoll_wait_errno==EINTR)
        {
            pollresult={{PollStatus::Interrupted},0,epoll_wait_errno};
        }
        else 
        {
            pollresult={{PollStatus::Failed},0,epoll_wait_errno};
        }
    }
     return pollresult;
}

UpdateResult EpollPoller::update_channel(Channel* channel,std::uint32_t new_events)//传入Channel 如果状态为New就可以完成第一次的注册,否则可以根据目前的状态来进行updata
{
    //判断channel是否有效
    if(channel==nullptr)
    {
        //无效channel
        return UpdateResult{{UpdateStatus::InvalidState},0};
    }
    if(channel->owner_loop_!=owner_loop_)//是否同属于一个eventLoop中的channel
    {
        return UpdateResult{{UpdateStatus::InvalidState},0};
    }
    auto it=channels_.find(channel->fd_);
    if(it!=channels_.end()&&it->second!=channel)
    {
        return UpdateResult{{UpdateStatus::InvalidState},0};
    }
    //检查注册表与状态机是否一致
    switch(channel->registration_state_)
    {
        case RegistrationState::New:
        {
            if(!(it==channels_.end()&&channel->events_==0))
            {
                return UpdateResult{{UpdateStatus::InvalidState},0};
            }
            break;
        }
        case RegistrationState::Added:
        {
            if(!(it!=channels_.end()&&channel->events_!=0))
            {
                return UpdateResult{{UpdateStatus::InvalidState},0};
            }
            break;
        }
        case RegistrationState::Deleted:
        {
            if(!(it!=channels_.end()&&channel->events_==0))
            {
                return UpdateResult{{UpdateStatus::InvalidState},0};
            }
            break;
        }
        default:
        {
            return UpdateResult{{UpdateStatus::InvalidState},0};
        }
    }
    //通过注册表以及状态机检查
    if(it==channels_.end())//channel是否存在于channels_中
    {
        if(new_events==0)
        {
            return UpdateResult{{UpdateStatus::NoChange},0};
        }
        else
        {
            UpdateResult updateresult={{UpdateStatus::InvalidState},0};
            //这个表示没有在epollpoller中注册也没有在epoll实例中注册
            //1,根据new_events注册到epollpoller中
            auto it_=channels_.emplace(channel->fd_,channel);
            if(it_.second==false)
            {
                return updateresult;
            }
            //2,根据new_events注册到epoll实例中
            updateresult=poller_ctl(EPOLL_CTL_ADD,channel,new_events);  
            if(updateresult.status_==UpdateStatus::Success)
            {
                channel->registration_state_=RegistrationState::Added;
                //更新事件监视flag
                channel->events_=new_events;
            }
            else 
            {
                //失败之后,回滚
                channels_.erase(it_.first);
            }
            return updateresult;
        }
    }
    else
    {
        //有效channel,但new_events为0
        if(new_events==0)
        {
            UpdateResult updateresult;
            //传入的new_events为0,要结合Channel自身的状态来判断是否执行系统调用
            switch(channel->registration_state_)
            {
                case RegistrationState::New:
                {
                    updateresult={{UpdateStatus::NoChange},0};
                    break;
                }
                case RegistrationState::Added:
                {
                    updateresult=poller_ctl(EPOLL_CTL_DEL,channel,new_events);
                    if(updateresult.status_==UpdateStatus::Success)
                    {
                        channel->registration_state_=RegistrationState::Deleted;
                        channel->events_=0;
                    }
                    break;
                }
                case RegistrationState::Deleted:
                {
                    updateresult={{UpdateStatus::NoChange},0};
                    break;
                }
                default:
                {
                    updateresult={{UpdateStatus::InvalidState},0};
                    break;
                }
            }
            return updateresult;
        }
        else //有效channel,但new_events不为0 
        {
            //等于原来的事件
            if(new_events==channel->events_)
            {
                return UpdateResult{{UpdateStatus::NoChange},0};
            }
            else //不等于原来的事件
            {
                UpdateResult updateresult={{UpdateStatus::InvalidState},0};
                //根据channel的关系来自动选择更新分支
                switch(channel->registration_state_)
                {
                    case RegistrationState::Added:
                    {
                        //表示这个已经注册在epollpoller与epoll中但是需要修改状态
                        updateresult=poller_ctl(EPOLL_CTL_MOD,channel,new_events);
                        if(updateresult.status_==UpdateStatus::Success)
                        {
                             channel->events_=new_events;
                        }
                        return updateresult;   
                    }
                    case RegistrationState::Deleted:
                    {
                        //表示这个已经注册在epollpoller中,但是epoll中没有进行注册
                        updateresult=poller_ctl(EPOLL_CTL_ADD,channel,new_events);  
                        if(updateresult.status_==UpdateStatus::Success)
                        {
                            channel->registration_state_=RegistrationState::Added;
                            channel->events_=new_events;
                        }
                        return updateresult;   
                    }
                    default:
                    {
                        return updateresult;
                    }
                }
            }
        }
    }
}
UpdateResult EpollPoller::remove_channel(Channel* channel)//移除Channel的注册关系,不再监视对应的fd及其事件
{
    //移除两层注册关系,一层是epoll实例层的注册关系,一层是epollpoller层的注册关系
    if(channel==nullptr)
    {
        return UpdateResult{{UpdateStatus::InvalidState},0};
    }
    //判断是否是同一个eventloop中的channel
    if(owner_loop_!=channel->owner_loop_)
    {
        return UpdateResult{{UpdateStatus::InvalidState},0};
    }
    //然后判断这个channel是否真的在channels_中注册了
    auto it=channels_.find(channel->fd_);
    if(it==channels_.end())
    {
        //找不到可能就是没有注册,判断channel的注册状态
        if(channel->registration_state_==RegistrationState::New&&channel->events_==0)
        {
            //两层都没有注册
            return UpdateResult{{UpdateStatus::NoChange},0};
        }
        return UpdateResult{{UpdateStatus::InvalidState},0};
    }
    else if(it->second!=channel)
    {
        return UpdateResult{{UpdateStatus::InvalidState},0};
    }
    else
    {
        switch((channel->registration_state_))
        {
            case RegistrationState::Added:
            {
                UpdateResult updateresult={{UpdateStatus::InvalidState},0};
                if(!(channel->events_!=0))
                {
                    return updateresult;
                }
                updateresult=std::move(poller_ctl(EPOLL_CTL_DEL,channel,0));
                if(updateresult.status_==UpdateStatus::Success)
                {
                    channels_.erase(it);
                    channel->registration_state_=RegistrationState::New;
                    channel->events_=0;
                }
                return updateresult;
            }
            case RegistrationState::Deleted:
            {
                UpdateResult updateresult={{UpdateStatus::InvalidState},0};
                if(!(channel->events_==0))
                {
                    return updateresult;
                }
                channels_.erase(it);
                updateresult={{UpdateStatus::Success},0};
                channel->registration_state_=RegistrationState::New;
                channel->events_=0;
                return updateresult;
            }
            default:
            {
                return UpdateResult{{UpdateStatus::InvalidState},0};
            }
        }
    }
}
bool  EpollPoller::has_channel(const Channel* channel) const noexcept//判断是否跟踪指定的Channel
{
    if(channel==nullptr)
        return false;
    auto it=channels_.find(channel->fd_);
    if(it!=channels_.end()&&it->second==channel)
        return true;
    return false;
}
UpdateResult EpollPoller::poller_ctl(int op,Channel * channel,std::uint32_t new_events)//调用epoll_ctl来对fd进行EPOLLADD,EPOLLCTL,EPOLLDEL等操作
{
    //先判断channel是否有效
    UpdateResult updateresult;//返回的结果
    if(channel==nullptr)
    {
        updateresult={{UpdateStatus::InvalidState},0};
        return updateresult;
    }
    int ret=0;
    //判断op是什么操作
    if(op==EPOLL_CTL_DEL)//删除操作,不需要构建事件掩码
    {
        ret=epoll_ctl(epoll_fd_.get(),op,channel->fd_,nullptr);
    }
    else
    {
        //创建epoll_event
        epoll_event _epoll_event{};
        _epoll_event.data.ptr=channel;
        _epoll_event.events=new_events;
        if(channel->trigger_mode_==TriggerMode::EdgeTriggered)
        {
            _epoll_event.events=new_events|EPOLLET;
        }
        ret=epoll_ctl(epoll_fd_.get(),op,channel->fd_,&_epoll_event);
    }
    if(ret==-1)
    {
        int epoll_ctl_errno=errno;
        updateresult={{UpdateStatus::SystemError},epoll_ctl_errno};
    }
    else 
    {
        updateresult={{UpdateStatus::Success},0};
    }
    return updateresult;
}
void EpollPoller::get_active_events(int events_num,std::vector<ActiveEvent>& active_events)//根据events_num的大小提取events_中的事件的数量,填入到active_events中
{
    //根据返回的数量来取对应数量的active_events;
    for(int i=0;i<events_num;++i)
    {
        ActiveEvent activeevent;
        activeevent.channel=static_cast<Channel*>(events_[i].data.ptr);
        activeevent.revents=events_[i].events;
        active_events.push_back(std::move(activeevent));
    }
    //判断是否扩容,避免重复扩容
    if(events_num==events_.size()&&events_num<EVENTS_MAXNUM)
    {   
        //需要扩容
        events_expansion(((events_num*2)>EVENTS_MAXNUM?EVENTS_MAXNUM:events_num*2));
    }
}
void EpollPoller::events_expansion(int new_size)//这个表示对events_扩容的函数
{
    try
    {
        events_.resize(new_size);
    }
    catch(const std::exception& e)
    {
        //打印日志
    }
}
std::size_t EpollPoller::event_buffer_size()const noexcept//返回当前epollpoller中的事件容器的大小,便于eventLoop对active_fd容器进行内存分配
{
    return events_.size();
}
}
