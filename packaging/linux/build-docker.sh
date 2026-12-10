#!/usr/bin/env bash
# Builds the Linux packages inside Docker, from any machine with Docker (macOS or Linux).
#
#   packaging/linux/build-docker.sh              -> amd64 and arm64
#   packaging/linux/build-docker.sh amd64        -> one architecture
#
# Output in dist/: dietlumina-<ver>-linux-<arch>.tar.gz (portable folder with install.sh)
# and dietlumina_<ver>_<arch>.deb. A non-native architecture runs emulated: slower.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
ARCHS=("$@"); [[ ${#ARCHS[@]} -gt 0 ]] || ARCHS=(amd64 arm64)
mkdir -p "$ROOT/dist"
for A in "${ARCHS[@]}"; do
  IMG="dietlumina-build:$A"
  echo "==> [$A] build image"
  docker build --platform "linux/$A" -t "$IMG" -f "$ROOT/packaging/linux/Dockerfile" "$ROOT/packaging/linux"
  echo "==> [$A] build"
  # the compiled libraries stay in a Docker volume between runs (remove: docker volume rm dietlumina-prefix-$A)
  docker run --rm --platform "linux/$A" -v "$ROOT:/src:ro" -v "$ROOT/dist:/out" \
    -v "dietlumina-prefix-$A:/work/third_party/prefix" "$IMG" bash -euo pipefail -c '
    tar -C /src --exclude=./.git --exclude=./third_party/prefix --exclude=./build-release --exclude=./build \
        --exclude=./dist --exclude=./app/frontend/node_modules --exclude=./app/build/bin --exclude=./bench/dataset \
        -cf - . | tar -C /work -xf -
    packaging/linux/package.sh
    cp dist/* /out/'
done
ls -la "$ROOT/dist" | grep -i linux
