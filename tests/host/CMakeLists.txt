cmake_minimum_required(VERSION 3.16)
project(sevenchord_host_tests C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(CORE_DIR ${CMAKE_CURRENT_LIST_DIR}/../../components/sevenchord_core)

# Every core source is compiled into each test; the core has no hardware dependency.
file(GLOB CORE_SOURCES CONFIGURE_DEPENDS ${CORE_DIR}/*.c)

enable_testing()

function(add_core_test name)
    add_executable(test_${name} test_${name}.c ${CORE_SOURCES})
    target_include_directories(test_${name} PRIVATE ${CORE_DIR}/include)
    target_compile_options(test_${name} PRIVATE -Wall -Wextra -Wpedantic -Werror)
    if(NOT WIN32)
        target_link_libraries(test_${name} PRIVATE m)
    endif()
    add_test(NAME ${name} COMMAND test_${name})
endfunction()

add_core_test(core)
add_core_test(strum)
add_core_test(midi)
add_core_test(engine)
add_core_test(arp)
add_core_test(input)
add_core_test(xsel)
add_core_test(dir)
