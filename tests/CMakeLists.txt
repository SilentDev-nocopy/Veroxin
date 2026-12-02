add_executable(veroxin_cli_tests test_cli.cpp)
target_link_libraries(veroxin_cli_tests PRIVATE veroxin_core)

add_executable(veroxin_lexer_tests test_lexer.cpp)
target_link_libraries(veroxin_lexer_tests PRIVATE veroxin_core)

add_executable(veroxin_parser_tests test_parser.cpp)
target_link_libraries(veroxin_parser_tests PRIVATE veroxin_core)

add_executable(veroxin_sema_tests test_sema.cpp)
target_link_libraries(veroxin_sema_tests PRIVATE veroxin_core)

add_executable(veroxin_codegen_tests test_codegen.cpp)
target_link_libraries(veroxin_codegen_tests PRIVATE veroxin_core)

add_executable(veroxin_module_tests test_modules.cpp)
target_link_libraries(veroxin_module_tests PRIVATE veroxin_core)

add_test(NAME cli_unit_tests COMMAND veroxin_cli_tests)
add_test(NAME lexer_tests COMMAND veroxin_lexer_tests)
add_test(NAME parser_tests COMMAND veroxin_parser_tests)
add_test(NAME sema_tests COMMAND veroxin_sema_tests)
add_test(NAME codegen_tests COMMAND veroxin_codegen_tests)
add_test(NAME module_tests COMMAND veroxin_module_tests)

add_test(NAME cli_version COMMAND veroxin version)
set_tests_properties(cli_version PROPERTIES
    PASS_REGULAR_EXPRESSION "Veroxin compiler 0[.]1[.]0")

add_test(NAME cli_help COMMAND veroxin --help)
set_tests_properties(cli_help PROPERTIES
    PASS_REGULAR_EXPRESSION "Usage: veroxin")

add_test(NAME cli_bad_command COMMAND veroxin frobnicate)
set_tests_properties(cli_bad_command PROPERTIES WILL_FAIL TRUE)

