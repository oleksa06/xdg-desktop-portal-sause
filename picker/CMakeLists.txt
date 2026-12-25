set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
set(PICKER_QML_FILES)
foreach(name Main Header Footer Switch SearchField WindowGrid ScreenMap ScreenLabel AppIcon
             Theme Icon IconButton TextButton CheckRow ScrollThumb StateNote)
  # Everything sits at the module root, so types resolve without extra qmldir files.
  set_source_files_properties(qml/${name}.qml PROPERTIES QT_RESOURCE_ALIAS ${name}.qml)
  list(APPEND PICKER_QML_FILES qml/${name}.qml)
endforeach()

qt_add_library(portal_picker STATIC)
qt_add_qml_module(portal_picker
  URI Sause.Picker
  VERSION 1.0
  OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml/Sause/Picker
  QML_FILES ${PICKER_QML_FILES}
  SOURCES
    layout.cpp layout.h
    niri.cpp niri.h
    palette.cpp palette.h
    picker.cpp picker.h
    programs.cpp programs.h
    request.h
    setup.cpp setup.h
    windows.cpp windows.h)
target_include_directories(portal_picker PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_BINARY_DIR}/generated)
target_link_libraries(portal_picker PUBLIC Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::Svg PRIVATE portal_flags)

qt_add_executable(xdg-desktop-portal-sause-picker main.cpp)
target_link_libraries(xdg-desktop-portal-sause-picker PRIVATE portal_picker portal_pickerplugin portal_flags)
install(TARGETS xdg-desktop-portal-sause-picker RUNTIME DESTINATION ${CMAKE_INSTALL_LIBEXECDIR})
