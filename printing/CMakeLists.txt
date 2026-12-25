set(PRINTING_QML_FILES)
foreach(name Main FormRow RangeField Sheet)
  set_source_files_properties(qml/${name}.qml PROPERTIES QT_RESOURCE_ALIAS ${name}.qml)
  list(APPEND PRINTING_QML_FILES qml/${name}.qml)
endforeach()

qt_add_library(portal_printing STATIC)
qt_add_qml_module(portal_printing
  URI Sause.Printing
  VERSION 1.0
  OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml/Sause/Printing
  DEPENDENCIES TARGET portal_look
  QML_FILES ${PRINTING_QML_FILES}
  SOURCES job.cpp job.h pages.cpp pages.h request.h)
target_include_directories(portal_printing PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(portal_printing PUBLIC portal_look portal_lookplugin PRIVATE portal_flags)

qt_add_executable(xdg-desktop-portal-sause-print main.cpp)
target_link_libraries(xdg-desktop-portal-sause-print PRIVATE portal_printing portal_printingplugin portal_flags)
install(TARGETS xdg-desktop-portal-sause-print RUNTIME DESTINATION ${CMAKE_INSTALL_LIBEXECDIR})
