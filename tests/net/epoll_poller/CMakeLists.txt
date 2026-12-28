add_executable(epoll_poller_test epoll_poller_test.cpp)

target_compile_options(epoll_poller_test PRIVATE -Wall -Wextra -Wpedantic)

target_link_libraries(epoll_poller_test PUBLIC EPOLL_POLLER)
add_test(NAME epoll_poller_test COMMAND epoll_poller_test)