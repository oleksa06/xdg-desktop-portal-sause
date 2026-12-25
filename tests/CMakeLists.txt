find_package(Qt6 REQUIRED COMPONENTS Test)

function(portal_test name)
  qt_add_executable(${name} ${name}.cpp)
  target_link_libraries(${name} PRIVATE Qt6::Test portal_service portal_flags)
  target_compile_definitions(${name} PRIVATE
    SERVICE_BINARY="$<TARGET_FILE:xdg-desktop-portal-sause>" FAKE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fake")
  add_dependencies(${name} xdg-desktop-portal-sause)
  add_test(NAME ${name} COMMAND ${name})
  set_tests_properties(${name} PROPERTIES TIMEOUT 60)
endfunction()

portal_test(tst_names)
portal_test(tst_filechooser)
portal_test(tst_screencast)
target_sources(tst_screencast PRIVATE fakemutter.h)
add_test(NAME tst_screencast_slow COMMAND tst_screencast niriNeverStarts)
set_tests_properties(tst_screencast_slow PROPERTIES ENVIRONMENT PORTAL_SLOW=1 TIMEOUT 60)

# Renders the real picker to PNG files; see README.
qt_add_executable(picker-shot shot.cpp fakeniri.h)
target_link_libraries(picker-shot PRIVATE portal_picker portal_pickerplugin portal_flags)

qt_add_executable(tst_picker tst_picker.cpp fakeniri.h)
target_link_libraries(tst_picker PRIVATE Qt6::Test portal_picker portal_pickerplugin portal_flags)
target_compile_definitions(tst_picker PRIVATE PICKER_BINARY="$<TARGET_FILE:xdg-desktop-portal-sause-picker>")
add_dependencies(tst_picker xdg-desktop-portal-sause-picker)
add_test(NAME tst_picker COMMAND tst_picker)
set_tests_properties(tst_picker PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60)

qt_add_executable(print-shot printshot.cpp)
target_link_libraries(print-shot PRIVATE portal_printing portal_printingplugin portal_flags)

portal_test(tst_printing)
qt_add_executable(tst_printwindow tst_printwindow.cpp)
target_link_libraries(tst_printwindow PRIVATE Qt6::Test portal_printing portal_printingplugin portal_flags)
target_compile_definitions(tst_printwindow PRIVATE PRINT_BINARY="$<TARGET_FILE:xdg-desktop-portal-sause-print>")
add_dependencies(tst_printwindow xdg-desktop-portal-sause-print)
add_test(NAME tst_printwindow COMMAND tst_printwindow)
set_tests_properties(tst_printwindow PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60)
