# Some cases need GCC, whose output differs from clang's; without it they are skipped. On macOS `g++` is clang.
set(RIKTIG_TEST_GXX "")
if(NOT WIN32)
    foreach(name IN ITEMS g++ g++-16 g++-15 g++-14 g++-13)
        find_program(RIKTIG_FOUND_${name} ${name})
        if(RIKTIG_FOUND_${name} AND NOT RIKTIG_TEST_GXX)
            execute_process(COMMAND ${RIKTIG_FOUND_${name}} --version OUTPUT_VARIABLE version ERROR_QUIET)
            if(version MATCHES "Free Software Foundation")
                set(RIKTIG_TEST_GXX "${RIKTIG_FOUND_${name}}")
            endif()
        endif()
    endforeach()
endif()

add_executable(riktig-cpp-case-runner
    runner/CaseFiles.cpp
    runner/CaseRunner.cpp
    runner/NaiveExtractIife.cpp
    runner/NaiveExtractMethod.cpp
    runner/NaiveExtractObjectFromArguments.cpp
    runner/NaiveMakeMethodStatic.cpp
    runner/NaiveMoveStaticMember.cpp
    runner/NaiveConvertToInstanceMethod.cpp
    runner/NaiveRename.cpp
)
target_link_libraries(riktig-cpp-case-runner PRIVATE riktigrefactor-cpp)
target_compile_definitions(riktig-cpp-case-runner PRIVATE
    RIKTIG_TEST_CXX="${RIKTIG_CLANGXX}" RIKTIG_TEST_GXX="${RIKTIG_TEST_GXX}")

# Commands that print fixed text: the whole output is compared with a file.
add_test(NAME cli/skill
    COMMAND ${CMAKE_COMMAND} "-DCOMMAND=$<TARGET_FILE:riktig-cpp>;skill"
        "-DEXPECTED=${CMAKE_SOURCE_DIR}/src/cli/SKILL.md" -P ${CMAKE_CURRENT_SOURCE_DIR}/cli/ExpectOutput.cmake)

add_test(NAME cli/install
    COMMAND ${CMAKE_COMMAND} "-DCOMMAND=$<TARGET_FILE:riktig-cpp>;install"
        "-DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/cli/install.expected.txt" -P ${CMAKE_CURRENT_SOURCE_DIR}/cli/ExpectOutput.cmake)

add_test(NAME cli/help
    COMMAND ${CMAKE_COMMAND} "-DCOMMAND=$<TARGET_FILE:riktig-cpp>;--help"
        "-DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/cli/help.expected.txt" -P ${CMAKE_CURRENT_SOURCE_DIR}/cli/ExpectOutput.cmake)

# Commands on the small workspace tests/cli/duplicates.
function(add_workspace_test name exit_code)
    add_test(NAME cli/${name}
        COMMAND ${CMAKE_COMMAND} "-DCOMMAND=$<TARGET_FILE:riktig-cpp>;${ARGN}"
            "-DINPUT=${CMAKE_CURRENT_SOURCE_DIR}/cli/duplicates" "-DWORKSPACE=${CMAKE_CURRENT_BINARY_DIR}/cli/${name}"
            "-DEXIT_CODE=${exit_code}" "-DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/cli/${name}.expected.txt"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/cli/ExpectOutputInWorkspace.cmake)
endfunction()
add_workspace_test(experimental 1 rename --workspace . --file main.cpp --at 3:5 --new-name size)
add_workspace_test(experimental-without-workspace 1 rename --workspace missing --json)
add_workspace_test(replace-duplicate-method 0
    replace-duplicate-method --workspace . --file shapes.h --at 3:5 --keep-file main.cpp --keep-at 3:5 --experimental)
# The form before `--keep-at`, which gives the same result.
add_test(NAME cli/replace-duplicate-method-with-duplicate-at
    COMMAND ${CMAKE_COMMAND}
        "-DCOMMAND=$<TARGET_FILE:riktig-cpp>;replace-duplicate-method;--workspace;.;--file;main.cpp;--at;3:5;--duplicate-file;shapes.h;--duplicate-at;3:5;--experimental"
        "-DINPUT=${CMAKE_CURRENT_SOURCE_DIR}/cli/duplicates"
        "-DWORKSPACE=${CMAKE_CURRENT_BINARY_DIR}/cli/replace-duplicate-method-with-duplicate-at"
        "-DEXIT_CODE=0" "-DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/cli/replace-duplicate-method.expected.txt"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/cli/ExpectOutputInWorkspace.cmake)

# Tries the extractions at every place of the cases' programs; it takes hours, so it runs only with
# RIKTIG_EVERY_PLACE=1 and is otherwise reported as skipped.
add_executable(riktig-cpp-every-place runner/CaseFiles.cpp runner/EveryPlace.cpp)
target_link_libraries(riktig-cpp-every-place PRIVATE riktigrefactor-cpp)
target_compile_definitions(riktig-cpp-every-place PRIVATE
    RIKTIG_TEST_CXX="${RIKTIG_CLANGXX}" RIKTIG_TEST_GXX="${RIKTIG_TEST_GXX}")
