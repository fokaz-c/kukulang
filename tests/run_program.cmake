# Compile a .kuku program to C, build it, run it and compare the output.
# cmake -DKUKUC= -DCC= -DSRC= -DEXPECTED= -DRUNTIME= -DWORK= -P run_program.cmake
# -DSANITIZE=ON builds with ASan and UBSan and, for a program that exits 0,
# fails on leaks. A runtime error exit may leak.
# The expected file holds stdout+stderr followed by "exit=<status>".
file(MAKE_DIRECTORY ${WORK})

execute_process(COMMAND ${KUKUC} ${SRC} -o ${WORK}/out.c RESULT_VARIABLE rc)
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "kukuc failed: ${rc}")
endif()

file(READ ${EXPECTED} want)
set(sanitize)
if(SANITIZE)
    set(sanitize -g -fsanitize=address,undefined -fno-sanitize-recover=all)
    set(leaks 0)
    if(want MATCHES "exit=0\n$")
        set(leaks 1)
    endif()
    set(ENV{ASAN_OPTIONS} detect_leaks=${leaks})
endif()

execute_process(
    COMMAND ${CC} -std=c11 ${sanitize} -Wall -Wextra -pedantic -Werror
            -Wno-unused-variable -Wno-unused-but-set-variable
            -Wno-unused-function -I${RUNTIME}
            ${WORK}/out.c ${RUNTIME}/runtime.c -o ${WORK}/prog
    RESULT_VARIABLE rc)
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "C compiler rejected the generated code")
endif()

string(REGEX REPLACE "\\.expected$" ".in" input ${EXPECTED})
set(stdin_args)
if(EXISTS ${input})
    set(stdin_args INPUT_FILE ${input})
endif()

execute_process(COMMAND ${WORK}/prog ${stdin_args}
    OUTPUT_VARIABLE out ERROR_VARIABLE out RESULT_VARIABLE rc)
if(NOT "${out}exit=${rc}\n" STREQUAL want)
    message(FATAL_ERROR "wrong output:\n${out}exit=${rc}\nexpected:\n${want}")
endif()
