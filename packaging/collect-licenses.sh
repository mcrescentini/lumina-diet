#!/usr/bin/env bash
# Copies the full license texts of bundled third-party components into $1.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="$1"; mkdir -p "$OUT"
W="$(ls -d "$ROOT"/third_party/prefix/.work-* 2>/dev/null | head -1 || true)"
cp_first() { # name candidates...
  local name="$1"; shift
  for c in "$@"; do [[ -f "$c" ]] && { cp "$c" "$OUT/$name"; return; }; done
  echo "warning: license for $name not found" >&2
}
cp_first jpegli-LICENSE.txt "$ROOT/third_party/jpegli/LICENSE"
cp_first jpegli-PATENTS.txt "$ROOT/third_party/jpegli/PATENTS"
if [[ -n "$W" ]]; then
  cp_first libjpeg-turbo-LICENSE.md "$W/jpeg/LICENSE.md"
  cp_first lcms2-COPYING.txt "$W/lcms2/LICENSE" "$W/lcms2/COPYING"
  cp_first highway-LICENSE.txt "$W/hwy/LICENSE"
  cp_first libde265-COPYING.txt "$W/de265/COPYING"
  cp_first libheif-COPYING.txt "$W/heif/COPYING"
  cp_first ffmpeg-COPYING.LGPLv2.1.txt "$W/ffmpeg/COPYING.LGPLv2.1"
  cp_first libvmaf-LICENSE.txt "$W/vmaf/LICENSE"
fi
GOMOD="$(go env GOMODCACHE)"
# Every Go module linked into the app, the CLI or the agent (any OS).
for m in go.etcd.io/bbolt github.com/fsnotify/fsnotify gopkg.in/natefinch/lumberjack.v2 github.com/wailsapp/wails/v2 \
  golang.org/x/sys github.com/wailsapp/go-webview2 github.com/leaanthony/go-ansi-parser github.com/leaanthony/slicer \
  github.com/leaanthony/u github.com/pkg/errors github.com/rivo/uniseg; do
  d="$(cd "$ROOT" && go list -m -f '{{.Dir}}' "$m" 2>/dev/null || true)"
  name="$(echo "$m" | tr '/' '_')"
  for f in LICENSE LICENSE.txt LICENSE.md; do
    [[ -n "$d" && -f "$d/$f" ]] && { cp "$d/$f" "$OUT/$name-LICENSE.txt"; break; }
  done
  [[ -f "$OUT/$name-LICENSE.txt" ]] || echo "warning: license for $m not found" >&2
done
d="$(cd "$ROOT" && go list -m -f '{{.Dir}}' github.com/wailsapp/go-webview2 2>/dev/null || true)"
[[ -n "$d" && -f "$d/webviewloader/LICENSE" ]] && cp "$d/webviewloader/LICENSE" "$OUT/github.com_wailsapp_go-webview2_webviewloader-LICENSE.txt"
cp_first go-LICENSE.txt "$(go env GOROOT)/LICENSE" "$(cd "$ROOT" && go list -m -f "{{.Dir}}" golang.org/x/sys)/LICENSE"
cp_first svelte-LICENSE.md "$ROOT/app/frontend/node_modules/svelte/LICENSE.md"
echo "licenses collected in $OUT"
