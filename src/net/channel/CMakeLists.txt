add_library(CHANNEL STATIC channel.cpp) #静态库target

target_compile_options(CHANNEL PRIVATE -Wall -Wextra -Wpedantic) #编译选项

target_include_directories(CHANNEL PUBLIC ${PROJECT_SOURCE_DIR}/include)