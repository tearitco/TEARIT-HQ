# Studio SOP: Doom hangar (2026-12-09)

One procedure for this line. The owner plays the hangar. Grok builds the next piece. Claude owns the elevator and the dump-key chunks. A free worker writes a bounded file. A harness says pass or fail. A photo is the only thing that makes a shape RENDERED.

## 1. Where the work stands

| Piece | Status | Proof |
|---|---|---|
| Shape bank checker | DONE as a checker | `shape_bank` 7/7. Commit `1c8bea543`. It does not open the rig file on disk. |
| demon_big | PARTLY | Rig is imp1 times 1.5, body stack 2.7, two horns. `demon_rig` 3/3. Commits `f77f9c110`, `3342a0784`. Not on a map. Status CONCEPT. No photo. |
| Pistol | PARTLY | One box on Asa's right hand (`PART pistol` on `arm_r`, length 0.28) in both the hangar rig and the annex copy. Sprite `@.apps/doom/sprites/pistol.pdl` is the `pistol22` pixels, 16 rows. `pistol_shape` 4/4. Commits `59c24fd59`, `4f290cb06`. Status CONCEPT. No photo. The sprite is not drawn into a hotbar image. |
| Shotgun | OPEN | Numbers only (range 4, damage 15, 1 shell). No verb, no row, no sprite. |
| Flying bullet | OPEN | A shot is still one frozen box for the last action. |
| Mouse-drag look | OPEN | In source. Not in the renderer that is running. |

`grok` was pushed through `1c8bea543`. The demon and pistol commits are local until the next push.

## 2. Who does what

- **Owner.** Plays, looks, and decides. A shape is not done because a file exists. It is done when the owner can see it.
- **Grok.** Scope is the hangar. Writes the hand values before a worker runs. Reads every line that is kept. Commits on `grok` only, path by path. Does not push unless asked.
- **Claude.** Elevator and dump-key chunks. Uses `opencode/hy4-flash-free`. Do not take that model.
- **subq.** `opencode/subq-savant-1.4-free` for a small file with a check. `opencode/flint-40b-free` only if savant is unavailable. One job at a time, niced, 600 second cap. Scratch folder under `/tmp`. No house paths, no network.

## 3. How a phase is finished

1. Read the decision row (D198, D199) and this SOP. Do not rebuild a piece whose harness still passes.
2. Write the hand values yourself. A height, a row count, or an exact file. Include one case that must fail.
3. If the job is a bounded file, fill `TASK.md` from the free-worker template and run subq. Say 25, 50, 75, 100.
4. Judge with a script (`cmp`, `gcc -Werror`, or the harness). Then read every kept line.
5. Install. Declare the file in `state.pdl` as CONFIG. Point the shape row at it. Leave status CONCEPT until a photo you opened.
6. Add a harness case that can fail. Run it fresh. Run `shape_bank` again if the bank changed.
7. Commit on `grok`. Some hangar files are skip-worktree (`state.pdl`, `shapes.pdl`, `rig_asa.pdl`). Clear the flag, commit, put the flag back. Read `git diff --cached --name-only` first.
8. Photograph only when the owner asks to touch the live window. Open the PNG. Then, and only then, flip the shape to RENDERED.

A phase report is five lines: DONE, PARTLY, or OPEN; the commit; the harness name and the pass count; what the photo showed, or that there is no photo; what you did not prove.

## 4. What not to do

- Do not call the bullet a flying body.
- Do not call drag-look live.
- Do not put the demon on the map until a photo of the rig is the goal.
- Do not add shotgun numbers to a RULE row before the verb and the case exist.
- Do not edit `build_camera` or the shared yaw math.
- Do not use hy4 while Claude is on it.
- Do not commit `xyzfs/users`, harness result logs, or binaries.
- Do not `pkill -f prisc`. Do not reset the desktop.

## 5. Next three, in order

