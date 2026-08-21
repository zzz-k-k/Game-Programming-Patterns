cmake_minimum_required(VERSION 3.16)

project(command_model_example LANGUAGES CXX)

add_executable(command_model
    src/character.cpp
    src/getkey.cpp
    src/main.cpp
)

target_include_directories(command_model PRIVATE include)
target_compile_features(command_model PRIVATE cxx_std_17)

if(MSVC)
    target_compile_options(command_model PRIVATE /W4 /permissive- /utf-8)
else()
    target_compile_options(command_model PRIVATE -Wall -Wextra -Wpedantic)
endif()
