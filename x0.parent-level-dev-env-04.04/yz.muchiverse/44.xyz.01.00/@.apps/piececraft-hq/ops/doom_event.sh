#!/bin/sh
# doom_event.sh <verb> [arg] [arg]
# Session verbs match the RPG Maker title screen.
# Thing verbs match a Doom page. Every state change autosaves while hp > 0.
# hp 0 stops play and does not overwrite that autosave, so Continue
# returns to the last living state. Restart is the only fresh Hangar.
VERB="${1:-}"
A2="${2:-}"
A3="${3:-}"
A4="${4:-}"
HERE="$(cd "$(dirname "$0")" && pwd)"
PCHQ="$(cd "$HERE/.." && pwd)"
HOUSE="$(cd "$HERE/../../.." && pwd)"
BOOKDIR="$PCHQ/pieces/system/maps/doom"
# 2026-12-23 (owner: the huum clone of the Doom controls, D286): a window whose world is the HUUM book plays the SAME rules on huum's own folder (DOOM_BOOK=huum is read by doom_start_op and doom_hangar_op). Only the hangar verbs, only when the WINDOW's world says huum (PCHQ_PKG is the window's package); every other caller and every doom window is unchanged.
HUUM=0
if [ "$VERB" = hangar ] && [ -n "${PCHQ_PKG:-}" ] && [ "$(sed -n 's/^map_id=//p' "$PCHQ_PKG/pieces/world_01/state.txt" 2>/dev/null | head -1)" = huum ]; then
    HUUM=1; export DOOM_BOOK=huum
    BOOKDIR="$HOUSE/@.apps/huum/huum-pchq/pieces/system/maps/huum"
    WORLD_HUUM="$PCHQ_PKG/pieces/world_01/state.txt"
fi
PM="$HOUSE/#.desktop/khtpm_play_mode.state.txt"
ST="$BOOKDIR/state.pdl"
DP="$BOOKDIR/deadpool.pdl"
INBOX="$PCHQ/pieces/system/widget_cmds/inbox.txt"
WORLD="$PCHQ/pieces/world_01/state.txt"
[ "$HUUM" = 1 ] && WORLD="$WORLD_HUUM"
PLAYDESK=e1m1_hangar   # the desk folder whose play ledger and projection the hangar verb uses: the hangar, or (huum only, when the window shows the interior page) interior
AS="$BOOKDIR/autosave.pdl"
mkdir -p "$(dirname "$PM")" "$(dirname "$INBOX")" "$BOOKDIR" "$BOOKDIR/autosave"
[ -f "$ST" ] || printf 'hp=100\nammo=50\nkeys=0\nbattle=0\narmor=0\n' > "$ST"
[ -f "$DP" ] || printf 'SECTION | KEY | VALUE\n' > "$DP"

clamp() {
    v=$1; lo=$2; hi=$3
    [ "$v" -lt "$lo" ] && v=$lo
    [ "$v" -gt "$hi" ] && v=$hi
    printf '%s' "$v"
}

add_key() {
    k="$1"
    cur=$(sed -n "s/^$k=//p" "$ST" | head -1)
    cur=${cur:-0}
    n=$(clamp $((cur + $2)) "$3" "$4")
    if grep -q "^$k=" "$ST"; then
        sed -i "s/^$k=.*/$k=$n/" "$ST"
    else
        printf '%s=%s\n' "$k" "$n" >> "$ST"
    fi
}

# The book lives under piececraft-hq. The rpg-edit window that shows it keeps its own
# world_01 and its own widget inbox. Writing only the book copy leaves the page tab behind.
mirror_open_board() {
    desk="$1"
    root="$HOUSE/@.apps/rpg-edit-hq/rpg-edit-hq-pchq"
    w="$root/pieces/world_01/state.txt"
    [ -f "$w" ] || return 0
    grep -q '^map_id=doom$' "$w" || return 0
    grep -q '^desk_id=' "$w" && sed -i "s/^desk_id=.*/desk_id=$desk/" "$w" || printf 'desk_id=%s\n' "$desk" >> "$w"
    ib="$root/pieces/system/widget_cmds/inbox.txt"
    [ -d "$(dirname "$ib")" ] && printf 'CONFIRM_SET_DESK:%s\n' "$desk" >> "$ib"
}

set_world_desk() {
    desk="$1"
    [ -f "$WORLD" ] || return 0
    grep -q '^map_id=' "$WORLD" && sed -i 's/^map_id=.*/map_id=doom/' "$WORLD" || printf 'map_id=doom\n' >> "$WORLD"
    grep -q '^desk_id=' "$WORLD" && sed -i "s/^desk_id=.*/desk_id=$desk/" "$WORLD" || printf 'desk_id=%s\n' "$desk" >> "$WORLD"
    mirror_open_board "$desk"
    # The open Doom board drains doom-pchq, not the piececraft inbox. A missing map folder falls back to Title.
    dib="$HOUSE/@.apps/doom/doom-pchq/pieces/system/widget_cmds/inbox.txt"
    [ -d "$(dirname "$dib")" ] && printf 'CONFIRM_SET_DESK:%s\n' "$desk" >> "$dib"
}

one_desk() {
    printf 'CONFIRM_SET_DESK:%s\n' "$1" > "$INBOX"
    mirror_open_board "$1"
}

hero_xy() {
    sed -n 's/^desk_id=//p' "$WORLD" 2>/dev/null | head -1 >/dev/null
    x=0; y=0
    d=$(sed -n 's/^desk_id=//p' "$WORLD" 2>/dev/null | head -1)
    s="$BOOKDIR/$d/START.txt"
    if [ -f "$s" ]; then
        x=$(sed -n 's/^x=//p' "$s" | head -1)
        y=$(sed -n 's/^y=//p' "$s" | head -1)
    fi
    printf '%s,%s' "${x:-0}" "${y:-0}"
}

autosave() {
    hp=$(sed -n 's/^hp=//p' "$ST" | head -1)
    hp=${hp:-100}
    [ "$hp" -gt 0 ] || return 0
    map=$(sed -n 's/^map_id=//p' "$WORLD" 2>/dev/null | head -1)
    desk=$(sed -n 's/^desk_id=//p' "$WORLD" 2>/dev/null | head -1)
    mode=off
    grep -q '^mode=on' "$PM" 2>/dev/null && mode=on
    when=$(date '+%Y-%m-%d %H:%M:%S')
    {
        printf 'AUTO | map_id   | %s\n' "${map:-doom}"
        printf 'AUTO | desk_id  | %s\n' "${desk:-title}"
        printf 'AUTO | mode     | %s\n' "$mode"
        printf 'AUTO | hero_xy  | %s\n' "$(hero_xy)"
        printf 'AUTO | saved_at | %s\n' "$when"
    } > "$AS.tmp"
    mv -f "$AS.tmp" "$AS"
    cp "$ST" "$BOOKDIR/autosave/state.pdl"
    cp "$DP" "$BOOKDIR/autosave/deadpool.pdl"
}

