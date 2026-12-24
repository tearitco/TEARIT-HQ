# Claude's learnings and wisdom, the huum controls night (2026-12-24)

Written for the owner and for the next agent. Every item says what it cost or saved. RAN = I saw it; READ = I read code; NOT SEEN = open.

## 1. What worked (keep doing)
- **Read the state file the thing really uses, then photograph.** Four "it is broken" reports each had a different cause, found only by reading the right file: nobody possessed (the page, not state.txt, decides in a page-bound window), arrows dead (In: off), a Doom-path body judged by the cursor file instead of `play.txt`, relay letters dropped (X focus gate).
- **One page, one data line, one tiny engine hunk.** `auto_possess=` in cells.txt (14 lines of engine), `hud.pdl` for the hotbar, `huum_enter` verb plus a page_change hook op for "drop me in". No per-game C in shared files.
- **A harness case with hand values and a negative control for every fix** (`huum_glass`, `huum_hud`, `huum_enter`, `huum_electric`, `huum_interior`): they caught three of my own mistakes (the glass count, a capitalised page label, an empty session marker that would have restarted the game on every page change).
- **Use the engine's own features before inventing:** glass and mirror were already cell shapes 6 and 7; my first geom3d panes floated and were opaque.
- **Cheap workers for reading, me for judging:** a Haiku worker produced a correct 19-row test matrix and found the Doom-path fact in 3 minutes; Grok's read-only CPU sweep and relay explanation were right. Their code drafts were mostly comments: I wrote the code and read every line.
- **Commit by pathspec; for a file with another agent's hunks, stage a blob** (`git show HEAD:./f`, apply only my edit, `git hash-object -w`, `git update-index --cacheinfo`).

## 2. What failed or cost the most (avoid)
- **Testing in the window the owner is looking at.** I pressed camera keys in his window and left his view "upside down off the map". Use a NEW window for tests, say which one is his, close mine by exact pid.
- **Judging the mechanism, not the picture.** "The key works" (state changed) was wrong three times. Open the PNG.
- **Relay letter keys are not real keys:** `KEY_PRESSED: 117` needs Interact armed AND X focus; fixed in `khtpm_core_render.c` (a relay key now counts as focused when Interact is armed). Arrows and digits always passed, letters did not: that false negative cost an hour.
- **Hook arguments are split at spaces and carry the page LABEL** ("Interior", capital). Match case-insensitively by prefix like `huum_life_op`.
- **Default package vs instance:** with no other board window open a new window uses the DEFAULT package, whose `board/state/ui.txt` sits beside the package, not inside it. Look at both.
- **A page change clears possession:** re-arm the auto-possess when the page changes.
- **Eye height on a sunk island:** the camera anchor ignored the sink while the body used `lift = -zs`: first person floated. Camera and body must use the same lift rule. Only `event_lift=2` desks take the new branch (rmmc unchanged).
- **Glass off by one:** wall W is 3 high (levels 0 to 2), window X is a 1-high sill (level 0): open levels are 1 and 2, not 2 and 3.
- **Heavy things at once:** a compile, two windows, two orphan engines and a poll loop made the CPU feel throttled. Orphan `bv_render_3d --daemon` processes of closed windows (deleted session folders) must be killed by exact pid; never leave windows open.
- **After `huum_interior_op build` run `hangar_events_op` and `huum_mesh_op`,** or the trees, animals, marine and people vanish.

## 3. Recipes
- Drop in: hook `huum_enter_op` (page_hooks.pdl) runs `doom_event.sh huum_enter` once per engine session: archive play ledger, START row, project, events, bodies, held=hand, In on if off, first person.
- Test a window: new window; `CONFIRM_START_MAP:huum`, 18 s, `CONFIRM_SET_DESK:interior` in `<pkg>/pieces/system/widget_cmds/inbox.txt`; read `<pkg>/pieces/xelector_01/state.txt`, `bv_state.txt`, `play.txt`; `dump_frame_png_op`; open it.
- Skill to read first next time: `.claude/skills/user-control-troubleshooting/SKILL.md` (matrix + traps).

## 4. Status at the end of the night
Seen on a new window: possessed on open, bare-hand first person at human eye level on the ground (walls at eye height), hotbar shows only `hand`, relay `u`/`y` change the camera, arrows move the body with In on, glass is a translucent block in the wall (owner sees windows, not yet in the openings: fixed to levels 1 and 2, close-up NOT yet photographed).
NOT SEEN / NOT DONE: first person is still the engine's voxel arm view-model (owner wants the body's own arms and a pinned head eye: Grok jobs F1 to F3); click-to-possess and residents in the bars; the controls HUD legend (job K); power, climate, postal ops; the `?` tutorials cell; alpha/beta copies; rmmc regression after the renderer change (cases named in the skill, not yet run as a batch).

## 5. Why first person was slow to get right (the honest part, late 2026-12-24)
First person is the control the owner feels most, and it was the slowest: five separate causes stacked, each hiding the next. (1) the eye height came from a cursor level tuned for Doom, so it floated on the sunk island; (2) the MakeHuman twin of the possessed body filled the view from inside its head (sky only); (3) a walk-clock stamp in the events index was read as a floor level, throwing the body 38 million blocks up after the FIRST step (the owner found it, my photos were all of a body standing still; see HOUSE_CODE_PITFALLS.md); (4) the body faces its last step, not the camera, so arms pointed sideways; (5) the rig's arm rotation sign and pivots are not obvious, and a window keeps its engine and rig files, so each guess cost a 2.5 minute new-window cycle.
STATE NOW (seen): the eye is pinned to the possessed body's head (`eye=80.50 2.59 80.20`, human height, ground and walls in view, hotbar `hand`, no pistol). NOT DONE: the body's own arms are not visible yet (the engine reports them posed forward at shoulder height, x +-0.15, but no pixels show: unexplained); walking three steps in the last test did not move the marine, so the stamp fix is built but its walking proof is NOT seen.

## 6. Added very late (2026-12-24): what the last hours taught
- **Measure the key, not the belief.** Every claim about the look keys was wrong until I sent each key and read `cam_yaw`, `cam_pitch`, `cam_pan_x` and `eye=` before and after. Then the owner asked for the same thing on the HUD (last key + the action), which is the right tool: it makes the next "it does not respond" a 10-second diagnosis instead of an hour.
- **Announce your own driving.** The owner watches while I open a new window and press keys; a silent script looks like a crash. `banner_op` prints every step on the HUD.
- **Alpha and beta are data, not code.** One op variable (`HUUM_VARIANT`) and two data folders; the harness case proves the data differs (negative controls) and two opened photos prove it is on screen. What is NOT proven: beta auto-possess, inside-room photos, labels.
- **Still not done (said plainly):** visible first-person arms, pad stick, rmmc regression batch, click-to-possess, power/climate/postal ops.
- **Control experiment saved me again (arms).** I nearly reported "arms visible": the picture had hands. Changing the pose three times and getting the same bytes showed they were another feature's overlay. A visible object proves nothing until a change to its cause changes the picture.
