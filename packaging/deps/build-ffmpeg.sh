#!/usr/bin/env bash
# Builds an LGPL-only ffmpeg/ffprobe (separate programs, bundled next to the app) with
# libvmaf for the quality search and only OS/GPU encoders. No GPL, no nonfree parts.
#
#   packaging/deps/build-ffmpeg.sh            -> third_party/prefix/<os>-<arch>/ffmpeg/{ffmpeg,ffprobe}
#   ARCH=x86_64 packaging/deps/build-ffmpeg.sh   (macOS on Apple silicon: Intel build)
#
# Sources come from packaging/deps/sources (see common.sh). Needs: meson + ninja (libvmaf),
# nasm for x86_64.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
source "$ROOT/packaging/deps/versions.env"
source "$ROOT/packaging/deps/common.sh"
PREFIX="${PREFIX:-$ROOT/third_party/prefix/$OS-$ARCH}"
WORK="${WORK:-$ROOT/third_party/prefix/.work-$OS-$ARCH}"
OUT="$PREFIX/ffmpeg"
EXE=""; [[ "$OS" == mingw* || "$OS" == msys* ]] && EXE=.exe
JOBS="${JOBS:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)}"
export MACOSX_DEPLOYMENT_TARGET="${MACOSX_DEPLOYMENT_TARGET:-13.0}"
mkdir -p "$WORK" "$OUT"
export PKG_CONFIG_PATH="$PREFIX/lib/pkgconfig"
# macOS: only the prefix. Linux: the prefix first, then the system for libva (VA-API).
[[ "$OS" == darwin ]] && export PKG_CONFIG_LIBDIR="$PREFIX/lib/pkgconfig"

MESON_X=(); FF_X=(); ARCHFLAG=""
if [[ "$OS" == darwin ]]; then
  ARCHFLAG="-arch $ARCH -mmacosx-version-min=$MACOSX_DEPLOYMENT_TARGET"
  if [[ $CROSS == 1 ]]; then
    cat > "$WORK/meson-cross-$ARCH.ini" <<INI
[binaries]
c = ['clang', '-arch', '$ARCH']
cpp = ['clang++', '-arch', '$ARCH']
ar = 'ar'
strip = 'strip'
pkg-config = 'pkg-config'
[host_machine]
system = 'darwin'
cpu_family = '$ARCH'
cpu = '$ARCH'
endian = 'little'
INI
    MESON_X=(--cross-file "$WORK/meson-cross-$ARCH.ini")
    FF_X=(--enable-cross-compile --target-os=darwin --arch="$ARCH" --cc="clang -arch $ARCH" --cxx="clang++ -arch $ARCH")
  fi
fi

# libvmaf (static, BSD-2-Clause-Patent), models built in.
if [[ ! -f "$PREFIX/.done-vmaf-$VMAF_VER" ]]; then
  fetch "https://github.com/Netflix/vmaf/archive/refs/tags/v$VMAF_VER.tar.gz" vmaf vmaf-$VMAF_VER.tar.gz
  meson setup "$WORK/vmaf/b" "$WORK/vmaf/libvmaf" ${MESON_X[@]+"${MESON_X[@]}"} --prefix="$PREFIX" --libdir=lib --buildtype=release \
    --default-library=static -Denable_tests=false -Denable_docs=false -Dbuilt_in_models=true \
    -Denable_float=true ${ARCHFLAG:+-Dc_args="$ARCHFLAG" -Dcpp_args="$ARCHFLAG" -Dc_link_args="$ARCHFLAG" -Dcpp_link_args="$ARCHFLAG"}
  ninja -C "$WORK/vmaf/b" -j"$JOBS" && ninja -C "$WORK/vmaf/b" install
  touch "$PREFIX/.done-vmaf-$VMAF_VER"
fi