death_screen() {
    feed="$HOUSE/@.apps/rpg-edit-hq/state/game_ui.txt"
    script="$HERE/doom_event.sh"
    act="sh \"$script\" restart_game doom e1m1_hangar"
    {
        printf 'gm_on=1\ndoom_dead=1\ngm_pop=1\ngmbar_on=1\n'
        printf 'gm_title=YOU DIED\ngm_nt=1\ngmt_0_text=Your body is still on the map.\n'
        printf 'gm_nb=1\ngmb_0_label=Reset\ngmb_0_act=%s\n' "$act"
        printf 'gmbar_title=YOU DIED\ngmbar_n=1\ngmbar_min_act=%s\n' "$act"
        printf 'gmbar_0_label=Reset\ngmbar_0_sprite=\ngmbar_0_act=%s\n' "$act"
    } > "$feed"
}

# 2026-12-23 (owner: the first-person arm is not the same colour as the voxel arm): the viewmodel's skin= and sleeve= come from the RIG rows (head = the voxel arm's skin colour, arm = its sleeve) through the C op rig_color_op, 
# so there is one authority per colour. Falls back to the old typed values only if the op or the rig file is missing. Used by the two held.txt writers below.
arm_colors() {
    rc="$HOUSE/&.widgits/_shared-lib/ops/+x/rig_color_op.+x"; rg="$HOUSE/@.apps/doom/doom-pchq/pieces/system/maps/doom/e1m1_hangar/rig_asa.pdl"
    SKIN=$("$rc" "$rg" head 2>/dev/null) || SKIN=249,193,157
    SLEEVE=$("$rc" "$rg" arm 2>/dev/null) || SLEEVE=64,72,67
}

# 2026-12-23 (owner: never start the Doom camera high and bad, start at game level): on a game START the editor window that shows Doom gets the house's first-person key (y, D152) sent to ITS OWN board session by the
# C op bv_keys, so the view starts at the marine's eye. Only start_game / restart_game call it (a player who then picks another view keeps it). STOPGAP, removal condition: the engine reads a per-book start view
# (wishlist doom_start_view); without it the fresh editor session opens in free-roam (mode 3, cause not found).
first_person_start() {
    kk="$HOUSE/&.widgits/board-viewer/tools/+x/bv_keys.+x"
    [ -x "$kk" ] || return 0
    for wr in "$HOUSE/@.apps/rpg-edit-hq/instances"/*/; do
        [ -f "${wr}pieces/world_01/state.txt" ] || continue
        grep -q '^map_id=\(doom\|huum\)$' "${wr}pieces/world_01/state.txt" || continue
        bs=$(sed -n 's/^bv_session=//p' "${wr}board/state/ui.txt" 2>/dev/null | head -1)
        [ -n "$bs" ] && [ -d "$bs" ] && "$kk" "$bs" y > /dev/null 2>&1
    done
}

# 2026-12-23 (D275, owner: health above the hotbar, hunger shown even though Doom does not use it, ammo near the right hand): publish the marine's HUD every action. The numbers come from the entity's stat
# TABLE (@.apps/doom/hud.pdl, data) and its state projection ($ST) through the reusable C op `hud_op publish`, which writes the feed file atomically. This shell function holds NO logic of its own (owner
# 2026-12-23: "why is the doom op .sh? we use C, pal or events"): this driver is LEGACY glue (created 2026-10-09, before the no-new-.sh rule) and is to be replaced by event pages calling ops (wishlist
# doom_driver_events); until then new behaviour goes into a C op and the shell only calls it. The four numbers are unused now (corner anchors, classes ov-anchor-bl / ov-anchor-br); the args stay until publish drops them. Former STOPGAP for the 1260x556 Doom
# window, removal condition: the HUD layout slots (D275 addendum 1) replace them.
hud_feed() {
    # PER-WINDOW and one authority (owner 2026-12-23): the same op the page-change hook runs, once per Doom editor window, reading @.apps/doom/hud.pdl (its SOURCE rows name the state files). Nothing here knows a stat.
    op="$HOUSE/&.widgits/_shared-lib/ops/+x/hud_op.+x"
    [ -x "$op" ] || return 0
    for wr in "$HOUSE/@.apps/rpg-edit-hq/instances"/*/; do
        [ -f "${wr}pieces/world_01/state.txt" ] || continue
        grep -q '^map_id=doom$' "${wr}pieces/world_01/state.txt" || continue
        PCHQ_PKG="${wr%/}" "$op" page "$HOUSE" doom x || true
    done
}

died() {
    printf 'mode=off\n' > "$PM"
    death_screen
}

reset_state() {
    printf 'hp=100\nammo=50\nkeys=0\nbattle=0\narmor=0\n' > "$ST"
}

