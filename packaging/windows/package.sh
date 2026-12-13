#!/usr/bin/env bash
# Windows release build. Run inside an MSYS2 UCRT64 shell:
#   pacman -S --needed mingw-w64-ucrt-x86_64-{toolchain,cmake,ninja,meson,nasm,pkgconf,go,nsis,zlib,amf-headers,libvpl} curl make diffutils zip
#   Node.js: the official Windows installer (the MSYS2 nodejs breaks the UI bundler)
#   go install github.com/wailsapp/wails/v2/cmd/wails@v2.17.1
#   packaging/windows/package.sh
#
# Dependencies are built from source (packaging/deps/build-deps.sh): the MSYS2 libheif
# package links x265 (GPL) and many codecs we must not ship.
# Environment: SIGN_CMD  optional command used to sign each .exe/.dll (e.g. SignPath or
#              Azure Trusted Signing CLI); FFMPEG_DIR optional folder with an LGPL ffmpeg.exe/ffprobe.exe
#              to use instead of the one built here
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$ROOT"
VERSION="$(sed -n 's/.*"productVersion": *"\([^"]*\)".*/\1/p' app/wails.json)"
ARCH="$(uname -m)"
OSID="$(uname -s | tr '[:upper:]' '[:lower:]')"
PREFIX="$ROOT/third_party/prefix/$OSID-$ARCH"
B="$ROOT/build-release/windows-$ARCH"
DIST="$ROOT/dist"
export PATH="$PATH:$(cygpath -u "$(go env GOPATH)")/bin"   # GOPATH is a Windows path

packaging/deps/build-deps.sh
[[ -n "${FFMPEG_DIR:-}" ]] || { packaging/deps/build-ffmpeg.sh; FFMPEG_DIR="$PREFIX/ffmpeg"; }
export PKG_CONFIG_PATH="$PREFIX/lib/pkgconfig" PKG_CONFIG_LIBDIR="$PREFIX/lib/pkgconfig"

cmake -S . -B "$B" -G Ninja -DCMAKE_BUILD_TYPE=Release -DDL_BUILD_TESTS=OFF -DCMAKE_PREFIX_PATH="$PREFIX"
cmake --build "$B" --target dlumina_all

export CGO_ENABLED=1
export CGO_LDFLAGS="-L$(cygpath -m "$B")/core -static-libgcc -static-libstdc++ -Wl,-Bstatic -lwinpthread -Wl,-Bdynamic"
mkdir -p "$B/bin"
go build -trimpath -ldflags "-s -w" -o "$B/bin/dlumina-agent.exe" ./cmd/dlumina-agent
go build -trimpath -ldflags "-s -w" -o "$B/bin/dlumina.exe" ./cmd/dlumina
(cd app && wails build -clean -skipbindings -trimpath -ldflags "-s -w -H windowsgui" -webview2 embed)

OUT="$ROOT/app/build/bin"
cp "$B/bin/dlumina-agent.exe" "$B/bin/dlumina.exe" "$OUT/"
cp "$PREFIX/bin/libheif.dll" "$PREFIX/bin/libde265.dll" "$OUT/" 2>/dev/null || cp "$PREFIX"/bin/libheif*.dll "$PREFIX"/bin/libde265*.dll "$OUT/"
cp "$FFMPEG_DIR/ffmpeg.exe" "$FFMPEG_DIR/ffprobe.exe" "$OUT/"
cp THIRD_PARTY_NOTICES.md "$OUT/"
cp LICENSE "$OUT/LICENSE.txt"
packaging/collect-licenses.sh "$OUT/licenses"

# The MinGW runtime the shared libraries were built against (GCC runtime library
# exception, zlib licence): copied next to them. Only these, never other MSYS2 DLLs.
MINGW_BIN="$(dirname "$(command -v gcc)")"
for i in 1 2 3; do
  for f in "$OUT"/*.exe "$OUT"/*.dll; do
    for dll in $(objdump -p "$f" | awk '/DLL Name:/ {print $3}'); do
      case "$dll" in libstdc++-6.dll|libgcc_s_seh-1.dll|libwinpthread-1.dll|zlib1.dll|libz-1.dll)
        [[ -f "$OUT/$dll" ]] || cp "$MINGW_BIN/$dll" "$OUT/" ;;
      esac
    done
  done
done

# Dependency check: only Windows system DLLs and our bundled DLLs.
fail=0
for f in "$OUT"/*.exe "$OUT"/*.dll; do
  for dll in $(objdump -p "$f" | awk '/DLL Name:/ {print $3}'); do
    lower="$(echo "$dll" | tr '[:upper:]' '[:lower:]')"
    [[ -f "$OUT/$dll" ]] && continue
    [[ -f "/c/Windows/System32/$dll" || "$lower" == api-ms-win-* || "$lower" == ext-ms-* ]] && continue
    echo "unexpected DLL $dll (from $f)"; fail=1
  done
done
[[ $fail == 0 ]] || exit 1

if [[ -n "${SIGN_CMD:-}" ]]; then for f in "$OUT"/*.exe "$OUT"/*.dll; do $SIGN_CMD "$f"; done; fi

"$OUT/dlumina.exe" version
"$OUT/ffmpeg.exe" -hide_banner -version | head -1
tmp="$(mktemp -d)"; cp core/tests/data/sample.heic "$tmp/"
DLUMINA_CONFIG_DIR="$tmp/cfg" "$OUT/dlumina.exe" convert --out "$tmp/out" "$tmp/sample.heic" >/dev/null
[[ -f "$tmp/out/sample.jpg" ]] || { echo "smoke test failed"; exit 1; }

mkdir -p "$DIST"
makensis -DVERSION="$VERSION" -DSRC="$(cygpath -w "$OUT")" -DOUTFILE="$(cygpath -w "$DIST/DietLumina-$VERSION-windows-x64-setup.exe")" packaging/windows/installer.nsi
[[ -n "${SIGN_CMD:-}" ]] && $SIGN_CMD "$DIST/DietLumina-$VERSION-windows-x64-setup.exe"
(cd "$OUT" && zip -qr "$DIST/DietLumina-$VERSION-windows-x64-portable.zip" .)
sha256sum "$DIST"/DietLumina-"$VERSION"-windows-* | tee "$DIST/SHA256SUMS-windows.txt"
