cmake_minimum_required(VERSION 3.16)

project(CppCompilerBackend LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

file(GLOB_RECURSE CPP_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp
)

add_executable(cpp_compiler main.cpp ${CPP_SOURCES})

target_include_directories(cpp_compiler PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

enable_testing()
add_test(NAME cpp_valid_sample COMMAND cpp_compiler ${CMAKE_CURRENT_SOURCE_DIR}/tests/sample_valid.cpp)
set_tests_properties(cpp_valid_sample PROPERTIES PASS_REGULAR_EXPRESSION "\"success\":true")
add_test(NAME cpp_input_sample COMMAND cpp_compiler ${CMAKE_CURRENT_SOURCE_DIR}/tests/sample_input.cpp)
set_tests_properties(cpp_input_sample PROPERTIES PASS_REGULAR_EXPRESSION "\"success\":true.*READ firstName.*READ age.*READLINE fullName")
add_test(NAME cpp_optimized_sample COMMAND cpp_compiler ${CMAKE_CURRENT_SOURCE_DIR}/tests/sample_optimized.cpp)
set_tests_properties(cpp_optimized_sample PROPERTIES PASS_REGULAR_EXPRESSION "t1 = 3")
add_test(NAME cpp_runtime_output COMMAND cpp_compiler ${CMAKE_CURRENT_SOURCE_DIR}/tests/sample_runtime.cpp)
set_tests_properties(cpp_runtime_output PROPERTIES PASS_REGULAR_EXPRESSION "\"programOutput\":\\[\"Sum: 3.14 = 3\",\"OK\"\\]")
add_test(NAME cpp_for_loop_increment COMMAND cpp_compiler ${CMAKE_CURRENT_SOURCE_DIR}/tests/sample_for_loop.cpp)
set_tests_properties(cpp_for_loop_increment PROPERTIES PASS_REGULAR_EXPRESSION "\"programOutput\":\\[\"012321\"\\]")
add_test(
    NAME cpp_for_loop_plus_assign
    COMMAND ${CMAKE_COMMAND}
        -DCOMPILER=$<TARGET_FILE:cpp_compiler>
        -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/sample_for_loop_plus_assign.cpp
        -DINPUT_FILE=${CMAKE_CURRENT_SOURCE_DIR}/tests/sample_for_loop_plus_assign_input.txt
        -DEXPECTED_OUTPUT=15
        -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_runtime_output.cmake
)
add_test(NAME cpp_string_character_count COMMAND cpp_compiler ${CMAKE_CURRENT_SOURCE_DIR}/tests/sample_string_character_count.cpp)
set_tests_properties(cpp_string_character_count PROPERTIES PASS_REGULAR_EXPRESSION "\"programOutput\":\\[\"8\"\\]")
add_test(NAME cpp_continue_loops COMMAND cpp_compiler ${CMAKE_CURRENT_SOURCE_DIR}/tests/sample_continue.cpp)
set_tests_properties(cpp_continue_loops PROPERTIES PASS_REGULAR_EXPRESSION "\"programOutput\":\\[\"20\"\\]")
add_test(NAME cpp_break_loops COMMAND cpp_compiler ${CMAKE_CURRENT_SOURCE_DIR}/tests/sample_break.cpp)
set_tests_properties(cpp_break_loops PROPERTIES PASS_REGULAR_EXPRESSION "\"programOutput\":\\[\"10\"\\]")
add_test(
    NAME cpp_runtime_input
    COMMAND ${CMAKE_COMMAND}
        -DCOMPILER=$<TARGET_FILE:cpp_compiler>
        -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/sample_runtime_input.cpp
        -DINPUT_FILE=${CMAKE_CURRENT_SOURCE_DIR}/tests/sample_runtime_input.txt
        -DEXPECTED_OUTPUT=Hello,\ Ada!
        -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_runtime_output.cmake
)

function(add_invalid_compiler_test name source expected_error)
    add_test(
        NAME ${name}
        COMMAND ${CMAKE_COMMAND}
            -DCOMPILER=$<TARGET_FILE:cpp_compiler>
            -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/${source}
            -DEXPECTED_ERROR=${expected_error}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/expect_error.cmake
    )
endfunction()

add_invalid_compiler_test(cpp_invalid_semantic sample_invalid.cpp "Arithmetic operator")
add_invalid_compiler_test(cpp_invalid_lexical sample_lexical_invalid.cpp "Unexpected character")
add_invalid_compiler_test(cpp_invalid_syntax sample_syntax_invalid.cpp "expected ';'")
add_invalid_compiler_test(cpp_invalid_scope sample_scope_invalid.cpp "Undeclared variable")
add_invalid_compiler_test(cpp_invalid_continue sample_continue_invalid.cpp "only valid inside a loop")
add_invalid_compiler_test(cpp_invalid_break sample_break_invalid.cpp "only valid inside a loop")
