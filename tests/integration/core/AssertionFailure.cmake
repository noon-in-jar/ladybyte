execute_process(COMMAND "${program}" "${mode}"
    RESULT_VARIABLE status ERROR_VARIABLE diagnostics TIMEOUT 10)
if(status STREQUAL "0" OR NOT diagnostics MATCHES "${expected}")
    message(FATAL_ERROR "Unexpected fatal assertion result (${status}): ${diagnostics}")
endif()
