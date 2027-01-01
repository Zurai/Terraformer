# Tests that need neither a ROM nor the game around them. A project of its own, because
# the one above wants src/gen/, SDL and the launcher:
#
#   cmake -S tests -B build-tests -G Ninja
#   cmake --build build-tests
#   ctest --test-dir build-tests --output-on-failure
#
# Of the submodules only snesrecomp is needed (types.h).
cmake_minimum_required(VERSION 3.20)
project(TerraformerTests C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()
if(NOT MSVC)
    # Structures are filled in up to where the rest is zero, on purpose.
    add_compile_options(-Wall -Wextra -Werror -Wno-missing-field-initializers)
endif()
option(TERRA_SANITIZE "Address and undefined behavior sanitizer (not with MinGW)" OFF)
if(TERRA_SANITIZE)
    add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all)
    add_link_options(-fsanitize=address,undefined)
endif()

get_filename_component(ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
set(SRC "${ROOT}/src")
set(RUNNER "${ROOT}/snesrecomp/runner/src")
if(NOT EXISTS "${RUNNER}/types.h")
    message(FATAL_ERROR "snesrecomp is missing. Run: git submodule update --init snesrecomp")
endif()

enable_testing()
find_package(Python3 REQUIRED COMPONENTS Interpreter)

# terra_test(<name> <sources>...): one program, one test, in a folder of its own.
function(terra_test name)
    add_executable(${name} ${ARGN})
    target_include_directories(${name} PRIVATE "${SRC}")
    target_include_directories(${name} SYSTEM PRIVATE "${RUNNER}")
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/run/${name}")
    add_test(NAME ${name} COMMAND ${name} WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/run/${name}")
endfunction()

terra_test(test_file test_file.c ${SRC}/terra_file.c)
terra_test(test_seed test_seed.c ${SRC}/terra_seed.c ${SRC}/terra_places.c ${SRC}/terra_file.c)
include(${SRC}/terra_rando.cmake)
terra_test(test_settings test_settings.cpp ${TERRA_RANDO_SOURCES} ${SRC}/terra_places.c ${SRC}/terra_file.c)
add_test(NAME test_tools COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_tools.py)
