#!/bin/sh
# button.sh - open cli-hq (the house's own terminal window) as its own detached X11 window, or stop it.
# Usage: sh button.sh run | quit       Menu: 1.hq > cli-hq (the old `cli` cell, open_cli.sh, stays as it is).
# house_root is derived two levels up from this file (house/&.hq-apps/cli-hq/), like the other toy launchers.
# One instance per run: the renderer pid is kept in state/renderer.pid and verified through /proc/<pid>/cmdline (no pgrep -f, no pkill -f);
# a live one is stopped first (SIGTERM; the renderer ends its <module> manager, which hangs up every pty_op and its shell).
# Process registry (AGENTS.md): the renderer is registered here BEFORE it does any work (owner = this launcher's parent shell, lifetime keep-with-window via the
# renderer's own exit); the manager is registered by the renderer's <module> launcher and each pty_op by the manager (proc_reg_op, role child).
set -e
ACTION="${1:-run}"
HERE="$(cd "$(dirname "$0")" && pwd)"
HOUSE_ROOT="$(cd "$HERE/../.." && pwd)"
BIN="$HOUSE_ROOT/_.monads/_.livedesk-taskbar/ops/+x/khtpm_core_render.+x"
XHTPM="$HERE/cli-hq.xhtpm"
MGR="$HERE/ops/+x/cli_hq_manager.+x"
PTY="$HERE/ops/+x/pty_op"
REG="$HOUSE_ROOT/&.widgits/_shared-lib/ops/+x/proc_reg_op.+x"
PIDF="$HERE/state/renderer.pid"
mkdir -p "$HERE/state"

alive() { # pid of OUR renderer from the pid file, only if /proc says it still runs this xhtpm
    [ -f "$PIDF" ] || return 1
    p="$(cat "$PIDF" 2>/dev/null)"
    [ -n "$p" ] && [ -r "/proc/$p/cmdline" ] && tr '\0' ' ' < "/proc/$p/cmdline" | grep -q "cli-hq.xhtpm" && echo "$p"
}
stop_old() {
    p="$(alive || true)"
    [ -n "$p" ] || return 0
    kill -TERM "$p" 2>/dev/null || true
    i=0; while kill -0 "$p" 2>/dev/null && [ "$i" -lt 25 ]; do sleep 0.2; i=$((i+1)); done
    kill -0 "$p" 2>/dev/null && kill -KILL "$p" 2>/dev/null || true
    rm -f "$PIDF"
}

case "$ACTION" in
quit) stop_old; echo "cli-hq stopped"; exit 0 ;;
run) ;;
*) echo "usage: sh button.sh run | quit" >&2; exit 2 ;;
esac

if [ ! -x "$BIN" ]; then (cd "$HOUSE_ROOT/_.monads/_.livedesk-taskbar/ops" && sh build_core_render.sh) || true; fi
[ -x "$BIN" ] || { echo "cli-hq button.sh: missing renderer $BIN" >&2; exit 1; }
if [ ! -x "$MGR" ] || [ ! -x "$PTY" ]; then
    (cd "$HERE/ops" && gcc -std=gnu11 -Wall -Wextra -O2 -o +x/pty_op pty_op.c -lutil && gcc -std=gnu11 -Wall -Wextra -O2 -o +x/cli_hq_manager.+x cli_hq_manager.c) || true
fi
[ -x "$MGR" ] && [ -x "$PTY" ] || { echo "cli-hq button.sh: build failed (ops/+x)" >&2; exit 1; }

stop_old
LOG="$HERE/state/launch.log"
setsid nohup nice -n 10 "$BIN" "$HOUSE_ROOT" "$XHTPM" > "$LOG" 2>&1 < /dev/null &
RP=$!
echo "$RP" > "$PIDF"
[ -x "$REG" ] && "$REG" "$HOUSE_ROOT" register "$RP" owner "$PPID" window cli-hq cli-hq-renderer >/dev/null 2>&1 || true
sleep 1
if [ -n "$(alive || true)" ]; then echo "cli-hq launched (renderer pid $RP, log $LOG)"; else echo "cli-hq button.sh: FAILED to launch, see $LOG" >&2; cat "$LOG" >&2; exit 1; fi