1. Photograph `demon_big` and the pistol box, with the owner watching the window. Until those pictures are opened, both stay CONCEPT.
2. Do not rebuild doors or pickups. They already run in `doom_hangar_op` (D200). `doom_hangar_kit` passed 16/16 on 2026-12-09: a closed red door refuses the step, use writes `OPEN | red1`, the key and the clip are ledger rows.
3. Shotgun only as a set: verb, RULE numbers, case, sprite, photo. Not a row by itself. The flying bullet is still open and is not a second shape file.

## 6. Files

- This SOP: `13.agent-coms/GROK/SOP-DOOM-HANGAR-STUDIO-2026-12-09.md`
- Onboard: `ONBOARD-GROK.md` item 2c
- Worker steps: `OFFLOAD-TO-FREE-WORKERS-STEP-BY-STEP-FOR-GROK-2026-12-09.md`
- Sidequest: `SIDEQUEST-DOOM-PAINTING-DETAIL-AND-SHAPE-BANK-2026-12-01-FOR-GROK.md`
- Bank: `&.widgits/concept-bank/data/shapes/shapes.pdl`
- Rigs: `e1m1_hangar/rig_demon_big.pdl`, `e1m1_hangar/rig_asa.pdl`, `e1m2_annex/rig_asa.pdl`
- Sprite: `@.apps/doom/sprites/pistol.pdl`
- Cases in `harness/doom_shapes.pal`: `shape_bank`, `demon_rig`, `pistol_shape`, `shape_path`, `rig_stack`, `sprite_match`, `asa_copy`, `rules_lock` (solid W, damage 10, range 8, melee 2, door red, clip 10), `imp_lock` (imp1 30, imp2 40, imp2 hits for 15, next desk e1m2_annex), `annex_lock` (desk e1m2_annex, facing 1, bolt 30 hp and 10 damage, exit 13,13; the hangar file must fail this one), `concept_lock` (demon_big, pistol and shotgun stay CONCEPT; hero_asa stays RENDERED), `effect_lock` (tracer, flash, hurt and pool stay ENGINE_ROW), `place_lock` (desk e1m1_hangar, facing 2, exit 15,66, next e1m2_annex), `pickup_lock` (red key 9,64, clip 8,64, suit 7,64, stim 10,64), `stand_lock` (imp1 at 11,70 idle, imp2 at 13,62 idle), `room_lock` (secret 4,65, barrel 4,64,10, lift 3,65, switch 4,65 to lift1), `shot_lock` (ammo 1, sight 8, attack range 1). Behaviour of doors and pickups stays in `doom_hangar_kit`.

## 7. Player control (locked 2026-12-09)

Two positions exist. Do not treat them as one.

- The board piece `hero_01` is what the overlay prints. After Enter it read `poss hero_01` and `pos 9,66`. A later photo still printed `9,66`.
- The hangar ledger is `piececraft-hq/pieces/system/maps/doom/e1m1_hangar/play.txt`. Its projection `play_state.txt` read `pos_x=9`, `pos_y=68`, `hp=90`, `facing=N` after one north step. That ledger was already a fight (a shot, then `HURT | player | 100 | 90 | imp1`) before that step.

Keys, checked on this window. Send them with `bv_keys` to the board session named in `doom-pchq/state/ui.txt`. In must be on.

| Key | What it did |
|---|---|
| `y` | `camera_mode=1` on that session. Do not press `f` or `5`. |
| `8` | Selector moved to `9,66`, the hero cell. |
| Enter (`\n`) | `possessed_id=hero_01`. |
| arrow `1003` | Consumed. The hero piece did not move. |
| `j` | North. The ledger appended `IN \| move \| N` and `MOVE \| player \| 9 \| 68`. The overlay stayed at `9,66`. |

The other Doom verbs in `doom-pchq/pieces/system/keybinds.pdl`, not re-fired after the one north step: `k` south, `l` east, `b` west, `n` fire, `q`/`e` turn, space use, `z` restart, `.` tick. `9` releases possession. Do not press it while the hero should stay possessed.

Do not send another move into that ledger until the picture and the ledger are the same position. The rmmc window stays up. Subq does not press these keys.

