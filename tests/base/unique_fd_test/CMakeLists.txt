add_executable(unique_fd_test unique_fd_test.cpp)

target_compile_options(unique_fd_test PRIVATE -Wall -Wextra -Wpedantic)

target_link_libraries(unique_fd_test PUBLIC UNIQUE_FD)
add_test(NAME unique_fd_test COMMAND unique_fd_test)