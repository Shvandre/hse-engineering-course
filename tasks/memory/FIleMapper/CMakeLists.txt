cmake_minimum_required(VERSION 3.16)
project(FileMapper CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(sort_data sort_data.cpp)
add_executable(generator generator.cpp)
add_executable(validator validator.cpp)
