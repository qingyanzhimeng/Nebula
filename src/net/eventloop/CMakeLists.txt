add_library(EVENTLOOP STATIC eventloop.cpp) #静态库target

target_compile_options(EVENTLOOP PRIVATE -Wall -Wextra -Wpedantic) #编译选项

target_include_directories(EVENTLOOP PUBLIC ${PROJECT_SOURCE_DIR}/include)
