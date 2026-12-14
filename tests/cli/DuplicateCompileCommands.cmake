# Runs Extract Method in a workspace whose compile_commands.json lists one file twice: with the same command apart from
# the output file, the tool parses it once; with different commands, it refuses and says why.
set(workspace "${WORK_DIRECTORY}/duplicate-compile-commands")
file(REMOVE_RECURSE "${workspace}")
file(WRITE "${workspace}/main.cpp" "int twice(int value) { return value * 2; }\nint main() { return twice(2) == 4 ? 0 : 1; }\n")

function(write_commands second_define)
    file(WRITE "${workspace}/compile_commands.json" "[
  {\"directory\": \"${workspace}\", \"arguments\": [\"clang++\", \"-std=c++20\", \"-c\", \"main.cpp\", \"-o\", \"first.o\"], \"file\": \"main.cpp\"},
  {\"directory\": \"${workspace}\", \"arguments\": [\"clang++\", \"-std=c++20\", ${second_define}\"-c\", \"main.cpp\", \"-o\", \"second.o\"], \"file\": \"main.cpp\"}
]
")
endfunction()

set(extract ${TOOL} extract-method --experimental --workspace "${workspace}" --file main.cpp --from 1:31 --to 1:40
    --new-name doubled)

write_commands("")
execute_process(COMMAND ${extract} RESULT_VARIABLE exit_code OUTPUT_VARIABLE output ERROR_VARIABLE error)
if(NOT exit_code EQUAL 0 OR NOT output MATCHES "doubled")
    message(FATAL_ERROR "With the same command twice, expected the extraction, got exit code ${exit_code}:\n${output}${error}")
endif()

write_commands("\"-DSECOND\", ")
execute_process(COMMAND ${extract} RESULT_VARIABLE exit_code OUTPUT_VARIABLE output ERROR_VARIABLE error)
if(NOT exit_code EQUAL 1 OR NOT "${output}${error}" MATCHES "workspace-does-not-compile.*gives main.cpp 2 different commands")
    message(FATAL_ERROR "With different commands, expected the refusal, got exit code ${exit_code}:\n${output}${error}")
endif()