The play camera for a person or an agent is the engine default, not a pitched experiment. On this Doom window that is `camera_mode=2` (third person), `cam_yaw=180`, `cam_pitch=6`, pan and height 0. `u` selects third person. `f` restores that pitch and the pan. Do not send `f` to the rmmc window.

`hero_place_op` copies `play_state.txt` pos_x and pos_y onto `hero_01` and leaves every other line, including `pos_z`. It refuses a dead player. Harness `hero_place` passed 16/16. It was run once on the open Doom hero: the overlay then read `pos 9,68` and `poss hero_01`, the same cell as the ledger. `doom_event.sh` was not edited. That file already had uncommitted changes on the live tree. The next `j` will move the ledger again and will not move the piece until something calls `hero_place_op`.

The board's actor list is already on the ledger cell. `e1m1_hangar/events.txt` (both the shared book and `doom-pchq`) has `9 68 ... rig:asa`. `hangar_events_op` writes that from `play_state.txt`. It does not move `hero_01`. One `t` on this window set `cam_pitch` from 6 to -25. The photo `/tmp/doom-photo/hangar-look.png` shows the room floor, a brown wall, and a green block. That frame's overlay still said `9,66`. A later frame, `/tmp/doom-photo/hangar-start.png` (2026-12-09), shows the same window with In on, `poss hero_01`, and HUD `pos 9,68,1`, which matches the ledger. The engine follows the possessed token (`bv_render_3d.c` `desk_token_cell`), the same follow rmmc uses. Writing the hero file to `START.txt` (9, 66) did not move that HUD. No pistol is in that frame. The asa row is red (`200 40 40`), so the green block is not that row.

## 8. Learnings the next agent must keep

- The rmmc board is another agent's. Doom lives at `@.apps/doom/doom-pchq`. Do not run `@.apps/doom/open.sh`. It rewrites the shared piececraft world and can push a desk into the rpg-edit world.
- `open_pchq_board.sh` reaps board-viewer sessions that are not in its live list. Launch only with `PCHQ_PKG` set to `doom-pchq`. The board template's projector argument must be `doom-pchq`. If it still says `piececraft-hq`, the canvas stays `no_session=1`.
- The rmmc window pid `3341169` was still up after the Doom window opened. Do not kill it.
- In must be on or window keys do nothing. Apostrophe dumps the PNG. `P` is only the 2D/3D toggle. Do not press `F` or `5` while looking. Do not edit camera equations.
- A shape stays CONCEPT until a photo of that shape is opened. `concept_lock` refuses a flip. The 2026-12-09 hangar photo shows the floor and the minimap, not the demon and not a pistol on a hand.
- Digits 1-9 do not select guns while a rig is possessed. The gun bar is a click. A shot is one frozen yellow box. The bullet does not fly.
- Doors, keys, and clips already run. Proof is `doom_hangar_kit` 16/16. Do not add a second path.
- Subq is `opencode/subq-savant-1.4-free`, one job, scratch under `/tmp`, hand values written first. Read every kept line. A blank line must not stop a scanner. Do not use hy4 while Claude is on it.
- Commits are on branch `grok` from the grok worktree, by path. `origin/grok` is `1c8bea543`. Later commits are local. Do not push unless the owner says so. `state.pdl`, `shapes.pdl`, and the Asa rigs are skip-worktree: clear the flag, commit, put the flag back.

## 9. Timeline (proposed order, not a promised date)

Each phase is one sitting. A phase is not done because the ledger passed. It is done when the acceptance line is true.

