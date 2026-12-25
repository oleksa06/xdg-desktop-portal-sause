qt_add_library(portal_service STATIC
  bustypes.cpp bustypes.h
  castsession.cpp castsession.h
  filechooser.cpp filechooser.h
  filer.cpp filer.h
  helper.cpp helper.h
  names.cpp names.h
  niricast.cpp niricast.h
  printing.cpp printing.h
  program.cpp program.h
  request.cpp request.h
  screencast.cpp screencast.h
  screenshot.cpp screenshot.h
  session.cpp session.h
  writer.cpp writer.h)
target_include_directories(portal_service PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_BINARY_DIR}/generated)
target_link_libraries(portal_service PUBLIC Qt6::Core Qt6::DBus PRIVATE portal_flags)

qt_add_executable(xdg-desktop-portal-sause main.cpp)
target_link_libraries(xdg-desktop-portal-sause PRIVATE portal_service portal_flags)
install(TARGETS xdg-desktop-portal-sause RUNTIME DESTINATION ${CMAKE_INSTALL_LIBEXECDIR})
