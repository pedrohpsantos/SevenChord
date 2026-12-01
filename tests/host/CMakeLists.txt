cmake_minimum_required(VERSION 3.16)
project(sevenchord_host_tests C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

# Optional build modes (all off by default; scripts/dev.ps1 and the CI pipeline turn them on):
#   -DSC_SANITIZE=ON  AddressSanitizer + UndefinedBehaviorSanitizer; any finding aborts the test.
#   -DSC_COVERAGE=ON  gcov instrumentation, read by gcovr (see .gitlab-ci.yml).
option(SC_SANITIZE "Build the host tests with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(SC_COVERAGE "Instrument the host tests for coverage" OFF)

set(CORE_DIR ${CMAKE_CURRENT_LIST_DIR}/../../components/sevenchord_core)

# Every core source is compiled into each test; the core has no hardware dependency.
file(GLOB CORE_SOURCES CONFIGURE_DEPENDS ${CORE_DIR}/*.c)

# The code under test gets a stricter set of warnings than the tests themselves.
set_source_files_properties(${CORE_SOURCES} PROPERTIES COMPILE_OPTIONS
    "-Wconversion;-Wshadow;-Wcast-qual;-Wstrict-prototypes;-Wmissing-prototypes;-Wformat=2;-Wundef;-Wdouble-promotion")

enable_testing()

function(add_core_test name)
    add_executable(test_${name} test_${name}.c ${CORE_SOURCES})
    target_include_directories(test_${name} PRIVATE ${CORE_DIR}/include)
    target_compile_options(test_${name} PRIVATE -Wall -Wextra -Wpedantic -Werror)
    if(SC_SANITIZE)
        target_compile_options(test_${name} PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=all
                               -fno-omit-frame-pointer -g)
        target_link_options(test_${name} PRIVATE -fsanitize=address,undefined)
    endif()
    if(SC_COVERAGE)
        target_compile_options(test_${name} PRIVATE --coverage -O0 -g)
        target_link_options(test_${name} PRIVATE --coverage)
    endif()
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
add_core_test(tone)
add_core_test(jingle)
