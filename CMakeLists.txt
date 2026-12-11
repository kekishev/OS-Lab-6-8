cmake_minimum_required(VERSION 3.24)
project(OS_Lab_6_8 C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)

# RabbitMQ C client, built as a static library without SSL
include(FetchContent)
set(ENABLE_SSL_SUPPORT OFF)
set(BUILD_SHARED_LIBS OFF)
FetchContent_Declare(rabbitmq-c
        URL https://github.com/alanxz/rabbitmq-c/archive/refs/tags/v0.18.1.tar.gz
        URL_HASH SHA256=0779bd4f00175ff2f722f9dc43b542bea3bc606ed079e7099fa8a18627c2ddc9)
FetchContent_MakeAvailable(rabbitmq-c)

set(SRC ${CMAKE_SOURCE_DIR}/src/main)

add_library(common STATIC ${SRC}/common/common.c)
target_link_libraries(common PUBLIC rabbitmq::rabbitmq-static)
add_executable(controller ${SRC}/controller.c)
add_executable(worker ${SRC}/worker.c)
target_link_libraries(controller PRIVATE common)
target_link_libraries(worker PRIVATE common)
add_dependencies(controller worker)

foreach (target common controller worker)
    if (MSVC)
        target_compile_definitions(${target} PRIVATE _CRT_SECURE_NO_WARNINGS)
        target_compile_options(${target} PRIVATE /W4 /utf-8)
    else ()
        target_compile_options(${target} PRIVATE -Wall -Wextra)
    endif ()
endforeach ()
