cmake_minimum_required(VERSION 3.20)
project(kukulang C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Compiler flags
add_compile_options(-Wall -Wextra -pedantic)

# Compiler sources
set(SOURCES
    src/main.c
    src/lexer.c
    src/parser.c
    src/sema.c
    src/codegen.c
    src/util.c
)

# kukuc binary
add_executable(kukuc ${SOURCES})
target_include_directories(kukuc PRIVATE src)

# Runtime library (compiled separately, linked by clang after codegen)
add_library(kukuruntime STATIC runtime/runtime.c)

# Debug build
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    target_compile_options(kukuc PRIVATE -g -O0 -fsanitize=address)
    target_link_options(kukuc PRIVATE -fsanitize=address)
endif()

# Tests (run with: ctest --output-on-failure)
enable_testing()
foreach(t lexer parser sema)
    add_executable(test_${t} tests/test_${t}.c src/lexer.c src/parser.c src/sema.c)
    target_include_directories(test_${t} PRIVATE src tests)
    add_test(NAME ${t} COMMAND test_${t})
endforeach()

add_executable(test_runtime tests/test_runtime.c)
target_include_directories(test_runtime PRIVATE runtime tests)
target_link_libraries(test_runtime PRIVATE kukuruntime)
add_test(NAME runtime COMMAND test_runtime)

# Install
install(TARGETS kukuc DESTINATION bin)
