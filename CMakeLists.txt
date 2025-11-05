cmake_minimum_required(VERSION 3.27)
project(cbox)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_compile_options(-Wall -Wextra -Wpedantic)
add_definitions(-D_GNU_SOURCE)

add_executable(cbox
        src/main.cpp
        src/container.cpp
        src/cgroup_manager.cpp
        src/image_manager.cpp
)

target_include_directories(cbox PRIVATE include)