#!/bin/sh
# button.sh - open cli-hq (the house's own terminal window) as its own detached X11 window, or stop it.
# Usage: sh button.sh run | quit [id]       Menu: 1.hq > cli-hq (the old `cli` cell, open_cli.sh, stays as it is).
# 2026-12-23 (owner: "it should open a new term with a new uuid"): EVERY run opens a NEW window. Each window is an INSTANCE: its own package folder
#   instances/<id>/ (id = the first 8 characters of a fresh uuid) holding a copy of the xhtpm and css, a copy of the two programs (ops/+x/cli_hq_manager.+x, pty_op: the
#   manager finds pty_op in its package and the tab buttons call the package's manager) and its own state/ (ui, screen, keys, cmd, renderer.pid, launch.log). Copy-based
#   isolation, the same pattern as the board-viewer sessions; nothing is shared between two terminals except the programs' source.
# `quit` stops EVERY live instance (and the pre-instance window of the first version, state/renderer.pid); `quit <id>` stops one.
# RUNTIME FILE CAP (RUNTIME-FILE-GROWTH-STANDARD row cli-hq): each run first prunes the instance folders whose renderer is gone (and older than 1 minute, so a window being
#   started by a click a moment ago is never touched), so the folder holds only live windows.
# STALE GUARD (2026-12-23): the two programs are rebuilt when any of their sources is newer (or they are missing); a stale binary must not hide a fix.
# house_root is derived two levels up from this file (house/&.hq-apps/cli-hq/), like the other toy launchers.
# The renderer pid is kept in <instance>/state/renderer.pid and verified through /proc/<pid>/cmdline (no pgrep -f, no pkill -f).
# Process registry (AGENTS.md): the renderer is registered here BEFORE it does any work. Owner = the WINDOW ITSELF (2026-12-28): with owner = the launching shell, which
# exits at once, the reaper ended every new window after about a minute ("cli-hq does not open"). The window lives until it is closed or quit; the
# manager is registered by the renderer's <module> launcher and each pty_op by the manager (proc_reg_op, role child).
set -e
ACTION="${1:-run}"
HERE="$(cd "$(dirname "$0")" && pwd)"
HOUSE_ROOT="$(cd "$HERE/../.." && pwd)"
BIN="$HOUSE_ROOT/_.monads/_.livedesk-taskbar/ops/+x/khtpm_core_render.+x"
MGR="$HERE/ops/+x/cli_hq_manager.+x"
PTY="$HERE/ops/+x/pty_op"
REG="$HOUSE_ROOT/&.widgits/_shared-lib/ops/+x/proc_reg_op.+x"
INSTROOT="$HERE/instances"
mkdir -p "$HERE/state"

