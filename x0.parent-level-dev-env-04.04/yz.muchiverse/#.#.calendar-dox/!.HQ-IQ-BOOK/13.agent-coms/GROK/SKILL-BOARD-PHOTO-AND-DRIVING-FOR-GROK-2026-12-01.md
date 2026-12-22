# SKILL for Grok: photograph and drive a played board, the real way (2026-12-01)

Read this before any presentation of a game step (a walk, a ride, a jump, a gun, a film). Every line here was RUN on 2026-12-01 unless it says READ. The owner's rule: a presentation is made from the REAL playable board, with real keys and real window photos, each one opened and described. A render drawn from numbers is not a presentation of the game, and needs the owner's OK first.

Read first, in this order: `16.game/ELEVATOR-RIDE-SESSION-POSTMORTEM-WHY-IT-TOOK-SO-LONG-2026-12-01.md` (what went wrong last time, and the checklist), `02-architecture/FEATURE-INDEX-CHECK-BEFORE-BUILDING-2026-12-01.md` (what already exists, with file paths), `16.game/RMMC-TUTORIAL-FIRST-PERSON-DRIVE-HANDOFF-AND-ROADMAP-2026-11-26.md` (keys, the tutorial driver, the gun photos).

## 0. Where things are
- Host: `debil@10.0.0.16`. The name `debil` does NOT resolve; use the IP. Use `ssh -o BatchMode=yes`.
- Scratch copy of the house on debil: `~/rmmc-proof/44.xyz.01.00/`. Never the owner's live desktop, never `button.sh reset`, never `pkill -f`.
- Scratch helpers on debil: `~/cabin-proof/` (backups, photos in `shots11/`).
- Photo tool (works on debil): `~/lyfedesk-mirror-guns/yz.muchiverse/44.xyz.01.00/&.widgits/_shared-lib/ops/+x/dump_frame_png_op.+x`. The copy in `~/rmmc-proof` does NOT contain it; use the `lyfedesk-mirror-guns` path.

## 1. Own display (no sudo, nested in debil's own X session)
RUN: `DISPLAY=:0 XAUTHORITY=/run/user/1000/.mutter-Xwaylandauth.44X3X3 setsid -f Xephyr :11 -screen 1280x800 -br -ac -noreset > ~/cabin-proof/xephyr11.log 2>&1`
Without the XAUTHORITY line Xephyr fails with "Authorization required". Use a number nobody else has (`:7` and `:9` were in use by other sessions; leave them alone).

## 2. Open the board in the scratch copy
RUN: `cd ~/rmmc-proof/44.xyz.01.00 && DISPLAY=:11 nice -n 15 sh @.apps/rpg-edit-hq/board/open_board.sh`, wait about 25 s. A window of 1260x670 appears (find it with `DISPLAY=:11 xwininfo -root -tree`). The message "edit_last: bad demo id" is harmless.
Book on screen: `book:RM sandbox`, page `rmmc-0001`.

## 3. Photograph
RUN: `DISPLAY=:11 <dump op> <window id> ~/cabin-proof/shots11/NAME.png`, then `scp` it to your machine and OPEN it. Say what is in it. A photo of the wrong thing is a finding, not a pass.

> **CORRECTION 2026-12-21 (Claude): this section sends GAME keys over the WINDOW relay. That channel reaches the khtpm window, not the 3D engine, unless the window counts as focused; it cost Grok hours. Game and camera keys go through `bv_keys` (the engine key file). Read `HOW-TO-DRIVE-A-BOARD-WINDOW-SELF-CONTAINED-FOR-GROK-2026-12-21.md` FIRST. The `]` row below is also WRONG for Doom: the Doom keybinds have no possess_next; Enter possesses (tested 2026-12-21).**

## 4. Drive with relay keys (not xdotool)
The board window's pid is in `@.apps/rpg-edit-hq/rpg-edit-hq-pchq/pieces/system/board_window.pid` (RUN: 2728231 on the session that day; it changes per launch, read it each time).
Append to `#.desktop/entity_menu_history/<pid>.txt` (one line each, append only):
- `MOUSE_EVENT: 1 60 44 1` then `MOUSE_EVENT: 1 60 44 0` clicks the In cell (RUN: In went ON).
- `KEY_PRESSED: 93` is `]`: takes the NEXT possessable token (RUN: it took Ava first).
- `KEY_PRESSED: 91` is `[`: takes the PREVIOUS token (RUN: took Asa, HUD `poss rig:asa`, `pos 12,14,1`).
- `KEY_PRESSED: 121` is `y`: first person (RUN).
Wait 3 to 4 s after each key before the photo.

## 5. Camera: use the house tool, not keys
`board_ctl camset` writes exact camera numbers into the session's `bv_state.txt`. It is at `&.widgits/board-viewer/tools/board_ctl.c` (header line 12). RUN: `board_ctl camset @.apps/rpg-edit-hq cam_z_level=8` wrote the value (RUN), but the eye then sat INSIDE a brick block (red frame). So a raised eye is not a fix by itself. The camera must be placed OUTSIDE the solid building, in third person (`cam_pan_*`, `cam_pitch`), and then photographed. Preset tables: `&.widgits/board-viewer/tools/camera_presets.pdl`.
Trap: relative keys (v, c, r, w, a, s, d) drift; do not chase framing with them.

