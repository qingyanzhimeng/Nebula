add_executable(channel_test channel_test.cpp)

target_compile_options(channel_test PRIVATE -Wall -Wextra -Wpedantic)

target_link_libraries(channel_test PUBLIC CHANNEL)
add_test(NAME channel_test COMMAND channel_test)