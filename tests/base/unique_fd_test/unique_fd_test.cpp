#include "nebula/base/unique_fd/unique_fd.h"
#include <iostream>
#include <fcntl.h>
#include <sys/eventfd.h>
#include <string>
#include <cerrno>
#include <cstdlib>
#include <unistd.h>
#include <type_traits>
void check(bool condition ,std::string error_description)//根据传入的condition来判断是否打印错误信息,用于自动化测试
{
    if(!condition)
    {
        std::cerr<<error_description<<std::endl;
        std::exit(EXIT_FAILURE);
    }
}
int is_fd_open(int fd) //对文件描述符是否被打开,返回0表示没有被打开,是无效的文件描述符,返回1表示已经打开了有效的文件描述符
{
    int ret=fcntl(fd,F_GETFL);
    if(ret==-1)
    {
        if(errno==EBADF)
            return 0;
        return -1;
    }
    return 1;
}


//测试默认构造函数
void test_default_constructor()
{
    std::cout<<"test_default_constructor begin:"<<std::endl;
    nebula::base::UniqueFd fd1;
    check(fd1.get()==-1,"默认构造失败");
    bool ret=fd1.valid();
    check(ret==false,"valid函数判断错误");
    std::cout<<"test_default_constructor end:"<<std::endl;
}

void test_adopt_constructor()//测试有参构造函数以及析构函数
{
    std::cout<<"test_adopt_constructor begin:"<<std::endl;
    int event_fd=eventfd(0,EFD_CLOEXEC|EFD_NONBLOCK);
    check(event_fd!=-1,"event_fd create error");
    {
        check(is_fd_open(event_fd)==1,"");
        //返回成功
        nebula::base::UniqueFd fd(event_fd);
        check(is_fd_open(event_fd)==1,"");
        check(event_fd==fd.get(),"有参构造函数构造失败");
        bool ret=fd.valid();
        check(ret==true,"valid判断失败");
        check(is_fd_open(event_fd)==1,"");
    }
    check(is_fd_open(event_fd)==0,"");
    std::cout<<"test_adopt_constructor end:"<<std::endl;
}


