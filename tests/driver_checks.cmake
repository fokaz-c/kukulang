# Driver behaviour that a single program test cannot show.
# cmake -DKUKUC= -DCC= -DRUNTIME= -DWORK= -P driver_checks.cmake
file(REMOVE_RECURSE ${WORK})
file(MAKE_DIRECTORY ${WORK})

# -o must never overwrite the input, however the two paths reach it
set(source "print with 1\n")
file(WRITE ${WORK}/in.kuku "${source}")
file(CREATE_LINK ${WORK}/in.kuku ${WORK}/soft.c SYMBOLIC)
file(CREATE_LINK ${WORK}/in.kuku ${WORK}/hard.kuku) # a hard link

function(expect_refused input output)
    execute_process(COMMAND ${KUKUC} ${input} -o ${output}
        WORKING_DIRECTORY ${WORK} RESULT_VARIABLE rc ERROR_QUIET)
    file(READ ${WORK}/in.kuku now)
    if(NOT rc EQUAL 2 OR NOT now STREQUAL source)
        message(FATAL_ERROR "${input} -o ${output}: exit ${rc}, not refused")
    endif()
endfunction()

expect_refused(in.kuku in.kuku)
expect_refused(in.kuku ./in.kuku)
expect_refused(in.kuku ${WORK}/in.kuku)
expect_refused(in.kuku soft.c)
expect_refused(in.kuku hard.kuku)
expect_refused(hard.kuku in.kuku)

# a long "otherwise if" chain must not nest in the C (clang stops at 256)
set(chain "set n to 399 as int\nif n is 0 then\n    print with 0\n")
foreach(i RANGE 1 399)
    string(APPEND chain "otherwise if n is ${i} then\n    print with ${i}\n")
endforeach()
string(APPEND chain "otherwise\n    print with -1\nend\n")
file(WRITE ${WORK}/chain.kuku "${chain}")
execute_process(COMMAND ${KUKUC} chain.kuku -o chain.c
    WORKING_DIRECTORY ${WORK} RESULT_VARIABLE rc)
file(READ ${WORK}/chain.c c)
if(NOT rc EQUAL 0 OR c MATCHES "\t\t\t\t\t\t\t\t")
    message(FATAL_ERROR "chain was not compiled flat")
endif()
execute_process(COMMAND ${CC} -std=c11 -Wall -Werror -I${RUNTIME}
    ${WORK}/chain.c ${RUNTIME}/runtime.c -o ${WORK}/chain RESULT_VARIABLE rc)
execute_process(COMMAND ${WORK}/chain OUTPUT_VARIABLE out)
if(NOT rc EQUAL 0 OR NOT out STREQUAL "399\n")
    message(FATAL_ERROR "chain gave the wrong result: ${out}")
endif()

# an unknown escape is a compile error that names it
file(WRITE ${WORK}/escape.kuku "print with 1\nprint with \"a\\qb\"\n")
execute_process(COMMAND ${KUKUC} escape.kuku -o escape.c
    WORKING_DIRECTORY ${WORK} RESULT_VARIABLE rc ERROR_VARIABLE err)
if(NOT rc EQUAL 1 OR NOT err MATCHES "line 2: .*unknown escape '\\\\q'"
   OR EXISTS ${WORK}/escape.c)
    message(FATAL_ERROR "unknown escape: exit ${rc}: ${err}")
endif()

# every syntax error is reported, and nothing is checked or written after them
file(WRITE ${WORK}/bad.kuku "set x 1 as int\nprint with y\nprint 2\n")
execute_process(COMMAND ${KUKUC} bad.kuku -o bad.c --ast
    WORKING_DIRECTORY ${WORK} RESULT_VARIABLE rc OUTPUT_VARIABLE out
    ERROR_VARIABLE err)
set(wanted "line 1: expected 'to', got number '1'\n")
string(APPEND wanted "line 3: expected 'with', got number '2'\n")
if(NOT rc EQUAL 1 OR NOT err STREQUAL wanted OR NOT out STREQUAL ""
        OR EXISTS ${WORK}/bad.c)
    message(FATAL_ERROR "syntax errors: exit ${rc}, printed: ${out}${err}")
endif()