| Phase | What | Done when |
|---|---|---|
| 0. Locks and a private window | Text checkers and `@.apps/doom/doom-pchq` | Done 2026-12-09. Tip `59e9c6a23`. Gameplay is not complete. |
| 1. A played view | In on, possess Asa, first person, no `F` | A photo you opened shows the pistol box on the hand, or you write that it does not and leave CONCEPT. Same for the two imps. |
| 2. Hangar completion | Walk, red key, red door, exit cell 15,66, then the annex | `doom_hangar_level2` still passes, and a photo of this window shows the exit cell and the level change. That is gameplay completion of E1M1. |
| 3. Tutorial harness | One lesson in data: five steps, the key, the door, the exit | A harness case that can fail. Completion is a ledger row, not a stored check mark. Do not type digits into an open top-bar menu. |
| 4. mp4 | A short film of phase 2, real frames only | Stills from phase 2 exist first. Then one niced ffmpeg job, on debil if the machine is hot. No generated art. No second board while an engine is starting. |

Shotgun and the flying bullet stay after phase 2. They are not part of the tutorial or the mp4.

## 10. First and second level, playable parity (2026-12-09)

Playable means a person, on this window, walks a level with the keys and the picture changes, and reaches the end. A ledger pass with no new frame is not the end of that level. The two desks are `e1m1_hangar` and `e1m2_annex`. Do not build a second walker. The pages and `doom_hangar_level2` already are the path.

| Step | E1M1 hangar | E1M2 annex | State on 2026-12-09 |
|---|---|---|---|
| Rules and pages | Move, fire, use, key, red door, exit 15,66 | `next` lands at START 2,7; exit 13,13; one imp and a bolt | Ledger harnesses recorded PASS on 2026-12-01 (`doom_hangar_level2` 16/16, `doom_hangar_kit` 16/16). Not re-run today. |
| Open on the start cell | `START.txt` is 9,66. A first world uses it. | `START.txt` is 2,7. | This window's HUD is the token at 9,68, not the start cell. A house reset keeps the ledger. |
| A step changes the picture | One key, the HUD cell changes, the PNG is opened | Same, after the page tab says `e1m2_annex` | Not done. The last opened frame is still 9,68. An arrow did not walk. `j` walked the ledger only. |
| The goal on screen | Key, red door, then HUD 15,66 | HUD at the annex start, then one step, then the annex exit | Not done on this window. An older film named the annex page while the HUD still said 9,66. |
| What stays out | A new key scheme, a new door op, camera equations | A maze, a second enemy, shotgun, a flying bullet | Those are later. The annex is still the 15 by 15 room from 2026-12-01. |

Order from here. Stop when a row's picture is opened.

1. One south step on this window (`k`, the existing verb), then `hero_place_op`, then a new PNG. The HUD must leave 9,68. If it does not, stop and say so. Tried 2026-12-09: `k` and `doom_event.sh hangar move S` were refused (exit 3). The block is imp1 on 9,69. Engine north decreases y, so that imp is south of the player. One `move N` then succeeded: ledger and `events.txt` are `9 67` for `rig:asa`, hp 90. The opened frame `/tmp/doom-photo/hangar-north.png` still prints HUD `pos 9,68,1`. `bv_state.txt` `selector_y` stayed 68. Claude's already-written tip is engine key `8`, not a file edit (`HANDOFF-2026-12-01-FINAL` section 1). One `8` on this Doom session set `selector_y` to 67. `/tmp/doom-photo/hangar-key8.png` shows HUD `pos 9,67,1`. After a verb, place the hero, then press `8` on this window so the HUD catches the new cell. Key `8` alone snaps to the old hero file. Do not press it on rmmc.

### One shown step (the reusable recipe)

Do these four in order. Skip none.

1. `doom_event.sh hangar move <N|E|S|W>` — the existing page. If it prints `refused by a rule`, stop.
2. `hero_place_op` on `play_state.txt` for both `hero_01` and `xelector_01`.
3. Engine key `8` on the Doom board session only.
4. Dump the window and open the PNG. The HUD cell must match `play_state.txt`.

`doom_path_op` only names those pages. It does not walk, does not write the ledger, and does not open a door. A living monster cell is blocked. A dead one is not. North decreases y. Harness `doom_path` was 10/10 on 2026-12-09.

