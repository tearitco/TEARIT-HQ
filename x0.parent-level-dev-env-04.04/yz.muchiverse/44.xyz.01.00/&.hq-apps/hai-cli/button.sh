#!/bin/bash
# button.sh - open hai-cli (the hai FSM chat window, W0: it follows the chat ledger) as its own detached X11 window.
# Usage: sh button.sh run | stop | ensure      Menu: H-AI > hai-cli (livedesk_taskbar.pdl ai_menu_12).
# EXPERIMENTAL / SKETCHY BEHAVIOUR (owner, 2026-11-29): a taskbar click that downloads code from the internet and compiles it is experimental. Switch it off with the row `HAI_AUTO_INSTALL | off` in hai_home.pdl (then a missing package only prints how to get it). A restorable snapshot of the whole #.hai folder (full git history) is kept in backup/hai-snapshot-*.zip: see backup/README.md.
# INSTALL ON CLICK (2026-11-29, owner: "a link/script that downloads and installs it when clicked in the taskbar"): the hai package is a SEPARATE repo (never copied into the house). When the package folder is missing, run and ensure CLONE it from HAI_REPO (default https://github.com/jbro885wgu/harnecient-hai.git, branch HAI_REF=hai) into HAI_HOME, then BUILD the three window programs (hai_manager, hai_send, hai_session) that are missing; nothing outside the package folder, no sudo, one network use (the clone). `sh button.sh ensure` does only that and starts no window. HAI_HOME in the environment overrides the hai_home.pdl row; if the pdl path cannot be created on this machine the clone goes to $HOME/.local/share/harnecient-hai.
# This folder is only the launcher; the window, ops and data are the hai package named in hai_home.pdl.
# Renderer pid is kept in state/renderer.pid; stop signals exactly that pid (no pgrep -f).
set -e
mkdir -p "$(dirname "$0")/state"; exec >"$(dirname "$0")/state/launch.log" 2>&1   # last launch only (overwritten each run: capped by construction)
set -x
ACTION="${1:-run}"
HERE="$(cd "$(dirname "$0")" && pwd)"
HOUSE_ROOT="$(cd "$HERE/../.." && pwd)"
HAI_HOME="${HAI_HOME:-$(sed -n 's/^HAI_HOME[ ]*|[ ]*//p' "$HERE/hai_home.pdl" | head -1)}"
HAI_AUTO="$(sed -n 's/^HAI_AUTO_INSTALL[ ]*|[ ]*//p' "$HERE/hai_home.pdl" | head -1)"
HAI_REPO="${HAI_REPO:-https://github.com/jbro885wgu/harnecient-hai.git}"; HAI_REF="${HAI_REF:-hai}"
BIN="$HOUSE_ROOT/_.monads/_.livedesk-taskbar/ops/+x/khtpm_core_render.+x"
XHTPM="$HAI_HOME/window/hai.xhtpm"
mkdir -p "$HERE/state"
stop_old() {
    p="$(cat "$HERE/state/renderer.pid" 2>/dev/null || true)"
    [ -n "$p" ] && kill -0 "$p" 2>/dev/null && kill -TERM "$p" 2>/dev/null || true
    rm -f "$HERE/state/renderer.pid"
}
if [ "$ACTION" = "stop" ]; then stop_old; echo "hai-cli stopped"; exit 0; fi
# ---- install on click: clone the package when it is missing, build what is missing (idempotent; an existing checkout is never touched)
GATE="$HOUSE_ROOT/&.widgits/_shared-lib/ops/+x/cpu_gate.+x"
build_one() {      # build_one <name>: compile window/<name>.c into window/bin/<name> (the Build line in the file header), through cpu_gate when it exists
    [ -x "$HAI_HOME/window/bin/$1" ] && return 0
    mkdir -p "$HAI_HOME/window/bin"
    if [ -x "$GATE" ]; then "$GATE" "$HOUSE_ROOT" run "hai-build-$1" --wait 120 -- sh -c "cd \"$HAI_HOME/window\" && gcc -std=gnu11 -Wall -Wextra -O2 -I../ops -o bin/$1 $1.c ../ops/hai_chat_core.c"
    else (cd "$HAI_HOME/window" && nice -n 15 gcc -std=gnu11 -Wall -Wextra -O2 -I../ops -o "bin/$1" "$1.c" ../ops/hai_chat_core.c); fi
}
ensure_hai() {
    if [ ! -f "$HAI_HOME/window/hai.xhtpm" ]; then
        [ "$HAI_AUTO" = "off" ] && { echo "hai-cli: the hai package is missing at $HAI_HOME and HAI_AUTO_INSTALL is off. Get it: git clone --branch $HAI_REF $HAI_REPO \"$HAI_HOME\"  or restore backup/hai-snapshot-*.zip (see backup/README.md)" >&2; return 1; }
        command -v git >/dev/null 2>&1 || { echo "hai-cli: git is needed to download the hai package" >&2; return 1; }
        if [ -e "$HAI_HOME" ] && [ -n "$(ls -A "$HAI_HOME" 2>/dev/null)" ]; then echo "hai-cli: $HAI_HOME exists but has no window/hai.xhtpm: not touching it" >&2; return 1; fi
        mkdir -p "$(dirname "$HAI_HOME")" 2>/dev/null || HAI_HOME="$HOME/.local/share/harnecient-hai"
        echo "hai-cli: downloading $HAI_REPO ($HAI_REF) into $HAI_HOME"
        git clone --quiet --depth 1 --branch "$HAI_REF" "$HAI_REPO" "$HAI_HOME" || { echo "hai-cli: the download failed (network? repo address?)" >&2; return 1; }
        XHTPM="$HAI_HOME/window/hai.xhtpm"
    fi
    for p in hai_manager hai_send hai_session; do build_one "$p" || { echo "hai-cli: building $p failed" >&2; return 1; }; done
}
if [ "$ACTION" = "ensure" ]; then ensure_hai && echo "hai-cli: package ready at $HAI_HOME"; exit $?; fi
ensure_hai || exit 1
XHTPM="$HAI_HOME/window/hai.xhtpm"
[ -n "$HAI_HOME" ] && [ -f "$XHTPM" ] || { echo "hai-cli: no window at '$XHTPM' (fix hai_home.pdl)" >&2; exit 1; }
[ -x "$BIN" ] || { echo "hai-cli: missing renderer $BIN" >&2; exit 1; }
[ -x "$HAI_HOME/window/bin/hai_manager" ] || { echo "hai-cli: build the manager first (header of window/hai_manager.c)" >&2; exit 1; }
stop_old
setsid nohup "$BIN" "$HOUSE_ROOT" "$XHTPM" >/dev/null 2>&1 < /dev/null &
echo $! > "$HERE/state/renderer.pid"
printf '%s %s 0 0 hai-cli\n' "$!" "$!" >> "$HOUSE_ROOT/#.desktop/livedesk_proc_list.txt" 2>/dev/null || true
disown 2>/dev/null || true
sleep 2
if kill -0 "$(cat "$HERE/state/renderer.pid")" 2>/dev/null; then echo "hai-cli launched (renderer pid $(cat "$HERE/state/renderer.pid"))"; else echo "hai-cli: failed to start" >&2; exit 1; fi