pid_of() { # pid of the renderer recorded in $1 (a pid file), only if /proc says it still runs a cli-hq xhtpm
    [ -f "$1" ] || return 1
    p="$(cat "$1" 2>/dev/null)"
    [ -n "$p" ] && [ -r "/proc/$p/cmdline" ] && tr '\0' ' ' < "/proc/$p/cmdline" | grep -q "cli-hq.xhtpm" && echo "$p"
}
stop_pid() { # SIGTERM, wait up to 5 s, then SIGKILL; the renderer ends its <module> manager, which hangs up every pty_op and its shell
    p="$1"
    [ -n "$p" ] || return 0
    kill -TERM "$p" 2>/dev/null || true
    i=0; while kill -0 "$p" 2>/dev/null && [ "$i" -lt 25 ]; do sleep 0.2; i=$((i+1)); done
    kill -0 "$p" 2>/dev/null && kill -KILL "$p" 2>/dev/null || true
}
stop_instance() { # $1 = instance folder
    p="$(pid_of "$1/state/renderer.pid" || true)"
    stop_pid "$p"
    rm -f "$1/state/renderer.pid"
}
prune_dead() { # the folders of closed windows: no live renderer and older than 1 minute
    [ -d "$INSTROOT" ] || return 0
    for d in "$INSTROOT"/*; do
        [ -d "$d" ] || continue
        case "$d" in "$INSTROOT"/*) ;; *) continue ;; esac
        [ -z "$(pid_of "$d/state/renderer.pid" || true)" ] || continue
        [ -n "$(find "$d" -maxdepth 0 -mmin +1 2>/dev/null)" ] || continue
        rm -rf "$d"
    done
}

case "$ACTION" in
quit)
    WANT="${2:-}"
    if [ -n "$WANT" ]; then
        case "$WANT" in *[!0-9a-f]*|"") echo "cli-hq: bad id '$WANT'" >&2; exit 2 ;; esac
        [ -d "$INSTROOT/$WANT" ] || { echo "cli-hq: no instance $WANT" >&2; exit 1; }
        stop_instance "$INSTROOT/$WANT"; echo "cli-hq $WANT stopped"; exit 0
    fi
    N=0
    for d in "$INSTROOT"/*; do [ -d "$d" ] || continue; [ -n "$(pid_of "$d/state/renderer.pid" || true)" ] && N=$((N+1)); stop_instance "$d"; done
    p="$(pid_of "$HERE/state/renderer.pid" || true)"; [ -n "$p" ] && { stop_pid "$p"; rm -f "$HERE/state/renderer.pid"; N=$((N+1)); }
    echo "cli-hq stopped ($N window(s))"; exit 0 ;;
run) ;;
*) echo "usage: sh button.sh run | quit [id]" >&2; exit 2 ;;
esac

if [ ! -x "$BIN" ]; then (cd "$HOUSE_ROOT/_.monads/_.livedesk-taskbar/ops" && sh build_core_render.sh) || true; fi
[ -x "$BIN" ] || { echo "cli-hq button.sh: missing renderer $BIN" >&2; exit 1; }
STALE=0
for s in cli_hq_manager.c vt_core.c cli_font57.inc pty_op.c; do [ "$HERE/ops/$s" -nt "$MGR" ] && STALE=1; done
[ "$HERE/ops/pty_op.c" -nt "$PTY" ] && STALE=1
if [ ! -x "$MGR" ] || [ ! -x "$PTY" ] || [ "$STALE" = 1 ]; then
    mkdir -p "$HERE/ops/+x"
    (cd "$HERE/ops" && gcc -std=gnu11 -Wall -Wextra -O2 -o +x/pty_op pty_op.c -lutil && gcc -std=gnu11 -Wall -Wextra -O2 -o +x/cli_hq_manager.+x cli_hq_manager.c) || true
fi
[ -x "$MGR" ] && [ -x "$PTY" ] || { echo "cli-hq button.sh: build failed (ops/+x)" >&2; exit 1; }

prune_dead
ID="$(cut -c1-8 /proc/sys/kernel/random/uuid 2>/dev/null || true)"
[ -n "$ID" ] || ID="$(date +%s)"
INST="$INSTROOT/$ID"
mkdir -p "$INST/state" "$INST/ops/+x"
cp "$HERE/cli-hq.xhtpm" "$HERE/cli-hq.css" "$INST/"
cp "$MGR" "$INST/ops/+x/cli_hq_manager.+x"
cp "$PTY" "$INST/ops/+x/pty_op"
LOG="$INST/state/launch.log"
# cascade: every live window shifts the next one, or two terminals open exactly on top of each other and look like one (2026-12-28)
N=0; for d in "$INSTROOT"/*; do [ -n "$(pid_of "$d/state/renderer.pid" || true)" ] && N=$((N+1)); done
POS=$((90 + 36 * (N % 8)))
# argument 3 = the instance folder: the renderer places the window from <folder>/window_pos.txt (the plus-phone hook; a resizable window ignores x y arguments)
echo "$((POS + 70)) $POS" > "$INST/window_pos.txt"   # x starts past 140 px: the desktop pushes anything left of it to 140, which hid the x step
setsid nohup nice -n 10 "$BIN" "$HOUSE_ROOT" "$INST/cli-hq.xhtpm" "$INST" > "$LOG" 2>&1 < /dev/null &
RP=$!
echo "$RP" > "$INST/state/renderer.pid"
[ -x "$REG" ] && "$REG" "$HOUSE_ROOT" register "$RP" owner "$RP" window cli-hq cli-hq-renderer >/dev/null 2>&1 || true
sleep 1
if [ -n "$(pid_of "$INST/state/renderer.pid" || true)" ]; then echo "cli-hq $ID launched (renderer pid $RP, folder instances/$ID, log $LOG)"; else echo "cli-hq button.sh: FAILED to launch, see $LOG" >&2; cat "$LOG" >&2; exit 1; fi
