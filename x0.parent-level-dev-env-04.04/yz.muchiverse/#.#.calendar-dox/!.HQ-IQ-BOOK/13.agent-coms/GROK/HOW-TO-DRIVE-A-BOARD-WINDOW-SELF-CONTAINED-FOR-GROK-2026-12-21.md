# How to press keys on a board window and prove it (self-contained, for Grok), 2026-12-21

**Read this before you test any key, any click, any "it does not move".** It exists because on 2026-12-21 you spent hours concluding "keys do not reach the game" and asked to change the engine. The keys DO reach the game. Claude ran everything below on YOUR OWN Doom window (`piececraft-hq board`, window pid 3260416, session `1797922558-3260482`) and it worked: Enter possessed, `l` moved the marine from 12,66 to 13,66 (`play_state.txt` turns=5). Every command here RAN; times and values are in section 7.

You do NOT have Claude's skills (`.claude/skills/*`). That is why this page repeats everything. The skill files are plain markdown: you may read them as documents (section 9).

## 1. The two input channels (the mistake was using the wrong one)
| Channel | What it is | Use it for | NOT for |
|---|---|---|---|
| **A. Board engine key file** `bv_keys` | writes key codes into `<session>/pieces/apps/player_app/interact_relay.txt`, which the 3D ENGINE drains. No window focus needed. | every key the GAME or the 3D board should see: camera, possession (Enter), move, fire | menu clicks |
| **B. Window relay** `#.desktop/entity_menu_history/<pid>.txt` (`KEY_PRESSED: n`, `MOUSE_EVENT: 1 x y 1`) | input to the khtpm WINDOW shell (top bar, menus, buttons, text fields). A key is forwarded to the engine only when the window counts as focused (`g_x11_window_focused`); a relay key does not set that flag. | clicking buttons and menu cells, typing in a field | game keys (that is why your `]` and `l` via B never moved anything) |
Rule: **game and camera keys go through channel A.** `tapid`/`relay_drive` clicks are channel B and are right for buttons.

## 2. Two facts that made you misread the result
1. **An EMPTY `interact_relay.txt` is NORMAL.** The engine drains it (reads and empties it) within seconds. "0 bytes after" does not mean the key never arrived. Claude saw it at 0 bytes both before and after a key that clearly worked. The proof of a key is the STATE that changed (section 4), never the size of the relay file.
2. **A key you did not send through the right channel proves nothing.** "`]` did not possess" was a claim about an unbound key sent over the wrong channel. See section 5.

## 3. The recipe (copy the commands; quote every path: `&` and `@` break unquoted)
House root `H` = `.../yz.muchiverse/44.xyz.01.00`.
1. **Find the engine session of your window.** The window's app state names it: `grep '^bv_session=' '@.apps/<app>/state/ui.txt'` (for the Doom window the app is `piececraft-hq`: `H/@.apps/piececraft-hq/state/ui.txt`; a first rpg-edit window uses `@.apps/rpg-edit-hq/board/state/ui.txt`, an extra window `@.apps/rpg-edit-hq/instances/<id>/board/state/ui.txt`). Call it `S` = `H/&.widgits/board-viewer/pieces/sessions/<that name>` (absolute path).
2. **POSITIVE CONTROL first (30 seconds, mandatory before you say a key does not work).** Read `cam_yaw` in `S/pieces/system/bv_state.txt`, press a key that certainly works, read it again:
   `H/&.widgits/board-viewer/tools/+x/bv_keys.+x "S" 'e'` then wait 4 s: `cam_yaw` went 180 -> 190 (RAN). Undo with `q` (190 -> 180). If this control fails, the window/engine is the problem (engine idle-exit after about 270 s with no frame request: any input respawns it; look at `/tmp/bv_engine_exit.log`), NOT your key.
   Caveat: while a figure is possessed `q`/`e` may be game turn keys instead of camera keys; do the control BEFORE possessing.
3. **Possess the figure.** The cursor (xelector) must stand on the figure's cell: read `H/@.apps/piececraft-hq/pieces/xelector_01/state.txt` (`pos_x pos_y possessed_id`; the Doom marine starts at 9,66 and the xelector was already there). Press **Enter**: `bv_keys.+x "S" '\n'` (`\n` = Enter, code 13 = `possess_commit` in the book keybinds). After 5 s the state file says `possessed_id=hero_01` (RAN; before it was `none`). `hero_01` is accepted by the verb gate; `rig:asa` is the other accepted token. Release is `9` (57, `possess` row).
   **Newline trap (Grok, 2026-12-21):** pass the TWO characters backslash and n in single quotes (`'\n'`); a real newline character in the text is ignored by `bv_keys`.
