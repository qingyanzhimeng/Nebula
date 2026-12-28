#ifndef NEBULA_BASE_UNIQUE_FD_H
#define NEBULA_BASE_UNIQUE_FD_H
//-----头文件描述-----
//这个UniqueFd只负责对应的文件描述符的管理,管理有效文件描述符的生命周期
//该头文件定义对外的接口有
// UniqueFd() noexcept =default;//默认构造函数,初始化fd_==-1
// explicit UniqueFd(const int fd) noexcept;//传入一个有效的文件描述符,交给UniqueFd进行管理
// UniqueFd(UniqueFd && other) noexcept;//移动构造,首先将对方的资源获取,然后将对方的fd_置为-1
// UniqueFd& operator=(UniqueFd && other) noexcept;//移动赋值:先释放自己拥有的资源,然后获取传进来的资源,然后将对方的fd_置为-1
// int get() const noexcept;//返回自身管理的fd_ 有效就返回有效的,无效返回无效的-1
// bool valid() const noexcept;//根据判断自己管理的fd是否>=0来判断是否有效
// int release() noexcept;//将本身的fd_返回,同时将本身的fd_置为-1
// void reset(int fd=-1) noexcept;//先判断传入的fd是否>=-1 ,传入自己直接返回不释放资源,传入有效的资源释放自己的资源接替传入的资源,什么都不传入释放自己的资源

//头文件
#include <utility>
#include <unistd.h>
#include <cassert>

namespace nebula::base
{
class UniqueFd
{
public:
UniqueFd() noexcept =default;//默认构造函数
explicit UniqueFd(const int fd) noexcept;//传入一个有效的文件描述符,交给UniqueFd进行管理
UniqueFd(UniqueFd && other) noexcept;//移动构造
UniqueFd& operator=(UniqueFd && other) noexcept;//移动赋值
UniqueFd(const UniqueFd&)=delete;
UniqueFd& operator=(const UniqueFd &)=delete;
~UniqueFd() noexcept;//析构函数
public://成员函数
int get() const noexcept;//获得管理的fd
bool valid() const noexcept;//判断是否有效
int release() noexcept;//放弃所有权
void reset(int fd=-1) noexcept;//关闭或者替换资源
private:
void clean() noexcept;//关闭自身的文件描述符,然后设置为空
private:
int fd_=-1;//UniqueFd管理的fd
};

}
#endif