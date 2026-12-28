add_library(EPOLL_POLLER STATIC epoll_poller.cpp) #静态库target

target_compile_options(EPOLL_POLLER PRIVATE -Wall -Wextra -Wpedantic) #编译选项

target_include_directories(EPOLL_POLLER PUBLIC ${PROJECT_SOURCE_DIR}/include)

target_link_libraries(EPOLL_POLLER PUBLIC UNIQUE_FD)
target_link_libraries(EPOLL_POLLER PUBLIC CHANNEL)