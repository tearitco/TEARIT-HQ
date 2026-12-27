#!/bin/sh
# button.sh - launch Auto Battle (autobattle.xhtpm): one x11-hq window with the composited strip.
# The ab_manager <module> inside the xhtpm is forked by the renderer, so closing the window stops it too.
#   button.sh [run|<house_root>]
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
HOUSE_ROOT="${1:-}"
[ -n "$HOUSE_ROOT" ] && [ -d "$HOUSE_ROOT" ] || HOUSE_ROOT="$HERE/../.."
HOUSE_ROOT="$(cd "$HOUSE_ROOT" && pwd)"
XHTPM="$HERE/autobattle.xhtpm"
RENDER_OPS="$HOUSE_ROOT/_.monads/_.livedesk-taskbar/ops"
BIN="$RENDER_OPS/+x/khtpm_core_render.+x"
[ -x "$BIN" ] || (cd "$RENDER_OPS" && sh build_core_render.sh) || true
[ -x "$BIN" ] || { echo "autobattle: missing $BIN" >&2; exit 1; }
for f in ab_op ab_manager retro_pixel_op; do
  [ -x "$HERE/ops/+x/$f.+x" ] || { mkdir -p "$HERE/ops/+x"; cc -std=c11 -O2 -o "$HERE/ops/+x/$f.+x" "$HERE/ops/$f.c" -lm; }
done
mkdir -p "$HERE/state"
for p in $(pgrep -f "khtpm_core_render\.\+x .*autobattle\.xhtpm" 2>/dev/null || true); do kill "$p" 2>/dev/null || true; done
sleep 0.3
setsid nohup "$BIN" "$HOUSE_ROOT" "$XHTPM" >/dev/null 2>&1 &
