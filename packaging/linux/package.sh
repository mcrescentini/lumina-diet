#!/usr/bin/env bash
# Linux release build (x86_64/aarch64). Normally run through packaging/linux/build-docker.sh,
# which provides the tools (Ubuntu 22.04, see Dockerfile). On a machine with the same tools:
#   packaging/linux/package.sh
#
# Produces in dist/:
#   dietlumina-<ver>-linux-<arch>.tar.gz   portable folder: run ./install.sh or bin/dietlumina
#   dietlumina_<ver>_<arch>.deb
#   dietlumina-<ver>-1.<arch>.rpm       Fedora and derivatives
# Libraries (libheif, libde265) and ffmpeg/ffprobe are inside. Taken from the system, as
# every Linux desktop app does: glibc, libstdc++, GTK 3 and WebKitGTK 4.1 (the window), libva
# (hardware video encoding, installed with the GPU drivers).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$ROOT"
VERSION="$(sed -n 's/.*"productVersion": *"\([^"]*\)".*/\1/p' app/wails.json)"
ARCH="$(uname -m)"
case "$ARCH" in x86_64) DEBARCH=amd64 ;; aarch64) DEBARCH=arm64 ;; *) DEBARCH="$ARCH" ;; esac
PREFIX="$ROOT/third_party/prefix/linux-$ARCH"
B="$ROOT/build-release/linux-$ARCH"
DIST="$ROOT/dist"
export PATH="$PATH:$(go env GOPATH)/bin"

echo "==> Dependencies"
packaging/deps/build-deps.sh
packaging/deps/build-ffmpeg.sh
export PKG_CONFIG_PATH="$PREFIX/lib/pkgconfig:$(pkg-config --variable pc_path pkg-config)"

echo "==> Core"
cmake -S . -B "$B" -G Ninja -DCMAKE_BUILD_TYPE=Release -DDL_BUILD_TESTS=OFF -DCMAKE_PREFIX_PATH="$PREFIX" >/dev/null
cmake --build "$B" --target dlumina_all

echo "==> Go binaries and app"
export CGO_ENABLED=1
export CGO_LDFLAGS="-L$B/core -Wl,-rpath,\$ORIGIN/../lib/dietlumina -static-libstdc++ -static-libgcc"
mkdir -p "$B/bin"
go build -trimpath -ldflags "-s -w" -o "$B/bin/dlumina-agent" ./cmd/dlumina-agent
go build -trimpath -ldflags "-s -w" -o "$B/bin/dlumina" ./cmd/dlumina
(cd app && wails build -clean -skipbindings -trimpath -tags webkit2_41 -ldflags "-s -w")

