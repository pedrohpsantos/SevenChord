cmake_minimum_required(VERSION 3.16)
project(sevenchord_host_tests C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(CORE_DIR ${CMAKE_CURRENT_LIST_DIR}/../../components/sevenchord_core)

enable_testing()

add_executable(test_core test_core.c ${CORE_DIR}/sevenchord_core.c)
target_include_directories(test_core PRIVATE ${CORE_DIR}/include)
target_compile_options(test_core PRIVATE -Wall -Wextra -Wpedantic -Werror)

add_test(NAME core COMMAND test_core)
