find_package(Qt6 REQUIRED COMPONENTS Test)

function(portal_test name)
  qt_add_executable(${name} ${name}.cpp)
  target_link_libraries(${name} PRIVATE Qt6::Test portal_service portal_flags)
  target_compile_definitions(${name} PRIVATE
    SERVICE_BINARY="$<TARGET_FILE:xdg-desktop-portal-sause>" FAKE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fake")
  add_dependencies(${name} xdg-desktop-portal-sause)
  add_test(NAME ${name} COMMAND ${name})
endfunction()

portal_test(tst_names)
portal_test(tst_filechooser)
