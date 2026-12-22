cmake_minimum_required(VERSION 3.16) #支持的最小的版本

project(Nebula LANGUAGES CXX) #项目名字与语言

set(CMAKE_CXX_STANDARD 17) #设置C++标准为C++17
set(CMAKE_CXX_STANDARD_REQUIRED ON) #设置C++标准为必须的

include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
add_subdirectory(src)
add_subdirectory(apps)