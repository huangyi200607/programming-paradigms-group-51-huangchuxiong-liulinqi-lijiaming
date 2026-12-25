string(RANDOM LENGTH 12 ALPHABET 0123456789abcdef test_id)
set(test_dir "${CMAKE_CURRENT_BINARY_DIR}/checkpoint-restart-${test_id}")
file(MAKE_DIRECTORY "${test_dir}")

foreach(stage save resume verify)
    execute_process(
        COMMAND "${test_exe}" "${stage}"
        WORKING_DIRECTORY "${test_dir}"
        RESULT_VARIABLE result
    )
    if(NOT result STREQUAL "0")
        message(FATAL_ERROR "${stage} failed (${result}). Test files at ${test_dir}")
    endif()
endforeach()

file(REMOVE "${test_dir}/adventure.save" "${test_dir}/completed.history")
