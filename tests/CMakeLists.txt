# Each .cpp file is a test. main.cpp makes a program of it.
if(NOT NOTRE_MODULE)
  set(CMAKE_CXX_SCAN_FOR_MODULES OFF) # which takes as long as building the small tests
endif()
add_library(notre-test-main STATIC main.cpp)
target_compile_features(notre-test-main PUBLIC cxx_std_17)

# add_program(NAME SOURCE LIBRARIES...): a program that ctest runs.
function(add_program name source)
  add_executable(${name} ${source})
  target_link_libraries(${name} PRIVATE notre ${ARGN})
  if(MSVC)
    target_compile_options(${name} PRIVATE /utf-8 /W4 $<$<BOOL:${NOTRE_STRICT}>:/WX>)
  else()
    target_compile_options(${name} PRIVATE -Wall -Wextra -Wconversion $<$<BOOL:${NOTRE_STRICT}>:-Werror>)
  endif()
  # "a+"_notre is an extension that GCC has to be asked for.
  if(CMAKE_CXX_COMPILER_ID STREQUAL GNU AND CMAKE_CXX_STANDARD EQUAL 17)
    target_compile_definitions(${name} PRIVATE NOTRE_ENABLE_LITERALS)
  endif()
  add_test(NAME ${name} COMMAND ${name})
  set_tests_properties(${name} PROPERTIES SKIP_RETURN_CODE 77)
endfunction()

file(GLOB sources CONFIGURE_DEPENDS *.cpp)
list(REMOVE_ITEM sources ${CMAKE_CURRENT_SOURCE_DIR}/main.cpp)
foreach(source IN LISTS sources)
  get_filename_component(name ${source} NAME_WE)
  add_program(test-${name} ${source} notre-test-main)
endforeach()

file(GLOB sources CONFIGURE_DEPENDS ../examples/*.cpp)
if(CMAKE_CXX_STANDARD EQUAL 17)
  set(sources ../examples/cxx17-syntax.cpp)
endif()
foreach(source IN LISTS sources)
  get_filename_component(name ${source} NAME_WE)
  add_program(example-${name} ${source})
endforeach()
