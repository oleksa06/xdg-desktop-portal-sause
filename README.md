# xdg-desktop-portal-sause

A desktop portal for niri. When a program asks for a file, the window is
[Filer](../filer) instead of Nautilus. Sharing the screen comes next. Everything
else is left to the portals that are there already.

    program -> xdg-desktop-portal -> org.freedesktop.impl.portal.desktop.sause -> filer --choose -

## State

| Interface | |
|---|---|
| FileChooser: OpenFile, SaveFile, SaveFiles | done, not yet switched on |
| ScreenCast | planned |
| Screenshot, PickColor | to be seen |

Extra check boxes and lists of a program (`choices`) are not shown; they keep
their default values.

## What it needs

`filer`, `xdg-desktop-portal`, `qt6-base` (6.12 or newer) and `systemd`.
To build: `cmake`, `ninja`, `git` and a C++20 compiler (`base-devel`).

## Build

    cmake --preset release && cmake --build --preset release && ctest --preset release
    cmake --preset asan && cmake --build --preset asan && ctest --preset asan

`makepkg -s` next to `PKGBUILD` builds a package of the last commit.

## Switching on and back

Installing changes nothing by itself: which portal answers is written in
`portals.conf(5)`. A file in `~/.config/xdg-desktop-portal/` replaces the one of
the system as a whole, so it has to hold all of its lines. `xdg-desktop-portal`
reads it when it starts.

## When something goes wrong

    journalctl --user -u xdg-desktop-portal-sause -u xdg-desktop-portal
