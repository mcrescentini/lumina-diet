# Shared by build-deps.sh and build-ffmpeg.sh. The pinned source archives live in
# packaging/deps/sources (Git LFS) with their SHA-256 in SHA256SUMS, so a clone of the
# repository builds without downloading anything from the projects' sites. If an archive
# is missing it is downloaded from its URL and must still match SHA256SUMS.
SOURCES="$ROOT/packaging/deps/sources"
OS="$(uname -s | tr '[:upper:]' '[:lower:]')"
HOST_ARCH="$(uname -m)"
ARCH="${ARCH:-$HOST_ARCH}"          # macOS: ARCH=x86_64 on Apple silicon cross-compiles
CROSS=0; [[ "$ARCH" != "$HOST_ARCH" ]] && CROSS=1
if [[ $CROSS == 1 && "$OS" != darwin ]]; then
  echo "cross-compiling is supported only on macOS; on Linux build inside a container of the target architecture" >&2
  exit 1
fi

sha256_of() { if command -v sha256sum >/dev/null; then sha256sum "$1"; else shasum -a 256 "$1"; fi | awk '{print $1}'; }

fetch() { # url dir-name archive-name -> $WORK/<dir-name>
  local src="$SOURCES/$3" want got d="$WORK/$2"
  want="$(awk -v f="$3" '$2 == f {print $1}' "$SOURCES/SHA256SUMS")"
  [[ -n "$want" ]] || { echo "ERROR: $3 is not listed in $SOURCES/SHA256SUMS" >&2; exit 1; }
  if [[ ! -f "$src" ]]; then
    echo "$3 not in the repository: downloading $1" >&2
    curl -fsSL --retry 3 -o "$src.part" "$1" && mv "$src.part" "$src"
  fi
  got="$(sha256_of "$src")"
  [[ "$got" == "$want" ]] || { echo "ERROR: $3 checksum $got, expected $want" >&2; exit 1; }
  rm -rf "$d"; mkdir -p "$d"; tar -xf "$src" -C "$d" --strip-components 1
}