From the live cell 9,66 after the step below, it printed `STEPS | N move_n | N move_n` to the red key at 9,64, and `STEPS | E move_e` six times to the exit 15,66. Run them one shown step at a time. The picture is not done until each HUD is opened.

Shown on 2026-12-09: `move N` from 9,67 reached 9,66. The first key `8`, before `hero_place_op`, left the selector at 67. After the place and a second `8`, `/tmp/doom-photo/hangar-n2.png` shows HUD `pos 9,66,1`. Two more shown north steps landed on the key. `/tmp/doom-photo/hangar-key-2.png` shows HUD `pos 9,64,1`. The ledger has `key_red=1`. The red door is `red1` at 11,64. `doom_path_op` does not know a closed door, so do not follow it through that cell. Shown later the same day: `use` wrote `OPEN | red1`, then east steps reached 15,64. `/tmp/doom-photo/hangar-after-door.png` shows HUD `pos 15,64,1`. South was refused because imp2 stands on 15,65. The exit 15,66 is past that imp. hp is 60. The level is not finished.

### The film recipe

Do not rewrite a lesson file or delete a delivered film. The next version is a new id and a new filename. The three that stay are `hangar_walk_blocked` (the refused step, `0.doom-walk-the-hangar.mp4`), `hangar_walk_cells` (digits in the voice, `0.doom-hangar-to-the-annex.mp4`), and `hangar_walk` (the current shape, `0.hangar-to-annex-words.mp4`). `tutorial_video_op check doom` printed `ok videos=3 series=1 steps=18`.

A tutorial is data, in the shape Claude wrote in `CORRECTION-TUTORIAL-FORMAT-FROM-CLAUDE-FOR-GROK-2026-12-09.md` (commit 4b7cabeb5). `@.apps/doom/tutorials.pdl` has one TUTORIAL, one VIDEO (`v_hangar_walk`, out `XO`), and one SERIES. Each STEP ends with `-`. Each spoken line spells its numbers and has a different Japanese subtitle. `doom_lesson_form_op` fails when a STEP carries a command or the spoken English contains a digit. The sabotage in `doom_lesson` is a line that says "cell 9".

The first film, `0.doom-walk-the-hangar.mp4` (40.045 s), stops on a refused south step and says the level is not finished. It does not reach the annex.

The lesson was rewritten after the exit was stepped. The same six steps now run from cell 9,66 to the annex start at 2,7. `tutorial_video_op check doom` printed `ok videos=1 series=1 steps=6`. `tutorial_film_op make` on `debil@10.0.0.16` wrote `XO/32.Dec/dec-9/grok-d9/0.doom-hangar-to-the-annex.mp4`. The first cut of that film, `0.doom-hangar-to-the-annex.mp4` (36.357 s), spoke digits. After the format correction the lines spell the numbers, and `tutorial_film_op make` wrote a new file, `0.hangar-to-annex-words.mp4`. ffprobe read 37.228 seconds. Steps 1 and 6 are the opened photos (`hangar-arm-spawn.png`, `hangar-exit.png`). Steps 2 through 5 are slides, because the key, the door, the shots, and cell 15,66 were not photographed on the winning run. The older files were not overwritten. Do not hand-roll ffmpeg. `doom_lesson` passed 7/7, including the digit sabotage.

### The picture must show the corridor, not a flat wall (2026-12-09)