void test_release()//测试release是否交付fd,而且不关闭fd
{
    std::cout<<"test_release begin:"<<std::endl;
    int event_fd=eventfd(0,EFD_CLOEXEC|EFD_NONBLOCK);
    check(event_fd!=-1,"event_fd create error");
    {
        check(is_fd_open(event_fd)==1,"");
        //返回成功
        nebula::base::UniqueFd fd(event_fd);
        check(is_fd_open(event_fd)==1,"");
        int old_fd=fd.release();
        check(old_fd==event_fd,"release出现错误");
        check(fd.get()==-1,"release出现错误");
        bool ret=fd.valid();
        check(ret==false,"valid实现失败");
        check(is_fd_open(event_fd)==1,"");
    }
    check(is_fd_open(event_fd)==1,"");
    close(event_fd);
    check(is_fd_open(event_fd)==0,"");
    std::cout<<"test_release end:"<<std::endl;
}
void test_move_constructor()//移动语义测试
{
    std::cout<<"test_move_constructor begin:"<<std::endl;
    //测试移动构造
    int event_fd=eventfd(0,EFD_CLOEXEC|EFD_NONBLOCK);
    check(event_fd!=-1,"eventfd create error");
    check(is_fd_open(event_fd)==1,"");
    nebula::base::UniqueFd fd(event_fd);
    check(is_fd_open(event_fd)==1,"");
    check(fd.get()==event_fd,"有参构造函数失败!!");
    check(fd.valid()==true,"valid函数判断有误");
    nebula::base::UniqueFd fd2(std::move(fd));
    check(is_fd_open(event_fd)==1,"");
    check(fd.get()==-1,"有参构造函数失败!!");
    check(fd.valid()==false,"valid函数判断有误");
    check(fd2.get()==event_fd,"有参构造函数失败!!");
    check(fd2.valid()==true,"valid函数判断有误");
    //测试赋值
    check(is_fd_open(event_fd)==1,"");
    nebula::base::UniqueFd fd3;
    check(fd3.get()==-1,"有参构造函数失败!!");
    check(fd3.valid()==false,"valid函数判断有误");  
    fd3=std::move(fd2);
    check(is_fd_open(event_fd)==1,"");
    check(fd2.get()==-1,"有参构造函数失败!!");
    check(fd2.valid()==false,"valid函数判断有误"); 
    check(fd3.get()==event_fd,"有参构造函数失败!!");
    check(fd3.valid()==true,"valid函数判断有误");  
    //测试自移动赋值
    check(is_fd_open(event_fd)==1,"");
    fd3=std::move(fd3);
    check(is_fd_open(event_fd)==1,"");
    check(fd3.get()==event_fd,"有参构造函数失败!!");
    check(fd3.valid()==true,"valid函数判断有误");  
    std::cout<<"test_move_constructor end:"<<std::endl;
    //验证移动赋值本身fd有效的情况
    int event_fd2=eventfd(0,EFD_CLOEXEC|EFD_NONBLOCK);
    check(event_fd2!=-1,"eventfd create error");
    check(is_fd_open(event_fd2)==1,"");
    {
        nebula::base::UniqueFd fd4(event_fd2);
        check(is_fd_open(event_fd2)==1,"");
        check(fd4.get()==event_fd2,"有参构造函数失败!!");
        check(fd4.valid()==true,"valid函数判断有误"); 
        fd4=std::move(fd3);
        check(is_fd_open(event_fd2)==0,"");
        check(is_fd_open(event_fd)==1,"");
        check(fd4.get()==event_fd,"有参构造函数失败!!");
        check(fd4.valid()==true,"valid函数判断有误"); 
        check(fd3.get()==-1,"有参构造函数失败!!");
        check(fd3.valid()==false,"valid函数判断有误"); 
    }
    check(is_fd_open(event_fd)==0,"");
    //
    
}
void test_reset()
{
    std::cout<<"test_reset begin:"<<std::endl;
    //测试reset的状态机转换是否正确
    nebula::base::UniqueFd fd;
    check(fd.get()==-1,"有参构造函数失败!!");
    check(fd.valid()==false,"valid函数判断有误"); 
    //测试从empty->empty
    fd.reset(); 
    check(fd.get()==-1,"有参构造函数失败!!");
    check(fd.valid()==false,"valid函数判断有误"); 

    int event_fd=eventfd(0,EFD_CLOEXEC|EFD_NONBLOCK);
    check(event_fd!=-1,"eventfd create error");
    check(is_fd_open(event_fd)==1,"");
    nebula::base::UniqueFd fd2(event_fd);
    check(is_fd_open(event_fd)==1,"");
    check(fd2.get()==event_fd,"有参构造函数失败!!");
    check(fd2.valid()==true,"valid函数判断有误");
    //测试reset自身的fd
    fd2.reset(event_fd);
    check(is_fd_open(event_fd)==1,"");
    check(fd2.get()==event_fd,"有参构造函数失败!!");
    check(fd2.valid()==true,"valid函数判断有误");

    int event_fd2=eventfd(0,EFD_CLOEXEC|EFD_NONBLOCK);
    check(event_fd2!=-1,"eventfd create error");
    check(is_fd_open(event_fd2)==1,"");
    //测试reset其他有效的fd,然后是否关闭自己的fd
    fd2.reset(event_fd2);
    check(is_fd_open(event_fd2)==1,"");
    check(is_fd_open(event_fd)==0,"");
    check(fd2.get()==event_fd2,"有参构造函数失败!!");
    check(fd2.valid()==true,"valid函数判断有误");

    //测试从owning到empty
    fd2.reset();
    check(is_fd_open(event_fd2)==0,"");
    check(fd2.get()==-1,"有参构造函数失败!!");
    check(fd2.valid()==false,"valid函数判断有误");
    std::cout<<"test_reset end:"<<std::endl;
}
//空对象测试
void test_empty_state()
{   
    std::cout<<"test_empty_state begin:"<<std::endl;
    nebula::base::UniqueFd fd;
    check(fd.get()==-1,"有参构造函数失败!!");
    check(fd.valid()==false,"valid函数判断有误");
    //空对象调用release
    int old_fd=fd.release();
    check(old_fd==-1,"空对象release失败");
    check(fd.get()==-1,"有参构造函数失败!!");
    check(fd.valid()==false,"valid函数判断有误");
    //空对象移动构造
    nebula::base::UniqueFd fd2(std::move(fd));
    check(fd2.get()==-1,"有参构造函数失败!!");
    check(fd2.valid()==false,"valid函数判断有误");
    check(fd.get()==-1,"有参构造函数失败!!");
    check(fd.valid()==false,"valid函数判断有误");
    //将持有资源的对象移动赋值给空对象
    int event_fd=eventfd(0,EFD_CLOEXEC|EFD_NONBLOCK);
    check(event_fd!=-1,"eventfd create error");
    check(is_fd_open(event_fd)==1,"eventfd create error");
    check(fd2.get()==-1,"有参构造函数失败!!");
    check(fd2.valid()==false,"valid函数判断有误");
    fd2.reset(event_fd);
    check(is_fd_open(event_fd)==1,"eventfd create error");
    check(fd2.get()==event_fd,"有参构造函数失败!!");
    check(fd2.valid()==true,"valid函数判断有误");
    fd=std::move(fd2);
    check(is_fd_open(event_fd)==1,"eventfd create error");
    check(fd2.get()==-1,"有参构造函数失败!!");
    check(fd2.valid()==false,"valid函数判断有误");
    check(fd.get()==event_fd,"有参构造函数失败!!");
    check(fd.valid()==true,"valid函数判断有误");
    //将空对象移动赋值给持有资源的对象
    fd=std::move(fd2);
     check(fd2.get()==-1,"有参构造函数失败!!");
    check(fd2.valid()==false,"valid函数判断有误");
    check(fd.get()==-1,"有参构造函数失败!!");
    check(fd.valid()==false,"valid函数判断有误");
    check(is_fd_open(event_fd)==0,"eventfd create error");
    std::cout<<"test_empty_state end:"<<std::endl;
}

