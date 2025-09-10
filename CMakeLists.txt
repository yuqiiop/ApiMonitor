cmake_minimum_required(VERSION 4.0)
project(ApiMonitor C)

add_compile_options("/utf-8")

set(BASE_DIR E:\\SuperCodes\\CDEV\\console\\ApiMonitor) #设置项目根目录

set(EXECUTABLE_OUTPUT_PATH ${BASE_DIR}/build)
set(LIBRARY_OUTPUT_PATH ${BASE_DIR}/build)

set(CMAKE_C_STANDARD 17)

add_library(ApiMonitor SHARED
        core/ApiMonitor.c
        test/Test.c
        test/TestDll.c
        test/TestDll.h
        core/cliTest.c)

add_executable(ApiMonitorTest
        test/Test.c
)

add_executable(CliTest core/cliTest.c)

target_link_libraries(CliTest ApiMonitor)
target_link_libraries(ApiMonitorTest ApiMonitor)

foreach (target ApiMonitorTest CliTest ApiMonitor)
    target_compile_definitions(${target} PRIVATE UNICODE)
endforeach ()
add_library(InjectDll core/InjectDll.c)
