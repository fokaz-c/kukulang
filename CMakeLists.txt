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
    src/builtins.c
    src/codegen_c.c
)

# kukuc binary
add_executable(kukuc ${SOURCES})
target_include_directories(kukuc PRIVATE src)

# Runtime library (compiled separately, linked with the generated C)
add_library(kukuruntime STATIC runtime/runtime.c)

# Debug build
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    target_compile_options(kukuc PRIVATE -g -O0 -fsanitize=address)
    target_link_options(kukuc PRIVATE -fsanitize=address)
endif()

# Tests (run with: ctest --output-on-failure)
include(CheckCSourceCompiles)
enable_testing()
foreach(t lexer parser sema)
    add_executable(test_${t} tests/test_${t}.c src/lexer.c src/parser.c src/sema.c
        src/builtins.c)
    target_include_directories(test_${t} PRIVATE src tests)
    add_test(NAME ${t} COMMAND test_${t})
endforeach()

add_executable(test_runtime tests/test_runtime.c)
target_include_directories(test_runtime PRIVATE runtime tests)
target_link_libraries(test_runtime PRIVATE kukuruntime)
add_test(NAME runtime COMMAND test_runtime)

# End to end: .kuku -> C -> executable, then compare output. Where the C
# compiler has the sanitizers, each program also runs under them as memory_*.
set(CMAKE_REQUIRED_FLAGS -fsanitize=address,undefined)
set(CMAKE_REQUIRED_LINK_OPTIONS -fsanitize=address,undefined)
check_c_source_compiles("int main(void) { return 0; }" HAVE_SANITIZERS)
unset(CMAKE_REQUIRED_FLAGS)
unset(CMAKE_REQUIRED_LINK_OPTIONS)
foreach(p battle calculator hello-world structs factorial fibonacci fizzbuzz primes
          temperature greeting conversions semantics input divzero
          features modzero text badconvert bigconvert memory)
    set(src ${CMAKE_SOURCE_DIR}/examples/${p}.kuku)
    if(NOT EXISTS ${src})
        set(src ${CMAKE_SOURCE_DIR}/tests/programs/${p}.kuku)
    endif()
    add_test(NAME program_${p} COMMAND ${CMAKE_COMMAND}
        -DKUKUC=$<TARGET_FILE:kukuc> -DCC=${CMAKE_C_COMPILER} -DSRC=${src}
        -DEXPECTED=${CMAKE_SOURCE_DIR}/tests/programs/${p}.expected
        -DRUNTIME=${CMAKE_SOURCE_DIR}/runtime
        -DWORK=${CMAKE_BINARY_DIR}/programs/${p}
        -P ${CMAKE_SOURCE_DIR}/tests/run_program.cmake)
    if(HAVE_SANITIZERS)
        add_test(NAME memory_${p} COMMAND ${CMAKE_COMMAND}
            -DKUKUC=$<TARGET_FILE:kukuc> -DCC=${CMAKE_C_COMPILER} -DSRC=${src}
            -DEXPECTED=${CMAKE_SOURCE_DIR}/tests/programs/${p}.expected
            -DRUNTIME=${CMAKE_SOURCE_DIR}/runtime
            -DWORK=${CMAKE_BINARY_DIR}/memory/${p} -DSANITIZE=ON
            -P ${CMAKE_SOURCE_DIR}/tests/run_program.cmake)
    endif()
endforeach()

add_test(NAME bounded_memory COMMAND ${CMAKE_COMMAND}
    -DKUKUC=$<TARGET_FILE:kukuc> -DCC=${CMAKE_C_COMPILER}
    -DSRC=${CMAKE_SOURCE_DIR}/tests/programs/bounded.kuku
    -DRUNTIME=${CMAKE_SOURCE_DIR}/runtime
    -DWORK=${CMAKE_BINARY_DIR}/bounded
    -P ${CMAKE_SOURCE_DIR}/tests/bounded.cmake)

add_test(NAME driver COMMAND ${CMAKE_COMMAND}
    -DKUKUC=$<TARGET_FILE:kukuc> -DCC=${CMAKE_C_COMPILER}
    -DRUNTIME=${CMAKE_SOURCE_DIR}/runtime -DWORK=${CMAKE_BINARY_DIR}/driver
    -P ${CMAKE_SOURCE_DIR}/tests/driver_checks.cmake)

# Install
include(GNUInstallDirs)
install(TARGETS kukuc DESTINATION ${CMAKE_INSTALL_BINDIR})
# generated C is compiled together with these
install(FILES runtime/runtime.h runtime/runtime.c
    DESTINATION ${CMAKE_INSTALL_DATADIR}/kukuc/runtime)
