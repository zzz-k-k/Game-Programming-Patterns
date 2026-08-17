cmake_minimum_required(VERSION 3.16)

project(command_console_example LANGUAGES CXX)

add_executable(command_console
    src/command_parser.cpp
    src/command_registry.cpp
    src/console_application.cpp
    src/main.cpp
)

target_include_directories(command_console PRIVATE include)
target_compile_features(command_console PRIVATE cxx_std_17)

if(MSVC)
    target_compile_options(command_console PRIVATE /W4 /permissive- /utf-8)
else()
    target_compile_options(command_console PRIVATE -Wall -Wextra -Wpedantic)
endif()
