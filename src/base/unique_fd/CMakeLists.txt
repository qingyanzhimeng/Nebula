add_library(UNIQUE_FD STATIC unique_fd.cpp) #静态库target

target_compile_options(UNIQUE_FD PRIVATE -Wall -Wextra -Wpedantic) #编译选项

message(STATUS "PROJECT_SOURCE_DIR = ${PROJECT_SOURCE_DIR}")

target_include_directories(UNIQUE_FD PUBLIC ${PROJECT_SOURCE_DIR}/include)