revive_all() {
    printf 'SECTION | KEY | VALUE\n' > "$DP"
    for ev in "$BOOKDIR"/*/events.pdl; do
        [ -f "$ev" ] || continue
        desk=$(basename "$(dirname "$ev")")
        awk -F'|' -v desk="$desk" '
            BEGIN { n=0 }
            $1 ~ /EVENT/ {
                n++
                x=y=g=tr=""
                split($2, a, " ")
                for (i in a) {
                    split(a[i], kv, "=")
                    if (kv[1]=="x") x=kv[2]
                    if (kv[1]=="y") y=kv[2]
                    if (kv[1]=="glyph") g=kv[2]
                }
                split($3, b, " ")
                for (i in b) {
                    split(b[i], kv, "=")
                    if (kv[1]=="trigger") tr=kv[2]
                }
                if (tr=="player-touch" || tr=="on-touch" || tr=="event-touch") tr="on-touch"
                if (tr=="") tr="on-click"
                name=g
                if (g=="N") name="New Game"
                if (g=="Q") name="Quit"
                if (g=="H") name="Health"
                if (g=="A") name="Ammo"
                if (g=="K") name="Key"
                if (g=="E") name="Monster"
                if (g=="S") name="Start"
                if (g=="X") name="Exit"
                if (g=="~") name="Nukage"
                printf "%d\t%s\t%s\t%s\t%s\n", n, name, x, y, tr
            }
        ' "$ev" > "$BOOKDIR/$desk/bar.txt"
    done
}

is_dead() {
    desk="$1"; id="$2"
    awk -F'|' -v desk="$desk" -v id="$id" '
        { gsub(/^[ \t]+|[ \t]+$/, "", $2); gsub(/^[ \t]+|[ \t]+$/, "", $3) }
        $2=="desk" { d=$3 }
        $2=="ev" && $3==id && d==desk { hit=1 }
        END { exit hit ? 0 : 1 }
    ' "$DP"
}

# A killed verb must not leave gcc running. Reap only an orphan whose command is a Doom op.
reap_orphan_gcc() {
    ps -eo pid,ppid,cmd | awk '/gcc/ && /@\.apps\/doom\/ops/ && $2 == 1 { print $1 }' | while read -r p; do
        [ -n "$p" ] && kill "$p" 2>/dev/null
    done
}

# build_op <bin> <source>: compile a house op on first use (small C, no optimisation flags beyond -O2)
build_op() {
    # 2026-12-01 (D196): rebuilt when the source is newer than the binary (a stale page dispatcher would refuse the mon_* verbs)
    [ -x "$1" ] && [ ! "$2" -nt "$1" ] && return 0
    lock="$BOOKDIR/.build.lock"
    if ! mkdir "$lock" 2>/dev/null; then
        old=$(cat "$lock/pid" 2>/dev/null)
        if [ -n "$old" ] && kill -0 "$old" 2>/dev/null; then
            echo "doom build already running" >&2
            return 9
        fi
    fi
    echo $$ > "$lock/pid"
    mkdir -p "$(dirname "$1")"
    gcc -std=gnu11 -O2 -w -o "$1" "$2" -lm   # -lm (2026-12-23): huum_people_op / huum_chat_op use hypot, sincos, floor; without it a rebuild after a source change FAILED to link and the residents silently stopped
    rc=$?
    rm -f "$lock/pid"
    rmdir "$lock" 2>/dev/null
    return $rc
}
reap_orphan_gcc

# 2026-12-22 (owner: the start must always be ON the board): true when EVERY window showing Doom (piececraft, the main editor package, each editor instance) has the marine possessed AND stands above the floor (pos_z > 0). pc_generate_chunk resets possessed_id and pos_z in each window at its own time, so the New Game loop must watch all of them, not only piececraft.
doom_windows_ok() {
    for xe2 in "$PCHQ/pieces/xelector_01/state.txt" "$HOUSE/@.apps/rpg-edit-hq/rpg-edit-hq-pchq/pieces/xelector_01/state.txt" "$HOUSE/@.apps/rpg-edit-hq/instances"/*/pieces/xelector_01/state.txt; do
        [ -f "$xe2" ] || continue
        wr="${xe2%/pieces/xelector_01/state.txt}"
        if [ "$xe2" != "$PCHQ/pieces/xelector_01/state.txt" ]; then
            grep -q '^map_id=doom$' "$wr/pieces/world_01/state.txt" 2>/dev/null || continue
        fi
        id=$(sed -n 's/^possessed_id=//p' "$xe2" 2>/dev/null | head -1)
        z=$(sed -n 's/^pos_z=//p' "$xe2" 2>/dev/null | head -1)
        z=${z%%.*}
        [ "$id" = "rig:asa" ] || return 1
        [ "${z:-0}" -gt 0 ] 2>/dev/null || return 1
    done
    return 0
}

# hangar_start: a new hangar play. doom_start_op writes the START and RESET rows; the old play ledger is archived (renamed), never deleted.
hangar_start() {
    build_op "$HOUSE/@.apps/doom/ops/+x/doom_start_op.+x" "$HOUSE/@.apps/doom/ops/doom_start_op.c" || return 0
    PL="$BOOKDIR/e1m1_hangar/play.txt"
    [ -f "$PL" ] && mv "$PL" "$BOOKDIR/e1m1_hangar/play.$(date +%s).archived.txt"
    "$HOUSE/@.apps/doom/ops/+x/doom_start_op.+x" "$HOUSE" start e1m1_hangar >/dev/null 2>&1
    # 2026-12-01 (owner: a relaunch starts a new game by itself): with the old play ledger archived, rebuild the play projection
    # (no ledger = the start state, imp alive) and the events the board draws, so the board never shows the last game's dead imp.
    build_op "$HOUSE/@.apps/doom/ops/+x/doom_hangar_op.+x" "$HOUSE/@.apps/doom/ops/doom_hangar_op.c" || return 0
    build_op "$HOUSE/@.apps/doom/ops/+x/hangar_events_op.+x" "$HOUSE/@.apps/doom/ops/hangar_events_op.c" || return 0
    "$HOUSE/@.apps/doom/ops/+x/doom_hangar_op.+x" "$HOUSE" project >/dev/null 2>&1
    board_events e1m1_hangar
    return 0
}

# The open board follows pieces under doom-pchq. The annex map folder is a symlink to the book, so one write covers it. The hangar folder is its own copy, so write that events.txt too. Both files are projections of play_state.txt.
board_events() {
    desk="$1"
    op="$HOUSE/@.apps/doom/ops/+x/hangar_events_op.+x"
    if [ "$HUUM" = 1 ]; then   # huum: its own events.txt (the marine row the camera follows) and the MakeHuman body position; NEVER the doom board copy below
        "$op" "$BOOKDIR/$PLAYDESK" "$BOOKDIR/$desk" >/dev/null 2>&1
        build_op "$HOUSE/@.apps/huum/ops/+x/huum_mesh_op.+x" "$HOUSE/@.apps/huum/ops/huum_mesh_op.c" && "$HOUSE/@.apps/huum/ops/+x/huum_mesh_op.+x" "$BOOKDIR/$PLAYDESK" >/dev/null 2>&1
        if [ -f "$BOOKDIR/$PLAYDESK/people.pdl" ] && [ "$PLAYDESK" = interior ]; then   # the huum residents: their CLOCK (huum_life_op: people tick + chat tick + Kokoro voices, one tick a second while a window shows the interior) runs by itself; the page_change hook starts it, an action only makes sure it runs (and rebuilds a changed op WITH -lm)
            for lo in huum_people_op huum_chat_op huum_life_op; do build_op "$HOUSE/@.apps/huum/ops/+x/$lo.+x" "$HOUSE/@.apps/huum/ops/$lo.c"; done
            "$HOUSE/@.apps/huum/ops/+x/huum_life_op.+x" "$HOUSE" ensure huum Interior >/dev/null 2>&1
        fi
        return 0
    fi
    "$op" "$BOOKDIR/e1m1_hangar" "$BOOKDIR/$desk" >/dev/null 2>&1
    inst="$HOUSE/@.apps/doom/doom-pchq/pieces/system/maps/doom/$desk"
    [ -d "$inst" ] || return 0
    [ "$inst/events.txt" -ef "$BOOKDIR/$desk/events.txt" ] && return 0
    "$op" "$BOOKDIR/e1m1_hangar" "$inst" >/dev/null 2>&1
}

