# A long input and joining loop must run in a small address space.
# cmake -DKUKUC= -DCC= -DSRC= -DRUNTIME= -DWORK= -P bounded.cmake
file(MAKE_DIRECTORY ${WORK})

execute_process(COMMAND ${KUKUC} ${SRC} -o ${WORK}/out.c RESULT_VARIABLE rc)
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "kukuc failed: ${rc}")
endif()
execute_process(COMMAND ${CC} -std=c11 -Wall -Werror -I${RUNTIME}
    ${WORK}/out.c ${RUNTIME}/runtime.c -o ${WORK}/prog RESULT_VARIABLE rc)
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "C compiler rejected the generated code")
endif()

# 20000 lines of 2000 bytes: 40 MB of input
string(REPEAT "a" 1999 line)
string(APPEND line "\n")
string(REPEAT "${line}" 1000 chunk)
file(WRITE ${WORK}/in "20000\n")
foreach(i RANGE 1 20)
    file(APPEND ${WORK}/in "${chunk}")
endforeach()

# ulimit -v is in KiB: 64 MB. Without freeing this needs hundreds of MB.
execute_process(COMMAND sh -c "ulimit -v 65536 && exec ./prog"
    WORKING_DIRECTORY ${WORK} INPUT_FILE ${WORK}/in
    OUTPUT_VARIABLE out ERROR_VARIABLE out RESULT_VARIABLE rc)
if(NOT rc EQUAL 0 OR NOT out STREQUAL "false\ndone\n")
    message(FATAL_ERROR "exit ${rc}: ${out}")
endif()
