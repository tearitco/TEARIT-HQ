# Tmojio play test: the tester's report and repeatable steps (2026-12-28)

## Tmojio play test, 2026-12-28 (window 0xc00003, pid 282863, page "tactics")

Result: **6 PASS, 1 FAIL, 1 NOT TESTED.** Photos are in this folder.

| # | Check | Result | Photo | What the photo shows |
|---|---|---|---|---|
| 1 | Right-click a monster opens its menu | **PASS** | 01a_rclick_enemy.png | Real right-click on the buddy's leaf: its menu opened (Where it can go, Boop it, Voice off). Own monsters not right-clicked. |
| 2 | Right-click or Esc cancels move squares | **FAIL** (Esc) | 02a, 02b (right-click); 02c, 02d, 02e (Esc) | Real right-click on an empty square cleared the squares (02a to 02b). Real Esc did not: they are still there in 02d and in the later 02e. |
| 3 | Your team at the bottom | **PASS** | 07a_new_game.png | Blue at the bottom, orange at the top. |
| 4 | Newest message readable | **PASS** | 07a_new_game.png, 07b_squares_before_new.png | The new message is at the bottom of the side panel, fully readable. |
| 5 | Level and points on your team lines | **PASS** | 07a_new_game.png | "flame *** Lv1 (0/3)" and the same for the other three. |
| 6 | Finished game says who won and how to restart | **PASS** (one case) | 06_game_over.png | "Out of time! The buddy wins", "The buddy won. Press New game", and a New game button. A player win and a win by putting monsters to sleep were not tested. |
| 7 | New game starts clean | **PASS** | 07b_squares_before_new.png, 07c_new_after_squares.png | New game started while squares were shown: no squares left. |
| 8 | Spoken order moves the right monster | **NOT TESTED** | none | Voice checks skipped, as the task says. |

## Esc failure (check 2)
- Reproduce: take a monster, open Move, press Esc with the game window focused.
- The window received the key: `KEY_PRESSED: 27` is the last row seen in `#.desktop/entity_menu_history/282863.txt`.
- The game driver reads Esc from the board session's `pieces/keyboard/history.txt`. That file was still dated 17:59, before the test.
- Likely cause (inferred from the above and the driver source, not proven): the window does not pass Esc on to the session.
- Limits: tried once, with an xdotool key press, on squares opened by the `cmd_move` command. Esc after opening the squares with a mouse click was not tested.

## Also seen
- 07a: a thin cursor frame sits on the leaf (slime) while the flame is the active monster. 07c, a later new game, has it on the flame.
- 06: the bottom "New game" strip covers part of one of your monsters.

## Not covered
- Relay right-click: not tried in this run.

## State left behind
- I started new games, so the finished game in 06 is no longer the current one.
- The last game was left with move squares open and your clock running (2:25 in 02e), so it may since have ended on time.
- Voice orders were ON when I started; I did not change them.

## Steps
## How to repeat the test

The window id, pid and session folder change between runs. Check them first. Ask the person at the machine before the first xdotool command, and ask them to keep off the mouse and keyboard.

### Setup
```bash
cd /tmp/gp/emma-window/tester
H=/home/no/Desktop/github/work/NNEST-12.00/x0.parent-level-dev-env-04.04/yz.muchiverse/44.xyz.01.00
G="$H/@.apps/rpg-edit-hq/state/games/tmojio"
C="$H/@.apps/tmojio/ops/+x/tmojio_ctl.+x"
D="$H/&.widgits/_shared-lib/ops/+x/dump_frame_png_op.+x"
W=0xc00003
pgrep -af 'khtpm_core_render.*piececraft-hq'; xwininfo -id $W
```
The picture lags, so wait about 15 s before every photo, and open every photo.

### Check 6 (needs a finished game; this run found one already finished)
```bash
"$D" $W "$PWD/06_game_over.png"
```

### Checks 3, 4, 5, 7
```bash
"$C" new "$G"; sleep 15; "$D" $W "$PWD/07a_new_game.png"
"$C" take_0 "$G"; sleep 2; "$C" cmd_move "$G"; sleep 15; "$D" $W "$PWD/07b_squares_before_new.png"
"$C" new "$G"; sleep 15; "$D" $W "$PWD/07c_new_after_squares.png"
```

### Real right-click helper
Window coordinates equal photo pixels. It puts the pointer back afterwards.
```bash
cat > rclick.sh <<'EOF'
##!/bin/bash
eval "$(xdotool getmouselocation --shell)"; OX=$X; OY=$Y
xdotool mousemove --window 0xc00003 "$1" "$2"; sleep 0.3
eval "$(xdotool getmouselocation --shell)"
if [ "$WINDOW" != "$((0xc00003))" ]; then echo "ABORT: another window is under the pointer"; xdotool mousemove "$OX" "$OY"; exit 1; fi
xdotool click 3; sleep 0.5
xdotool mousemove "$OX" "$OY"
EOF
```

### Check 1
```bash
bash rclick.sh 403 160 && sleep 14 && "$D" $W "$PWD/01a_rclick_enemy.png"
```

### Check 2, right-click
```bash
"$C" take_0 "$G"; sleep 1; "$C" cmd_move "$G"; sleep 14; "$D" $W "$PWD/02a_squares_shown.png"
bash rclick.sh 800 350 && sleep 14 && "$D" $W "$PWD/02b_after_real_rclick.png"
tail -4 "$G/driver.log"     # expect "pick button 3"
```

### Check 2, Esc
```bash
"$C" cmd_move "$G"; sleep 14; "$D" $W "$PWD/02c_squares_before_esc.png"
PREV=$(xdotool getactivewindow)
xdotool windowactivate --sync $W; sleep 0.5
[ "$(xdotool getwindowfocus)" = "$((W))" ] && xdotool key Escape
sleep 0.5; xdotool windowactivate "$PREV"
sleep 14; "$D" $W "$PWD/02d_after_real_esc.png"
"$D" $W "$PWD/02e_esc_still_later.png"   # taken later, to rule out lag
```

### Where the Esc went
```bash
tail -6 "$H/#.desktop/entity_menu_history/282863.txt"      # KEY_PRESSED: 27 was here
S=$(grep -m1 '^bv_session=' "$H/@.apps/rpg-edit-hq/board/state/ui.txt" | cut -d= -f2-)
ls -la "$S/pieces/keyboard/history.txt"; tail -5 "$S/pieces/keyboard/history.txt"   # not updated
```

### Check 8
Not run (voice checks skipped).