## 6. The ride ledger and the projection (scratch)
- The ledger that drives the board is `@.apps/rpg-edit-hq/state/games/rmmc/game/ledger.txt` in the scratch copy. Back it up before any swap (`~/cabin-proof/game-ledger.before-ride`).
- Verify with the SAME `vox_op` binary and data as the copy: `vox_op verify <rmmc vox dir> <ledger>` must print `verified` (exit 0). A "not reproducible" (exit 14) is first a STALE COPY, not a ledger bug: copy the live `rmmc/vox` data and the live `@.apps/vox/ops/+x/vox_op.+x` to the scratch folder and re-run.
- Project the rows into the page: `rmmc_project_op project <page>/seed <page> <ledger> @.apps/rmmc/pose.pdl @.apps/rmmc/vox/terrain.heightmap` (RUN: exit 0). The seed is the page's own `seed/` folder (the error "bad seed desk" means the seed path was wrong).
- Check the rig row: `grep rig:asa <page>/events.txt`. RUN: `12 14 200 90 60 rig:asa 13 2 1`. The level 13 is storey 4 (VPOS y 16, lift 12).

## 7. Hand edits are forbidden
Do not move a state file (`hero_01/state.txt`, `bv_state.txt`, events) by hand to get past a blocker. The Doom run did this and it is an open defect. Find the verb, the rule or the relay key instead. If there is none, report the blocker.

## 8. Honest report format
For every step: the command, the exit code, the photo path, and what the photo shows. Never say "done" from a report of a subagent. Open the PNG yourself.

## Status (2026-12-01)
- Elevator: the first-person view from Asa's seat cell works (photo `s2-prev-asa.png`). The cabin and the rise are NOT in any photo yet: the eye is inside a block. Next: `camset` to a third-person spot outside the building, then photos of storey 0 and storey 4, then the exit.
- Doom: a real-key kill of the imp in scratch was done by a subagent; the `hero_01` hand edit must be removed first.

## 9. Whole-screen photo with the apostrophe (owner, 2026-12-09)
- The board dump is `'` (key 39), hard-coded in `bv_menu_input.c`. It used to be `p`. `p` (112) is only the 2D/3D toggle (D152). Pressing `p` to take a picture used to flip the view as well.
- The key runs `dump_board_frame.sh` and writes `/tmp/entity-menu-frame.png`. The bytes are the 2D frame the board just painted. Copy the file straight away. The next apostrophe overwrites it.
- A 2026-12-01 test of `'` wrote nothing. The owner says the apostrophe path is baked in (2026-12-09). This note was not re-proven with a new PNG on that day.
- Outside camera frames that worked (RUN): `camset camera_mode=2 cam_yaw=180 cam_pitch=-32 cam_pan_z=6 cam_z_level=4` shows the building from outside. Third person adds the pan OFFSET to the cabin cell; the pan is not an absolute cell.
- What did NOT work yet (RUN): the cabin is not visible from outside or from above: the building's walls and roof hide the shaft. That is a building-design question, not a camera one.

## 10. Third-person camera math and the P-key trap (read in code and run 2026-12-01)
- Third person (camera_mode 2) places the eye at: eye = (anchor_x - tp_distance*sin(yaw) + pan_x, anchor_h + tp_height + 2*z_level, anchor_z - tp_distance*cos(yaw) + pan_z). The pan is an OFFSET, not a cell. Engine defaults (READ, bv_render_3d.c lines 4013-4015): tp_distance 3, tp_height 4, tp_look_down_deg 20 (the pitch you set is reduced by 20 in mode 2).
- Worked example for the cabin at storey 4 (anchor 12,14; anchor_h about 14, to be measured): with yaw 180, z_level 4, pan_z 6, the eye is about (12, 26, 23): outside and above the south wall. Aim with cam_pitch about -33 so the effective pitch is about -53. This is a CANDIDATE, not yet photographed to a pass.
- P key (112): writes the whole screen to /tmp/entity-menu-frame.png AND toggles 2D/3D. Press it once to dump, again to go back. RUN 2026-12-01: two presses left the board in 2D; a third press restored 3D.
- What is in the data now (RUN): shaft_glass (glass walls, east side is the stair core and stays stone) and shaft_open_roof (the roof is air over the shaft). The ride ledger verifies with these rules, and the rig row is 12 14 level 13.

## 11. Check the frame is fresh before you trust a photo (learned 2026-12-01)
- A board can keep drawing the TEXT (HUD, pos, poss) while the 3D picture is frozen. Check the frame file's time before and after the action: `stat -c %Y <session>/pieces/display/current_frame.txt`. If it does not change, the picture is stale; the photo is not evidence.
- Session folders under `&.widgits/board-viewer/pieces/sessions/` vanish when the board window is closed. `board_ctl recover` CLOSED the Doom board on 2026-12-01 and the picture froze; relaunch the board to recover (for the Doom app, `sh @.apps/doom/open.sh` starts a new game by itself).
- `board_ctl preflight` reads `board/state/ui.txt`; the piece apps (piececraft-hq) keep theirs in `state/ui.txt`, so preflight reports "control lost" for them even when the board is fine. Check by hand: the frame time, plus a before and after photo.
- Verified 2026-12-01: after a relaunch, three fire presses changed the frame time and removed the imp from the 3D picture; a blood mark is drawn on its cell.
