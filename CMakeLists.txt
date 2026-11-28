cmake_minimum_required(VERSION 3.20)
project(veroxin VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(veroxin_core STATIC
    src/diag/diagnostic.cpp
    src/cli/cli.cpp
    src/ast/dump.cpp
    src/lexer/lexer.cpp
    src/parser/parser.cpp
    src/frontend/frontend.cpp
    src/sema/sema.cpp
)
target_include_directories(veroxin_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")

add_executable(veroxin src/main.cpp)
target_link_libraries(veroxin PRIVATE veroxin_core)

include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
