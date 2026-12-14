#!/usr/bin/env bash
# Builds the distributable macOS app and DMG: one Universal app (Apple silicon + Intel)
# with every library and ffmpeg inside, nothing to install on the target Mac.
#
#   packaging/macos/package.sh            -> dist/DietLumina-<ver>-macos-universal.dmg
#
# Runs on an Apple silicon Mac (the Intel half is cross-compiled). Needs the build tools
# listed in README.md (Build); the libraries are built from packaging/deps/sources.
#
# Environment:
#   ARCHS                     architectures to build (default "arm64 x86_64"; one value
#                             gives a single-architecture DMG)
#   MACOSX_DEPLOYMENT_TARGET  minimum macOS (default 13.0, the oldest Go 1.27 supports)
#   SIGN_ID                   codesign identity ("Developer ID Application: …"); default ad-hoc "-"
#   NOTARY_PROFILE            notarytool keychain profile; when set the app and DMG are notarized
#   APPLE_API_KEY_PATH, APPLE_API_KEY_ID, APPLE_API_ISSUER
#                             App Store Connect API key (.p8): notarizes like NOTARY_PROFILE (CI)
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$ROOT"
ARCHS="${ARCHS:-arm64 x86_64}"
export MACOSX_DEPLOYMENT_TARGET="${MACOSX_DEPLOYMENT_TARGET:-13.0}"
T="$MACOSX_DEPLOYMENT_TARGET"
SIGN_ID="${SIGN_ID:--}"
NOTARY=()
if [[ -n "${NOTARY_PROFILE:-}" ]]; then
  NOTARY=(--keychain-profile "$NOTARY_PROFILE")
elif [[ -n "${APPLE_API_KEY_PATH:-}" && -n "${APPLE_API_KEY_ID:-}" && -n "${APPLE_API_ISSUER:-}" ]]; then
  NOTARY=(--key "$APPLE_API_KEY_PATH" --key-id "$APPLE_API_KEY_ID" --issuer "$APPLE_API_ISSUER")
