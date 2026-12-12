file(MAKE_DIRECTORY "${WORK}")
set(output "${WORK}/tokens.i64")
execute_process(
    COMMAND "${CMAKE_COMMAND}" -E env --unset=EVE_ONNX_GPU "${PROBE}" "${MODEL}" y "${output}" " +1, -2 "
    RESULT_VARIABLE status OUTPUT_VARIABLE log ERROR_VARIABLE error)
if(NOT status STREQUAL "0" OR NOT log MATCHES "ONNX_RUN_PASS backend=engine_cpu")
    message(FATAL_ERROR "ONNX CPU probe failed (${status}): ${log}${error}")
endif()
file(READ "${output}" output_bytes HEX)
if(NOT output_bytes STREQUAL "0100000000000000feffffffffffffff")
    message(FATAL_ERROR "ONNX probe returned unexpected Int64 bytes: ${output_bytes}")
endif()

foreach(ids IN ITEMS "1trailing" "1," "1,,2" "9223372036854775808")
    execute_process(COMMAND "${PROBE}" "${MODEL}" y "${output}" "${ids}"
        RESULT_VARIABLE status ERROR_VARIABLE error)
    if(NOT status STREQUAL "2" OR NOT error MATCHES "Token IDs must be")
        message(FATAL_ERROR "ONNX probe failed to reject token list '${ids}' (${status}): ${error}")
    endif()
endforeach()
