cmake_minimum_required(VERSION 3.16)
project(modem_server LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

add_compile_options(-Wall -Wextra)

# Core library: matcher, loader, session (no POSIX dependency).
add_library(modem_core STATIC
    src/matcher.cpp
    src/config_loader.cpp
    src/session.cpp
)
target_include_directories(modem_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

# Executable: TTY server front end.
add_executable(modem_server src/main.cpp)
target_link_libraries(modem_server PRIVATE modem_core)

target_compile_options(modem_core PRIVATE -Wall -Wextra -Wpedantic)
target_compile_options(modem_server PRIVATE -Wall -Wextra -Wpedantic)

enable_testing()
find_package(Python3 COMPONENTS Interpreter REQUIRED)
add_subdirectory(tests)
add_test(NAME modem_server_pty_smoke
    COMMAND ${CMAKE_COMMAND} -E env
            MODEM_SERVER=$<TARGET_FILE:modem_server>
            MODEM_CONFIG=${CMAKE_CURRENT_SOURCE_DIR}/config/at_rules.txt
            ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/pty_smoke.py)
set_tests_properties(modem_server_pty_smoke PROPERTIES
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
