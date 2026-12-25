# xdg-desktop-portal-sause

A desktop portal for niri. When a program asks for a file, the window is
[Filer](../filer) instead of Nautilus. Sharing the screen comes next. Everything
else is left to the portals that are there already.

    program -> xdg-desktop-portal -> org.freedesktop.impl.portal.desktop.sause -> filer --choose -

## State

| Interface | |
|---|---|
| FileChooser: OpenFile, SaveFile, SaveFiles | done |
| ScreenCast | the window to choose is there, not connected yet |
| Screenshot, PickColor | to be seen |

Extra check boxes and lists of a program (`choices`) are not shown; they keep
their default values.

## What it needs

`filer`, `xdg-desktop-portal`, `qt6-base` (6.12 or newer) and `systemd`.
To build: `cmake`, `ninja`, `git` and a C++20 compiler (`base-devel`).

## Build

    cmake --preset release && cmake --build --preset release && ctest --preset release
    cmake --preset asan && cmake --build --preset asan && ctest --preset asan

`build/tests/picker-shot OUT.png SCENE` saves a picture of the window that asks what to share, with made up
windows; the scenes are listed at the top of `tests/shot.cpp`. Run it with `QT_QPA_PLATFORM=offscreen`.

`-DPORTAL_PROBE=ON` also builds `portal-probe`, which tries capturing on the real niri. It opens a
window and needs `libpipewire`, `libglvnd` and `libdrm`; `--check` does neither.

`makepkg -s` next to `PKGBUILD` builds a package of the last commit.

## Switching on and back

Installing changes nothing by itself: which portal answers is written in
`portals.conf(5)`. A file in `~/.config/xdg-desktop-portal/` replaces the one of
the system as a whole, so it has to hold all of its lines. `xdg-desktop-portal`
reads it when it starts.

`~/.config/xdg-desktop-portal/niri-portals.conf`, with everything but files left as it was:

    [preferred]
    default=gnome;gtk;
    org.freedesktop.impl.portal.FileChooser=sause;
    org.freedesktop.impl.portal.Access=gtk;
    org.freedesktop.impl.portal.Notification=gtk;
    org.freedesktop.impl.portal.Secret=gnome-keyring;

Back to how it was:

    rm ~/.config/xdg-desktop-portal/niri-portals.conf; systemctl --user restart xdg-desktop-portal

## When something goes wrong

    journalctl --user -u xdg-desktop-portal-sause -u xdg-desktop-portal
