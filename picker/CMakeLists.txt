set(PICKER_QML_FILES)
foreach(name Main Footer SearchField WindowGrid ScreenMap ScreenLabel StateNote)
  # Everything sits at the module root, so types resolve without extra qmldir files.
  set_source_files_properties(qml/${name}.qml PROPERTIES QT_RESOURCE_ALIAS ${name}.qml)
  list(APPEND PICKER_QML_FILES qml/${name}.qml)
endforeach()

qt_add_library(portal_picker STATIC)
qt_add_qml_module(portal_picker
  URI Sause.Picker
  VERSION 1.0
  OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml/Sause/Picker
  DEPENDENCIES TARGET portal_look
  QML_FILES ${PICKER_QML_FILES}
  SOURCES
    layout.cpp layout.h
    niri.cpp niri.h
    picker.cpp picker.h
    request.h
    windows.cpp windows.h)
target_include_directories(portal_picker PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_BINARY_DIR}/generated)
target_link_libraries(portal_picker PUBLIC portal_look portal_lookplugin PRIVATE portal_flags)

qt_add_executable(xdg-desktop-portal-sause-picker main.cpp)
target_link_libraries(xdg-desktop-portal-sause-picker PRIVATE portal_picker portal_pickerplugin portal_flags)
install(TARGETS xdg-desktop-portal-sause-picker RUNTIME DESTINATION ${CMAKE_INSTALL_LIBEXECDIR})
