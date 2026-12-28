#!/bin/sh
# pchq_instance_init.sh <instance_data_dir>   (PCHQ-SESSIONS-DESIGN.md)
# Create the DATA folder of one pc-hq instance (a game's own world / hero / xelector / maps / engine sessions). Plain folders and plain copies only: no symlinks (they do not work on Windows) and
# no copy of any program: the programs stay in @.apps/piececraft-hq and every script finds them from there. The instance folder NAME must be unique in the house (board-viewer scopes its engine
# session by it): e.g. @.apps/dsr-rpg/dsr-rpg-pchq. Safe to run twice (it does not overwrite a file that exists, except the two logged cases of the D300 P2 block below: refresh of a provably untouched stale copy, and the app's own pchq-overlay files). open_pchq_board.sh runs it when PCHQ_PKG names a folder without .instance-ready.
set -eu
DATA="${1:-}"
[ -n "$DATA" ] || { echo "usage: pchq_instance_init.sh <instance_data_dir>" >&2; exit 1; }
PKG="$(cd "$(dirname "$0")/.." && pwd)"
mkdir -p "$DATA"
DATA="$(cd "$DATA" && pwd)"
[ "$DATA" != "$PKG" ] || { echo "pchq_instance_init: refusing to initialise the default instance itself" >&2; exit 1; }
for d in pieces/system/maps pieces/system/chunks pieces/system/widget_cmds pieces/sessions pieces/apps/player_app pieces/display pieces/keyboard data state; do mkdir -p "$DATA/$d"; done
# the per-piece state files (the game's daemon rewrites world / hero / xelector as it plays; these are only the starting shape)
for p in hero_01 xelector_01 sun_01 moon_01 world_01; do
    # PCHQ_NO_HERO=1 (set by a board that drives its own characters, e.g. rpg-edit-hq, owner 2026-11-26): the hero placeholder is not part of that instance. What it did is kept by the engine for the page's own rig: tokens
    # (8 snaps to the character, 9 jumps back to the last one, Enter and [ ] take one; BOOK 16.game/TUTORIAL-HARNESS-...-2026-11-26.md section 15). Default (unset) = every instance gets the hero as before.
    if [ "$p" = hero_01 ] && [ "${PCHQ_NO_HERO:-0}" = 1 ]; then rm -rf "$DATA/pieces/hero_01"; continue; fi
    [ -d "$DATA/pieces/$p" ] || { [ -d "$PKG/pieces/$p" ] && cp -R "$PKG/pieces/$p" "$DATA/pieces/$p"; } || mkdir -p "$DATA/pieces/$p"
done
# with no hero the xelector must not remember one: its "last possessed" would be a piece that does not exist (a harmless no-op, but a vestige that agents keep copying)
if [ "${PCHQ_NO_HERO:-0}" = 1 ] && [ -f "$DATA/pieces/xelector_01/state.txt" ]; then sed -i 's/^last_possessed_id=hero_01$/last_possessed_id=none/; s/^possessed_id=hero_01$/possessed_id=none/' "$DATA/pieces/xelector_01/state.txt"; fi
# pieces/registry = the assets the engine looks up UNDER the game root: the HUD font (fonts/ascii/<code>/glyph.txt: without it the 3D HUD is black on black), emoji and phymoji assets (1.3 MB, plain copies)
[ -d "$DATA/pieces/registry" ] || { [ -d "$PKG/pieces/registry" ] && cp -R "$PKG/pieces/registry" "$DATA/pieces/registry"; } || mkdir -p "$DATA/pieces/registry"
# the small configuration files of pieces/system (keys, hud, legend, view, manifest ...); not the maps, the generated chunks, pids or session pointers
for f in "$PKG"/pieces/system/*; do
    [ -f "$f" ] || continue
    b="$(basename "$f")"
    case "$b" in *.pid|session_dir.txt|house_root.txt|locations.pdl|board_widget_bridge.txt|.engine-start.lock) continue ;; esac
    [ -f "$DATA/pieces/system/$b" ] || cp -p "$f" "$DATA/pieces/system/$b"
done
# D300 P2 (decision log, owner 2026-12-28: refactor so it is easy): the loop above copies only when the instance LACKS the file, so a change to the shared base never reached a board that already existed (stale keys on ten boards). Two
# exceptions to "never overwrites", both logged to pieces/system/config_refresh.log (last 50 lines): (1) REFRESH: an instance copy of a shared config file whose sha256 is listed in defaults/base_history/<file>.shas (a COMMITTED older
# version of the base, so provably untouched) is replaced by the current base, but only for a board named in defaults/refresh_boards.pdl (one board at a time, each after a live check); a copy matching no committed version is tuned or
# board-specific and is KEPT. (2) OVERLAY: the app's own versions in <app>/pchq-overlay/*.pdl are copied over the instance at every launch (this replaces the copy loops that sat in individual board launchers).
APP=""; case "$DATA" in */@.apps/*) APP="${DATA#*/@.apps/}"; APP="${APP%%/*}" ;; esac
CLOG="$DATA/pieces/system/config_refresh.log"
clog() { printf '%s %s\n' "$(date '+%Y-%m-%d %H:%M:%S')" "$1" >> "$CLOG"; tail -n 50 "$CLOG" > "$CLOG.tmp" && mv "$CLOG.tmp" "$CLOG"; }
shaof() { sha256sum < "$1" | cut -d' ' -f1; }
if [ -n "$APP" ] && [ -f "$PKG/defaults/refresh_boards.pdl" ] && grep -Eq "^BOARD[[:space:]]*\|[[:space:]]*$APP[[:space:]]*\$" "$PKG/defaults/refresh_boards.pdl"; then
    for f in "$PKG"/pieces/system/*; do
        [ -f "$f" ] || continue
        b="$(basename "$f")"; HS="$PKG/defaults/base_history/$b.shas"; INST="$DATA/pieces/system/$b"
        [ -f "$HS" ] && [ -f "$INST" ] || continue
        cur="$(shaof "$INST")"; [ "$cur" != "$(shaof "$f")" ] || continue
        if grep -q "^$cur" "$HS"; then cp -p "$f" "$INST" && clog "refreshed $b (it was an untouched older version of the base)"
        else grep -qs "kept $b" "$CLOG" || clog "kept $b (matches no committed base version: tuned or board-specific)"; fi
    done
fi
if [ -n "$APP" ] && [ -d "$PKG/../$APP/pchq-overlay" ]; then
    for o in "$PKG/../$APP/pchq-overlay"/*.pdl; do
        [ -f "$o" ] || continue
        t="$DATA/pieces/system/$(basename "$o")"; cmp -s "$o" "$t" 2>/dev/null || { cp -f "$o" "$t" && clog "overlay $(basename "$o")"; }
    done
fi
[ -f "$DATA/pieces/system/widget_cmds/inbox.txt" ] || : > "$DATA/pieces/system/widget_cmds/inbox.txt"
[ -f "$DATA/pieces/keyboard/history.txt" ] || : > "$DATA/pieces/keyboard/history.txt"
printf 'instance=%s\ncreated=%s\n' "$(basename "$DATA")" "$(date '+%Y-%m-%d %H:%M:%S')" > "$DATA/pieces/system/.instance-ready"
echo "pchq_instance_init: $DATA ready"
