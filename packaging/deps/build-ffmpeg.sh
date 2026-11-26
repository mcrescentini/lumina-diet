#!/usr/bin/env bash
# Builds an LGPL-only ffmpeg/ffprobe (separate programs, bundled next to the app) with
# libvmaf for the quality search and only OS/GPU encoders. No GPL, no nonfree parts.
#
#   packaging/deps/build-ffmpeg.sh            -> third_party/prefix/<os>-<arch>/ffmpeg/{ffmpeg,ffprobe}
#   FFMPEG_DIR=<that folder> packaging/<os>/package.sh
#
# Needs: meson + ninja (libvmaf), nasm on x86_64.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
source "$ROOT/packaging/deps/versions.env"
OS="$(uname -s | tr '[:upper:]' '[:lower:]')"
ARCH="$(uname -m)"
PREFIX="${PREFIX:-$ROOT/third_party/prefix/$OS-$ARCH}"
WORK="${WORK:-$ROOT/third_party/prefix/.work-$OS-$ARCH}"
OUT="$PREFIX/ffmpeg"
JOBS="${JOBS:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)}"
export MACOSX_DEPLOYMENT_TARGET="${MACOSX_DEPLOYMENT_TARGET:-12.0}"
mkdir -p "$WORK" "$OUT"
export PKG_CONFIG_PATH="$PREFIX/lib/pkgconfig" PKG_CONFIG_LIBDIR="$PREFIX/lib/pkgconfig"

fetch() {
  [[ -f "$WORK/$2" ]] || curl -fsSL --retry 3 -o "$WORK/$2" "$1"
  local d="$WORK/${2%%.tar*}"; rm -rf "$d"; mkdir -p "$d"; tar -xf "$WORK/$2" -C "$d" --strip-components 1
}

# libvmaf (static, BSD-2-Clause-Patent), models built in.
if [[ ! -f "$PREFIX/.done-vmaf-$VMAF_VER" ]]; then
  fetch "https://github.com/Netflix/vmaf/archive/refs/tags/v$VMAF_VER.tar.gz" vmaf.tar.gz
  meson setup "$WORK/vmaf/b" "$WORK/vmaf/libvmaf" --prefix="$PREFIX" --libdir=lib --buildtype=release \
    --default-library=static -Denable_tests=false -Denable_docs=false -Dbuilt_in_models=true \
    -Denable_float=true ${MACOSX_DEPLOYMENT_TARGET:+-Dc_args=-mmacosx-version-min=$MACOSX_DEPLOYMENT_TARGET -Dcpp_args=-mmacosx-version-min=$MACOSX_DEPLOYMENT_TARGET}
  ninja -C "$WORK/vmaf/b" -j"$JOBS" && ninja -C "$WORK/vmaf/b" install
  touch "$PREFIX/.done-vmaf-$VMAF_VER"
fi

fetch "https://ffmpeg.org/releases/ffmpeg-$FFMPEG_VER.tar.xz" ffmpeg.tar.xz
HW=()
case "$OS" in
  darwin) HW=(--enable-videotoolbox --enable-audiotoolbox) ;;
  linux)  HW=(--enable-vaapi --enable-nvenc --enable-ffnvcodec) ;;
  mingw*|msys*) HW=(--enable-mediafoundation --enable-amf --enable-nvenc --enable-ffnvcodec --enable-libvpl) ;;
esac
EXTRA_C=""; EXTRA_LD=""
[[ "$OS" == darwin ]] && { EXTRA_C="-mmacosx-version-min=$MACOSX_DEPLOYMENT_TARGET"; EXTRA_LD="$EXTRA_C"; }
cd "$WORK/ffmpeg"
./configure --prefix="$OUT/install" --disable-gpl --disable-nonfree --disable-version3 \
  --disable-shared --enable-static --disable-doc --disable-debug --disable-ffplay \
  --disable-autodetect --enable-pthreads --enable-zlib --enable-libvmaf "${HW[@]}" \
  --pkg-config-flags=--static --extra-cflags="$EXTRA_C" --extra-ldflags="$EXTRA_LD" \
  --extra-libs="-lc++" >/dev/null
make -j"$JOBS" >/dev/null
cp ffmpeg ffprobe "$OUT/"
"$OUT/ffmpeg" -hide_banner -L 2>/dev/null | grep -qi "Lesser General Public License" || { echo "ffmpeg is not LGPL!"; exit 1; }
"$OUT/ffmpeg" -hide_banner -buildconf | grep -E "disable-gpl|enable-libvmaf"
echo "ffmpeg (LGPL) in $OUT"
