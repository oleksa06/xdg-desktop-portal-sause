# Builds the last commit of this repository: run makepkg next to this file.
pkgname=xdg-desktop-portal-sause
pkgver=0.1.0
pkgrel=1
pkgdesc='Desktop portal for niri: files are chosen in Filer, windows, screens and prints in windows of its own'
arch=('x86_64')
license=('LicenseRef-none')
depends=(
  'filer'                 # the window that opens and saves files
  'glibc'
  'libgcc'
  'libstdc++'
  'pipewire'              # pw-dump: the serial of a stream
  'qt6-base'
  'qt6-declarative'       # the window that asks what to share
  'qt6-svg'               # icons
  'systemd'               # systemd-run: Filer outlives a restart of the portal
  'xdg-desktop-portal'    # programs talk to it, and it talks to us
)
provides=('xdg-desktop-portal-impl')
options=('!debug')
makedepends=('cmake' 'git' 'ninja')
source=("$pkgname::git+file://$startdir")
sha256sums=('SKIP')

# Grows with every commit: with the same version makepkg would install the old package again.
pkgver() {
  cd "$pkgname"
  printf '0.1.0.r%s.g%s' "$(git rev-list --count HEAD)" "$(git rev-parse --short HEAD)"
}

build() {
  cmake -S "$pkgname" -B out -G Ninja -DCMAKE_BUILD_TYPE=None -DCMAKE_INSTALL_PREFIX=/usr \
    -DCMAKE_INSTALL_LIBEXECDIR=lib -DPORTAL_TESTS=OFF -Wno-dev
  cmake --build out
}

package() {
  DESTDIR="$pkgdir" cmake --install out
}
