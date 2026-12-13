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
target_compile_definitions(riktig-cpp-case-runner PRIVATE RIKTIG_TEST_CXX="${RIKTIG_CLANGXX}")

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

add_executable(riktig-cpp-report-issue-test runner/ReportIssueTest.cpp)
target_link_libraries(riktig-cpp-report-issue-test PRIVATE riktigrefactor-cpp)
add_test(NAME report-issue COMMAND riktig-cpp-report-issue-test "${CMAKE_CURRENT_SOURCE_DIR}/report-issue/approved.md")

add_executable(riktig-cpp-doctor-test runner/DoctorTest.cpp)
target_link_libraries(riktig-cpp-doctor-test PRIVATE riktigrefactor-cpp)
add_test(NAME doctor COMMAND riktig-cpp-doctor-test "${CMAKE_CURRENT_SOURCE_DIR}/doctor/approved.txt")

file(GLOB_RECURSE case_files CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/cases/*/case.json")
foreach(case_file IN LISTS case_files)
    get_filename_component(case_directory "${case_file}" DIRECTORY)
    file(RELATIVE_PATH case_name "${CMAKE_CURRENT_SOURCE_DIR}/cases" "${case_directory}")
    add_test(NAME "${case_name}" COMMAND riktig-cpp-case-runner "${case_directory}")
endforeach()