echo "==> Layout"
PKG="$B/dietlumina"; rm -rf "$PKG"
install -Dm755 app/build/bin/DietLumina "$PKG/bin/dietlumina"
install -Dm755 "$B/bin/dlumina" "$PKG/bin/dlumina"
install -Dm755 "$B/bin/dlumina-agent" "$PKG/bin/dlumina-agent"
install -m755 "$PREFIX/ffmpeg/ffmpeg" "$PREFIX/ffmpeg/ffprobe" "$PKG/bin/"
mkdir -p "$PKG/lib/dietlumina"
cp -a "$PREFIX"/lib/libheif.so* "$PREFIX"/lib/libde265.so* "$PKG/lib/dietlumina/"
for f in "$PKG"/bin/*; do patchelf --set-rpath '$ORIGIN/../lib/dietlumina' "$f"; done
for s in 16 32 48 64 128 256 512; do
  install -Dm644 "app/build/linux/icon_$s.png" "$PKG/share/icons/hicolor/${s}x${s}/apps/dietlumina.png"
done
install -Dm644 packaging/linux/dietlumina.desktop "$PKG/share/applications/dietlumina.desktop"
install -Dm644 THIRD_PARTY_NOTICES.md "$PKG/share/doc/dietlumina/THIRD_PARTY_NOTICES.md"
install -Dm644 LICENSE "$PKG/share/doc/dietlumina/LICENSE"
packaging/collect-licenses.sh "$PKG/share/doc/dietlumina/licenses"

echo "==> Checks"
# Every library must be bundled or part of the base system / desktop stack.
SYSTEM_RE='^(linux-vdso|ld-linux|libc|libm|libdl|libpthread|librt|libgcc_s|libstdc\+\+|libz|libva|libva-drm|libdrm|libgtk-3|libgdk-3|libwebkit2gtk-4\.1|libjavascriptcoregtk-4\.1|libsoup-3\.0|libglib-2\.0|libgobject-2\.0|libgio-2\.0|libgmodule-2\.0|libpango|libcairo|libatk|libharfbuzz|libgdk_pixbuf)'
fail=0
for f in "$PKG"/bin/* "$PKG"/lib/dietlumina/*.so.*; do
  [[ -L "$f" ]] && continue
  if ldd "$f" | grep -q "not found"; then echo "unresolved libraries in $f:"; ldd "$f" | grep "not found"; fail=1; fi
  for n in $(readelf -d "$f" | sed -n 's/.*Shared library: \[\(.*\)\]/\1/p'); do
    [[ -e "$PKG/lib/dietlumina/$n" ]] && continue
    [[ "$n" =~ $SYSTEM_RE ]] || { echo "unexpected library $n (from $(basename "$f"))"; fail=1; }
  done
done
[[ $fail == 0 ]] || { echo "dependency check failed"; exit 1; }
glibc="$(objdump -T "$PKG"/bin/* "$PKG"/lib/dietlumina/*.so.* 2>/dev/null | grep -o 'GLIBC_[0-9.]*' | sort -uV | tail -1)"
echo "highest glibc symbol: $glibc"

echo "==> Smoke test"
"$PKG/bin/dlumina" version
tmp="$(mktemp -d)"; cp core/tests/data/sample.heic "$tmp/"
DLUMINA_CONFIG_DIR="$tmp/cfg" "$PKG/bin/dlumina" convert --out "$tmp/out" "$tmp/sample.heic" >/dev/null
[[ -f "$tmp/out/sample.jpg" ]] || { echo "smoke test failed"; exit 1; }
"$PKG/bin/ffmpeg" -hide_banner -version | head -1
rm -rf "$tmp"

mkdir -p "$DIST"
echo "==> tar.gz"
install -m755 packaging/linux/install.sh "$PKG/install.sh"
install -m644 packaging/linux/LEGGIMI.txt "$PKG/LEGGIMI.txt"
install -m644 packaging/linux/README.txt "$PKG/README.txt"
TGZ="$DIST/dietlumina-$VERSION-linux-$DEBARCH.tar.gz"
tar -C "$B" --owner=0 --group=0 -czf "$TGZ" dietlumina

echo "==> System layout (.deb and .rpm)"
# Everything in /usr/lib/dietlumina, commands linked into /usr/bin. The bundled ffmpeg and
# ffprobe stay private there: /usr/bin/ffmpeg belongs to the distribution's ffmpeg package.
# The programs find ffmpeg and the agent next to their real path (os.Executable resolves
# the /usr/bin links).
SYS="$B/sysroot"; rm -rf "$SYS"; mkdir -p "$SYS/usr/lib/dietlumina" "$SYS/usr/bin"
cp -a "$PKG"/bin "$PKG"/lib "$SYS/usr/lib/dietlumina/"
cp -a "$PKG"/share "$SYS/usr/"
for n in dietlumina dlumina dlumina-agent; do ln -s "../lib/dietlumina/bin/$n" "$SYS/usr/bin/$n"; done
sed -i 's|^Exec=.*|Exec=/usr/bin/dietlumina %F|' "$SYS/usr/share/applications/dietlumina.desktop"
SUMMARY="Lighter photos and videos, same look"
DESCRIPTION="Optimizes JPEG photos, converts HEIC to JPEG and re-encodes videos, using a
perceptual metric to keep the visual quality."

echo "==> .deb"
DEB="$B/deb"; rm -rf "$DEB"; mkdir -p "$DEB/DEBIAN"
cp -a "$SYS/usr" "$DEB/"
cat > "$DEB/DEBIAN/control" <<CTRL
Package: dietlumina
Version: $VERSION
Architecture: $DEBARCH
Maintainer: Rootlabs <noreply@dietlumina.invalid>
Homepage: https://github.com/mcrescentini/lumina-diet
Depends: libgtk-3-0, libwebkit2gtk-4.1-0, libva2, libva-drm2
Section: graphics
Priority: optional
Description: $SUMMARY
$(sed 's/^/ /' <<<"$DESCRIPTION")
CTRL
dpkg-deb --root-owner-group --build "$DEB" "$DIST/dietlumina_${VERSION}_${DEBARCH}.deb"

echo "==> .rpm"
# Fedora and derivatives. Dependencies are written by hand (no automatic scan: the bundled
# libraries are private and must not be offered to the rest of the system).
RPMTOP="$B/rpm"; rm -rf "$RPMTOP"; mkdir -p "$RPMTOP"/{SPECS,RPMS,BUILD,BUILDROOT}
RPMARCH="$ARCH"
cat > "$RPMTOP/SPECS/dietlumina.spec" <<SPEC
%define debug_package %{nil}
%define __os_install_post %{nil}
%define _build_id_links none
Name:      dietlumina
Version:   $VERSION
Release:   1
Summary:   $SUMMARY
License:   GPL-3.0-or-later
URL:       https://github.com/mcrescentini/lumina-diet
Vendor:    Rootlabs
BuildArch: $RPMARCH
AutoReqProv: no
Requires:  gtk3, webkit2gtk4.1, libva

%description
$DESCRIPTION

%install
mkdir -p %{buildroot}
cp -a "$SYS/usr" %{buildroot}/

%files
/usr/bin/dietlumina
/usr/bin/dlumina
/usr/bin/dlumina-agent
/usr/lib/dietlumina
/usr/share/applications/dietlumina.desktop
/usr/share/icons/hicolor/*/apps/dietlumina.png
%doc /usr/share/doc/dietlumina
SPEC
rpmbuild -bb --quiet --define "_topdir $RPMTOP" --define "_rpmdir $DIST" \
  --define "_build_name_fmt %%{NAME}-%%{VERSION}-%%{RELEASE}.%%{ARCH}.rpm" "$RPMTOP/SPECS/dietlumina.spec"
RPM="$DIST/dietlumina-$VERSION-1.$RPMARCH.rpm"
rpm -qip "$RPM" | sed -n '1,4p'; rpm -qpR "$RPM"
(cd "$DIST" && sha256sum "$(basename "$TGZ")" "dietlumina_${VERSION}_${DEBARCH}.deb" "$(basename "$RPM")" | tee "SHA256SUMS-linux-$DEBARCH.txt")
