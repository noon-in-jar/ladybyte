execute_process(COMMAND "${program}" "${mode}" RESULT_VARIABLE status ERROR_VARIABLE log)
if(status EQUAL 0 OR NOT log MATCHES "AddressSanitizer: ${expected}")
    message(FATAL_ERROR "Unexpected ${mode} result ${status} ${log}")
endif()
