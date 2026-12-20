execute_process(
    COMMAND "${BENCHMARK}" --self-test
    COMMAND_ERROR_IS_FATAL ANY
)
execute_process(
    COMMAND "${BENCHMARK}" --rate 48000 --channels 1 --signal silence --seconds 0.002 --repeats 1
    OUTPUT_VARIABLE report
    OUTPUT_STRIP_TRAILING_WHITESPACE
    COMMAND_ERROR_IS_FATAL ANY
)
string(REPLACE "\n" ";" records "${report}")
list(LENGTH records count)
if(NOT count EQUAL 2)
    message(FATAL_ERROR "Expected one environment record and one case record")
endif()
list(GET records 0 environment)
list(GET records 1 result)
string(JSON version GET "${environment}" schema)
string(JSON rate GET "${result}" rate_hz)
string(JSON status GET "${result}" render_status)
string(JSON allocations GET "${result}" numerics ordinary_allocations)
if(NOT version STREQUAL "amber-signal.nv-benchmark.v1" OR NOT rate EQUAL 48000 OR
   NOT status STREQUAL "converged" OR NOT allocations EQUAL 0)
    message(FATAL_ERROR "Unexpected benchmark metadata or silence result")
endif()

execute_process(
    COMMAND "${BENCHMARK}" --oversampled --rate 44100 --channels 2 --block 17
        --signal silence --seconds 0.002 --repeats 1
    OUTPUT_VARIABLE report
    OUTPUT_STRIP_TRAILING_WHITESPACE
    COMMAND_ERROR_IS_FATAL ANY
)
string(REPLACE "\n" ";" records "${report}")
list(LENGTH records count)
if(NOT count EQUAL 4)
    message(FATAL_ERROR "Expected one environment and three oversampling timing records")
endif()
list(GET records 1 result)
string(JSON path GET "${result}" path)
string(JSON rate GET "${result}" internal_rate_hz)
string(JSON status GET "${result}" render_status)
string(JSON replay GET "${result}" numerics replay_mismatches)
if(NOT path STREQUAL "2x" OR NOT rate EQUAL 88200 OR NOT status STREQUAL "converged" OR
   NOT replay EQUAL 0)
    message(FATAL_ERROR "Unexpected 2x benchmark metadata or partition replay result")
endif()

foreach(solver IN ITEMS dense exact-zero schur)
    execute_process(
        COMMAND "${BENCHMARK}" --oversampled --linear "${solver}" --rate 48000
            --channels 2 --block 17 --signal stress --seconds 0.002 --repeats 1
        OUTPUT_VARIABLE report
        OUTPUT_STRIP_TRAILING_WHITESPACE
        COMMAND_ERROR_IS_FATAL ANY
    )
    string(REPLACE "\n" ";" records "${report}")
    list(GET records 1 result)
    string(JSON selected GET "${result}" linear)
    string(JSON replay GET "${result}" numerics replay_mismatches)
    string(JSON allocations GET "${result}" numerics ordinary_allocations)
    if(NOT selected STREQUAL solver OR NOT replay EQUAL 0 OR NOT allocations EQUAL 0)
        message(FATAL_ERROR "Linear selector or 2x replay changed: ${solver}")
    endif()
endforeach()
