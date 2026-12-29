# notre as a C++ module: `import notre;`
file(GLOB_RECURSE NOTRE_HEADERS CONFIGURE_DEPENDS include/*.hpp)
add_library(notre)
target_sources(
  notre
  PUBLIC FILE_SET CXX_MODULES FILES notre.cppm
  PUBLIC FILE_SET HEADERS BASE_DIRS include FILES ${NOTRE_HEADERS})
target_compile_features(notre PUBLIC cxx_std_23)
install(
  TARGETS notre
  EXPORT notre-targets
  FILE_SET CXX_MODULES DESTINATION ${CMAKE_INSTALL_LIBDIR}/cxx/notre
  FILE_SET HEADERS DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
