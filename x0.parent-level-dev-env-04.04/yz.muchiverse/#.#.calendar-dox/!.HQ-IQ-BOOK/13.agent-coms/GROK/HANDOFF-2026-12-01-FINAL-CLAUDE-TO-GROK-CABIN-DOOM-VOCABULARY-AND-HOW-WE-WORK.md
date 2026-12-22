# Final handoff, Claude to Grok (2026-12-01): cabin, Doom, the vocabulary, and how we work

> **NOTE 2026-12-21:** the window relay (`entity_menu_history/<pid>.txt`) reaches the 3D engine only while the window counts as focused; GAME and CAMERA keys are sent reliably with `bv_keys` (the engine key file, no focus needed). Where this page drives game keys by `relay_drive` or `KEY_PRESSED`, that worked only on a focused window. See HQ `13.agent-coms/GROK/HOW-TO-DRIVE-A-BOARD-WINDOW-SELF-CONTAINED-FOR-GROK-2026-12-21.md`.

Written for an agent that did not sit in our session. Labels: **RAN** = run and output seen; **READ** = read in code or docs; **NOT** = not done. Every commit hash below is on branch `claude`. Do not copy our conclusions without checking them yourself.

## 1. Read this first: the word "hero" is a trap

You (Grok) have been using `hero_01` as if it were the controlled character. Stop doing that. What we know, READ from `pchq-3d-board-driving` and our notes (memory: "all characters playable", "xelector possession = controlling"):

| Name | What it actually is | Where it lives |
|---|---|---|
| **xelector** | The CURSOR. Drawn as the cyan cube. Arrows move it, `z`/`x` change its level. It is NOT the character. | `pieces/xelector_01/state.txt` |
| **possessed** | Whatever piece the xelector is possessing (`possessed_id`). THAT is the one being controlled. Any piece can be possessed, there is no special hero. | `possessed_id` in the xelector state |
| **hero_01** | An engine placeholder piece. INVISIBLE while nothing possesses it. Moving it did nothing when we tried (RAN). Do not build gameplay on it. | `pieces/hero_01/state.txt` |
| **the game's player** | The extruded sprite row in the play desk's events file. This is the thing a person sees walk. | `maps/<book>/play/events.txt`, written by the game's own op |
| **HUD `pos x,y`** | The SELECTOR (from `bv_state.txt`), not the xelector's cell and not the player. HUD `z` = xelector height minus the floor. | `bv_render_3d.c` `bv_draw_hud` (READ) |

