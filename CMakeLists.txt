cmake_minimum_required(VERSION 3.21)
# Read the auto-released package version without requiring a Python interpreter.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/pyproject.toml" "${CMAKE_CURRENT_SOURCE_DIR}/doclang/doclang.xsd")
file(STRINGS "pyproject.toml" version_line REGEX "^version = " LIMIT_COUNT 1)
if(NOT version_line MATCHES "^version = \"([0-9]+[.][0-9]+[.][0-9]+)")
  message(FATAL_ERROR "Cannot determine the DocLang release from pyproject.toml")
endif()
project(doclang VERSION "${CMAKE_MATCH_1}" LANGUAGES C CXX)

option(DOCLANG_BUILD_PYTHON "Build the Python extension" ON)
option(DOCLANG_BUILD_C_TESTS "Build C99 API tests" OFF)
option(DOCLANG_BUILD_CPP_TESTS "Build native C++ tests" OFF)
option(DOCLANG_BUILD_VALIDATION_TESTS "Build native validation tests" OFF)
option(DOCLANG_BUILD_BENCHMARKS "Build the standalone native benchmark driver" OFF)

include(FetchContent)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(BUILD_SHARED_LIBS OFF)

find_package(pugixml CONFIG QUIET)
if(NOT TARGET pugixml::pugixml)
  set(PUGIXML_INSTALL OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(
    pugixml
    GIT_REPOSITORY https://github.com/zeux/pugixml.git
    GIT_TAG v1.15
    GIT_SHALLOW TRUE
  )
  FetchContent_MakeAvailable(pugixml)
endif()

find_package(miniz CONFIG QUIET)
if(TARGET miniz::miniz)
  set(DOCLANG_MINIZ_TARGET miniz::miniz)
elseif(TARGET miniz)
  set(DOCLANG_MINIZ_TARGET miniz)
else()
  set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
  set(BUILD_FUZZERS OFF CACHE BOOL "" FORCE)
  set(INSTALL_PROJECT OFF CACHE BOOL "" FORCE)
  # miniz 3.0.2 declares CMake 3.0 and leaves CMP0077 unset.
  set(CMAKE_POLICY_VERSION_MINIMUM 3.10)
  set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
  FetchContent_Declare(
    miniz
    GIT_REPOSITORY https://github.com/richgel999/miniz.git
    GIT_TAG 3.0.2
    GIT_SHALLOW TRUE
  )
  FetchContent_MakeAvailable(miniz)
  unset(CMAKE_POLICY_DEFAULT_CMP0077)
  unset(CMAKE_POLICY_VERSION_MINIMUM)
  set(DOCLANG_MINIZ_TARGET miniz)
endif()

find_package(LibXml2 REQUIRED)
# Keep schema selection in lockstep with doclang/_schemas.py. Never use
# the working minor's grammar to validate a different pre-1.0 version.
set(DOCLANG_SCHEMA_DATA "")
foreach(minor RANGE 7 12)
  if(minor EQUAL 12)
    set(schema_dir "${CMAKE_CURRENT_SOURCE_DIR}/doclang")
  else()
    set(schema_dir "${CMAKE_CURRENT_SOURCE_DIR}/doclang/schemas/0.${minor}")
  endif()
  foreach(kind IN ITEMS xsd sch)
    set(path "${schema_dir}/doclang.${kind}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${path}")
    file(READ "${path}" ${kind})
  endforeach()
  string(APPEND DOCLANG_SCHEMA_DATA
    "  { R\"XSD(${xsd})XSD\", R\"SCH(${sch})SCH\" },\n")
endforeach()
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/generated/doclang/validation")
configure_file(
  "${CMAKE_CURRENT_SOURCE_DIR}/src/doclang/validation/schema_data.h.in"
  "${CMAKE_CURRENT_BINARY_DIR}/generated/doclang/validation/schema_data.h"
  @ONLY)

add_library(doclang_native INTERFACE)
target_compile_features(doclang_native INTERFACE cxx_std_20)
target_include_directories(doclang_native INTERFACE
  ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_link_libraries(doclang_native INTERFACE
  pugixml::pugixml ${DOCLANG_MINIZ_TARGET} LibXml2::LibXml2)

if(DOCLANG_BUILD_BENCHMARKS)
  add_executable(doclang_benchmark tests/cpp/benchmark.cpp)
  target_link_libraries(doclang_benchmark PRIVATE doclang_native)
  if(WIN32)
    target_link_libraries(doclang_benchmark PRIVATE Psapi)
  endif()
endif()

# Keep the generated public version header separate from private schema data.
configure_file(include/doclang_version.h.in include/doclang_version.h @ONLY)
set(doclang_compat "${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}")
add_library(doclang_c SHARED
  src/capi/doclang.cpp
  src/capi/vocabulary.cpp
  src/capi/traversal.cpp
  src/capi/index.cpp
  src/capi/grid.cpp
  src/capi/editing.cpp
  src/capi/structure.cpp
  src/capi/validation.cpp
  src/capi/dclx_document.cpp
  src/capi/queries.cpp)
add_library(Doclang::c ALIAS doclang_c)
target_link_libraries(doclang_c PRIVATE doclang_native)
target_compile_definitions(doclang_c PRIVATE DCLG_BUILDING)
target_include_directories(doclang_c PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/include>")
set_target_properties(doclang_c PROPERTIES
  OUTPUT_NAME doclang VERSION "${PROJECT_VERSION}" SOVERSION "${doclang_compat}"
  C_VISIBILITY_PRESET hidden CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
if(WIN32)
  set_target_properties(doclang_c PROPERTIES RUNTIME_OUTPUT_NAME "doclang-${doclang_compat}")
elseif(APPLE)
  set(exports "${CMAKE_CURRENT_SOURCE_DIR}/src/capi/doclang.exp")
  target_link_options(doclang_c PRIVATE "LINKER:-exported_symbols_list,${exports}")
  set_property(TARGET doclang_c APPEND PROPERTY LINK_DEPENDS "${exports}")
elseif(UNIX)
  set(exports "${CMAKE_CURRENT_SOURCE_DIR}/src/capi/doclang.map")
  target_link_options(doclang_c PRIVATE "LINKER:--version-script=${exports}")
  set_property(TARGET doclang_c APPEND PROPERTY LINK_DEPENDS "${exports}")
endif()

add_library(doclang_sdk INTERFACE)
add_library(Doclang::sdk ALIAS doclang_sdk)
target_compile_features(doclang_sdk INTERFACE cxx_std_20)
target_link_libraries(doclang_sdk INTERFACE doclang_c)

if(NOT DOCLANG_BUILD_PYTHON)
  include(GNUInstallDirs)
  include(CMakePackageConfigHelpers)
  set_target_properties(doclang_c PROPERTIES EXPORT_NAME c)
  set_target_properties(doclang_sdk PROPERTIES EXPORT_NAME sdk)
  target_include_directories(doclang_c PUBLIC "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")
  install(TARGETS doclang_c doclang_sdk EXPORT DoclangTargets
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}")
  install(FILES include/doclang.h include/doclang.hpp
    "${CMAKE_CURRENT_BINARY_DIR}/include/doclang_version.h" DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")

  set(doclang_cmake_dir "${CMAKE_INSTALL_LIBDIR}/cmake/Doclang")
  install(EXPORT DoclangTargets NAMESPACE Doclang:: DESTINATION "${doclang_cmake_dir}")
  configure_package_config_file(cmake/DoclangConfig.cmake.in DoclangConfig.cmake
    INSTALL_DESTINATION "${doclang_cmake_dir}")
  write_basic_package_version_file(DoclangConfigVersion.cmake
    VERSION "${PROJECT_VERSION}" COMPATIBILITY SameMinorVersion)
  install(FILES "${CMAKE_CURRENT_BINARY_DIR}/DoclangConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/DoclangConfigVersion.cmake" DESTINATION "${doclang_cmake_dir}")

  file(RELATIVE_PATH doclang_pc_prefix "${CMAKE_INSTALL_FULL_LIBDIR}/pkgconfig" "${CMAKE_INSTALL_PREFIX}")
  configure_file(cmake/doclang.pc.in doclang.pc @ONLY)
  install(FILES "${CMAKE_CURRENT_BINARY_DIR}/doclang.pc" DESTINATION "${CMAKE_INSTALL_LIBDIR}/pkgconfig")
endif()

if(DOCLANG_BUILD_PYTHON)
  find_package(Python 3.10 REQUIRED COMPONENTS Interpreter Development.Module)
  execute_process(COMMAND "${Python_EXECUTABLE}" -m nanobind --cmake_dir
    OUTPUT_VARIABLE nanobind_DIR OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
  find_package(nanobind CONFIG REQUIRED)
  nanobind_add_module(_native src/python/native.cpp)
  target_link_libraries(_native PRIVATE doclang_sdk)
  # Wheels contain the ABI-named runtime only. Installing both the real file and
  # its SONAME symlink would duplicate the shared library in a ZIP archive.
  if(NOT WIN32)
    set_target_properties(doclang_c PROPERTIES VERSION "${doclang_compat}")
  endif()
  if(APPLE)
    set(wheel_rpath "@loader_path")
  elseif(UNIX)
    set(wheel_rpath "$ORIGIN")
  endif()
  if(UNIX)
    set_target_properties(_native doclang_c PROPERTIES INSTALL_RPATH "${wheel_rpath}")
  endif()
  install(TARGETS doclang_c LIBRARY DESTINATION doclang NAMELINK_SKIP RUNTIME DESTINATION doclang)
  install(TARGETS _native LIBRARY DESTINATION doclang RUNTIME DESTINATION doclang)
endif()

if(DOCLANG_BUILD_C_TESTS OR DOCLANG_BUILD_CPP_TESTS OR DOCLANG_BUILD_VALIDATION_TESTS)
  include(CTest)
  if(BUILD_TESTING)
    if(DOCLANG_BUILD_C_TESTS)
      add_subdirectory(tests/c)
    endif()
    if(DOCLANG_BUILD_CPP_TESTS OR DOCLANG_BUILD_VALIDATION_TESTS)
      add_subdirectory(tests/cpp)
    endif()
  endif()
endif()
