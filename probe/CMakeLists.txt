# Tries capturing on the real niri; needs a yes of whoever sits there. Not part of the package.
find_package(Qt6 REQUIRED COMPONENTS Gui)
find_package(PkgConfig REQUIRED)
pkg_check_modules(PIPEWIRE REQUIRED IMPORTED_TARGET libpipewire-0.3)
pkg_check_modules(GL REQUIRED IMPORTED_TARGET egl glesv2 libdrm)
qt_add_executable(portal-probe main.cpp gpu.cpp gpu.h stream.cpp stream.h)
target_link_libraries(portal-probe PRIVATE Qt6::Gui Qt6::DBus PkgConfig::PIPEWIRE PkgConfig::GL portal_flags)
