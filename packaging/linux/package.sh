#!/usr/bin/env bash
# Linux release build (x86_64/aarch64). Build on the oldest supported distro
# (Ubuntu 22.04) so the glibc requirement stays low.
#   sudo apt install build-essential cmake ninja-build pkg-config curl golang nodejs npm \
#        libgtk-3-dev libwebkit2gtk-4.1-dev zlib1g-dev file
#   go install github.com/wailsapp/wails/v2/cmd/wails@v2.17.1
#   packaging/linux/package.sh
# Produces an AppImage (WebKitGTK is taken from the system, as is usual for WebKit apps)
# and a .deb. Environment: FFMPEG_DIR optional folder with LGPL ffmpeg/ffprobe.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$ROOT"
VERSION="$(sed -n 's/.*"productVersion": *"\([^"]*\)".*/\1/p' app/wails.json)"
ARCH="$(uname -m)"
PREFIX="$ROOT/third_party/prefix/linux-$ARCH"
B="$ROOT/build-release/linux-$ARCH"
DIST="$ROOT/dist"
export PATH="$PATH:$(go env GOPATH)/bin"

packaging/deps/build-deps.sh
export PKG_CONFIG_PATH="$PREFIX/lib/pkgconfig:$(pkg-config --variable pc_path pkg-config)"

cmake -S . -B "$B" -G Ninja -DCMAKE_BUILD_TYPE=Release -DDL_BUILD_TESTS=OFF -DCMAKE_PREFIX_PATH="$PREFIX"
cmake --build "$B" --target dlumina_all

export CGO_ENABLED=1
export CGO_LDFLAGS="-L$B/core -Wl,-rpath,\$ORIGIN/../lib/dietlumina -static-libstdc++"
mkdir -p "$B/bin"
go build -trimpath -ldflags "-s -w" -o "$B/bin/dlumina-agent" ./cmd/dlumina-agent
go build -trimpath -ldflags "-s -w" -o "$B/bin/dlumina" ./cmd/dlumina
(cd app && wails build -clean -skipbindings -trimpath -tags webkit2_41 -ldflags "-s -w")

# --- AppDir layout (shared by AppImage and .deb) ---
APPDIR="$B/AppDir"; rm -rf "$APPDIR"
install -Dm755 app/build/bin/DietLumina "$APPDIR/usr/bin/dietlumina"
install -Dm755 "$B/bin/dlumina" "$APPDIR/usr/bin/dlumina"
install -Dm755 "$B/bin/dlumina-agent" "$APPDIR/usr/bin/dlumina-agent"
mkdir -p "$APPDIR/usr/lib/dietlumina"
cp -a "$PREFIX"/lib/libheif.so* "$PREFIX"/lib/libde265.so* "$APPDIR/usr/lib/dietlumina/"
[[ -n "${FFMPEG_DIR:-}" ]] && install -m755 "$FFMPEG_DIR/ffmpeg" "$FFMPEG_DIR/ffprobe" "$APPDIR/usr/bin/"
for s in 16 32 48 64 128 256 512; do
  install -Dm644 "app/build/linux/icon_$s.png" "$APPDIR/usr/share/icons/hicolor/${s}x${s}/apps/dietlumina.png"
done
install -Dm644 design/icon.svg "$APPDIR/usr/share/icons/hicolor/scalable/apps/dietlumina.svg"
install -Dm644 packaging/linux/dietlumina.desktop "$APPDIR/usr/share/applications/dietlumina.desktop"
install -Dm644 THIRD_PARTY_NOTICES.md "$APPDIR/usr/share/doc/dietlumina/THIRD_PARTY_NOTICES.md"
packaging/collect-licenses.sh "$APPDIR/usr/share/doc/dietlumina/licenses"

# Dependency check: bundled libs resolve, nothing else outside the system.
for f in "$APPDIR"/usr/bin/* "$APPDIR"/usr/lib/dietlumina/*.so.*; do
  [[ -L "$f" ]] && continue
  if LD_LIBRARY_PATH="$APPDIR/usr/lib/dietlumina" ldd "$f" 2>/dev/null | grep -q "not found"; then
    echo "unresolved libraries in $f"; ldd "$f" | grep "not found"; exit 1
  fi
done
"$APPDIR/usr/bin/dlumina" version
tmp="$(mktemp -d)"; cp core/tests/data/sample.heic "$tmp/"
DLUMINA_CONFIG_DIR="$tmp/cfg" "$APPDIR/usr/bin/dlumina" convert --out "$tmp/out" "$tmp/sample.heic" >/dev/null
[[ -f "$tmp/out/sample.jpg" ]] || { echo "smoke test failed"; exit 1; }

mkdir -p "$DIST"
# --- AppImage ---
ln -sf usr/share/applications/dietlumina.desktop "$APPDIR/dietlumina.desktop"
ln -sf usr/share/icons/hicolor/256x256/apps/dietlumina.png "$APPDIR/dietlumina.png"
cat > "$APPDIR/AppRun" <<'RUN'
#!/bin/sh
HERE="$(dirname "$(readlink -f "$0")")"
export PATH="$HERE/usr/bin:$PATH"
case "$1" in
  cli) shift; exec "$HERE/usr/bin/dlumina" "$@" ;;
  agent) shift; exec "$HERE/usr/bin/dlumina-agent" "$@" ;;
esac
exec "$HERE/usr/bin/dietlumina" "$@"
RUN
chmod +x "$APPDIR/AppRun"
TOOL="$B/appimagetool-$ARCH.AppImage"
[[ -x "$TOOL" ]] || { curl -fsSL -o "$TOOL" "https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-$ARCH.AppImage"; chmod +x "$TOOL"; }
ARCH="$ARCH" "$TOOL" --appimage-extract-and-run "$APPDIR" "$DIST/DietLumina-$VERSION-linux-$ARCH.AppImage"

# --- .deb ---
DEBARCH="$(dpkg --print-architecture 2>/dev/null || echo amd64)"
DEB="$B/deb"; rm -rf "$DEB"; mkdir -p "$DEB/DEBIAN"
cp -a "$APPDIR/usr" "$DEB/"
cat > "$DEB/DEBIAN/control" <<CTRL
Package: dietlumina
Version: $VERSION
Architecture: $DEBARCH
Maintainer: Diet Lumina <noreply@dietlumina.invalid>
Depends: libgtk-3-0, libwebkit2gtk-4.1-0
Recommends: ffmpeg
Section: graphics
Priority: optional
Description: Lighter photos and videos, same look
 Optimizes JPEG photos, converts HEIC to JPEG and re-encodes videos, using a
 perceptual metric to keep the visual quality.
CTRL
dpkg-deb --root-owner-group --build "$DEB" "$DIST/dietlumina_${VERSION}_${DEBARCH}.deb"
sha256sum "$DIST"/*"$VERSION"* | tee "$DIST/SHA256SUMS-linux.txt"
