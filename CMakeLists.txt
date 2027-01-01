cmake_minimum_required(VERSION 3.14...4.3)
option(NOTRE_MODULE "Build the module notre, which needs C++23 and CMake 3.30" OFF)
if(NOTRE_MODULE)
  include(cmake/import-std.cmake) # has to come before project()
endif()
project(
  notre
  VERSION 4.2.0
  DESCRIPTION "Regular expressions that the compiler reads, checks and turns into code"
  HOMEPAGE_URL "https://github.com/alexios-angel/notre"
  LANGUAGES CXX)

if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
  set(NOTRE_IS_TOP ON)
else()
  set(NOTRE_IS_TOP OFF)
endif()
set(NOTRE_CXX_STANDARD 20 CACHE STRING "The oldest C++ that a user of notre may choose: 17, 20 or 23")
option(NOTRE_BUILD_TESTS "Build the tests, which ctest runs" ${NOTRE_IS_TOP})
option(NOTRE_STRICT "Treat warnings as errors, for work on notre itself" OFF)

include(CMakePackageConfigHelpers)
include(GNUInstallDirs)

if(NOTRE_MODULE)
  include(cmake/module.cmake)
else()
  add_library(notre INTERFACE)
  target_compile_features(notre INTERFACE cxx_std_${NOTRE_CXX_STANDARD})
  target_include_directories(notre INTERFACE $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
                                             $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
  # A constant result has two pointers into its text. Without /GF, MSVC 14.29
  # can give each of them its own copy of a string literal.
  set(is_old_msvc $<AND:$<CXX_COMPILER_ID:MSVC>,$<VERSION_LESS:$<CXX_COMPILER_VERSION>,19.30>>)
  target_compile_options(notre INTERFACE $<${is_old_msvc}:/GF>)
  install(TARGETS notre EXPORT notre-targets)
  install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR} FILES_MATCHING PATTERN *.hpp)
endif()
add_library(notre::notre ALIAS notre)

# For a program that was written for CTRE: <ctre.hpp>, made of notre.
add_library(ctre INTERFACE)
target_link_libraries(ctre INTERFACE notre)
target_include_directories(ctre INTERFACE $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/compat>
                                          $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/notre/compat>)
install(TARGETS ctre EXPORT notre-targets)
install(DIRECTORY compat/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/notre/compat)
add_library(notre::ctre ALIAS ctre)

if(NOTRE_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()

# What find_package(notre) and pkg-config read.
set(NOTRE_CMAKE_DIR ${CMAKE_INSTALL_LIBDIR}/cmake/notre)
configure_package_config_file(cmake/notre-config.cmake.in notre-config.cmake
                              INSTALL_DESTINATION ${NOTRE_CMAKE_DIR})
write_basic_package_version_file(notre-config-version.cmake COMPATIBILITY SameMajorVersion ARCH_INDEPENDENT)
install(FILES ${PROJECT_BINARY_DIR}/notre-config.cmake ${PROJECT_BINARY_DIR}/notre-config-version.cmake
        DESTINATION ${NOTRE_CMAKE_DIR})
install(EXPORT notre-targets NAMESPACE notre:: DESTINATION ${NOTRE_CMAKE_DIR})
configure_file(cmake/notre.pc.in notre.pc @ONLY)
install(FILES ${PROJECT_BINARY_DIR}/notre.pc DESTINATION ${CMAKE_INSTALL_DATADIR}/pkgconfig)
install(FILES LICENSE NOTICE DESTINATION ${CMAKE_INSTALL_DOCDIR})

# cpack -G DEB, RPM, TGZ or ZIP makes a package from a build folder. It has only
# text in it, which is the same for every system and processor.
if(NOTRE_IS_TOP)
  set(CPACK_PACKAGE_FILE_NAME ${PROJECT_NAME}-${PROJECT_VERSION})
  set(CPACK_PACKAGE_CONTACT "${PROJECT_HOMEPAGE_URL}/issues")
  set(CPACK_DEBIAN_PACKAGE_NAME libnotre-dev)
  set(CPACK_DEBIAN_PACKAGE_ARCHITECTURE all)
  set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
  set(CPACK_RPM_PACKAGE_NAME libnotre-devel)
  set(CPACK_RPM_PACKAGE_ARCHITECTURE noarch)
  include(CPack)
endif()
