# Doom hangar: what is there, what is missing, and the roadmap (for Grok, 2026-12-01)

Labels: **RAN** = run today, result seen. **READ** = read in code or files today. **OPEN** = not done. **DECIDE** = the owner decides. Scope: the Doom hangar only. Elevator and the dump-key chunks belong to Claude.

## 1. The owner's questions, answered short
- **Enemy sprites?** Not yet. The one enemy (imp1) is a box rig (six coloured boxes, `rig_imp1.pdl`), and that is enough for the turn-based loop. Sprites come after there are at least three enemy types, and then through the skin method (`rig_<name>.skin.csv`, the precedent is `rmmc`). READ.
- **Music (random MIDI)?** Yes later, but blocked today. RAN: the Doom folder has no audio file at all. READ: there is no MIDI synth on debil (`fluidsynth`, `timidity` missing; `ffmpeg` missing there too; no sudo, so installing needs the owner). Needs a decision on the source of the MIDI files (see section 5).
- **Gunblasts?** Missing. The shot is a tracer line and a blood pool only. There is no muzzle flash and no sound. READ. The house already has a sound player: `&.widgits/ui-sounds/ops/ui_sound_player.+x` (READ), so a shot sound is cheap.
- **What is the Doom setup missing?** See section 2.

## 2. What exists (READ or RAN), and what is missing
| Piece | Exists | Missing or weak |
|---|---|---|
| Map | E1M1 hangar, 108 rows (READ: `e1m1_hangar/map.txt`), spawn 9,66, exit at 15,66 (READ: `rules.pdl`) | one room; no doors (only the `solid` rule), no second level, no keys |
| Player | Asa as a box rig (`rig:asa`), possessed from the board, first and third person (RAN, photos) | no animation beyond the rig's step; no health bar graphic |
| Enemies | one imp (`MONSTER | imp1 | 11 | 70 | 30 | idle`), hp 30, sight 8, attacks adjacent for 10 (READ: `rules.pdl`, RAN: kill in 3 shots) | one enemy type; no death pose; no hit flash |
| Weapon | pistol: range 8, damage 10, one ammo per shot (READ: rules), tracer line and blood pool in 3D (RAN) and 2D (RAN, commit f96608658 draws events) | no muzzle flash, no sound, no reload |
| Rules | 9 RULE rows, all numbers in data; every player verb is an event page (commit 6d034d181, decision D195) | the monster phase is still inside `doom_hangar_op.c` (one rule op, not split into pages); the start path is still shell (`doom_event.sh`) |
| HUD | health and ammo mirrored from the ledger into `state.pdl`; death (`died`); completing the exit (`next_level`) (READ) | `next_level` leads nowhere (no second desk) |
| Views | 3D, 2D flat (fixed, f96608658), a 2x2 toggle on Shift+P with panes a and b (commit fe729b257, RAN) | panes c (HUD text) and d (play state) are the subagent's current job |
| Rig files | `rig_asa.pdl`, `rig_imp1.pdl` exist on debil's scratch desk (RAN) | DONE 2026-12-01 (commit a87ade74c): copied into the repo desk folder, sha256 checked against debil, declared CONFIG in @.apps/doom/state.pdl. PROVENANCE (READ): no current op writes them; the Doom asa rig differs from the rmmc asa rig; origin of the imp rig is unknown. Treat them as hand-written data from now on. |
| Harness | `doom_hangar` (6 cases, all PASS on fresh verdicts today), `doom_pages` (9, PASS), `doom_hangar_gate` (7, PASS earlier) | no harness case yet for sound, flash, second monster, doors, pickups |

## 3. The roadmap (in order; each step has an acceptance test)
**Step 0 (now): the 2x2 panes c and d.** In progress by a subagent. Acceptance: photos opened, the HUD and monster numbers match `play_state.txt`, frame time changes, Shift+P back to single view is a control. Then commit each pane separately.

**Step 1: make the repo complete. DONE (a87ade74c).** The rig files are committed as CONFIG in the desk. Acceptance: a fresh copy of the repo renders the imp and Asa as boxes (photo) and `doom_hangar` still passes. Decide first whether the rig file is hand-written data (yes: CONFIG) or generated (then it must be a PROJECTION declared in `state.pdl`).