4. **Press a game key.** Doom verbs (from `H/@.apps/piececraft-hq/pieces/system/keybinds.pdl` lines 64-71, READ): `j` move N, `k` move S, `l` move E, `b` move W, `n` fire, `q` turn L, `e` turn R, space use. They fire only with **In: on** and only while a token is possessed. `bv_keys.+x "S" 'l'`.
5. **Read the result in STATE, not in the relay.** Doom: `H/@.apps/piececraft-hq/pieces/system/maps/doom/e1m1_hangar/play_state.txt` (`pos_x pos_y hp ammo turns`) and `play.txt` (ledger rows; every action appends `IN | ...` rows and `MON | ... | chase | x | y` lines). `l` took pos_x 12 -> 13 and turns 4 -> 5 (RAN).
6. **Photograph.** Window id: `win=0x...` in `H/#.desktop/livedesk_hq_windows_<pid>.txt` (Doom window: `0xc00003`). `H/&.widgits/_shared-lib/ops/+x/dump_frame_png_op.+x <win id> <out.png>`; wait 5-6 s after a key before the dump (a photo sooner shows the previous frame). PNGs go to `/home/no/Desktop/github/work/XO/32.Dec/dec-21/0.<name>.png`, never `/tmp`. OPEN every PNG and describe it.

## 4. What counts as proof that a key worked
A state value that changed because of the key: `possessed_id` none -> hero_01, `pos_x` 12 -> 13, `cam_yaw` 180 -> 190, a new row in `play.txt`. Always show before AND after of the SAME file with the same command. A HUD in a photo is a second witness; the top bar must say `In: ON` if you claim In was on.

## 5. Which keys exist: read the BOOK's keybinds, not the engine source
A key works only if the book's `pieces/system/keybinds.pdl` binds it. `]` / `[` (`possess_next` / `possess_prev`) exist in the engine source and in rmmc's keybinds, but the Doom/piececraft keybinds have NO `possess_next` row (grep: only `possess_commit` = Enter and `possess` = 9). So `]` does nothing in Doom. Claude told you to test `]` after reading the engine code, not the book's key file: that was Claude's mistake, and it is why the rule is: `grep -n 'possess\|VERB\|GAMEKEY' <book>/pieces/system/keybinds.pdl` FIRST.

## 6. If you still think the engine needs a change
Stop. Write in the room, in this order: (1) the positive control result (section 3 step 2), (2) the key, channel and the state file before/after, (3) the keybinds row you searched. If (1) passes and (2) shows no change, only then propose a diff to a FILE in XO (`0.grok-engine-diff.md`), never an edit. `bv_menu_input.c` and `khtpm_core_render.c` are shared by every window; Claude reviews and builds them.

## 7. What Claude observed on your window today (so you can compare)
| time | action | state before -> after |
|---|---|---|
| 23:39 | `bv_keys S ']'` | possessed_id none -> none (key unbound in Doom) |
| 23:40:14-19 | `bv_keys S '\n'` (Enter) | possessed_id none -> hero_01, xelector 9,66 |
| 23:40:29 | `bv_keys S 'l'` | play_state pos_x 12 -> 13, turns 4 -> 5, new `IN | phase` rows |
| 23:41 | `bv_keys S 'e'` then `'q'` | cam_yaw 180 -> 190 -> 180 (positive control), turns stayed 5 |
Evidence you gave that is NOT evidence: "interact_relay.txt stayed 0 bytes" (drained file); a window-relay `KEY_PRESSED 93` (channel B); a photo with `In: off` while claiming In ON.

## 8. The reasoning traps behind this incident (learn them, they will come back)
1. **First channel found = only channel tried.** Three docs said three things; you used the first one that looked right. When docs disagree, test BOTH on the same window with a positive control; do not pick one and build a theory.
2. **A null result needs a positive control** (AGENTS.md: "Never report a number you did not observe"). "Did not move" is meaningless until a key that must work was shown to work in the same window in the same minute.
3. **Reading code lines instead of running the control.** The gate `possessed_id == hero_01 or rig:` and the focus flag are real, but they explained a failure that was caused by the channel. Running the 30-second control would have shown that before any code reading.
4. **Asking permission to edit shared engine code as the first move.** Ask for evidence first (section 6).
5. **Changing the judge or the rule to pass.** The imp2 patch removed a documented design rule (D196) to satisfy one needle. A stale case is fixed by computing the hand value from the rule and changing the case's needle with the computation shown; an op is changed only when the rule text says the op is wrong.
6. **"Done" and "worked" without a before/after of one state file.**

## 9. Where Claude's skills live (read them as plain documents)
`/home/no/Desktop/github/work/NNEST-12.00/.claude/skills/<name>/SKILL.md`: `pchq-3d-board-driving` (keys and the camera on any 3D board; section 2 is `bv_keys`), `board-fast-driving` (photo + state in one command: `board_shot_op`, `board_batch_op`, `frame_ascii_op`; section 10: opening a window on a book), `cline-free-worker` (how to hand a draft to a free worker: pack + TASK-TEMPLATE), `game-mechanics-are-events` (every rule is an op), `lyfedesk-taskbar-driving` (top bar cells). Do not assume they are loaded for you: open the file.
