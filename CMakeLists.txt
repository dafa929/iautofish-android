cmake_minimum_required(VERSION 3.21)
project(iautofish LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

file(GLOB_RECURSE SOURCES "src/*.cpp")
add_library(${PROJECT_NAME} SHARED ${SOURCES})

find_library(log-lib log)
target_link_libraries(${PROJECT_NAME} PRIVATE ${log-lib} dl)