if [[ -f "$PREFIX/.done-ffmpeg-$FFMPEG_VER" && -x "$OUT/ffmpeg$EXE" && -x "$OUT/ffprobe$EXE" && "${1:-}" != "--force" ]]; then
  echo "ffmpeg $FFMPEG_VER ($ARCH) already built in $OUT"; exit 0
fi
# NVIDIA codec headers (MIT, headers only: NVENC is loaded from the driver at run time).
if [[ "$OS" != darwin && ! -f "$PREFIX/.done-nvcodec-$NVCODEC_VER" ]]; then
  fetch "https://github.com/FFmpeg/nv-codec-headers/archive/refs/tags/n$NVCODEC_VER.tar.gz" nvcodec nv-codec-headers-$NVCODEC_VER.tar.gz
  make -C "$WORK/nvcodec" PREFIX="$PREFIX" install >/dev/null
  touch "$PREFIX/.done-nvcodec-$NVCODEC_VER"
fi

fetch "https://ffmpeg.org/releases/ffmpeg-$FFMPEG_VER.tar.xz" ffmpeg ffmpeg-$FFMPEG_VER.tar.xz
HW=(); CXXLIB=-lstdc++; EXTRA_LD=""; THREADS=--enable-pthreads
case "$OS" in
  darwin) HW=(--enable-videotoolbox --enable-audiotoolbox); CXXLIB=-lc++; EXTRA_LD="$ARCHFLAG" ;;
  # VA-API (Intel/AMD) links the system libva, which comes with the GPU drivers it talks
  # to; NVENC is loaded at run time from the NVIDIA driver.
  linux)  HW=(--enable-vaapi --enable-nvenc --enable-ffnvcodec) ;;
  # Windows: Media Foundation (loaded at run time), NVENC and AMF (headers only, the
  # driver is loaded at run time), Quick Sync through the libvpl dispatcher (MIT) when its
  # static library is installed. Linked statically: ffmpeg.exe needs only system DLLs.
  mingw*|msys*)
    HW=(--enable-mediafoundation --enable-nvenc --enable-ffnvcodec)
    [[ -f "$MINGW_PREFIX/include/AMF/core/Factory.h" ]] && HW+=(--enable-amf)
    [[ -f "$MINGW_PREFIX/lib/libvpl.a" ]] && HW+=(--enable-libvpl)
    # Windows threads for FFmpeg itself (its pthreads check fails with MinGW); libvmaf still
    # uses winpthreads, linked statically.
    EXTRA_LD="-static"; THREADS=--enable-w32threads; CXXLIB="-lstdc++ -lpthread" ;;
esac
cd "$WORK/ffmpeg"
./configure ${FF_X[@]+"${FF_X[@]}"} --prefix="$OUT/install" --disable-gpl --disable-nonfree --disable-version3 \
  --disable-shared --enable-static --disable-doc --disable-debug --disable-ffplay \
  --disable-autodetect $THREADS --enable-zlib --enable-libvmaf ${HW[@]+"${HW[@]}"} \
  --pkg-config-flags=--static --extra-cflags="$ARCHFLAG" --extra-ldflags="$EXTRA_LD" \
  --extra-libs="$CXXLIB -lm" >/dev/null || { echo "ffmpeg configure failed:"; tail -40 ffbuild/config.log; exit 1; }
make -j"$JOBS" >/dev/null
cp "ffmpeg$EXE" "ffprobe$EXE" "$OUT/"
touch "$PREFIX/.done-ffmpeg-$FFMPEG_VER"
if [[ $CROSS == 0 || "$ARCH" == x86_64 ]]; then   # x86_64 runs under Rosetta
  "$OUT/ffmpeg$EXE" -hide_banner -L 2>/dev/null | grep -qi "Lesser General Public License" || { echo "ffmpeg is not LGPL!"; exit 1; }
  "$OUT/ffmpeg$EXE" -hide_banner -buildconf | grep -E "disable-gpl|enable-libvmaf"
fi
echo "ffmpeg (LGPL, $ARCH) in $OUT"