kill_event() {
    desk="$1"; id="$2"
    [ -n "$desk" ] && [ -n "$id" ] || return 0
    is_dead "$desk" "$id" && return 0
    evf="$BOOKDIR/$desk/events.pdl"
    [ -f "$evf" ] || return 0
    line=$(awk -v id="$id" 'BEGIN{n=0} $1=="EVENT"{n++; if (n==id+0) { print; exit }}' "$evf")
    [ -n "$line" ] || return 0
    x=$(printf '%s' "$line" | sed -n 's/.*x=\([0-9]*\).*/\1/p')
    y=$(printf '%s' "$line" | sed -n 's/.*y=\([0-9]*\).*/\1/p')
    g=$(printf '%s' "$line" | sed -n 's/.*glyph=\([^ ]*\).*/\1/p')
    when=$(date '+%Y-%m-%d %H:%M:%S')
    {
        printf 'DEAD | desk           | %s\n' "$desk"
        printf 'DEAD | ev             | %s\n' "$id"
        printf 'DEAD | x_y            | %s,%s\n' "$x" "$y"
        printf 'DEAD | glyph          | %s\n' "$g"
        printf 'DEAD | sprite         | frames/%s.rgba\n' "$g"
        printf 'DEAD | pal            | ev/%s\n' "$id"
        printf 'DEAD | died_at        | %s\n' "$when"
    } >> "$DP"
    if [ -f "$BOOKDIR/$desk/bar.txt" ]; then
        awk -F'\t' -v id="$id" '$1 != id { print }' "$BOOKDIR/$desk/bar.txt" > "$BOOKDIR/$desk/bar.txt.tmp"
        mv -f "$BOOKDIR/$desk/bar.txt.tmp" "$BOOKDIR/$desk/bar.txt"
    fi
}

