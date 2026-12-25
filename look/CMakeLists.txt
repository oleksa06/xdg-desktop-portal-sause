# What our windows have in common: colours, sizes, small controls, names of programs.
set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
set(LOOK_QML_FILES)
foreach(name Theme Icon IconButton TextButton CheckRow ScrollThumb Switch AppIcon AskHeader Drop)
  # Everything sits at the module root, so types resolve without extra qmldir files.
  set_source_files_properties(qml/${name}.qml PROPERTIES QT_RESOURCE_ALIAS ${name}.qml)
  list(APPEND LOOK_QML_FILES qml/${name}.qml)
endforeach()

qt_add_library(portal_look STATIC)
qt_add_qml_module(portal_look
  URI Sause.Look
  VERSION 1.0
  OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml/Sause/Look
  QML_FILES ${LOOK_QML_FILES}
  SOURCES
    asker.cpp asker.h
    icons.cpp icons.h
    palette.cpp palette.h
    programs.cpp programs.h
    setup.cpp setup.h)
target_include_directories(portal_look PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_BINARY_DIR}/generated)
target_link_libraries(portal_look PUBLIC Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::Svg PRIVATE portal_flags)
