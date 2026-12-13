execute_process(COMMAND "${program}" "${mode}"
    RESULT_VARIABLE status ERROR_VARIABLE diagnostics)
if(NOT status STREQUAL "0" OR NOT diagnostics MATCHES "Ladybyte allocation failed")
    message(FATAL_ERROR "Unexpected allocation failure result (${status}): ${diagnostics}")
endif()