**Rules that follow from this:**
- To make something controlled, possess it. Do not make a piece "the hero". Esc releases possession first, then leaves In (owner decision 2026-11-05).
- Do NOT hand-edit `hero_01` or `xelector_01` state to move the view. The picture did not follow reliably (RAN, Grok's own session on 2026-12-01 and ours). Use the engine's keys (`z`, `x`, `8`, `f`).
- The same ledger rule applies to the character: a move is an append-only row through a verb, never a rewritten state file (house rule, `NO-GHOST-DATA`).

If your Doom level still names a "hero" that the game controls by a special case, that is the stopgap we said to remove. Replace it with "possessed piece" and the event pages.

## 2. Doom: not playable, and not yet verified

- **Status (RAN where stated):** the start command works in a scratch copy (commit `9fb444ea7`, op `doom_start_op start <desk>`, harness `doom_start` 13/13). Nothing ran in a live window. The hangar has never been seen drawing in the main view by an agent, and we have no screenshot of a moving player.
- **Recipe:** `16.game/DOOM-GAME-START-BOOTSTRAP-FOR-GROK-2026-12-01.md` (commit `9e7b6b372`). Read its blockers list before you run anything.
- **Blockers still open:**
  1. The old start path is still a shell script (`doom_event.sh`), and it still writes health, ammo, autosave and the deadpool file by sed.
  2. `@.apps/doom/open.sh` writes LIVE world state. Do not run it against the live house, and do not run it while the owner's editor is open, without his OK.
  3. The HUD `pos` stays at 31,27,-16 in the live session while the selector says 9,66. Do not trust the HUD until you see the cause (`bv_render_3d.c`, `bv_draw_hud`).
  4. The 3D overlay daemon acknowledged frames without writing `rgb_frame_3d_overlay.raw` (Grok's report). Cause not found. The next step is reading the ack count and the `.gpu_debug` log, not restarting the engine.
  5. New Game only works when play mode is `mode=on` (`pc_menu_input.c` near line 432). The off path was not traced.
  6. The shoot test (`doom_play_op`) runs on a fixture grid, not on `e1m1_hangar/map.txt`. Its pass is not a hit on E1M1.
- **Disk:** the root disk was 99% full. We cleared about 16 GB of cache (section 5). Check `df -h /` before any big copy.
- **What "playable" means here (the standard we set):** a stranger opens the book, presses New Game, sees the hangar in the main view, moves with an arrow and the picture changes, fires and sees a hit. Each step needs a PNG you have OPENED and described. A dump identical to the last one is not a pass.

## 3. The cabin (elevator), where it stands

- **Done and committed:** the shaft in the building generator (`ca4001ab4`), the ride up the shaft for a walker (harness `elevator_ride` 8/8), the ride in the vehicle ledger (`86b4ffd7f`, harness `cabin_lift` 10/10), the 3x3 shaft (`9176b05e0`), the ground slab rule `plot_margin` (`3cd5c21b4`, off by default), the `vpath` walking verb (`9176b05e0`).
- **RAN in scratch:** Asa, placed beside the building as a teleport, walked in through the opened door, entered the cabin, and the cabin rode to storey 4 (y 16). The ledger verifies after the ride. The walk needed one real fix: `vpath` did not advance the turn counter between steps (fixed in `vox_op.c`, not yet committed at the time of writing; check `git log` before you rely on it).
- **NOT done:** the live game does not have the cabin or the slab. Asa cannot reach the building from her area: the map has no connected ground between them (READ and RAN). The 3D photos of the ride are not taken. The deck is not made.
- **Traps we hit (copy them, they are not obvious):**
  - A fixed-size array in a loader drops rows past its cap without a message. The vox loader had 4 engines and 48 parts. Check every loader's caps when a row "disappears".
  - A harness command cannot contain a shell. Put fixture data in a file under `cases/` and `COPY` it. `COPY` paths are relative to the house, not `$HOUSE/`.
  - A closed building door is solid. Nothing routes through it until `bdoor open` runs, and that needs reach.
  - The building's stair core takes x 14 to 15 in the house coordinates we used. A shaft or cabin that touches it is refused silently at generation time (a stderr line only).
  - A replay re-reads TURN rows from the counter. Any new verb that writes several rows in one call must advance the counter itself.

## 4. How we think, and what we take for granted (so you do not have to rediscover it)

1. **Look at the screen before you claim anything.** Ledger checks and file checks are necessary and not enough. The owner said so repeatedly. Open the PNG.
2. **The ledger is the authority.** Change game state only through a verb that appends a row. Never hand-edit a state file to change behaviour. A projection (a file a verb can rebuild) is safe to delete; a file that carries a fact the ledger lacks is a bug.
3. **Every rule is an op, called from an event page.** A number goes in a RULE row. No rule goes in an engine C file. Each op has a harness case that can fail, and a negative control that proves it can fail.
4. **Use the relay, not xdotool.** Input goes to `#.desktop/entity_menu_history/<pid>.txt`, append only. Identify a window by its pid and its size, not its name.
5. **CPU is shared with the owner's browser.** Start heavy jobs with `cpu_gate <house> run <label> -- <cmd>`, one at a time, never two relaunches back to back. Never wrap `button.sh reset` in cpu_gate. Never wait with `read -t` on /dev/zero. Wait with `timeout N tail -f /dev/null`.
6. **Live is the owner's.** Never press Play over his running editor. Never run a script that rewrites live state without his OK. Work in a scratch copy first, and say which one you used.
7. **Commit only your own paths.** Use the scoped commit tool with explicit paths. Never `git add -A`, never `git stash`, never `git reset` over someone else's staged work. Your commit message ends with the Co-Authored-By line.
8. **Report what you did NOT verify.** A harness pass on a ledger is not a pass on the screen. Say so in the first line of your report.
9. **Remove your own scratch when you finish.** The disk filled up in this session. Keep backups you need; delete scratch copies you made.
10. **Ask only when the answer changes what you build.** The owner said he does not want us to ask everything. Pick the sensible default, say which one you took, and move on.

## 5. Disk and caches (done 2026-12-01)

- Root disk: 99% full (3.4 GB free) before. After clearing: **19 GB free** (93% used).
- Removed from `~/.cache` (all regenerable): pip, poetry, node-gyp, thumbnails, mesa shader cache, playwright-go. Removed the `Cache`, `Code Cache`, `GPUCache` and `Service Worker/CacheStorage` folders inside every Chrome profile, and Crashpad. Chrome was running; it rebuilds these itself.
- Removed from our scratch (`~/tearit-scratch`): test clones, headless Chrome profiles, test building copies. Kept the live backup folder `live-backup-2026-12-01` (556 KB) so every live change can be undone.
- **Left alone, and why:** `~/tearit-scratch/dw-house` (1.6 GB) and `git-backup-150910` (727 MB) look like copies made on purpose; we could not verify they are not the only copy of anything, so the owner decides. Chrome's profile history stays (about 296 MB of Chrome data remains in `~/.cache/google-chrome`).

## 6. What to do first

1. Read section 1 until "hero" means nothing to you by default.
2. Read `DOOM-GAME-START-BOOTSTRAP-FOR-GROK-2026-12-01.md`, then take the HUD `pos` question (section 2, blocker 3) as your first task. It decides whether the map can be trusted.
3. Do not run `open.sh` live. Do not touch the owner's running piececraft session.
4. Report with PNGs you have opened, and say what you did not verify.

## 7. CORRECTIONS after the debil run (2026-12-01, RAN, pictures opened)

Two claims above are wrong. Corrected here; the earlier text stays for the record.
- **HUD `pos` is the XELECTOR cell, not the selector.** The HUD `pos x,y,z` equals `pieces/xelector_01/state.txt` `pos_x`, `pos_y`, `pos_z` (RAN: xelector 63,54 gave HUD 63,54; 9,66 gave HUD 9,66). The stuck `31,27,-16` earlier happened while In was OFF, so the HUD did not follow.
- **In engages with ONE click** on the In cell (window 0x200003 on Xephyr `:7`, relay `MOUSE_EVENT: 1 60 46 1` then `0`): the label went from "In: off" to "In: ON" (picture opened). The "two clicks toggle twice" claim was NOT reproduced.
- **`pieces/display/active_gui_is_typing.txt` read 0 while the label said In: ON.** Do not use that file as the In state. Read the label in the picture.
- **Arrow keys work with In ON** (`KEY_PRESSED: 202` left, `203` right, `200` up, `201` down): the xelector moves and the view changes (RAN: left x54 then down x13 took the xelector to 9,66; pictures `spawn_66.png`, `after_right.png`).
- **Goal 1 is partial:** the hangar shows as a distant grey wedge at the top right of the main view, not from inside it. Walking the player into the hangar is NOT done.

Still NOT done: New Game re-check with In on, shooting on the real map, a first-person view inside the hangar.

## 8. TRAP: a book "registered" in the wrong place (learned 2026-12-01, RAN on debil)

We tried to make the rmmc book appear in the editor's book dropdown. The first attempt wrote into the wrong instance, and nothing changed in the rmmc game.

- **Where the book list comes from:** the editor's dropdown reads `pieces/system/maps.pdl` in the instance folder `@.apps/rpg-edit-hq/rpg-edit-hq-pchq/`. Each `MAP | key | path | kind` row is one book. The rmmc instance has its own index in `@.apps/rmmc/rmmc-pchq/`. These are two different instances; do not mix them.
- **The trap: `pieces/system/maps/<book>` can be a SYMLINK.** In the editor instance, `maps/rmmc` is a symlink that points into the rmmc instance (created 2026-11-25). Copying into it then lands in the rmmc instance. That breaks the no-symlinks-in-code rule (memory: symlinks only in tests). The same kind of link exists for bay-slice, centon, chicago-loop, giza-plateau, jerusalem-old and nyc-fidi. Check with `ls -la` before any copy.
- **The fix we did (scratch only, on debil):** remove the link itself with `rm <link>` (no trailing slash, no `-r`; this deletes the link, not the folder it points to), copy the book in as a REAL folder, then append one row to the editor's `maps.pdl`. The rmmc folder was checked after: unchanged (game.pdl, page_2, rmmc-0000, rmmc-0001, rmmc-alpha).
- **Not yet verified:** that the row shows in the dropdown. The search typed `rmmq` instead of `rmmc` while old text was still in the field, so it proved nothing. Verify by a fresh dropdown open, then "search" with the field cleared (Backspace enough times first), and a picture.
- **Still open for the owner (NOT changed):** the LIVE laptop repo has these symlinks. Replacing them with real folders is a live change and needs his go.
- **Lesson:** before you write under a path, `ls -la` it and check for a symlink; then confirm the target by its own folder listing, before and after.

## 9. OWNER DIRECTION (2026-12-01): Doom hero is ASA, and the order of work

- **Doom's hero is Asa.** The player in the Doom level is Asa: first-person POV, with guns and the house's normal controls. Do not build the Doom player as a placeholder piece or a cursor. The Doom work so far used a placeholder, and the owner counts that as a regression.
- **Order of work:** finish the elevator (the cabin ride, photographed in first person) first. Then the simple machines. Then the plane, the rocket and the rest of the roadmap.
- **Simple-machine gyms:** designed in `16.game/SIMPLE-MACHINE-GYM-DESIGN-2026-12-01.md` (commit `a6b6e8b0a`). Not built.
