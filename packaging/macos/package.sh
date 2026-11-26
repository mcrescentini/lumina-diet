#!/usr/bin/env bash
# Builds a distributable macOS app bundle and DMG.
#
#   packaging/macos/package.sh
#
# Environment:
#   MACOSX_DEPLOYMENT_TARGET  minimum macOS (default 12.0)
#   SIGN_ID                   codesign identity ("Developer ID Application: …"); default ad-hoc "-"
#   NOTARY_PROFILE            notarytool keychain profile; when set the app and DMG are notarized
#   FFMPEG_DIR                folder with LGPL ffmpeg + ffprobe to bundle (optional; see
#                             packaging/deps/build-ffmpeg.sh). Without it, video uses a system ffmpeg.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$ROOT"
ARCH="$(uname -m)"
export MACOSX_DEPLOYMENT_TARGET="${MACOSX_DEPLOYMENT_TARGET:-12.0}"
T="$MACOSX_DEPLOYMENT_TARGET"
SIGN_ID="${SIGN_ID:--}"
VERSION="$(sed -n 's/.*"productVersion": *"\([^"]*\)".*/\1/p' app/wails.json)"
PREFIX="$ROOT/third_party/prefix/darwin-$ARCH"
B="$ROOT/build-release/darwin-$ARCH"
DIST="$ROOT/dist"
export PATH="$PATH:$(go env GOPATH)/bin"

echo "==> Dependencies"
packaging/deps/build-deps.sh
export PKG_CONFIG_PATH="$PREFIX/lib/pkgconfig" PKG_CONFIG_LIBDIR="$PREFIX/lib/pkgconfig"

echo "==> Core"
cmake -S . -B "$B" -G Ninja -DCMAKE_BUILD_TYPE=Release -DDL_BUILD_TESTS=OFF \
  -DCMAKE_OSX_DEPLOYMENT_TARGET="$T" -DCMAKE_PREFIX_PATH="$PREFIX" \
  -DCMAKE_IGNORE_PREFIX_PATH="/opt/homebrew;/usr/local;/opt/local" >/dev/null
cmake --build "$B" --target dlumina_all

echo "==> Go binaries"
export CGO_ENABLED=1
export CGO_CFLAGS="-O2 -mmacosx-version-min=$T"
export CGO_LDFLAGS="-L$B/core -mmacosx-version-min=$T -Wl,-rpath,@executable_path/../Frameworks"
GOFLAGS_REL=(-trimpath -ldflags "-s -w")
mkdir -p "$B/bin"
go build "${GOFLAGS_REL[@]}" -o "$B/bin/dlumina-agent" ./cmd/dlumina-agent
go build "${GOFLAGS_REL[@]}" -o "$B/bin/dlumina" ./cmd/dlumina

echo "==> App"
(cd app && wails build -clean -skipbindings -trimpath -ldflags "-s -w" 2>&1 | grep -vE "ld: warning|sponsor|leaanthony")
APP="$ROOT/app/build/bin/Diet Lumina.app"
C="$APP/Contents"

echo "==> Bundle"
cp "$B/bin/dlumina-agent" "$B/bin/dlumina" "$C/MacOS/"
mkdir -p "$C/Frameworks" "$C/Resources/licenses"
cp -L "$PREFIX/lib/libheif.1.dylib" "$PREFIX/lib/libde265.0.dylib" "$C/Frameworks/"
chmod 644 "$C/Frameworks/"*.dylib
if [[ -n "${FFMPEG_DIR:-}" ]]; then
  cp "$FFMPEG_DIR/ffmpeg" "$FFMPEG_DIR/ffprobe" "$C/MacOS/"
fi
cp THIRD_PARTY_NOTICES.md "$C/Resources/"
packaging/collect-licenses.sh "$C/Resources/licenses"

for bin in "$C/MacOS/"*; do
  if ! otool -l "$bin" | grep -q "@executable_path/../Frameworks"; then
    install_name_tool -add_rpath @executable_path/../Frameworks "$bin" 2>/dev/null || true
  fi
done

echo "==> Checks"
fail=0
for f in "$C/MacOS/"* "$C/Frameworks/"*; do
  file "$f" | grep -q Mach-O || continue
  while read -r dep; do
    case "$dep" in
      /usr/lib/*|/System/*) ;;
      @rpath/*) [[ -f "$C/Frameworks/${dep#@rpath/}" ]] || { echo "missing $dep (from $f)"; fail=1; } ;;
      *) echo "non-portable dependency $dep (from $f)"; fail=1 ;;
    esac
  done < <(otool -L "$f" | tail -n +2 | awk '{print $1}' | grep -v "^$(basename "$f")\$" | grep -v "@rpath/$(basename "$f")\$" || true)
  minos=$(otool -l "$f" | awk '/LC_BUILD_VERSION/{f=1} f&&/minos/{print $2; exit}')
  if [[ -n "$minos" ]] && [[ "$(printf '%s\n%s\n' "$minos" "$T" | sort -V | tail -1)" != "$T" ]]; then
    echo "$f requires macOS $minos (> $T)"; fail=1
  fi
done
[[ $fail == 0 ]] || { echo "bundle checks failed"; exit 1; }

echo "==> Sign ($SIGN_ID)"
SIGN=(codesign --force --sign "$SIGN_ID")
[[ "$SIGN_ID" != "-" ]] && SIGN+=(--options runtime --timestamp --entitlements packaging/macos/entitlements.plist)
for f in "$C/Frameworks/"*.dylib; do "${SIGN[@]}" "$f"; done
for f in "$C/MacOS/"*; do [[ "$(basename "$f")" == DietLumina ]] || "${SIGN[@]}" "$f"; done
"${SIGN[@]}" "$APP"
codesign --verify --deep --strict "$APP"

echo "==> Smoke test"
"$C/MacOS/dlumina" version
tmp="$(mktemp -d)"; cp core/tests/data/sample.heic "$tmp/"
DLUMINA_CONFIG_DIR="$tmp/cfg" "$C/MacOS/dlumina" convert --out "$tmp/out" "$tmp/sample.heic" >/dev/null
[[ -f "$tmp/out/sample.jpg" ]] || { echo "smoke test failed"; exit 1; }
rm -rf "$tmp"

if [[ -n "${NOTARY_PROFILE:-}" ]]; then
  echo "==> Notarize app"
  ditto -c -k --keepParent "$APP" "$B/app.zip"
  xcrun notarytool submit "$B/app.zip" --keychain-profile "$NOTARY_PROFILE" --wait
  xcrun stapler staple "$APP"
fi

echo "==> DMG"
mkdir -p "$DIST"
STAGE="$B/dmg"; rm -rf "$STAGE"; mkdir -p "$STAGE"
cp -R "$APP" "$STAGE/"
ln -s /Applications "$STAGE/Applications"
DMG="$DIST/DietLumina-$VERSION-macos-$ARCH.dmg"
rm -f "$DMG"
hdiutil create -volname "Diet Lumina" -srcfolder "$STAGE" -ov -format UDZO "$DMG" >/dev/null
[[ "$SIGN_ID" != "-" ]] && codesign --sign "$SIGN_ID" --timestamp "$DMG"
if [[ -n "${NOTARY_PROFILE:-}" ]]; then
  xcrun notarytool submit "$DMG" --keychain-profile "$NOTARY_PROFILE" --wait
  xcrun stapler staple "$DMG"
fi
shasum -a 256 "$DMG" | tee "$DMG.sha256"
echo "Done: $DMG"
