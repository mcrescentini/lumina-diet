#!/usr/bin/env bash
# Builds the release dependencies from source into third_party/prefix/<os>-<arch>.
#
#   static (permissive): libjpeg-turbo, Little CMS, Highway
#   shared (LGPL, must stay replaceable by the user): libde265, libheif (decoder only)
#
# macOS: built for MACOSX_DEPLOYMENT_TARGET (default 13.0) so the app runs on older
# systems than the build machine. Usage: packaging/deps/build-deps.sh [--clean]
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
source "$ROOT/packaging/deps/versions.env"
source "$ROOT/packaging/deps/common.sh"
PREFIX="${PREFIX:-$ROOT/third_party/prefix/$OS-$ARCH}"
WORK="${WORK:-$ROOT/third_party/prefix/.work-$OS-$ARCH}"
JOBS="${JOBS:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)}"
export MACOSX_DEPLOYMENT_TARGET="${MACOSX_DEPLOYMENT_TARGET:-13.0}"

[[ "${1:-}" == "--clean" ]] && rm -rf "$PREFIX" "$WORK"
mkdir -p "$PREFIX" "$WORK"
export PKG_CONFIG_PATH="$PREFIX/lib/pkgconfig"
export PKG_CONFIG_LIBDIR="$PREFIX/lib/pkgconfig"   # never pick up system copies

# The OS zlib is used (macOS SDK / Linux distro); expose it to pkg-config inside the prefix.
mkdir -p "$PREFIX/lib/pkgconfig"
if [[ ! -f "$PREFIX/lib/pkgconfig/zlib.pc" ]]; then
  printf 'Name: zlib\nDescription: system zlib\nVersion: 1.2.12\nLibs: -lz\nCflags:\n' > "$PREFIX/lib/pkgconfig/zlib.pc"
fi

CMAKE_COMMON=(-G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$PREFIX"
  -DCMAKE_PREFIX_PATH="$PREFIX" -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_POSITION_INDEPENDENT_CODE=ON
  -DCMAKE_OSX_DEPLOYMENT_TARGET="$MACOSX_DEPLOYMENT_TARGET" -DCMAKE_INSTALL_NAME_DIR="@rpath"
  -DCMAKE_INSTALL_RPATH='$ORIGIN'
  -DCMAKE_IGNORE_PREFIX_PATH="/opt/homebrew;/usr/local;/opt/local" -DCMAKE_FIND_USE_PACKAGE_REGISTRY=OFF)
[[ "$OS" == darwin ]] && CMAKE_COMMON+=(-DCMAKE_OSX_ARCHITECTURES="$ARCH")
[[ $CROSS == 1 ]] && CMAKE_COMMON+=(-DCMAKE_SYSTEM_NAME=Darwin -DCMAKE_SYSTEM_PROCESSOR="$ARCH")
ARCHFLAG=""; HOSTOPT=()
[[ "$OS" == darwin ]] && ARCHFLAG="-arch $ARCH -mmacosx-version-min=$MACOSX_DEPLOYMENT_TARGET"
[[ $CROSS == 1 ]] && HOSTOPT=(--host="$ARCH-apple-darwin")


stamp() { [[ -f "$PREFIX/.done-$1" ]]; }
done_() { touch "$PREFIX/.done-$1"; }

if ! stamp jpeg-$JPEGTURBO_VER; then
  fetch "https://github.com/libjpeg-turbo/libjpeg-turbo/releases/download/$JPEGTURBO_VER/libjpeg-turbo-$JPEGTURBO_VER.tar.gz" jpeg libjpeg-turbo-$JPEGTURBO_VER.tar.gz
  cmake -S "$WORK/jpeg" -B "$WORK/jpeg/b" "${CMAKE_COMMON[@]}" -DENABLE_SHARED=OFF -DENABLE_STATIC=ON -DWITH_TURBOJPEG=OFF -DWITH_TOOLS=OFF -DWITH_TESTS=OFF
  cmake --build "$WORK/jpeg/b" -j"$JOBS" && cmake --install "$WORK/jpeg/b" && done_ jpeg-$JPEGTURBO_VER
fi

if ! stamp lcms2-$LCMS2_VER; then
  fetch "https://github.com/mm2/Little-CMS/releases/download/lcms$LCMS2_VER/lcms2-$LCMS2_VER.tar.gz" lcms2 lcms2-$LCMS2_VER.tar.gz
  (cd "$WORK/lcms2" && CFLAGS="-O2 -fPIC $ARCHFLAG" LDFLAGS="$ARCHFLAG" \
    ./configure ${HOSTOPT[@]+"${HOSTOPT[@]}"} --prefix="$PREFIX" --disable-shared --enable-static --without-jpeg --without-tiff >/dev/null && make -j"$JOBS" >/dev/null && make install >/dev/null)
  done_ lcms2-$LCMS2_VER