**Step 2: feel of a shot (gunblast).** One-tick muzzle flash at the shooter's cell (an event row `flash`, drawn for one action, from the projection's `shot_len`), and a shot sound through `ui_sound_player` (a generated short tone, no sample files). Hit flash: the imp's rig turns red for one action on a `HURT` row. Death: the imp's rig lies flat (a `dead` pose row). Acceptance: 2D and 3D photos before and after, each opened; `doom_hangar` and `doom_pages` still pass; a new harness case that the flash row appears after `fire` and disappears after `move` (can fail).
**Step 2 status (2026-12-01, claude):** (a) muzzle flash: DONE. Derived `last_action` (none, move, fire) in the replay projection; `flash` row at the shooter's cell on the muzzle side only after a fire; harness `doom_flash` 18/18 PASS, sabotage `-DDH_MUT_STICKY_LAST` keeps the flash after a move and the absence check FAILs. Photos (3D, opened): `a2-flash-after-fire-marker-bumped.png` (yellow flash box at Asa's muzzle, tracer south), `a3-no-flash-after-move-E.png` (no flash, no tracer after one move). Caveat found: the 3D picture only re-renders when `bv_screen_changed.txt` grows; photos taken without a bump showed a stale frame. (c) hit flash: DONE. Derived `last_hit` in the replay; a `hurt:<id>` row on the hit monster's cell after a fire (one action: a move clears it); bv_render_3d recolours the rig on that cell red (255,32,32). Harness `doom_hurt` 26/26 PASS, sabotages `-DDH_MUT_NO_HIT_MARK` (no row) and `-DDH_MUT_STICKY_HIT` (row kept after a move) make the checks FAIL. Photos (3D, opened): `c1-before-hit-imp-normal.png` (dark red imp), `c2-after-hit-imp-red.png` (imp all bright red, HIT 30 to 20), `c3-after-one-move-W-no-red.png` (back to dark red). Caveat: the normal rig is already red-brown, so the flash is a brightness change, not a new hue. (d) death pose: DONE. A dead monster keeps its pool and gets `rig:<id> x y ... 0 6 0` (pose 6, no STATE row = rest pose); bv_render_3d BV_RIG_POSE_LYING flattens the six boxes onto the floor along the facing (height 0.12, figure length 1.8 blocks scaled to 0.55 of the cell). Harness `doom_dead` 16/16 PASS (the lying row and the pool on the imp's cell after the third hit; a sabotage `-DHE_MUT_NO_LYING` writes none). Geometry checked numerically with the same evaluator (all six boxes y 0.00 to 0.12, legs north, head south). Photos (3D, opened): `d1-imp-standing-before-kill.png` (standing imp, bright red from the hit), `d2-after-kill-lying-pose.png` (flat on the floor, bright red on the kill action), `d3-after-kill-then-move-W.png` (flat dark red on its pool). Caveat: the steep camera makes the flat figure hard to read; a side photo is not taken. (b) shot sound: PARTLY DONE. The `shot` SOUND rows (soft and retro, generated triangle or square thump, no sample file) and a `shot` CUE are in `&.widgits/ui-sounds/ui_sounds.pdl`; `doom_event.sh hangar fire` appends ONE `shot` line to the desktop's ui_cue.txt after an accepted fire (not after a move or a refused fire). Harness `doom_shot_cue` 10/10 PASS (the real verb, scratch house) and `ui_shot_sound` 10/10 PASS (renderer checks, player dry run: `played shot`, `skip unknown`, `skip ui_off`). Live, on debil scratch: one real board fire appended exactly one `shot` line; the player in DRAIN mode played it and the recording of the default sink is audible (max -19 dB, pw-record). NOT PROVEN: the player in LIVE mode logged `played shot` but the recording stayed silent (max -91 dB) in three runs, while pw-play of a known file was captured (-6.7 dB); the cause is in the house live feed path (ui_sound_player.c, clock-paced write), not in the shot row. Open until that is explained.

**Step 3: a second enemy type.** Add `MONSTER | imp2` with different hp and damage as data rows (no new C). A second rule set only if the numbers are not enough (then a new rule op with its own harness case, decision log row first). Acceptance: two monsters, each killed with the same shots (photo), and the monster phase still in one op.

**Step 4: split the monster phase into pages.** Decide with the five design-choice questions (`02-architecture/DESIGN-CHOICE-TEST-AND-DECISION-LOG.md`), add the row, then move each monster behaviour into an event page calling one op. Acceptance: `verbgen check` passes; the existing `doom_hangar` cases pass unchanged.

**Step 5: a second level and the exit.** A second desk through the `game_new` template (READ: `16.game/GAME-FOUNDATION-GENERATOR-HOW-TO-AGENT-GUIDE-2026-11-09.md`), with the exit at 15,66 leading to it. Acceptance: a playthrough from E1M1 to the second desk with the ledger replaying to the same state (`doom_hangar_complete` extended).

**Step 6: pickups and doors.** Ammo and health as event rows with ledger rows on pickup (no ghost data: the ledger is the authority). Doors as a rule (open on possession, closed otherwise). Acceptance: pickup changes `ammo` in the ledger replay; a closed door refuses a move (exit 3, nothing written).

**Step 7: sound and music.** Sound through `ui_sound_player` for shot, hurt, death, pickup. Music: a looping track per desk, the choice random among a playlist. Acceptance: a recording check with `parec` on the default sink (the house method, `lyfedesk-taskbar-driving` section 7), not an opinion. Blocked: see section 5.

**Step 8: the 4 panes as they should be.** Pane d (play state) and c (HUD) done in step 0; add a minimap pane only if the engine's minimap is not enough. Acceptance: the single-pane view is unchanged (control).

## 4. Rules for every step (non-negotiable)
- Every rule is an op called from an event page; the numbers are RULE rows; a harness case beside it that can fail (house rule, D92).
- The ledger is the only game state. A flash, a pool, a tracer, a sound is a PROJECTION or an event row, never state a rule reads back.
- One heavy job at a time on debil, niced. Frame time and the photo opened every time. Never the owner's engine pid 3172495.
- Commit only your paths. Do not push.

## 5. Decisions for the owner (DECIDE)
1. **Music source.** Random MIDI needs a synth on debil (none; installing needs the owner with sudo) and MIDI files. Options: (a) the owner's own MIDI collection, (b) public-domain MIDI, (c) generated tones with no file. Doom's own music is id Software's: do not ship it or any Doom WAD asset.
2. **Gunblast style.** A generated tone (no files, house op), or a sample the owner picks.
3. **Enemy count for the first release.** Two types (imp plus one) or more.
4. **Turn-based or real-time.** Today the monsters act once per player action. Real-time would change the ledger design; keep turn-based unless the owner says otherwise.
5. **The second level.** The owner's book map, or a new generated desk.
