add_executable(test_c_document test_document.c)
set_target_properties(test_c_document PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_link_libraries(test_c_document PRIVATE Doclang::c)
add_test(NAME test_c_document COMMAND test_c_document)

if(WIN32)
  # The Windows loader searches beside the executable for doclang and its dependencies.
  set_target_properties(test_c_document PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")
endif()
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
set_tests_properties(test_c_document test_c_exports PROPERTIES LABELS capi)