slot_dir() {
    n="$1"
    case "$n" in
        ''|*[!0-9]*) return 1 ;;
    esac
    [ "$n" -ge 1 ] && [ "$n" -le 16 ] || return 1
    uuid=""
    login=$(ls -d "$HOUSE"/0.user-pal*/00.login-signup/current_login.txt 2>/dev/null | head -1)
    [ -n "$login" ] && uuid=$(sed -n 's/^current_user_uuid=//p' "$login" | head -1)
    if [ -z "$uuid" ]; then
        for d in "$HOUSE"/xyzfs/users/*/home/livedesk; do
            [ -d "$d" ] || continue
            uuid=$(basename "$(dirname "$(dirname "$d")")")
            break
        done
    fi
    if [ -n "$uuid" ]; then
        printf '%s/xyzfs/users/%s/home/livedesk/savegames/slot_%02d\n' "$HOUSE" "$uuid" "$n"
    else
        printf '%s/#.desktop/savegames/slot_%02d\n' "$HOUSE" "$n"
    fi
}

# D266 (2026-12-22, the gun kit): the gun numbers are RULE rows in @.apps/doom/hangar/gun_rules.pdl (one authority). The first-person hand needs only the four kickback numbers, copied into held.txt
# so the engine carries no game rules; the stamps `swing` (flash) and `kick` (kickback) are written on every accepted fire by held_stamp_op (CLOCK_MONOTONIC ms, the rmmc swing standard).
GUN_RULES="$HOUSE/@.apps/doom/hangar/gun_rules.pdl"
grule() { awk -F'|' -v k="$1" '$1 ~ /^RULE/ { n = $2; gsub(/[ \t]/, "", n); if (n == k) { v = $3; gsub(/[ \t]/, "", v); print v } }' "$GUN_RULES" 2>/dev/null | head -1; }
kick_lines() { for k in kick_back_milli kick_pitch_decideg kick_rise_ms kick_fall_ms; do v=$(grule "$k"); [ -n "$v" ] && printf '%s=%s\n' "$k" "$v"; done; }
# Every window root that is showing Doom (the same set write_gun fills).
doom_roots() { printf '%s\n' "$HOUSE/@.apps/rpg-edit-hq/rpg-edit-hq-pchq/"; for wr in "$HOUSE/@.apps/rpg-edit-hq/instances"/*/ "$HOUSE/@.apps/piececraft-hq/"; do [ -f "${wr}pieces/world_01/state.txt" ] && grep -q '^map_id=doom$' "${wr}pieces/world_01/state.txt" && printf '%s\n' "$wr"; done; }
stamp_held() {
    so="$HOUSE/&.widgits/_shared-lib/ops/+x/held_stamp_op.+x"; ss="$HOUSE/&.widgits/_shared-lib/ops/held_stamp_op.c"
    build_op "$so" "$ss" || return 0
    doom_roots | while read -r wr; do [ -f "${wr}pieces/system/held.txt" ] && "$so" "${wr}pieces/system/held.txt" swing kick >/dev/null 2>&1; done
    return 0
}
# The first-person hand reads pieces/system/held.txt (shape= pistol rifle tube flame water).
# The bottom strip is the editor game bar. A click runs this verb. Digits stay the rmmc hotbar.
write_gun() {
    name="$1"
    model=""
    case "$name" in
        pistol) item=pistol22; shape=pistol; model=m1911 ;;
        rifle) item=autogun; shape=rifle; model=ak47 ;;
        tube) item=bazooka; shape=tube; model=rpg7 ;;
        flame) item=flamer; shape=flame ;;
        water) item=watergun; shape=water ;;
        hand|none) item=hand; shape= ;;   # 2026-12-24 (owner: first person shows a voxel gun, not a hand): bare hands, no weapon: the engine draws the arm when the shape is empty (bv_draw_hand)
        left|fist_l) item=fist_l; shape= ;;
        right|fist_r) item=fist_r; shape= ;;
        *) return 0 ;;
    esac
    root="$HOUSE/@.apps/rpg-edit-hq/rpg-edit-hq-pchq"
    held="$root/pieces/system/held.txt"
    mkdir -p "$(dirname "$held")"
    arm_colors
    printf 'item=%s\nswing=0\nkind=\nshape=%s\nskin=%s\nsleeve=%s\nmodel=%s\narm=\n' "$item" "$shape" "$SKIN" "$SLEEVE" "$model" > "$held"; kick_lines >> "$held"
    # 2026-12-22 (owner: the first-person view should show the hand holding the gun): the engine draws the hand from <the window's own root>/pieces/system/held.txt, and an editor window opened after the first one is an INSTANCE with its own root, so the held item must be written to every window that is showing Doom, not only the main editor package.
    for wr in "$HOUSE/@.apps/rpg-edit-hq/instances"/*/ "$HOUSE/@.apps/piececraft-hq/"; do
        [ -f "${wr}pieces/world_01/state.txt" ] || continue
        grep -q '^map_id=\(doom\|huum\)$' "${wr}pieces/world_01/state.txt" || continue   # 2026-12-24: the huum clone's windows get the held item too
        mkdir -p "${wr}pieces/system"
        printf 'item=%s\nswing=0\nkind=\nshape=%s\nskin=%s\nsleeve=%s\nmodel=%s\narm=\n' "$item" "$shape" "$SKIN" "$SLEEVE" "$model" > "${wr}pieces/system/held.txt"; kick_lines >> "${wr}pieces/system/held.txt"
    done
    feed="$HOUSE/@.apps/rpg-edit-hq/state/game_ui.txt"
    script="$HERE/doom_event.sh"
    {
        printf 'gm_on=1\ngm_pop=0\ngmbar_on=1\ngmbar_n=7\n'
        printf 'gmbar_title=Held  (held: %s)\n' "$item"
        printf 'gmbar_min_act=sh "%s" gun pistol\n' "$script"
        i=0
        for pair in "1 pistol:pistol" "2 rifle:rifle" "3 tube:tube" "4 flame:flame" "5 water:water" "6 left:left" "7 right:right"; do
            lab=${pair%%:*}
            key=${pair##*:}
            mark=""
            [ "$key" = "$name" ] && mark=" *"
            printf 'gmbar_%d_label=%s%s\ngmbar_%d_sprite=\ngmbar_%d_act=sh "%s" gun %s\n' "$i" "$lab" "$mark" "$i" "$i" "$script" "$key"
            i=$((i + 1))
        done
    } > "$feed"
}

case "$VERB" in
    gun)
        write_gun "${A2:-pistol}"
        ;;
    huum_enter)
        # 2026-12-24 (owner: "i should be dropped into control ez af"): ONE verb that puts the player INTO the huum house, controlling, with bare hands. Steps, each RAN by hand on 2026-12-24 before this was written: archive the interior play ledger (never delete), a START row on the interior desk, project, rewrite the events (the marine row now at START.txt), the MakeHuman bodies, the held item = hand (no gun), first person. Possession itself is the page's `auto_possess=` (cells.txt), so a window that is open already controls the marine. Usage: PCHQ_PKG=<window package> sh doom_event.sh huum_enter
        DX="${HUUM_DESK:-}"; [ -n "$DX" ] || DX=$(sed -n "s/^desk_id=//p" "$PCHQ_PKG/pieces/world_01/state.txt" 2>/dev/null | head -1); case "$DX" in interior|interior_alpha|interior_beta) ;; *) DX=interior ;; esac   # the desk this window shows: the house or one of its alpha/beta copies
        BOOKDIR="$HOUSE/@.apps/huum/huum-pchq/pieces/system/maps/huum"; export DOOM_BOOK=huum DOOM_RULES_FILE="$DX.rules.pdl"
        [ -f "$BOOKDIR/$DX/play.txt" ] && mv "$BOOKDIR/$DX/play.txt" "$BOOKDIR/$DX/play.$(date +%s).archived.txt"
        "$HOUSE/@.apps/doom/ops/+x/doom_start_op.+x" "$HOUSE" start "$DX" >/dev/null 2>&1 || exit 9
        "$HOUSE/@.apps/doom/ops/+x/doom_hangar_op.+x" "$HOUSE" project >/dev/null 2>&1
        "$HOUSE/@.apps/doom/ops/+x/hangar_events_op.+x" "$BOOKDIR/$DX" "$BOOKDIR/$DX" >/dev/null 2>&1
        [ -x "$HOUSE/@.apps/huum/ops/+x/huum_mesh_op.+x" ] && "$HOUSE/@.apps/huum/ops/+x/huum_mesh_op.+x" "$BOOKDIR/$DX" >/dev/null 2>&1
        sh "$0" gun hand
        SESS0=$(sed -n 's/^bv_session=//p' "$PCHQ_PKG/board/state/ui.txt" "$PCHQ_PKG/../board/state/ui.txt" 2>/dev/null | head -1)   # 2026-12-24: the essentials FIRST (In: ON and the possession notice), before the camera hook and its 6 s wait; a hook-time run reached neither when it ended early
        [ -n "$SESS0" ] && [ -d "$SESS0" ] && sh "$HERE/pchq_board_action.sh" "$SESS0" interact_on_only
        [ -n "$SESS0" ] && [ -d "$SESS0" ] && [ -x "$HOUSE/&.widgits/board-viewer/tools/+x/banner_op.+x" ] && "$HOUSE/&.widgits/board-viewer/tools/+x/banner_op.+x" "$SESS0" "YOU ARE IN CONTROL of Asa (desk $DX): arrows move, q e a d turn, y first person, u third person" >/dev/null 2>&1
        [ -x "$HOUSE/@.apps/earth-moth/ops/+x/page_camera_hook_op.+x" ] && PCHQ_PKG="$PCHQ_PKG" "$HOUSE/@.apps/earth-moth/ops/+x/page_camera_hook_op.+x" "$HOUSE" huum "$DX" >/dev/null 2>&1 && sleep 6   # the page's camera rows (TP look_orbit: a d turn, w s tilt, like an FPS) are applied again NOW: they were not in the window arrow_config of a fresh window; the op may also set its own first camera, so first person is sent AFTER it
        SESS=$(sed -n 's/^bv_session=//p' "$PCHQ_PKG/board/state/ui.txt" "$PCHQ_PKG/../board/state/ui.txt" 2>/dev/null | head -1); [ -n "$SESS" ] && sh "$HERE/pchq_board_action.sh" "$SESS" interact_on_only   # In: ON, so the arrows and keys reach the game
        [ -n "$SESS" ] && [ -d "$SESS" ] && "$HOUSE/&.widgits/board-viewer/tools/+x/bv_keys.+x" "$SESS" y >/dev/null 2>&1   # first person on THIS window's engine session (the default package window is not under instances/, which first_person_start walks)
        [ -n "$SESS" ] && [ -d "$SESS" ] && [ -x "$HOUSE/&.widgits/board-viewer/tools/+x/banner_op.+x" ] && "$HOUSE/&.widgits/board-viewer/tools/+x/banner_op.+x" "$SESS" "YOU ARE IN CONTROL of Asa (desk $DX): arrows move, q e a d turn, y first person, u third person" >/dev/null 2>&1   # 2026-12-24 (owner: possession was not announced): say it on the HUD
        exit 0
        ;;
    start_game|restart_game)
        printf 'mode=on\n' > "$PM"
        revive_all
        reset_state
        set_world_desk e1m1_hangar
        first_person_start
        one_desk e1m1_hangar
        hangar_start
        autosave
        write_gun pistol
        # pc_generate_chunk sets possessed_id=none after CONFIRM_SET_DESK.
        # Re-possess until the piececraft xelector has stayed rig:asa for 0.5 s.
        xe="$PCHQ/pieces/xelector_01/state.txt"
        stable=0
        i=0
        while [ "$i" -lt 80 ]; do
            doom_windows_ok && id="rig:asa" || id="none"
            if [ "$id" = "rig:asa" ]; then
                stable=$((stable + 1))
                [ "$stable" -ge 10 ] && break
            else
                stable=0
                "$HOUSE/@.apps/doom/ops/+x/doom_start_op.+x" "$HOUSE" possess e1m1_hangar >/dev/null 2>&1
            fi
            sleep 0.05
            i=$((i + 1))
        done
        ;;
    player_start)
        printf 'mode=on\n' > "$PM"
        autosave
        ;;
    stop_game)
        printf 'mode=off\n' > "$PM"
        ;;
    continue_game)
        [ -f "$AS" ] || exit 0
        map=$(awk -F'|' '/map_id/ { gsub(/ /,"",$3); print $3; exit }' "$AS")
        desk=$(awk -F'|' '/desk_id/ { gsub(/ /,"",$3); print $3; exit }' "$AS")
        mode=$(awk -F'|' '/AUTO/ && $2 ~ /mode/ { gsub(/ /,"",$3); print $3; exit }' "$AS")
        [ -f "$BOOKDIR/autosave/state.pdl" ] && cp "$BOOKDIR/autosave/state.pdl" "$ST"
        [ -f "$BOOKDIR/autosave/deadpool.pdl" ] && cp "$BOOKDIR/autosave/deadpool.pdl" "$DP"
        printf 'mode=%s\n' "${mode:-on}" > "$PM"
        set_world_desk "${desk:-title}"
        one_desk "${desk:-title}"
        ;;
    change_hp) add_key hp 10 0 200 ;;
    change_armor) add_key armor 1 0 200 ;;
    nukage) add_key hp -10 0 200 ;;
    change_ammo) add_key ammo 10 0 999 ;;
    change_items) add_key keys 1 0 3 ;;
    start_battle) add_key battle 1 0 9999 ;;
    next_level)
        cur=$(sed -n 's/^desk_id=//p' "$WORLD" 2>/dev/null | head -1)
        case "$cur" in
            e1m1_hangar) nxt=e1m2_annex ;;   # 2026-12-01 (D197): the exit of E1M1 leads to the second desk (the ledger row is written first by the hangar verb)
            e1m2_nukage) nxt=e1m3_toxin ;;
            e1m3_toxin) nxt=e1m4_command ;;
            e1m4_command) nxt=e1m5_lab ;;
            e1m5_lab) nxt=e1m6_central ;;
            e1m6_central) nxt=e1m7_computer ;;
            e1m7_computer) nxt=e1m8_anomaly ;;
            e1m8_anomaly) nxt=e1m9_base ;;
            *) nxt=title ;;
        esac
        set_world_desk "$nxt"
        one_desk "$nxt"
        ;;
    hangar)
        # 2026-12-01 (owner: the hangar keys): doom_hangar_op owns the play ledger (e1m1_hangar/play.txt) and its projection. This verb
        # runs the op, mirrors hp and ammo into state.pdl (the file the HUD reads) and sends a death to died, a completed hangar to
        # next_level. It does nothing outside the Doom hangar desk.
        WANTBOOK=doom; [ "$HUUM" = 1 ] && WANTBOOK=huum
        [ "$(sed -n 's/^map_id=//p' "$WORLD" 2>/dev/null | head -1)" = "$WANTBOOK" ] || exit 0
        # 2026-12-01 (D197): the hangar desks are the start desk and the NEXT desk; the ledger stays in the start desk's folder.
        DESK_NOW="$(sed -n 's/^desk_id=//p' "$WORLD" 2>/dev/null | head -1)"
        # Death opens the title desk, so Z would otherwise no-op. Z there is the restart.
        if [ "$DESK_NOW" = title ] && [ "$A2" = restart ]; then
            sh "$0" restart_game doom title
            exit $?
        fi
        case "$DESK_NOW" in e1m1_hangar|e1m2_annex) ;; interior|interior_alpha|interior_beta) [ "$HUUM" = 1 ] || exit 0 ;; *) exit 0 ;; esac
        # 2026-12-23 (owner: "i cant even examine the furniture": walk in the huum interior): the PAGE the window shows picks the huum desk that is played. The interior has its own rules file (huum_interior_op
        # writes it: solid furniture, no monsters), selected by DOOM_RULES_FILE for the rules op. When the ledger's current desk differs from the page, ONE `START | desk | <page>` row is appended (a ledger row,
        # hp and ammo reset like any start); the interior and the hangar each keep their own play ledger and projection folder (PLAYDESK).
        if [ "$HUUM" = 1 ]; then
            LEDD=$(grep '^START | desk | ' "$BOOKDIR/ledger.txt" 2>/dev/null | tail -1 | sed 's/^START | desk | //')
            if { case "$DESK_NOW" in interior*) [ "$LEDD" != "$DESK_NOW" ] ;; *) false ;; esac; } || { [ "$DESK_NOW" = e1m1_hangar ] && case "$LEDD" in interior*) true ;; *) false ;; esac; }; then
                "$HOUSE/@.apps/doom/ops/+x/doom_start_op.+x" "$HOUSE" start "$DESK_NOW" >/dev/null 2>&1 || exit 9
            fi
            case "$DESK_NOW" in interior*) PLAYDESK="$DESK_NOW"; DOOM_RULES_FILE="$DESK_NOW.rules.pdl"; export DOOM_RULES_FILE ;; esac
        fi
        OPBIN="$HOUSE/@.apps/doom/ops/+x/doom_hangar_op.+x"
        build_op "$OPBIN" "$HOUSE/@.apps/doom/ops/doom_hangar_op.c" || exit 9
        build_op "$HOUSE/@.apps/doom/ops/+x/doom_page_op.+x" "$HOUSE/@.apps/doom/ops/doom_page_op.c" || exit 9
        # 2026-12-01 (D195, EVENT-VERB-PAGES-DESIGN.md 3.4): the player verbs move and fire run their EVENT PAGE
        # (events/<verb>/, generated from verbs.pdl), and the page calls doom_page_op, which calls the same rule op. shoot stays raw
        # (harness and manual use). A page that cannot run (126/127, or missing) falls back to the raw op and logs ONE line to
        # e1m1_hangar/page_log.txt (a LOG: never read back). A refused rule (exit 3) exits as before.
        # D282 (2026-12-23, owner: "pressing a direction the unit is not facing should face them once before moving them"): the KEY path sends `move <step> <look>` (the second letter is only ever sent by the engine key handler; films and harnesses call `move D`). When the facing in the projection is not the step, this press TURNS the marine to face it (one or two free `turn` rows, no monster phase) and does not step; the next press steps. Facing and walking are one rule here, not two keys.
        if [ "$A2" = move ] && [ -n "$A4" ] && [ "${GAME_FACE_DONE:-}" != 1 ]; then
            FNOW=$(sed -n 's/^facing=//p' "$BOOKDIR/$PLAYDESK/play_state.txt" 2>/dev/null | head -1)
            # 2026-12-24 (owner: "arrows are for MOVE; look is q e w a s d, like every console FPS"): in FIRST PERSON the body faces where the camera looks, so a press never spends itself on turning toward the step: face the LOOK first (free turns, same press), then move/strafe in the step direction. Third person keeps D282 above (face the step once, then move). Camera mode read from this window's engine session.
            FPSS=$(sed -n 's/^bv_session=//p' "$PCHQ_PKG/board/state/ui.txt" "$PCHQ_PKG/../board/state/ui.txt" 2>/dev/null | head -1); FPCAM=$(sed -n 's/^camera_mode=//p' "$FPSS/pieces/system/bv_state.txt" 2>/dev/null | head -1)
            if [ "$FPCAM" = 1 ]; then
                case "$FNOW:$A4" in
                    N:E|E:S|S:W|W:N) GAME_FACE_DONE=1 sh "$0" hangar turn R ;;
                    N:W|W:S|S:E|E:N) GAME_FACE_DONE=1 sh "$0" hangar turn L ;;
                    N:S|S:N|E:W|W:E) GAME_FACE_DONE=1 sh "$0" hangar turn R; GAME_FACE_DONE=1 sh "$0" hangar turn R ;;
                esac
                FNOW="$A4"; A3="$A3"
            fi
            [ "$FPCAM" = 1 ] && FNOW="FP"
            case "$FNOW:$A3" in
                FP:*) ;;   # first person: facing was handled above, go on to the move
                N:N|E:E|S:S|W:W) A4="$A3" ;;   # facing = the step: the look letter of the camera must not turn the marine back
                :*) ;;
                N:E|E:S|S:W|W:N) GAME_FACE_DONE=1 sh "$0" hangar turn R; exit $? ;;
                N:W|W:S|S:E|E:N) GAME_FACE_DONE=1 sh "$0" hangar turn L; exit $? ;;
                N:S|S:N|E:W|W:E) GAME_FACE_DONE=1 sh "$0" hangar turn R && GAME_FACE_DONE=1 sh "$0" hangar turn R; exit $? ;;   # 180 degrees: two free turns in the one press
            esac
        fi
        PAGE=""
        # Bare hands (fist_l / fist_r) punch. A gun still fires.
        if [ "$A2" = fire ]; then
            helditem=$(sed -n 's/^item=//p' "$HOUSE/@.apps/rpg-edit-hq/rpg-edit-hq-pchq/pieces/system/held.txt" 2>/dev/null | head -1)
            case "$helditem" in fist_l|fist_r) A2=melee ;; esac
        fi
        case "$A2" in
            move) PAGE="move_$(printf '%s' "$A3" | tr 'NESW' 'nesw')" ;;
            fire) PAGE=fire ;;
            melee) ;;
            turn) case "$A3" in L) PAGE=turn_l ;; R) PAGE=turn_r ;; *) exit 2 ;; esac ;;
            use) PAGE=use ;;
            restart) PAGE=restart ;;
            tick) ;;
            shoot) ;;
            teleport) ;;   # D281: a portal button (the right bar); a FREE action: the raw op, no monster phase (like turning)
            aim) case "$A3" in on|off) ;; *) exit 2 ;; esac ;;   # D284: raise or lower the weapon (a held L2): a STANCE row, a free action, the raw op
            *) exit 2 ;;
        esac
        # 2026-12-01 (D196, roadmap step 4): a player move or fire is the PLAYER page alone (`player move|fire`, no monster phase), then the
        # three monster PHASE pages run in order (mon_sight, mon_attack, mon_chase), each one IN | phase row in the ledger. A shot stays one
        # full turn in the raw op (harness and manual use), which runs the same three phases in-process, so both paths write the same ledger.
        if [ "$A2" = shoot ]; then
            "$OPBIN" "$HOUSE" shoot "$A3" || exit $?
        elif [ "$A2" = melee ]; then
            "$OPBIN" "$HOUSE" melee || exit $?
        elif [ "$A2" = tick ]; then
            "$OPBIN" "$HOUSE" tick || exit $?
        elif [ "$A2" = aim ]; then
            "$OPBIN" "$HOUSE" player aim "$A3"; RC=$?
            [ "$RC" -eq 3 ] && RC=0   # refused = it would change nothing (already raised or lowered): not an error for a held button
            [ "$RC" -eq 0 ] || exit $RC
        elif [ "$A2" = teleport ]; then
            [ -n "$A3" ] || exit 2
            "$OPBIN" "$HOUSE" player teleport "$A3" || exit $?
        else
            RC=127
            if [ -f "$HOUSE/@.apps/doom/events/$PAGE/event_pkg/pages/page_1/cmd_1.sh" ]; then
                sh "$HOUSE/@.apps/doom/events/$PAGE/event_pkg/pages/page_1/cmd_1.sh"; RC=$?
            fi
            case "$RC" in
                126|127)
                    printf 'fallback %s rc=%s\n' "$PAGE" "$RC" >> "$BOOKDIR/$PLAYDESK/page_log.txt"
                    if [ "$A2" = move ]; then
                        if [ -n "$A4" ]; then "$OPBIN" "$HOUSE" player move "$A3" "$A4" || exit $?
                        else "$OPBIN" "$HOUSE" player move "$A3" || exit $?
                        fi
                    elif [ "$A2" = fire ]; then "$OPBIN" "$HOUSE" player fire || exit $?
                    elif [ "$A2" = turn ]; then "$OPBIN" "$HOUSE" player turn "$A3" || exit $?
                    elif [ "$A2" = use ]; then "$OPBIN" "$HOUSE" player use || exit $?
                    elif [ "$A2" = restart ]; then "$OPBIN" "$HOUSE" player restart || exit $?
                    else exit 2; fi ;;
                *) [ "$RC" = 0 ] || exit "$RC" ;;
            esac
            # D270 (2026-12-22, owner: "turn should not cost a game turn in Doom"): TURNING IS FREE. The monsters do not take their phases after a turn (interim, until the real-time ledger clock of D270 steps 2 and 3).
            MON_PHASES="mon_sight mon_attack mon_chase"; [ "$A2" = turn ] && MON_PHASES=""
            for MP in $MON_PHASES; do
                MRC=127
                if [ -f "$HOUSE/@.apps/doom/events/$MP/event_pkg/pages/page_1/cmd_1.sh" ]; then
                    sh "$HOUSE/@.apps/doom/events/$MP/event_pkg/pages/page_1/cmd_1.sh"; MRC=$?
                fi
                case "$MRC" in
                    126|127)
                        printf 'fallback %s rc=%s\n' "$MP" "$MRC" >> "$BOOKDIR/$PLAYDESK/page_log.txt"
                        "$OPBIN" "$HOUSE" phase "${MP#mon_}" || exit $? ;;
                    *) [ "$MRC" = 0 ] || exit "$MRC" ;;
                esac
            done
        fi
        PS="$BOOKDIR/$PLAYDESK/play_state.txt"
        "$OPBIN" "$HOUSE" project >/dev/null 2>&1
        # 2026-12-01: redraw the board's events after every action, so a dead imp is no longer drawn (the board reads events.txt).
        build_op "$HOUSE/@.apps/doom/ops/+x/hangar_events_op.+x" "$HOUSE/@.apps/doom/ops/hangar_events_op.c" || exit 9
        board_events "$DESK_NOW"
        for k in hp ammo; do
            v=$(sed -n "s/^$k=//p" "$PS" | head -1)
            if grep -q "^$k=" "$ST"; then sed -i "s/^$k=.*/$k=$v/" "$ST"; else printf '%s=%s\n' "$k" "$v" >> "$ST"; fi
        done
        # 2026-12-01 (feel of a shot, 2b): this branch is reached only when the rule op accepted the input (a refused fire exits above), so
        # every fire writes ONE `shot` cue to the desktop's UI cue file (`<CLOCK ms> <pid> <name>`, the marker ui_sound_player reads; /proc/uptime
        # is the same clock as CLOCK_MONOTONIC here). Nothing reads the cue back; the sound is a presentation of the event.
        case "$A2" in
            # 2026-12-01 (RUNTIME-FILE-GROWTH-STANDARD): the line goes through ui_cue_op, which keeps only the newest 200 cue lines; a failed build or write
            # is silent (a cue is presentation, the fire already happened).
            fire|shoot) [ -d "$HOUSE/#.desktop" ] && build_op "$HOUSE/&.widgits/ui-sounds/ops/+x/ui_cue_op.+x" "$HOUSE/&.widgits/ui-sounds/ops/ui_cue_op.c" && "$HOUSE/&.widgits/ui-sounds/ops/+x/ui_cue_op.+x" "$HOUSE/#.desktop/ui_cue.txt" "$(awk '{printf "%.0f", $1 * 1000}' /proc/uptime)" "$$" shot ;;
        esac
        # D266 (the gun kit): the same accepted fire stamps the first-person hand (swing = the 300 ms muzzle flash the engine already draws, kick = the kickback curve from gun_rules.pdl). The engine animates from the stamp's age: no memory, no loop.
        case "$A2" in fire|shoot) stamp_held ;; esac
        [ "$HUUM" = 1 ] && exit 0   # huum: death and the next level write the piececraft window files; not for the clone (restart is the verb)
        case "$(sed -n 's/^status=//p' "$PS" | head -1)" in
            dead) died ;;
            complete)
                # 2026-12-01 (D197): the exit writes the IN | level row (refused if the desk is already changed), then the window follows it.
                if [ "$DESK_NOW" = e1m1_hangar ] && "$OPBIN" "$HOUSE" next >/dev/null 2>&1; then
                    sh "$0" next_level
                    "$OPBIN" "$HOUSE" project >/dev/null 2>&1
                    board_events e1m2_annex
                fi ;;
        esac
        ;;
    kill_event) kill_event "$A2" "$A3" ;;
    revive_all) revive_all ;;
    autosave) autosave ;;
    save_slot|load_slot)
        slot=$(slot_dir "$A2") || exit 0
        if [ "$VERB" = save_slot ]; then
            mkdir -p "$slot"
            map=$(sed -n 's/^map_id=//p' "$WORLD" 2>/dev/null | head -1)
            desk=$(sed -n 's/^desk_id=//p' "$WORLD" 2>/dev/null | head -1)
            mode=off
            grep -q '^mode=on' "$PM" 2>/dev/null && mode=on
            {
                printf 'map_id=%s\ndesk_id=%s\nmode=%s\n' "${map:-doom}" "${desk:-title}" "$mode"
            } > "$slot/book.pdl"
            cp "$ST" "$slot/state.pdl"
            cp "$DP" "$slot/deadpool.pdl"
            printf 'SLOT | n | %s\nSLOT | saved_at | %s\n' "$A2" "$(date '+%Y-%m-%d %H:%M:%S')" > "$slot/meta.pdl"
        else
            [ -f "$slot/book.pdl" ] || exit 0
            map=$(sed -n 's/^map_id=//p' "$slot/book.pdl" | head -1)
            desk=$(sed -n 's/^desk_id=//p' "$slot/book.pdl" | head -1)
            mode=$(sed -n 's/^mode=//p' "$slot/book.pdl" | head -1)
            cp "$slot/state.pdl" "$ST" 2>/dev/null || true
            [ -f "$slot/deadpool.pdl" ] && cp "$slot/deadpool.pdl" "$DP"
            printf 'mode=%s\n' "${mode:-on}" > "$PM"
            set_world_desk "${desk:-title}"
            one_desk "${desk:-title}"
        fi
        ;;
    *) exit 0 ;;
esac
hp=$(sed -n 's/^hp=//p' "$ST" | head -1)
hp=${hp:-100}
if [ "$hp" -le 0 ]; then
    died
else
    case "$VERB" in
        stop_game|save_slot|load_slot|continue_game|kill_event) ;;
        *) autosave ;;
    esac
    [ "$VERB" = stop_game ] || hud_feed
fi
exit 0
