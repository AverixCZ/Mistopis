cmake_minimum_required(VERSION 3.22.1)
project(mistopis_android LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Reuse the exact same C++ geographic database & QuizEngine from the repo root
set(REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../../..")

add_library(mistopis_jni SHARED
    jni_bridge.cpp
    "${REPO_ROOT}/src/data_cr.cpp"
    "${REPO_ROOT}/src/data_evropa.cpp"
    "${REPO_ROOT}/src/data_svet.cpp"
)

target_include_directories(mistopis_jni PRIVATE "${REPO_ROOT}")
target_compile_options(mistopis_jni PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(mistopis_jni PRIVATE log)
