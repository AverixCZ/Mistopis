cmake_minimum_required(VERSION 3.20)
project(Mistopis LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(Mistopis
    main.cpp
    src/gtk3_dyn.cpp
    src/app.cpp
    src/data_cr.cpp
    src/data_evropa.cpp
    src/data_svet.cpp
)

target_compile_definitions(Mistopis PRIVATE
    MISTOPIS_ASSETS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets"
)

target_compile_options(Mistopis PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(Mistopis PRIVATE ${CMAKE_DL_LIBS})
