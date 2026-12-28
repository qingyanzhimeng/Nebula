#ifndef NEBULA_CHANNEL_H
#define NEBULA_CHANNEL_H
//头文件说明

//包含的头文件
#include <cstdint>
#include <functional>
#include "nebula/net/event_types/event_types.h"



namespace nebula::net
{
class EventLoop;
class Log_Critical;
//枚举类型表示,表示注册Channel是以什么方式进行注册的有ET,LT
/**
 * @brief Reactor 模型中的文件描述符事件分发组件。
 *
 * Channel 负责维护 FD 的事件兴趣、注册状态及事件回调，
 * 根据 EpollPoller 返回的就绪事件执行相应的回调函数。
 *
 * @note Channel 不拥有 FD 的所有权，不负责关闭 FD。
 * @note Channel 不支持拷贝和移动，以保证对象地址的稳定性。
 * @note Channel 具有线程归属，不是线程安全组件。
 * @note 销毁前必须解除注册，并确保不存在待处理的事件引用。
 */
class Channel
{
//设置友元
friend class EventLoop;//执行Channel的handle_event回调
friend class EpollPoller;//查看当前的Channel的状态例如RegistrationState ,修改Channel的events_
public:
using Callback=std::function<void()>;//定义Callback的类型
public:
Channel(EventLoop* owner_loop,int fd,TriggerMode triggermode);//有参构造函数
Channel(const Channel&)=delete;
Channel(Channel&&)=delete;
Channel& operator=(const Channel&)=delete;
Channel& operator=(Channel&&)=delete;
~Channel() noexcept;//析构函数
int fd()const noexcept;//返回Channel所临时管理的fd
std::uint32_t events() const noexcept;//返回Channel目前interest events
bool is_reading() const noexcept;//返回当前是否监视读事件
bool is_writing() const noexcept;//返回当前是否监视写事件
bool is_removed() const noexcept;//判断当前是否已经被标记为remove
RegistrationState registration_state() const noexcept;//返回当前的注册状态
TriggerMode trigger_mode() const noexcept;//返回这个Channel设置的触发的类型
void set_read_callback(Callback read_callback);//设置读回调 通过设置值传递可以做到保留外部接口的能力,可以在内部进行移动
void set_write_callback(Callback write_callback);//设置写回调
void set_error_callback(Callback error_callback);//设置错误回调
void set_close_callback(Callback close_callback);//设置关闭回调
UpdateResult enable_reading();//给当前这个Channel设置读监听状态
UpdateResult enable_writing();//给当前合格Channel设置写监听状态
UpdateResult disable_reading();//取消当前的Channel的读监听状态
UpdateResult disable_writing();//取消当前的Channel的写监听状态
UpdateResult disable_all();//取消当前的Channel所有的监听状态
UpdateResult remove();//标记为removed
private:
void handle_event(std::uint32_t revents);//根据epollpoller返回的ActiveEvent可以知道有什么事件需要进行处理
UpdateResult update(std::uint32_t new_events);//向Eventloop提交更新新的事件掩码
bool can_dispatch() const noexcept;//在处理handle_event的过程中,需要不断地回调,回调完要判断目前的状态是否可以继续往下面走
private:
EventLoop* const owner_loop_;//表示这个Channel输入哪个事件循环中
const int fd_=-1;//临时获取fd,不拥有fd的生命周期,因为是const类型所以需要在初始化列表进行初始化
const TriggerMode trigger_mode_;//表示事件触发方式
std::uint32_t events_=0;//表示感兴趣的事件标识
RegistrationState registration_state_=RegistrationState::New;//表示当前Channel的注册状态
bool removed_=false;//表示当前是否被标记为remove
//以下是对应的回调函数
Callback read_callback_;
Callback write_callback_;
Callback error_callback_;
Callback close_callback_;
};

}

#endif