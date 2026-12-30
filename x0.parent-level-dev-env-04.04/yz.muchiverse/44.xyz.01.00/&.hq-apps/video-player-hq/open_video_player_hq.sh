#!/bin/sh
# open_video_player_hq.sh - open a video in the house Video Player.
#
#   sh open_video_player_hq.sh <video file>     opens it, paused at the start: press Play or Space
#   sh open_video_player_hq.sh [house_root]     opens an empty player (drop a file on it); the Toys menu passes "run"
#
# One process is launched (the shared renderer on video-player-hq.xhtpm); the template's <module> (ops/+x/video_player_manager.+x) is forked by the renderer and stopped when the window closes.
set -e

HERE="$(cd "$(dirname "$0")" && pwd)"
FILE=""; HOUSE_ROOT=""
case "${1:-}" in
    "" | run) ;;
    *) if [ -f "$1" ]; then FILE="$(readlink -f "$1")"
       elif [ -d "$1/#.desktop" ]; then HOUSE_ROOT="$1"
       else echo "open_video_player_hq.sh: no such video file: $1" >&2; exit 1; fi ;;
esac
if [ -z "$HOUSE_ROOT" ]; then
    _d="$HERE"
    while [ "$_d" != "/" ] && { [ ! -d "$_d/#.desktop" ] || [ ! -d "$_d/&.widgits" ]; }; do _d="$(dirname "$_d")"; done
    HOUSE_ROOT="$_d"
fi
[ -d "$HOUSE_ROOT/#.desktop" ] || { echo "open_video_player_hq.sh: could not resolve the house root" >&2; exit 1; }
HOUSE_ROOT="$(cd "$HOUSE_ROOT" && pwd)"

XHTPM="$HERE/video-player-hq.xhtpm"
MGR="$HERE/ops/+x/video_player_manager.+x"
RENDER_OPS_DIR="$HOUSE_ROOT/_.monads/_.livedesk-taskbar/ops"
BIN="$RENDER_OPS_DIR/+x/khtpm_core_render.+x"

# the renderer build is hash-gated (cheap when unchanged); the player is rebuilt when its source is newer
(cd "$RENDER_OPS_DIR" && sh build_core_render.sh >/dev/null 2>&1) || true
if [ ! -x "$MGR" ] || [ "$HERE/ops/video_player_manager.c" -nt "$MGR" ] || [ "$HERE/ops/video_player_op.c" -nt "$HERE/ops/+x/video_player_op.+x" ]; then
    sh "$HERE/ops/build_video_player.sh" || true
fi
for f in "$BIN" "$MGR" "$XHTPM"; do
    [ -e "$f" ] || { echo "open_video_player_hq.sh: missing $f" >&2; exit 1; }
done

# close an older player window OF THIS HOUSE ONLY (matched by full path, fixed string)
mine() { ps -eo pid=,args= | grep -F -e " $HOUSE_ROOT $XHTPM" | grep -v grep | awk '{print $1}'; }
pids="$(mine)"
if [ -n "$pids" ]; then
    echo "$pids" | xargs -r kill -TERM 2>/dev/null || true
    sleep 1
    pids="$(mine)"; [ -n "$pids" ] && echo "$pids" | xargs -r kill -KILL 2>/dev/null || true
fi

rm -f "$HERE/canvas_view.txt" "$HERE/open.txt"
[ -n "$FILE" ] && printf '%s\n' "$FILE" > "$HERE/open.txt"

LOG_DIR="$HERE/audit"
mkdir -p "$LOG_DIR"
setsid nohup "$BIN" "$HOUSE_ROOT" "$XHTPM" >"$LOG_DIR/video-player-hq.log" 2>&1 < /dev/null &
printf '%s %s 0 0 video-player-hq\n' "$!" "$!" >> "$HOUSE_ROOT/#.desktop/livedesk_proc_list.txt" 2>/dev/null || true
sleep 1

if [ -n "$(mine)" ]; then
    echo "video-player-hq launched (renderer pid $(mine | tr '\n' ' '), log=$LOG_DIR/video-player-hq.log)"
else
    echo "open_video_player_hq.sh: FAILED to launch - check the log:" >&2
    cat "$LOG_DIR/video-player-hq.log" 2>/dev/null >&2
    exit 1
fi
