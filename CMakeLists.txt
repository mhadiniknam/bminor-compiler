cmake_minimum_required(VERSION 3.16)
project(bminor_phase1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(bminor_core
    src/token.cpp
    src/lexer.cpp
    src/ast.cpp
    src/parser.cpp
    src/symbol_table.cpp
    src/semantic_analyzer.cpp
    src/intellisense.cpp
    src/highlighter.cpp
)

target_include_directories(bminor_core PUBLIC include)
target_compile_options(bminor_core PRIVATE -Wall -Wextra -Wpedantic)

add_executable(bminor_ide src/main.cpp)
target_link_libraries(bminor_ide PRIVATE bminor_core)

enable_testing()
add_executable(bminor_tests tests/test_main.cpp)
target_link_libraries(bminor_tests PRIVATE bminor_core)
add_test(NAME bminor_tests COMMAND bminor_tests)
