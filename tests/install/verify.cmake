cmake_minimum_required(VERSION 3.21)

if(NOT BUILD_DIR OR NOT WORK_DIR)
  message(FATAL_ERROR "Specify BUILD_DIR and a temporary WORK_DIR outside the checkout")
endif()
file(REAL_PATH "${BUILD_DIR}" build)
file(REAL_PATH "${WORK_DIR}" work)
file(REAL_PATH "${CMAKE_CURRENT_LIST_DIR}/../.." checkout)
cmake_path(IS_PREFIX checkout "${work}" NORMALIZE in_checkout)
if(in_checkout)
  message(FATAL_ERROR "Consumer builds must run outside the checkout")
endif()

string(RANDOM LENGTH 10 suffix)
set(root "${work}/doclang-consumer-${suffix}")
set(prefix "${root}/relocated sdk")
execute_process(COMMAND "${CMAKE_COMMAND}" --install "${build}" --config Release
  --prefix "${root}/original" COMMAND_ERROR_IS_FATAL ANY)
file(RENAME "${root}/original" "${prefix}")
file(COPY "${CMAKE_CURRENT_LIST_DIR}/" DESTINATION "${root}/example")

if(WIN32)
  set(ENV{PATH} "${prefix}/bin;$ENV{PATH}")
  set(test_pc OFF)
else()
  file(GLOB_RECURSE pc_file "${prefix}/*/pkgconfig/doclang.pc")
  get_filename_component(pc_dir "${pc_file}" DIRECTORY)
  set(ENV{PKG_CONFIG_PATH} "${pc_dir}")
  set(test_pc ON)
endif()

execute_process(COMMAND "${CMAKE_COMMAND}" -S "${root}/example" -B "${root}/build"
  "-DCMAKE_PREFIX_PATH=${prefix}" "-DEXPECTED_PREFIX=${prefix}" "-DTEST_PKG_CONFIG=${test_pc}" -DCMAKE_BUILD_TYPE=Release
  COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${CMAKE_COMMAND}" --build "${root}/build" --config Release
  COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${CMAKE_CTEST_COMMAND}" --test-dir "${root}/build" -C Release
  --no-tests=error --output-on-failure --timeout 60 COMMAND_ERROR_IS_FATAL ANY)