fi
VERSION="$(sed -n 's/.*"productVersion": *"\([^"]*\)".*/\1/p' app/wails.json)"
DIST="$ROOT/dist"
export PATH="$PATH:$(go env GOPATH)/bin"
NAME="Diet Lumina.app"

echo "==> Tools"
missing=()
for t in cmake ninja pkg-config meson nasm go node npm wails lipo; do command -v "$t" >/dev/null || missing+=("$t"); done
if [[ ${#missing[@]} -gt 0 ]]; then
  echo "missing build tools: ${missing[*]} (see README.md, Build)"; exit 1
fi

goarch() { case "$1" in arm64) echo arm64 ;; x86_64) echo amd64 ;; *) echo "unknown arch $1" >&2; exit 1 ;; esac; }

build_arch() { # arch -> build-release/darwin-<arch>/app/Diet Lumina.app
  local A="$1" GA PREFIX B
  GA="$(goarch "$A")"
  PREFIX="$ROOT/third_party/prefix/darwin-$A"
  B="$ROOT/build-release/darwin-$A"
  echo "==> [$A] dependencies"
  ARCH="$A" packaging/deps/build-deps.sh
  ARCH="$A" packaging/deps/build-ffmpeg.sh
  export PKG_CONFIG_PATH="$PREFIX/lib/pkgconfig" PKG_CONFIG_LIBDIR="$PREFIX/lib/pkgconfig"

  echo "==> [$A] core"
  cmake -S . -B "$B" -G Ninja -DCMAKE_BUILD_TYPE=Release -DDL_BUILD_TESTS=OFF \
    -DCMAKE_OSX_DEPLOYMENT_TARGET="$T" -DCMAKE_OSX_ARCHITECTURES="$A" -DCMAKE_PREFIX_PATH="$PREFIX" \
    -DCMAKE_IGNORE_PREFIX_PATH="/opt/homebrew;/usr/local;/opt/local" >/dev/null
  cmake --build "$B" --target dlumina_all

  echo "==> [$A] Go binaries"
  export CGO_ENABLED=1 GOOS=darwin GOARCH="$GA"
  export CGO_CFLAGS="-O2 -mmacosx-version-min=$T"
  export CGO_LDFLAGS="-L$B/core -mmacosx-version-min=$T -Wl,-rpath,@executable_path/../Frameworks"
  mkdir -p "$B/bin"
  go build -trimpath -ldflags "-s -w" -o "$B/bin/dlumina-agent" ./cmd/dlumina-agent
  go build -trimpath -ldflags "-s -w" -o "$B/bin/dlumina" ./cmd/dlumina

  echo "==> [$A] app"
  local skip=()
  [[ -f app/frontend/dist/index.html && -n "${FRONTEND_BUILT:-}" ]] && skip=(-s)
  (cd app && wails build -clean -skipbindings ${skip[@]+"${skip[@]}"} -platform "darwin/$GA" -trimpath -ldflags "-s -w" 2>&1 \
    | grep -vE "ld: warning|sponsor|leaanthony" || true)
  [[ -x "app/build/bin/$NAME/Contents/MacOS/DietLumina" ]] || { echo "wails build failed ($A)"; exit 1; }
  FRONTEND_BUILT=1
  local C="app/build/bin/$NAME/Contents"
  cp "$B/bin/dlumina-agent" "$B/bin/dlumina" "$PREFIX/ffmpeg/ffmpeg" "$PREFIX/ffmpeg/ffprobe" "$C/MacOS/"
  mkdir -p "$C/Frameworks"
  cp -L "$PREFIX/lib/libheif.1.dylib" "$PREFIX/lib/libde265.0.dylib" "$C/Frameworks/"
  chmod 644 "$C/Frameworks/"*.dylib
  rm -rf "$B/app"; mkdir -p "$B/app"; cp -R "app/build/bin/$NAME" "$B/app/"
  unset GOOS GOARCH
}

for A in $ARCHS; do build_arch "$A"; done

echo "==> Bundle"
set -- $ARCHS
FIRST="$1"
OUTD="$ROOT/build-release/darwin-universal"
[[ $# -eq 1 ]] && OUTD="$ROOT/build-release/darwin-$FIRST/out"
APP="$OUTD/$NAME"; C="$APP/Contents"
rm -rf "$OUTD"; mkdir -p "$OUTD"
cp -R "$ROOT/build-release/darwin-$FIRST/app/$NAME" "$OUTD/"
if [[ $# -gt 1 ]]; then
  for f in "$C/MacOS/"* "$C/Frameworks/"*.dylib; do
    rel="${f#$APP/}"; parts=()
    for A in $ARCHS; do parts+=("$ROOT/build-release/darwin-$A/app/$NAME/$rel"); done
    lipo -create "${parts[@]}" -output "$f"
  done
fi
mkdir -p "$C/Resources/licenses"
cp THIRD_PARTY_NOTICES.md LICENSE "$C/Resources/"
packaging/collect-licenses.sh "$C/Resources/licenses"
for bin in "$C/MacOS/"*; do
  otool -l "$bin" | grep -q "@executable_path/../Frameworks" || \
    install_name_tool -add_rpath @executable_path/../Frameworks "$bin" 2>/dev/null || true
done

echo "==> Checks"
fail=0
for f in "$C/MacOS/"* "$C/Frameworks/"*; do
  file "$f" | grep -q Mach-O || continue
  archs="$(lipo -archs "$f")"
  for A in $ARCHS; do [[ " $archs " == *" $A "* ]] || { echo "$f lacks $A ($archs)"; fail=1; }; done
  while read -r dep; do
    case "$dep" in
      /usr/lib/*|/System/*) ;;
      @rpath/*) [[ -f "$C/Frameworks/${dep#@rpath/}" ]] || { echo "missing $dep (from $f)"; fail=1; } ;;
      *) echo "non-portable dependency $dep (from $f)"; fail=1 ;;
    esac
  done < <(otool -L "$f" | grep -v ':$' | awk '{print $1}' | grep -v "@rpath/$(basename "$f")\$" | sort -u || true)
  while read -r minos; do
    if [[ "$(printf '%s\n%s\n' "$minos" "$T" | sort -V | tail -1)" != "$T" ]]; then
      echo "$f requires macOS $minos (> $T)"; fail=1
    fi
  done < <(otool -l "$f" | awk '/LC_BUILD_VERSION/{f=1} f&&/minos/{print $2; f=0}' | sort -u)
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
for A in $ARCHS; do
  if [[ "$A" == x86_64 && "$(uname -m)" == arm64 ]] && ! arch -x86_64 /usr/bin/true 2>/dev/null; then
    echo "  [$A] skipped: Rosetta is not installed"; continue
  fi
  tmp="$(mktemp -d)"; cp core/tests/data/sample.heic "$tmp/"
  arch "-$A" "$C/MacOS/dlumina" version
  DLUMINA_CONFIG_DIR="$tmp/cfg" arch "-$A" "$C/MacOS/dlumina" convert --out "$tmp/out" "$tmp/sample.heic" >/dev/null
  [[ -f "$tmp/out/sample.jpg" ]] || { echo "smoke test failed ($A)"; exit 1; }
  arch "-$A" "$C/MacOS/ffmpeg" -hide_banner -version | head -1
  rm -rf "$tmp"
done

if [[ ${#NOTARY[@]} -gt 0 ]]; then
  echo "==> Notarize app"
  ditto -c -k --keepParent "$APP" "$OUTD/app.zip"
  xcrun notarytool submit "$OUTD/app.zip" ${NOTARY[@]+"${NOTARY[@]}"} --wait
  xcrun stapler staple "$APP"
fi

echo "==> DMG"
LABEL=universal; [[ $# -eq 1 ]] && LABEL="$FIRST"
mkdir -p "$DIST"
STAGE="$OUTD/dmg"; rm -rf "$STAGE"; mkdir -p "$STAGE"
cp -R "$APP" "$STAGE/"
ln -s /Applications "$STAGE/Applications"
DMG="$DIST/DietLumina-$VERSION-macos-$LABEL.dmg"
rm -f "$DMG"
# hdiutil fails now and then with "Resource busy" (Spotlight, other mounts): retry.
for try in 1 2 3 4 5; do
  hdiutil create -volname "Diet Lumina" -srcfolder "$STAGE" -ov -format UDZO "$DMG" >/dev/null && break
  [[ $try == 5 ]] && { echo "hdiutil create failed"; exit 1; }
  echo "hdiutil busy, retry $try"; sleep $((try * 5))
done
[[ "$SIGN_ID" != "-" ]] && codesign --sign "$SIGN_ID" --timestamp "$DMG"
if [[ ${#NOTARY[@]} -gt 0 ]]; then
  xcrun notarytool submit "$DMG" ${NOTARY[@]+"${NOTARY[@]}"} --wait
  xcrun stapler staple "$DMG"
fi
(cd "$DIST" && shasum -a 256 "$(basename "$DMG")" | tee "$(basename "$DMG").sha256")
echo "Done: $DMG"
