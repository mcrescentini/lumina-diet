#!/usr/bin/env bash
# Confronta Diet Lumina con uno strumento di riferimento sugli stessi originali.
#
#   bench/compare.sh <originali> <output_riferimento> [livello 0|1|2]
#
# 1. Metti gli originali (JPEG) in una cartella.
# 2. Passali nello strumento di riferimento (qualità massima, export in cartella,
#    nessun resize) e salva i risultati in un'altra cartella con gli stessi nomi.
# 3. Lancia questo script: ottimizza gli originali con Diet Lumina e stampa, per
#    ogni file, dimensioni e punteggio SSIMULACRA2 (vs originale) di entrambi.
set -euo pipefail
ORIG=${1:?cartella originali}
REF=${2:?cartella output riferimento}
LEVEL=${3:-1}
ROOT=$(cd "$(dirname "$0")/.." && pwd)
BENCH="$ROOT/build/core/dlumina-bench"
OUT=$(mktemp -d)
"$BENCH" optimize --level "$LEVEL" --out "$OUT" "$ORIG" > /dev/null

printf "%-32s %12s %12s %8s %12s %8s\n" file orig_bytes ref_bytes ref_s2 dl_bytes dl_s2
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
  printf "Risparmio riferimento: %.1f%%\nRisparmio Diet Lumina: %.1f%%\n", 100*(1-r/o), 100*(1-d/o)}'
rm -rf "$OUT"
