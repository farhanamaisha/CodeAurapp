execute_process(
    COMMAND "${COMPILER}" "${SOURCE}"
    INPUT_FILE "${INPUT_FILE}"
    OUTPUT_VARIABLE compiler_output
    RESULT_VARIABLE compiler_result
)

if(NOT compiler_result EQUAL 0)
    message(FATAL_ERROR "C++ compiler process failed: ${compiler_output}")
endif()

string(FIND "${compiler_output}" "\"programOutput\":[\"${EXPECTED_OUTPUT}\"]" output_position)
if(output_position EQUAL -1)
    message(FATAL_ERROR "Expected program output '${EXPECTED_OUTPUT}', got: ${compiler_output}")
endif()
