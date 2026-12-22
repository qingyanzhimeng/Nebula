#include "nebula/base/unique_fd/unique_fd.h"
 nebula::base::UniqueFd::UniqueFd(const int fd) noexcept//将fd_初始化为fd
{
    assert(fd >= -1);
    fd_=fd;
}
nebula::base::UniqueFd::UniqueFd(UniqueFd && other) noexcept//移动构造
:fd_(other.release())
{
}
nebula::base::UniqueFd& nebula::base::UniqueFd::operator=(UniqueFd && other) noexcept//移动赋值
{
    //判断是否是自赋值
    if(this==&other)
        return *this;
    //释放自身的资源
    clean();
    fd_=other.release();//转移资源
    return *this;
}
nebula::base::UniqueFd::~UniqueFd() noexcept//释放管理的文件描述符
{
    clean();
}
int nebula::base::UniqueFd::get() const noexcept//获得管理的fd
{
    return fd_;
}
bool nebula::base::UniqueFd::valid() const noexcept//判断是否有效
{
    return fd_>=0;
}
int nebula::base::UniqueFd::release() noexcept//放弃所有权,不关闭文件描述符
{
    int old_fd=fd_;
    fd_=-1;
    return old_fd;
}
void nebula::base::UniqueFd::reset(int fd) noexcept//关闭或者替换资源
{
    assert(fd>=-1);
    if(fd_==fd)//判断是否是同一个文件描述符
    {
        return ;
    }
    else
    {
        //传入的UniqueFd是有效的fd,释放自己的资源,接管fd
        clean();
        fd_=fd;
    }
}
void nebula::base::UniqueFd::clean() noexcept//关闭自身的文件描述符,然后设置为空
{
    int oldfd=release();
    if(oldfd>=0)
    {
        close(oldfd);
    }
}