//测试异常情况下,RAII是否还能很好的管理资源
void test_exception_safety()
{
    bool status=false;
    std::cout<<"test_exception_safety begin:"<<std::endl;
    //创建有效的fd
    int event_fd=eventfd(0,EFD_CLOEXEC|EFD_NONBLOCK);
    check(event_fd!=-1,"eventfd create error");
    check(is_fd_open(event_fd)==1,"eventfd create error");
   try
   {
      nebula::base::UniqueFd fd(event_fd);
      check(fd.get()==event_fd,"有参构造函数失败!!");
      check(fd.valid()==true,"valid函数判断有误");
      check(is_fd_open(event_fd)==1,"eventfd create error");
      //抛出异常
      throw std::runtime_error("抛出异常");
   }
   catch(const std::runtime_error& e)
   {
      status=true;
      std::cerr << e.what() << '\n';
      check(is_fd_open(event_fd)==0,"eventfd create error");
   }
   check(is_fd_open(event_fd)==0,"eventfd create error");
   if(status)
   {
        std::cout<<"进入了catch"<<std::endl;
   }
   std::cout<<"test_exception_safety end:"<<std::endl;
}
//测试声明的函数是否符合我们的类型要求
void type_traits()
{
    std::cout<<"type_traits begin:"<<std::endl;
    using T=nebula::base::UniqueFd;
    static_assert(std::is_default_constructible_v<T> == true);
    static_assert(std::is_copy_constructible_v<T> == false);
    static_assert(std::is_copy_assignable_v<T> == false);
    static_assert(std::is_move_constructible_v<T> == true);
    static_assert(std::is_move_assignable_v<T> == true);
    static_assert(std::is_nothrow_move_constructible_v<T> == true);
    static_assert(std::is_nothrow_move_assignable_v<T> == true);
    static_assert(std::is_nothrow_destructible_v<T> == true);
    static_assert(std::is_convertible_v<int, T> == false);
    std::cout<<"type_traits end:"<<std::endl;
}
int main()
{
    //测试默认构造函数
   test_default_constructor();
   test_adopt_constructor();
   test_release();
   test_move_constructor();
   test_reset();
   test_empty_state();
   test_exception_safety();
   type_traits();
    return 0;
}