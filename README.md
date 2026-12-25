# xdg-desktop-portal-sause

A desktop portal for niri. When a program asks for a file, the window is
[Filer](../filer) instead of Nautilus. When it asks to see the screen, a small window
lets one choose what. Everything else is left to the portals that are there already.

    program -> xdg-desktop-portal -> org.freedesktop.impl.portal.desktop.sause -> filer --choose -
                                                                             -> ...-sause-picker, then niri

## State

| Interface | |
|---|---|
| FileChooser: OpenFile, SaveFile, SaveFiles | done |
| ScreenCast: windows and monitors, remembered choices | done; one window or monitor at a time |
| Print: saving as PDF | done |
| Print: real printers | not yet; there is no CUPS on this computer |
| Screenshot: PickColor | done |
| Screenshot: pictures of the screen | not made; the program gets a failure |

Extra check boxes and lists of a program (`choices`) are not shown; they keep
their default values.

## What it needs

`filer`, `xdg-desktop-portal`, `qt6-base`, `qt6-declarative` and `qt6-svg` (6.12 or newer), `pipewire`
(`pw-dump`), `systemd`, and niri itself for sharing.
To build: `cmake`, `ninja`, `git` and a C++20 compiler (`base-devel`).

## Build

    cmake --preset release && cmake --build --preset release && ctest --preset release
    cmake --preset asan && cmake --build --preset asan && ctest --preset asan

`build/tests/picker-shot OUT.png SCENE` saves a picture of the window that asks what to share, with made up
windows; the scenes are listed at the top of `tests/shot.cpp`. Run it with `QT_QPA_PLATFORM=offscreen`.
`build/tests/print-shot` does the same for the print window.

`-DPORTAL_PROBE=ON` also builds `portal-probe`, which tries capturing on the real niri. It opens a
window and needs `libpipewire`, `libglvnd` and `libdrm`; `--check` does neither.

`makepkg -s` next to `PKGBUILD` builds a package of the last commit.

## Switching on and back

Installing changes nothing by itself: which portal answers is written in
`portals.conf(5)`. A file in `~/.config/xdg-desktop-portal/` comes first, and what
it does not settle is looked up in the one of the system. `xdg-desktop-portal`
reads it when it starts.

`~/.config/xdg-desktop-portal/niri-portals.conf`, in which the GNOME portal is not asked for
anything the others can do:

    [preferred]
    default=gtk;
    org.freedesktop.impl.portal.FileChooser=sause;
    org.freedesktop.impl.portal.ScreenCast=sause;
    org.freedesktop.impl.portal.Screenshot=sause;
    org.freedesktop.impl.portal.Print=sause;
    org.freedesktop.impl.portal.Secret=gnome-keyring;
    org.freedesktop.impl.portal.GlobalShortcuts=none;
    org.freedesktop.impl.portal.RemoteDesktop=none;
    org.freedesktop.impl.portal.InputCapture=none;
    org.freedesktop.impl.portal.Clipboard=none;
    org.freedesktop.impl.portal.Wallpaper=none;
    org.freedesktop.impl.portal.Background=none;
    org.freedesktop.impl.portal.Usb=none;

The lines with `none` kept the GNOME portal out while it was installed. They do no harm.

For the window that asks what to share: `packaging/niri.kdl` as `~/.config/niri/portal.kdl`, included in
`config.kdl`. With `float-layers.patch` also `NIRI_FLOAT_ON_TOP=dev.sause.portal` in
`~/.config/environment.d/niri-float.conf`, or it sinks below tiled windows.

Back to the GNOME portal, which was removed on 2026-12-25 together with Nautilus and Sushi:

    sudo pacman -S xdg-desktop-portal-gnome nautilus sushi
    mv ~/.config/xdg-desktop-portal/niri-portals.conf{,.sause}; systemctl --user restart xdg-desktop-portal

## When something goes wrong

    journalctl --user -u xdg-desktop-portal-sause -u xdg-desktop-portal
