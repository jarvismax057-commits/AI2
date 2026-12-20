if(NOT DEFINED PERSONAL_AI_EXECUTABLE OR NOT DEFINED WORK_DIR)
    message(FATAL_ERROR "PERSONAL_AI_EXECUTABLE and WORK_DIR are required")
endif()

file(REMOVE_RECURSE "${WORK_DIR}")
file(MAKE_DIRECTORY "${WORK_DIR}/data" "${WORK_DIR}/allowed")

set(DATA_DIR "${WORK_DIR}/data")
set(NOTE_FILE "${WORK_DIR}/allowed/note.txt")

execute_process(
    COMMAND "${PERSONAL_AI_EXECUTABLE}" --data-dir "${DATA_DIR}" --command "identity set IntegrationName"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error
)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "identity command failed: ${output} ${error}")
endif()

execute_process(
    COMMAND "${PERSONAL_AI_EXECUTABLE}" --data-dir "${DATA_DIR}" --command "memory add preferences true integration-tea"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error
)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "approved memory command failed: ${output} ${error}")
endif()

execute_process(
    COMMAND "${PERSONAL_AI_EXECUTABLE}" --data-dir "${DATA_DIR}" --command "memory add private false private-note"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error
)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "unapproved memory command failed: ${output} ${error}")
endif()

execute_process(
    COMMAND "${PERSONAL_AI_EXECUTABLE}" --data-dir "${DATA_DIR}" --command "permissions grant write ${WORK_DIR}/allowed"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error
)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "permission command failed: ${output} ${error}")
endif()

execute_process(
    COMMAND "${PERSONAL_AI_EXECUTABLE}" --data-dir "${DATA_DIR}" --command "permissions grant read ${WORK_DIR}/allowed"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error
)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "read permission command failed: ${output} ${error}")
endif()

execute_process(
    COMMAND "${PERSONAL_AI_EXECUTABLE}" --data-dir "${DATA_DIR}" --command "action write ${NOTE_FILE} false persisted"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error
)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "action write failed: ${output} ${error}")
endif()

execute_process(
    COMMAND "${PERSONAL_AI_EXECUTABLE}" --data-dir "${DATA_DIR}" --command "action read ${NOTE_FILE}"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error
)
if(NOT result EQUAL 0 OR NOT output MATCHES "persisted")
    message(FATAL_ERROR "action read failed or returned wrong content: ${output} ${error}")
endif()

execute_process(
    COMMAND "${PERSONAL_AI_EXECUTABLE}" --data-dir "${DATA_DIR}" --command "memory search integration"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error
)
if(NOT result EQUAL 0 OR NOT output MATCHES "integration-tea" OR output MATCHES "private-note")
    message(FATAL_ERROR "memory search returned incorrect records: ${output} ${error}")
endif()

execute_process(
    COMMAND "${PERSONAL_AI_EXECUTABLE}" --data-dir "${DATA_DIR}" --command "status"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error
)
if(NOT result EQUAL 0 OR NOT output MATCHES "IntegrationName")
    message(FATAL_ERROR "settings did not persist across processes: ${output} ${error}")
endif()

foreach(required_file settings.ini memory.db permissions.ini actions.log)
    if(NOT EXISTS "${DATA_DIR}/${required_file}")
        message(FATAL_ERROR "Missing persistent file: ${required_file}")
    endif()
endforeach()

message(STATUS "CLI integration workflow passed")