Default third person is `camera_mode=2`, `cam_yaw=180`, `cam_pitch=6`. That aim looks down into the floor, so a film frame reads as a wall. `q` and `e` are the hangar turn verbs on this board, so they turn the player. They are not a free camera orbit. `o` (bird's eye) set pitch to -90 and the opened frame was a dark cone (`/tmp/doom-photo/hangar-bird.png`).

The presentation aim that worked: key `u` back to third person, then `t` three times. Pitch went from 6 to -25. `/tmp/doom-photo/hangar-look2.png` shows the corridor, floor in the middle, walls on both sides. Do that before a film dump. Do not press `f`. That returns the aim that looks into the floor. Do not press these keys on the rmmc window. The camera equations were not edited.

### The arm is rmmc's view model (2026-12-09)

rmmc does not draw a gun in third person. `bv_draw_hand` runs only when `camera_mode` is 1, and only when `pieces/system/held.txt` exists. rmmc's driver writes that file from the picked item's GUN row (`shape=pistol` and the rest). Doom had no writer, so the drawer returned immediately. The pistol boxes were already in `bv_draw_hand`. Nothing new was modelled.

What was written, same fields as `held_write`: `item=pistol`, `swing=0`, `kind=` empty, `skin=138,90,58` (this map's rig head), `sleeve=21,22,26` (this map's rig arm), `shape=pistol`. File: `@.apps/doom/doom-pchq/pieces/system/held.txt`. Then key `y` (mode 1 resets pitch to 6) and `t` three times back to pitch -25, yaw 180.

The engine frame (`rgb_frame_3d_overlay.raw`, 931x392) showed the arm and the pistol. The window did not, until `state/pchq/ui.txt` `hb_visible=0`. The in-canvas hotbar covers the bottom of this 392px canvas. rmmc's live canvas is 951x773 (`board_view.txt` on session 1796817007-3341100), so the same model sits above its bar. Do not edit the shared drawer to move the arm while that other board is up. Leave Doom's in-canvas bar hidden so the gun stays in the picture. The bottom LyfeDesk bar is a different strip and stayed.

Opened proof: `/tmp/doom-photo/hangar-arm-spawn.png`. HUD `pos 9,66,1`, Player ON, corridor, arm and pistol in the lower right. `concept_lock` was not flipped. This is the existing view-model boxes, not a new rendered pistol sprite.

### The level is not finished

A restart put the player at 9,66, hp 100, both imps idle. The key and the red door were taken again, and the walk reached 15,64. imp1 then stood on 15,65. Stepping onto that cell is refused. Shooting while an imp is adjacent lets the imp hit on the same page (25 hp a time). The player died at 14,64, hp 0. A later `hangar restart` put the player back at 9,66, hp 100, ammo 50, facing south, both imps idle (11,70 and 13,62).

That attempt finished the hangar. North to 9,64 took the red key. `use` at 10,64 facing east opened `red1`. Both imps were then killed with `hangar shoot` (imp2 north on column 12, four shots, then imp1 south, three shots). A killing shot does not let that imp hit on the same page. The player stepped east to 15,64 and south onto 15,66. The op printed `status=complete`, then the projection was `desk=e1m2_annex`, `pos` 2,7, hp 5, ammo 43, facing east. Annex monsters are idle: imp1 at 10,3 and bolt at 13,13. Do not take another step at 5 hp. One hit ends it.

`/tmp/doom-photo/hangar-exit.png` shows HUD `pos 2,7,1`, Player ON, the arm and pistol, pitch -25. The page tab still says E1M1 Hangar and the debug line still says `doom:e1m1_hangar`. The ledger changed desks. The window title did not.

### The window follows onto the annex (2026-12-09, later the same morning)

`pc_generate_chunk` looks for `doom-pchq/pieces/system/maps/doom/<desk>/map.txt`. If that file is missing it falls back to `game.pdl` desk 1, which is `title`. The first `CONFIRM_SET_DESK:e1m2_annex` written into `@.apps/doom/doom-pchq/pieces/system/widget_cmds/inbox.txt` was consumed and the page became Title. The annex map already lived under piececraft-hq. A symlink `doom-pchq/.../maps/doom/e1m2_annex` points at that folder (one map, not a copy). The same inbox line was sent again. `doom_event.sh` was left as Claude had it.

Opened after that switch: `/tmp/doom-photo/annex-now.png`. The page cell reads `page:e1m2_annex`. The debug line reads `doom:e1m2_annex`. HUD `pos 2,7,1`. First person, yaw 180, pitch -25 (`bv_state.txt` on session `1796824080-3749077`). The arm and the pistol are in the lower right. `held.txt` and `hb_visible=0` were still set. The camera keys were not pressed. The player was not walked. Ledger still alive, hp 5, ammo 43, facing east.

New lesson `annex_arrival` (subq-savant drafted the two files; the comment was corrected so step 2 is named as the ledger). Older lessons were not rewritten. `tutorial_video_op check doom` printed `ok videos=4 series=1 steps=20`. `doom_lesson` verdict `passed=9 failed=0`, including the digit sabotage and `form-ok steps=2`. `tutorial_film_op make` wrote `XO/32.Dec/dec-9/grok-d9/0.annex-page-arrival.mp4`. ffprobe read 12.874 seconds. Step 1 is the opened photo. Step 2 is a slide. The three older mp4s are still in that folder.
2. Keep using the existing pages until the red key, the red door, and cell 15,66. Do not send `j` north again into the imp.
3. The exit's existing `next` must change this window's page to `e1m2_annex` and the HUD to 2,7. Photograph that frame.
4. One step on the annex, photographed. Then re-run `doom_hangar_level2` in a scratch house so the ledger half is fresh.
5. Arrows, only if they call those same pages. Do not add Doom letters to the shared `gamekeys.pdl`. `j` and `n` already belong to rmmc.

Item 3 of that list is the opened frame `/tmp/doom-photo/annex-now.png`. Item 4 stays undone on purpose: at 5 hp the annex is not walked.

### Every play frame is a photo (2026-12-09)

`set_world_desk` now also appends `CONFIRM_SET_DESK` to the doom-pchq inbox, so the open window changes desks only when the script changes desks. A fresh `hangar restart` returned the page to E1M1 Hangar. The same play then walked north, took the red key, used the door, shot until both imps were dead, walked to 15,66, and the exit step alone opened `page:e1m2_annex` at cell 2,7. Health ended at 5, ammo 41. The annex ledger has imp1 idle at 10,3 and bolt idle at 13,13. They show as the two marks on the minimap. They are not in the forward view from the start cell.

Twenty-one window dumps, one per action, are the film `XO/32.Dec/dec-9/grok-d9/0.hangar-every-frame.mp4`. ffprobe read 90.922 seconds. Every step is a photo. The narrator face is `overlay=24:500` and the subtitle starts at x=240, so the portrait sits beside the words and no longer covers the minimap. The older four mp4s stay. `doom_lesson` was `passed=11 failed=0`. The hangar frames look down at the floor (HUD z is -16). The annex frame looks down the room (HUD z is 1). That film is not a walk. The view box did not move. Do not send it as the moving picture.

### A still frame is not a step (2026-12-09)

The rookie mistake is shipping words that say the player walked when the opened picture is the same view. The HUD cell is text. It is not the picture. Before any walk film, run `shot_motion_op cells` on the view box (520,140 to 980,360). A pair whose cell changed and whose `changed=` is under 200 fails. An identical copy of a frame fails (changed=0). Open the first frame, a frame where the count is smallest, and the last frame yourself. `0.hangar-every-frame.mp4` fails this. Do not cut another film from those shots.

The eye follows `possessed_id=rig:asa` only from the events file under `doom-pchq`. `board_events` writes that copy. After the write, relay `126`, then the xelector cell must equal the ledger cell. The HUD `pos` is the session selector. Follow rewrites that selector only when the token cell differs from the eye. On the desk change the eye file can already say 2,7 while the HUD still says 15,65, and the photo is then the wrong cell of the new room. Set `possessed_id` again (the exit cleared it) and move the eye one cell off the token so the next frame pulls both back. A turn in the ledger does not yaw the camera. `q` and `e` yaw by ten degrees and do not change the ledger. Yaw 180 looks north. Yaw 270 looks east. Yaw 360 looks south. Aim along the step before the dump, or a step down an open hall is a few hundred pixels and looks almost still.

A dead imp is pattern 6 (`rig:<id> 0 2 6`). `0 6 0` stores the 6 as a facing, so the body stays standing. The red key is the row `9 64 220 20 30 key` while `key_red` is 0, and it is gone once the key is taken. It draws as a full-height red column, because an unnamed event is a column. It is on screen in the frame at 9,65 looking north, and gone on the next frame. It is not a key card. A card is a named draw. Do not edit the camera equations to get one. Level 1 for another agent is `&.widgits/_shared-lib/harness/doom_level1.pal` (scratch house, the film path, key, both bodies lying, flash then settle, exit, annex). Run it from a tree that has `doom_hangar_op.c` on disk. The grok sparse checkout often does not. Call `project` before the first events check. A copied live `play_state.txt` can already say `key_red=1`, and the key row is then missing.

### The flash was stripped, and that was the wrong fix (2026-12-09, owner)

The owner watched `0.hangar-key-fallen.mp4` (88.756 s, ffprobe) and saw no muzzle flash. That is because the film driver called `hangar_events_op settle` before every dump, including the fire frames. `settle` omits the flash row and the tracer row and does not write a ledger row. The previous cut, `0.hangar-arrival-moves.mp4`, has the opposite bug: the tracer box sat on the eye, so a yellow slab fills the lower view for the whole spoken line. Do not answer "the flash did not go away" by deleting it from the only photo. A sentence holds one photo for several seconds. The fire step's photo must contain the flash. The next photo is the settled one. If one sentence must show both, that step needs two frames. Do not settle the fire frame.

Owner, same day, on the body: hit redness is a flash of the same kind as the muzzle flash (one beat), then a lingering bloody mark whose size follows remaining health. Not the whole body painted red, and not a hole through the body. NOT BUILT. What exists is the 2026-12-01 hurt row, which recolours the whole rig, and the lying row, which is one flat red box. The next writer adds a named mark, smaller than the rig, area from health lost over health full, absent when health is full. A harness must fail if the mark covers the whole rig, and fail if it remains after a heal to full. Do not put that mark in camera C.

### What made this session slow (so the next agent does not repeat it)

- Do not write `selector_x` or `selector_y`. Do not press `8` (it resets the cursor). Digits are game keys while a rig is possessed. Possess with `possessed_id=rig:asa`, write the events file under `doom-pchq` (the window does not read the piececraft copy), then relay `126`.
- After the exit, possession is cleared. If the eye file already equals the token, follow does not rewrite the selector, and the annex photo keeps HUD 15,65. Set possession again and move the eye one cell off the token, nudge, then dump.
- `q` and `e` yaw the camera. `hangar turn L` or `R` changes the ledger facing and does not yaw. `hangar turn W` exits 2. Do not press `f` or `o`. Do not send keys to the rmmc window.
- HUD text is not motion. `shot_motion_op` on the view box, then open the PNG. A film whose words say the cell changed, while the opened view does not, fails.
- Commit on the grok worktree only. `git add --sparse`, then `git commit --trailer 'Agent: grok' -F <file> -- <paths>`. `commit_scoped` re-adds without `--sparse` and fails on these paths. `hangar_events_op.c` can be skip-worktree, so `git status` hides the diff until `git update-index --no-skip-worktree`. Do not switch the live checkout (it is `claude`, and `xyzfs/users` is live data). Do not push.
- `cpu_gate` refuses at die 85 C. Wait with `timeout N tail -f /dev/null`. Never `read -t` on `/dev/zero`.
- `concept_lock` stays. Do not place `demon_big`. Do not add a shotgun row. Do not say the pistol is anything but the view model already in the photos.

The reshoot that passed this gate is `XO/32.Dec/dec-9/grok-d9/0.hangar-arrival-moves.mp4`. `shot_motion_op cells` on box 520,140,980,360 with minimum 200 exited 0. The smallest step was 230. An identical copy of frame 1 exited 3 with changed=0. Opened frames: the start has the green block on the right, cell 15,64 has the two pillars close, and the last frame is the wood annex at HUD pos 2,7 with `poss rig:asa` and two marks on the minimap. `0.hangar-view-moves.mp4` is the cut whose last frame still showed HUD 15,65. Do not use it.
