---
name: board-film-direction
description: Use BEFORE filming or photographing any 3D board page (globe, planet, civ game, a city) for a presentation or video. The measured camera model (free camera sits on its own base cell), the camera director op camdir_op, named shots, the standard controls (goto_cell, End turn stored action, nudge, dump), and the checklist that stops the frame drifting or showing empty space.
---

# Film direction on a 3D board (measured 2026-12-20; full text: HQ-IQ-BOOK `!.PRESENTATIONS-THE-ONE-PLACE...` section 28)

1. **Camera mode 3 sits on `cam_base_x/z`, not on the cursor.** Moving only the cursor or the camera numbers (jump_view, `board_ctl camset`) leaves the base behind: the frame drifts or shows empty space. Use `&.widgits/board-viewer/tools/+x/camdir_op.+x shot <session> x y yaw pitch pan_x pan_y pan_z level` (writes target, cursor, base and camera together; harness case `camdir`).
2. **Named shots on the Earth civ page:** city = `180 -75 0 0 0 -49`; region = `180 -50 0 0 6 -47`; orbit = `180 -60 0 0 6 -20` (yaw pitch pan_x pan_y pan_z level). Level -50 touches the ground, -55 is under the crust.
3. **One shot** = camdir_op, wait 3 s, `bv_keys <session> '~'`, wait 6 s or more, `dump_frame_png_op <window id> out.png` (window by size 1432x692, never by name). A photo sooner than that shows the PREVIOUS frame. Proof the camera followed: the HUD `pos x,y` in the frame equals the target cell. Open every PNG.
4. **Game actions in a film** are the STORED actions of the game bar (`gmbar_0_act` = End turn in `@.apps/rpg-edit-hq/state/game_ui.txt`), run with fork + `execl("/bin/sh","sh","-c",line)`; never wrap them in another `sh -c '...'` (the quotes inside break it). The reusable driver is `@.apps/civ-planet/ops/+x/civ_film_op.+x <house> <window> <outdir> <turns> x,y ...` with `FILM_SHOT=city|region|orbit`.
5. **Never hand-edit a page** to stage a shot: the page is a projection of the ledger; stage through a verb (a ledger row).
6. **Not built yet (design in the doc, 28.5):** hide the HUD and strip, freeze the world, time of day. Say so on screen; do not fake them.
7. A browser-style relay click sometimes only arms a button: run its stored action instead and say that you did.
8. Heavy work (voice, ffmpeg) on debil; see skill `debil-window-presentations`.
9. **MANDATORY (owner 2026-12-20, "or they will be stuck forever"): a film of a game being played must contain a HOW TO START / PAUSE / PLAY section for the viewer, from the GUI, with real frames.** Read skill `game-viewer-instructions` BEFORE planning the shot list; put those shots first. A game film without it is not finished.
