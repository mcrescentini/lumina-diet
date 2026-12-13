#!/usr/bin/env bash
# Compares Diet Lumina with the output of any other JPEG optimizer on the same originals.
#
#   bench/compare.sh <originals> <other_output> [level 0|1|2]
#
# 1. Put the original JPEGs in a folder.
# 2. Optimize them with the other tool (no resizing) and save the results in another
#    folder with the same file names.
# 3. Run this script: it optimizes the originals with Diet Lumina and prints, for each
#    file, size and SSIMULACRA 2 score (vs the original) of both outputs.
set -euo pipefail
ORIG=${1:?originals folder}
REF=${2:?other tool output folder}
LEVEL=${3:-1}
ROOT=$(cd "$(dirname "$0")/.." && pwd)
BENCH="$ROOT/build/core/dlumina-bench"
OUT=$(mktemp -d)
"$BENCH" optimize --level "$LEVEL" --out "$OUT" "$ORIG" > /dev/null

printf "%-32s %12s %12s %8s %12s %8s\n" file orig_bytes other_bytes other_s2 dl_bytes dl_s2
tot_o=0; tot_r=0; tot_d=0
for f in "$ORIG"/*.jpg "$ORIG"/*.jpeg "$ORIG"/*.JPG; do
  [ -e "$f" ] || continue
  b=$(basename "$f")
  o=$(stat -f%z "$f" 2>/dev/null || stat -c%s "$f")
  r="$REF/$b"; d="$OUT/${b%.*}.jpg"
  rb=$o; rs="-"; db=$o; ds="-"
  if [ -e "$r" ]; then rb=$(stat -f%z "$r" 2>/dev/null || stat -c%s "$r"); rs=$("$BENCH" compare "$f" "$r" || echo "-"); fi
  if [ -e "$d" ]; then db=$(stat -f%z "$d" 2>/dev/null || stat -c%s "$d"); ds=$("$BENCH" compare "$f" "$d" || echo "-"); fi
  printf "%-32s %12d %12d %8s %12d %8s\n" "$b" "$o" "$rb" "$rs" "$db" "$ds"
  tot_o=$((tot_o+o)); tot_r=$((tot_r+rb)); tot_d=$((tot_d+db))
done
echo
awk -v o=$tot_o -v r=$tot_r -v d=$tot_d 'BEGIN{
  printf "Other tool saving:  %.1f%%\nDiet Lumina saving: %.1f%%\n", 100*(1-r/o), 100*(1-d/o)}'
rm -rf "$OUT"
