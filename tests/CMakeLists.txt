cmake_minimum_required(VERSION 3.16)

# Tiny assertion-based test runner (no external dependencies).
add_library(test_main STATIC test_main.cpp)
target_include_directories(test_main PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(test_main PRIVATE -Wall -Wextra -Wpedantic)

function(add_modem_test name)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE modem_core test_main)
    add_test(NAME ${name} COMMAND ${name})
endfunction()

add_modem_test(test_matcher)
add_modem_test(test_loader)
add_modem_test(test_session)
