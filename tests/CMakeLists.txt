cmake_minimum_required(VERSION 3.25...4.3)
if(NOT NOTRE_MODULE)
  set(CMAKE_CXX_SCAN_FOR_MODULES OFF) # which takes as long as building the small tests
endif()
set(CMAKE_CXX_MODULE_STD OFF) # Only the test of the module imports std. Some others are C++14 or C++17, which can't.

# GoogleTest and GoogleMock are built here and not taken from the system, so
# that they have the compiler, the flags and the C++ library of the tests.
include(FetchContent)
set(INSTALL_GTEST OFF)
FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/releases/download/v1.18.0/googletest-1.18.0.tar.gz
  URL_HASH SHA256=6e3191c1455468b3fc35a417fb565c1c5071aee1b7e7f85e30cf48a98d37d8b5
  SYSTEM)
FetchContent_MakeAvailable(googletest)
# As C++20, clang 14 can't read the <chrono> of a newer libstdc++.
set_target_properties(gtest gmock PROPERTIES CXX_STANDARD 17)

# Each .cpp file is a test. main.cpp makes a program of it.
add_library(notre-test-main STATIC main.cpp)
target_link_libraries(notre-test-main PUBLIC GTest::gmock)

# set_warnings(TARGET): what the code of a test may not cause.
function(set_warnings name)
  if(MSVC)
    target_compile_options(${name} PRIVATE /utf-8 /W4 $<$<BOOL:${NOTRE_STRICT}>:/WX>)
  else()
    target_compile_options(${name} PRIVATE -Wall -Wextra -Wconversion -Wshadow $<$<BOOL:${NOTRE_STRICT}>:-Werror>)
  endif()
  # "a+"_notre is an extension that GCC has to be asked for.
  if(CMAKE_CXX_COMPILER_ID STREQUAL GNU AND CMAKE_CXX_STANDARD EQUAL 17)
    target_compile_definitions(${name} PRIVATE NOTRE_ENABLE_LITERALS)
  endif()
endfunction()

# add_program(NAME SOURCE LIBRARIES...): a program that ctest runs.
function(add_program name source)
  add_executable(${name} ${source})
  target_link_libraries(${name} PRIVATE notre ${ARGN})
  set_warnings(${name})
  add_test(NAME ${name} COMMAND ${name})
  set_tests_properties(${name} PROPERTIES SKIP_RETURN_CODE 77)
endfunction()

file(GLOB sources CONFIGURE_DEPENDS *.cpp)
list(REMOVE_ITEM sources ${CMAKE_CURRENT_SOURCE_DIR}/main.cpp)
foreach(source IN LISTS sources)
  get_filename_component(name ${source} NAME_WE)
  add_program(test-${name} ${source} notre-test-main)
endforeach()
target_link_libraries(test-compat PRIVATE notre::ctre)

# A search looks at 16 bytes at once, at 32 with AVX2, or at one. The tests
# above have the first of these, but with MSVC the last one.
foreach(name needles searching)
  add_program(test-${name}-no-simd ${name}.cpp notre-test-main)
  target_compile_definitions(test-${name}-no-simd PRIVATE NOTRE_NO_SIMD)
endforeach()

# add_tests_for(SET FLAGS...): the same tests for processors that have a set of
# instructions. On others they skip themselves.
include(CheckCXXCompilerFlag)
function(add_tests_for set)
  string(REPLACE ";" " " flags "${ARGN}")
  check_cxx_compiler_flag("${flags}" NOTRE_KNOWS_${set})
  if(NOT NOTRE_KNOWS_${set})
    return()
  endif()
  add_library(needs-${set} OBJECT flags/needs.cpp)
  target_compile_definitions(needs-${set} PRIVATE NEEDS="${set}")
  foreach(name needles searching)
    add_program(test-${name}-${set} ${name}.cpp $<TARGET_OBJECTS:needs-${set}> notre-test-main)
    target_compile_options(test-${name}-${set} PRIVATE ${ARGN})
  endforeach()
  add_library(names-${set} OBJECT flags/names.cpp)
  target_link_libraries(names-${set} PRIVATE notre)
  target_compile_options(names-${set} PRIVATE ${ARGN})
  add_program(test-names-${set} flags/names.cpp $<TARGET_OBJECTS:names-${set}>
              $<TARGET_OBJECTS:needs-${set}> notre-test-main)
  target_compile_options(test-names-${set} PRIVATE -mno-avx2) # if all files have it
endfunction()
if(NOT MSVC)
  add_tests_for(avx2 -mavx2)
  add_tests_for(avx512bw -mavx512bw -mavx512vl)
endif()

# One program with files of both standards.
if(CMAKE_CXX_STANDARD EQUAL 20 AND NOT MSVC)
  foreach(standard 17 20)
    add_library(part-in-cpp${standard} OBJECT two-standards/part.cpp)
    target_include_directories(part-in-cpp${standard} PRIVATE ${PROJECT_SOURCE_DIR}/include)
    target_compile_definitions(part-in-cpp${standard} PRIVATE STANDARD=${standard})
    set_target_properties(part-in-cpp${standard} PROPERTIES CXX_STANDARD ${standard})
  endforeach()
  add_program(two-standards two-standards/main.cpp part-in-cpp17 part-in-cpp20 notre-test-main)
endif()

if(CMAKE_CXX_STANDARD EQUAL 17 AND NOT MSVC)
  target_compile_options(test-__utf8 PRIVATE -fchar8_t) # which has the type before C++20
endif()

file(GLOB sources CONFIGURE_DEPENDS ../examples/*.cpp)
if(CMAKE_CXX_STANDARD EQUAL 17 OR (CMAKE_CXX_COMPILER_ID STREQUAL GNU AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 10))
  set(sources ../examples/cxx17-syntax.cpp)
endif()
foreach(source IN LISTS sources)
  get_filename_component(name ${source} NAME_WE)
  add_program(example-${name} ${source})
endforeach()

if(NOTRE_MODULE)
  add_program(module module/import.cpp)
  set_target_properties(module PROPERTIES CXX_MODULE_STD ON)
endif()

# Programs that must not compile. The first line of each has what the compiler
# has to say.
file(GLOB sources CONFIGURE_DEPENDS refused/*.cpp)
foreach(source IN LISTS sources)
  get_filename_component(name ${source} NAME_WE)
  file(STRINGS ${source} says LIMIT_COUNT 1)
  string(REPLACE "// " "" says "${says}")
  add_library(refused-${name} OBJECT EXCLUDE_FROM_ALL ${source})
  if(name STREQUAL old_standard) # With the target, CMake would take a newer one.
    target_include_directories(refused-${name} PRIVATE ${PROJECT_SOURCE_DIR}/include)
    set_target_properties(refused-${name} PROPERTIES CXX_STANDARD 14)
  else()
    target_link_libraries(refused-${name} PRIVATE notre)
  endif()
  add_test(NAME refused-${name}
           COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target refused-${name})
  set_tests_properties(refused-${name} PROPERTIES PASS_REGULAR_EXPRESSION "${says}"
                                                  RESOURCE_LOCK build)
endforeach()

# CTRE's own tests, as they are there. They only have to compile.
file(GLOB sources CONFIGURE_DEPENDS ctre/*.cpp)
add_library(tests-of-ctre OBJECT ${sources})
target_link_libraries(tests-of-ctre PRIVATE notre::ctre)
set_warnings(tests-of-ctre)