fi

if ! stamp hwy-$HWY_VER; then
  fetch "https://github.com/google/highway/archive/refs/tags/$HWY_VER.tar.gz" hwy highway-$HWY_VER.tar.gz
  cmake -S "$WORK/hwy" -B "$WORK/hwy/b" "${CMAKE_COMMON[@]}" -DBUILD_SHARED_LIBS=OFF -DHWY_ENABLE_TESTS=OFF -DHWY_ENABLE_EXAMPLES=OFF -DHWY_ENABLE_CONTRIB=OFF -DBUILD_TESTING=OFF
  cmake --build "$WORK/hwy/b" -j"$JOBS" && cmake --install "$WORK/hwy/b" && done_ hwy-$HWY_VER
fi

if ! stamp de265-$DE265_VER; then
  fetch "https://github.com/strukturag/libde265/releases/download/v$DE265_VER/libde265-$DE265_VER.tar.gz" de265 libde265-$DE265_VER.tar.gz
  cmake -S "$WORK/de265" -B "$WORK/de265/b" "${CMAKE_COMMON[@]}" -DBUILD_SHARED_LIBS=ON -DENABLE_SDL=OFF -DENABLE_DECODER=OFF -DENABLE_ENCODER=OFF
  cmake --build "$WORK/de265/b" -j"$JOBS" && cmake --install "$WORK/de265/b" && done_ de265-$DE265_VER
fi

if ! stamp heif-$HEIF_VER; then
  fetch "https://github.com/strukturag/libheif/releases/download/v$HEIF_VER/libheif-$HEIF_VER.tar.gz" heif libheif-$HEIF_VER.tar.gz
  cmake -S "$WORK/heif" -B "$WORK/heif/b" "${CMAKE_COMMON[@]}" -DBUILD_SHARED_LIBS=ON \
    -DWITH_LIBDE265=ON -DWITH_X265=OFF -DWITH_X264=OFF -DCMAKE_DISABLE_FIND_PACKAGE_Brotli=TRUE -DWITH_OpenH264_DECODER=OFF -DWITH_AOM_DECODER=OFF -DWITH_AOM_ENCODER=OFF -DWITH_DAV1D=OFF \
    -DWITH_RAV1E=OFF -DWITH_SvtEnc=OFF -DWITH_KVAZAAR=OFF -DWITH_UVG266=OFF -DWITH_VVDEC=OFF -DWITH_VVENC=OFF \
    -DWITH_FFMPEG_DECODER=OFF -DWITH_JPEG_DECODER=OFF -DWITH_JPEG_ENCODER=OFF -DWITH_OpenJPEG_DECODER=OFF \
    -DWITH_OpenJPEG_ENCODER=OFF -DWITH_OPENJPH_ENCODER=OFF -DWITH_OPENJPH_DECODER=OFF -DWITH_LIBSHARPYUV=OFF \
    -DWITH_EXAMPLES=OFF -DWITH_GDK_PIXBUF=OFF -DWITH_UNCOMPRESSED_CODEC=ON -DENABLE_PLUGIN_LOADING=OFF \
    -DBUILD_TESTING=OFF -DWITH_HEADER_COMPRESSION=OFF -DENABLE_MULTITHREADING_SUPPORT=ON
  cmake --build "$WORK/heif/b" -j"$JOBS" && cmake --install "$WORK/heif/b" && done_ heif-$HEIF_VER
fi

# License guard: shared libraries may depend only on the OS and on each other.
check_deps() {
  local bad=0 f
  for f in "$PREFIX"/lib/*.dylib "$PREFIX"/lib/*.so*; do
    [[ -e "$f" && ! -L "$f" ]] || continue
    if [[ "$OS" == darwin ]]; then
      deps=$(otool -L "$f" | tail -n +2 | awk '{print $1}' | grep -vE '^(@rpath/|/usr/lib/|/System/)' || true)
    else
      deps=$(ldd "$f" 2>/dev/null | awk '/=>/ {print $3}' | grep -vE "^($PREFIX|/lib|/usr/lib|/lib64)" || true)
    fi
    if [[ -n "$deps" ]]; then echo "ERROR: $f links unexpected libraries:"; echo "$deps"; bad=1; fi
  done
  return $bad
}
check_deps

echo "Dependencies installed in $PREFIX"
echo "Use: PKG_CONFIG_PATH=$PREFIX/lib/pkgconfig PKG_CONFIG_LIBDIR=$PREFIX/lib/pkgconfig"