foreach(refactoring IN ITEMS extract-method extract-iife)
    add_test(NAME every-place/${refactoring}
        COMMAND riktig-cpp-every-place "${CMAKE_CURRENT_SOURCE_DIR}/cases/${refactoring}")
    set_tests_properties(every-place/${refactoring} PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 86400)
endforeach()

add_executable(riktig-cpp-pattern-regex-test runner/PatternRegexTest.cpp)
target_link_libraries(riktig-cpp-pattern-regex-test PRIVATE riktigrefactor-cpp)
add_test(NAME pattern-regex COMMAND riktig-cpp-pattern-regex-test)

add_executable(riktig-cpp-explanations-test runner/ExplanationsTest.cpp)
target_link_libraries(riktig-cpp-explanations-test PRIVATE riktigrefactor-cpp)
add_test(NAME explanations COMMAND riktig-cpp-explanations-test "${CMAKE_SOURCE_DIR}/src/riktig/RefusalCodes.h")

# The command line and the MCP server, as processes.
add_executable(riktig-cpp-interface-test runner/InterfaceTest.cpp)
target_link_libraries(riktig-cpp-interface-test PRIVATE riktigrefactor-cpp)
add_dependencies(riktig-cpp-interface-test riktig-cpp)
add_test(NAME interface COMMAND riktig-cpp-interface-test $<TARGET_FILE:riktig-cpp>)

add_executable(riktig-cpp-commit-test runner/CommitTest.cpp)
target_link_libraries(riktig-cpp-commit-test PRIVATE riktigrefactor-cpp)
add_dependencies(riktig-cpp-commit-test riktig-cpp)
add_test(NAME commit COMMAND riktig-cpp-commit-test $<TARGET_FILE:riktig-cpp>)

add_executable(riktig-cpp-report-issue-test runner/ReportIssueTest.cpp)
target_link_libraries(riktig-cpp-report-issue-test PRIVATE riktigrefactor-cpp)
add_test(NAME report-issue COMMAND riktig-cpp-report-issue-test "${CMAKE_CURRENT_SOURCE_DIR}/report-issue/approved.md")

add_executable(riktig-cpp-commit-message-test runner/CaseFiles.cpp runner/CommitMessageTest.cpp)
target_link_libraries(riktig-cpp-commit-message-test PRIVATE riktigrefactor-cpp)
target_compile_definitions(riktig-cpp-commit-message-test PRIVATE
    RIKTIG_TEST_CXX="${RIKTIG_CLANGXX}" RIKTIG_TEST_GXX="${RIKTIG_TEST_GXX}")
add_test(NAME commit-message COMMAND riktig-cpp-commit-message-test
    "${CMAKE_CURRENT_SOURCE_DIR}/cases" "${CMAKE_CURRENT_SOURCE_DIR}/commit-message/approved.txt")

add_executable(riktig-cpp-doctor-test runner/DoctorTest.cpp)
target_link_libraries(riktig-cpp-doctor-test PRIVATE riktigrefactor-cpp)
add_test(NAME doctor COMMAND riktig-cpp-doctor-test "${CMAKE_CURRENT_SOURCE_DIR}/doctor/approved.txt")

add_executable(riktig-cpp-comments-of-tools-test runner/CaseFiles.cpp runner/CommentsOfToolsTest.cpp)
target_link_libraries(riktig-cpp-comments-of-tools-test PRIVATE riktigrefactor-cpp)
target_compile_definitions(riktig-cpp-comments-of-tools-test PRIVATE
    RIKTIG_TEST_CXX="${RIKTIG_CLANGXX}" RIKTIG_TEST_GXX="${RIKTIG_TEST_GXX}")
add_test(NAME comments-of-tools
    COMMAND riktig-cpp-comments-of-tools-test "${CMAKE_SOURCE_DIR}/docs/change-comment.md")

add_executable(riktig-cpp-every-comment-test runner/CaseFiles.cpp runner/EveryCommentTest.cpp)
target_link_libraries(riktig-cpp-every-comment-test PRIVATE riktigrefactor-cpp)
target_compile_definitions(riktig-cpp-every-comment-test PRIVATE
    RIKTIG_TEST_CXX="${RIKTIG_CLANGXX}" RIKTIG_TEST_GXX="${RIKTIG_TEST_GXX}")
add_test(NAME every-comment COMMAND riktig-cpp-every-comment-test "${CMAKE_CURRENT_SOURCE_DIR}/cases")

file(GLOB_RECURSE case_files CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/cases/*/case.json")
foreach(case_file IN LISTS case_files)
    get_filename_component(case_directory "${case_file}" DIRECTORY)
    file(RELATIVE_PATH case_name "${CMAKE_CURRENT_SOURCE_DIR}/cases" "${case_directory}")
    add_test(NAME "${case_name}" COMMAND riktig-cpp-case-runner "${case_directory}")
    set_tests_properties("${case_name}" PROPERTIES SKIP_RETURN_CODE 77)
endforeach()
