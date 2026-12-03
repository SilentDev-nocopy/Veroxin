cmake_minimum_required(VERSION 3.20)
project(veroxin VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(LLVM REQUIRED CONFIG)
message(STATUS "Found LLVM ${LLVM_PACKAGE_VERSION}")
if(LLVM_VERSION_MAJOR VERSION_LESS 18)
    message(FATAL_ERROR
        "Veroxin requires LLVM 18 or newer; found ${LLVM_PACKAGE_VERSION}.")
endif()

add_library(veroxin_core STATIC
    src/diag/diagnostic.cpp
    src/cli/cli.cpp
    src/ast/dump.cpp
    src/lexer/lexer.cpp
    src/parser/parser.cpp
    src/frontend/frontend.cpp
    src/modules/loader.cpp
    src/modules/native.cpp
    src/sema/sema.cpp
    src/codegen/codegen.cpp
    src/build/driver.cpp
)
target_include_directories(veroxin_core PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    ${LLVM_INCLUDE_DIRS}
)
target_compile_definitions(veroxin_core PUBLIC ${LLVM_DEFINITIONS})
target_compile_definitions(veroxin_core PUBLIC
    VEROXIN_ASSETS_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/assets\")
target_link_libraries(veroxin_core PUBLIC LLVM)

add_executable(veroxin src/main.cpp)
target_link_libraries(veroxin PRIVATE veroxin_core)

include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
