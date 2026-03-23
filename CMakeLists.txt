cmake_minimum_required(VERSION 3.21)
project(ApiMonitor LANGUAGES C CXX ASM_MASM)

add_compile_options("$<$<COMPILE_LANGUAGE:C,CXX>:/utf-8>")

set(CMAKE_C_STANDARD 17)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

find_package(Qt6 REQUIRED COMPONENTS Widgets)

add_library(ApiMonitor SHARED
        core/ApiMonitor.c)
add_library(ApiMonitorTestDll SHARED test/TestDll.c)

add_executable(ApiMonitorTest
        test/Test.c
)

add_executable(CliTest core/cliTest.c)
add_library(InjectDll SHARED
        core/InjectDll.c
        core/syscalls_rw.c
        core/syscalls_rw_-asm.x64.asm)

add_executable(ApiMonitorQtUI
        ui/main.cpp
        ui/UiPreviewWindow.cpp
        ui/UiPreviewWindow.h
        ui/ApiMonitorBridge.cpp
        ui/ApiMonitorBridge.h
)

target_link_libraries(CliTest ApiMonitor)
target_link_libraries(ApiMonitorTest ApiMonitorTestDll)
target_link_libraries(ApiMonitorQtUI Qt6::Widgets ApiMonitor psapi dbghelp)
target_include_directories(ApiMonitorQtUI PRIVATE core ui)

add_dependencies(ApiMonitorTest InjectDll ApiMonitor)
add_dependencies(ApiMonitorQtUI InjectDll ApiMonitor)

foreach (target ApiMonitorTest CliTest ApiMonitor InjectDll ApiMonitorQtUI)
    target_compile_definitions(${target} PRIVATE UNICODE)
endforeach ()
