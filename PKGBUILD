# Maintainer: F1729

pkgname=qt-rtf-editor
_pkgbasename=QtRtfEditor
pkgrel=1

pkgver() {
  local repo_root
  repo_root="$(dirname "${BASH_SOURCE[0]}")"
  grep 'VERSION' "$repo_root/CMakeLists.txt" | grep -v 'cmake_minimum_required' | grep -oE '[0-9]+\.[0-9]+\.[0-9]+(\.[0-9]+)?' | head -n 1
}
pkgdesc='QTextEdit subclass with partial RTF support'
arch=('x86_64' 'aarch64')
url='https://github.com/Fritz1729/QtRtfEditor'
license=('LGPL-3.0-or-later' 'GPL-3.0-or-later')
depends=('qt6-base')
makedepends=('cmake' 'ninja' 'qt6-base')
checkdepends=('qt6-base')
source=()
sha256sums=()

prepare() {
  local repo_root
  repo_root="$(dirname "${BASH_SOURCE[0]}")"

  # Create a clean source tarball from the repository root.
  # The repository's own CMakeLists.txt files are used as-is; the demo
  # is disabled via BUILD_DEMO=OFF in build().
  tar -czf archive.tar.gz \
    --exclude='.git' \
    --exclude='3rdparty' \
    --exclude='tmp' \
    --exclude='Testing' \
    --exclude='pkg' \
    --exclude='build' \
    --exclude='*.tar.gz' \
    --exclude='*.pkg.tar.zst' \
    --exclude='.qtrtfeditor_recent.txt' \
    --exclude='.opencode' \
    --exclude='RTF_COVERAGE_PLAN.md' \
    --exclude='documentation' \
    -C "$repo_root" .

  # Extract into a directory outside the repo to avoid name collision with src/.
  mkdir -p "$srcdir"
  tar -xzf archive.tar.gz -C "$srcdir" --strip-components=1
  rm archive.tar.gz
}

build() {
  rm -rf "$srcdir/build"
  cmake -B build -S "$srcdir" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/usr \
    -DBUILD_SHARED_LIBS=ON \
    -DBUILD_TESTING=ON \
    -DBUILD_DEMO=OFF \
    -G Ninja
  cmake --build build
}

check() {
  ctest --test-dir build --output-on-failure
}

package() {
  # Licenses are installed by the root CMakeLists.txt.
  cmake --install build --prefix "${pkgdir}/usr"
}
