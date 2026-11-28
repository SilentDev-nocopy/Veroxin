add_executable(veroxin_cli_tests test_cli.cpp)
target_link_libraries(veroxin_cli_tests PRIVATE veroxin_core)

add_test(NAME cli_unit_tests COMMAND veroxin_cli_tests)

add_test(NAME cli_version COMMAND veroxin version)
set_tests_properties(cli_version PROPERTIES
    PASS_REGULAR_EXPRESSION "Veroxin compiler 0[.]1[.]0")

add_test(NAME cli_help COMMAND veroxin --help)
set_tests_properties(cli_help PROPERTIES
    PASS_REGULAR_EXPRESSION "Usage: veroxin")

add_test(NAME cli_bad_command COMMAND veroxin frobnicate)
set_tests_properties(cli_bad_command PROPERTIES WILL_FAIL TRUE)
