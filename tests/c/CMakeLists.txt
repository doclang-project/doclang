function(add_c_test group)
  set(name test_c_${group})
  add_executable(${name} test_${group}.c)
  set_target_properties(${name} PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
  target_link_libraries(${name} PRIVATE Doclang::c)
  if(WIN32)
    set_target_properties(${name} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")
  endif()
  add_test(NAME ${name} COMMAND ${name})
  set_tests_properties(${name} PROPERTIES LABELS capi)
endfunction()

add_c_test(document)
add_c_test(validation)
add_c_test(editing)
add_c_test(traversal)
if(MSVC)
  get_filename_component(tool_dir "${CMAKE_LINKER}" DIRECTORY)
  find_program(DCLG_DUMPBIN dumpbin HINTS "${tool_dir}" REQUIRED)
  set(inspector "${DCLG_DUMPBIN}")
else()
  set(inspector "${CMAKE_NM}")
endif()
add_test(NAME test_c_exports COMMAND "${CMAKE_COMMAND}"
  "-DHEADER=${PROJECT_SOURCE_DIR}/include/doclang.h"
  "-DLIBRARY=$<TARGET_FILE:doclang_c>"
  "-DINSPECTOR=${inspector}" "-DPLATFORM=${CMAKE_SYSTEM_NAME}"
  "-DUSE_DUMPBIN=${MSVC}" -P "${CMAKE_CURRENT_SOURCE_DIR}/exports.cmake")
set_tests_properties(test_c_exports PROPERTIES LABELS capi)
