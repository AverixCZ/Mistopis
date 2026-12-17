cmake_minimum_required(VERSION 3.20)
project(Mistopis LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Platform-independent core library (shared between Linux desktop and future Android NDK)
add_library(mistopis_core STATIC
    src/data_cr.cpp
    src/data_evropa.cpp
    src/data_svet.cpp
)
target_include_directories(mistopis_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(mistopis_core PRIVATE -Wall -Wextra -Wpedantic)

# Linux Desktop GTK3 + Cairo executable
add_executable(Mistopis
    main.cpp
    src/gtk3_dyn.cpp
    src/app.cpp
)
target_compile_definitions(Mistopis PRIVATE
    MISTOPIS_ASSETS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets"
)
target_compile_options(Mistopis PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(Mistopis PRIVATE mistopis_core ${CMAKE_DL_LIBS})

# Unit tests
enable_testing()
add_executable(MistopisTests tests/test_mistopis.cpp)
target_compile_options(MistopisTests PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(MistopisTests PRIVATE mistopis_core)
add_test(NAME MistopisTests COMMAND MistopisTests)
