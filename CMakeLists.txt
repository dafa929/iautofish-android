cmake_minimum_required(VERSION 3.21)
project(iautofish LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

file(GLOB_RECURSE SOURCES "src/*.cpp")
add_library(${PROJECT_NAME} SHARED ${SOURCES})

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# Tautkan pustaka GlossHook arm64-v8a
add_library(glosshook SHARED IMPORTED)
set_target_properties(glosshook PROPERTIES
    IMPORTED_LOCATION ${CMAKE_CURRENT_SOURCE_DIR}/libs/arm64-v8a/libGlossHook.so
)

find_library(log-lib log)
target_link_libraries(${PROJECT_NAME} PRIVATE glosshook ${log-lib})