add_test(NAME cli_check_hello COMMAND veroxin check examples/hello.vex)
set_tests_properties(cli_check_hello PROPERTIES
    PASS_REGULAR_EXPRESSION "check: OK"
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")

add_test(NAME cli_check_sema_error COMMAND veroxin check tests/fixtures/bad_sema.vex)
set_tests_properties(cli_check_sema_error PROPERTIES
    FAIL_REGULAR_EXPRESSION "error\\[ESEM001\\]"
    WILL_FAIL TRUE
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")

add_test(NAME cli_build_hello COMMAND veroxin build examples/hello.vex)
set_tests_properties(cli_build_hello PROPERTIES
    PASS_REGULAR_EXPRESSION "build: OK"
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")

add_test(NAME hello_output COMMAND "${CMAKE_SOURCE_DIR}/build/hello")
set_tests_properties(hello_output PROPERTIES
    PASS_REGULAR_EXPRESSION "Hello, world!"
    DEPENDS cli_build_hello)

add_test(NAME hello_desktop_launcher COMMAND "${CMAKE_COMMAND}" -E cat build/hello.desktop)
set_tests_properties(hello_desktop_launcher PROPERTIES
    PASS_REGULAR_EXPRESSION "Icon=.*veroxin[.]png"
    DEPENDS cli_build_hello
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")

add_test(NAME cli_build_break_dead_code COMMAND veroxin build tests/fixtures/break_dead_code.vex)
set_tests_properties(cli_build_break_dead_code PROPERTIES
    PASS_REGULAR_EXPRESSION "build: OK"
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")

add_test(NAME break_dead_code_output COMMAND "${CMAKE_SOURCE_DIR}/build/break_dead_code")
set_tests_properties(break_dead_code_output PROPERTIES
    PASS_REGULAR_EXPRESSION "done"
    FAIL_REGULAR_EXPRESSION "99"
    DEPENDS cli_build_break_dead_code)

add_test(NAME cli_clean_break_dead_code COMMAND veroxin clean tests/fixtures/break_dead_code.vex)
set_tests_properties(cli_clean_break_dead_code PROPERTIES
    PASS_REGULAR_EXPRESSION "clean: OK"
    DEPENDS break_dead_code_output
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")

add_test(NAME cli_build_unknown_target COMMAND veroxin build examples/hello.vex -t unknown)
set_tests_properties(cli_build_unknown_target PROPERTIES
    FAIL_REGULAR_EXPRESSION "EBLD002"
    WILL_FAIL TRUE
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")

add_test(NAME cli_clean_hello COMMAND veroxin clean examples/hello.vex)
set_tests_properties(cli_clean_hello PROPERTIES
    PASS_REGULAR_EXPRESSION "clean: OK"
    DEPENDS "hello_output;hello_desktop_launcher"
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")

add_test(NAME cli_check_module_app COMMAND veroxin check tests/fixtures/modules_app.vex)
set_tests_properties(cli_check_module_app PROPERTIES
    PASS_REGULAR_EXPRESSION "check: OK"
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")

add_test(NAME cli_build_module_app COMMAND veroxin build tests/fixtures/modules_app.vex)
set_tests_properties(cli_build_module_app PROPERTIES
    PASS_REGULAR_EXPRESSION "build: OK"
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")

add_test(NAME module_app_output COMMAND "${CMAKE_SOURCE_DIR}/build/modules_app")
set_tests_properties(module_app_output PROPERTIES
    PASS_REGULAR_EXPRESSION "42"
    DEPENDS cli_build_module_app)

add_test(NAME cli_clean_module_app COMMAND veroxin clean tests/fixtures/modules_app.vex)
set_tests_properties(cli_clean_module_app PROPERTIES
    PASS_REGULAR_EXPRESSION "clean: OK"
    DEPENDS module_app_output
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")

add_test(NAME cli_check_native_module_app COMMAND veroxin check tests/fixtures/native_module_app.vex)
set_tests_properties(cli_check_native_module_app PROPERTIES
    PASS_REGULAR_EXPRESSION "check: OK"
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")

add_test(NAME cli_build_native_module_app COMMAND veroxin build tests/fixtures/native_module_app.vex)
set_tests_properties(cli_build_native_module_app PROPERTIES
    PASS_REGULAR_EXPRESSION "build: OK"
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")

add_test(NAME native_module_app_output COMMAND "${CMAKE_SOURCE_DIR}/build/native_module_app")
set_tests_properties(native_module_app_output PROPERTIES
    PASS_REGULAR_EXPRESSION "2"
    DEPENDS cli_build_native_module_app)

add_test(NAME native_module_typed_output COMMAND "${CMAKE_SOURCE_DIR}/build/native_module_app")
set_tests_properties(native_module_typed_output PROPERTIES
    PASS_REGULAR_EXPRESSION "3"
    DEPENDS cli_build_native_module_app)

add_test(NAME cli_clean_native_module_app COMMAND veroxin clean tests/fixtures/native_module_app.vex)
set_tests_properties(cli_clean_native_module_app PROPERTIES
    PASS_REGULAR_EXPRESSION "clean: OK"
    DEPENDS native_module_app_output
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")

add_test(NAME cli_check_native_private COMMAND veroxin check tests/fixtures/native_private_app.vex)
set_tests_properties(cli_check_native_private PROPERTIES
    FAIL_REGULAR_EXPRESSION "ESEM017"
    WILL_FAIL TRUE
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")

add_test(NAME cli_build_missing_native_lib COMMAND veroxin build tests/fixtures/missing_lib_app.vex)
set_tests_properties(cli_build_missing_native_lib PROPERTIES
    FAIL_REGULAR_EXPRESSION "EBLD007"
    WILL_FAIL TRUE
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")

find_library(VEROXIN_SDL3_LIBRARY NAMES SDL3)
if(VEROXIN_SDL3_LIBRARY)
    add_test(NAME cli_build_sdl_app COMMAND veroxin build examples/sdl_app.vex)
    set_tests_properties(cli_build_sdl_app PROPERTIES
        PASS_REGULAR_EXPRESSION "build: OK"
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")

    add_test(NAME sdl_app_output COMMAND "${CMAKE_SOURCE_DIR}/build/sdl_app")
    set_tests_properties(sdl_app_output PROPERTIES
        ENVIRONMENT "SDL_VIDEODRIVER=dummy"
        PASS_REGULAR_EXPRESSION "TRUE"
        DEPENDS cli_build_sdl_app)

    add_test(NAME cli_clean_sdl_app COMMAND veroxin clean examples/sdl_app.vex)
    set_tests_properties(cli_clean_sdl_app PROPERTIES
        PASS_REGULAR_EXPRESSION "clean: OK"
        DEPENDS sdl_app_output
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
endif()

foreach(test_name cli_unit_tests lexer_tests parser_tests sema_tests codegen_tests module_tests)
    set_tests_properties(${test_name} PROPERTIES WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
endforeach()
