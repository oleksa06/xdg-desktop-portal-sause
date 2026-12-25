cmake_minimum_required(VERSION 3.24)
project(xdg-desktop-portal-sause VERSION 0.1.0 LANGUAGES CXX)

# The names live here only; code reads them from appinfo.h.
set(PORTAL_BUS_NAME "org.freedesktop.impl.portal.desktop.sause")
set(PORTAL_PICKER_ID "dev.sause.portal")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
include(GNUInstallDirs)

option(PORTAL_TESTS "Build the tests" ON)
option(PORTAL_PROBE "Build the trial of capturing" OFF)
option(PORTAL_SANITIZE "Build with ASan and UBSan" OFF)

find_package(Qt6 6.12 REQUIRED COMPONENTS Core DBus Gui Network Qml Quick Svg)
qt_standard_project_setup(REQUIRES 6.12)

add_library(portal_flags INTERFACE)
target_compile_options(portal_flags INTERFACE -Wall -Wextra)
target_compile_definitions(portal_flags INTERFACE QT_NO_CAST_FROM_ASCII QT_NO_CAST_TO_ASCII)
if(PORTAL_SANITIZE)
  target_compile_options(portal_flags INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer)
  target_link_options(portal_flags INTERFACE -fsanitize=address,undefined)
endif()

configure_file(cmake/appinfo.h.in ${CMAKE_BINARY_DIR}/generated/appinfo.h @ONLY)

add_subdirectory(service)
add_subdirectory(look)
add_subdirectory(picker)
add_subdirectory(printing)
if(PORTAL_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()

if(PORTAL_PROBE)
  add_subdirectory(probe)
endif()

foreach(file xdg-desktop-portal-sause.service ${PORTAL_BUS_NAME}.service sause.portal)
  configure_file(packaging/${file}.in ${CMAKE_BINARY_DIR}/packaging/${file} @ONLY)
endforeach()
install(FILES ${CMAKE_BINARY_DIR}/packaging/xdg-desktop-portal-sause.service DESTINATION lib/systemd/user)
install(FILES ${CMAKE_BINARY_DIR}/packaging/${PORTAL_BUS_NAME}.service DESTINATION ${CMAKE_INSTALL_DATADIR}/dbus-1/services)
install(FILES packaging/${PORTAL_PICKER_ID}.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES packaging/niri.kdl DESTINATION ${CMAKE_INSTALL_DATADIR}/${PROJECT_NAME})
install(FILES ${CMAKE_BINARY_DIR}/packaging/sause.portal DESTINATION ${CMAKE_INSTALL_DATADIR}/xdg-desktop-portal/portals)
