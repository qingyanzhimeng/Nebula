#ifndef NEBULA_BASE_UNIQUE_FD_H
#define NEBULA_BASE_UNIQUE_FD_H
//-----头文件描述-----
//这个UniqueFd只负责对应的文件描述符的管理,管理有效文件描述符的生命周期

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