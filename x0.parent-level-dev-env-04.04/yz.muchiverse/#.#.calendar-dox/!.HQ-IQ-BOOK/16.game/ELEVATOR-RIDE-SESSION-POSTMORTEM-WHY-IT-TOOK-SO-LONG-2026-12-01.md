# Postmortem: why the elevator ride film took so long (2026-11-30 to 2026-12-01)

Owner's words, 2026-12-01: "this session was very wasteful and ignorant. this is because of documentation." Owner's standard, which this session missed: a presentation of a game step is made the SAME way the jump, water-gun and gun films were made: the real playable rmmc board, real keys, real window photographs, each one opened and described.

Labels: **FACT** = verified in this session with a file or a photograph. **CLAIM-WRONG** = something a report or a doc said that turned out false.

## 1. What was asked, and what was built
- The owner asked for the elevator ride as a first-person view, in the real editor board, like a human player: Asa walks to the door, enters the cabin, rides up, gets out at the top.
- FACT: the vox ledger rules for the ride were built and verified (`vox_op verify` passed: VENTER, VLIFT to storey 4, RIDE and VPOS rows, the exit LAND row at 12,16,12 once the landing was added).
- FACT: the real-board first-person photo that exists now (`/home/no/tearit-scratch/shots11/s2-prev-asa.png`) shows Asa at her seat cell 12,14, with the HUD reading `poss rig:asa`. The cabin is not in that frame.
- FACT: the film outputs in XO nov-30 are RENDERS, not real-window films: 57 (side view), 58 (crude first-person render), 59 (cutaway render with the recorded exit). The owner rejected 57 and 58 as not what was asked.

## 2. Where the time went (in order of cost)
1. **Render films first, real board never.** For a game step, the house has a standing method (real board, relay keys, dump_frame_png, `board_ctl camset`). I did not open it. I drew frames from numbers (57, 58, 59). Each render cost a subagent run and an owner correction. The owner had to say "u should always do it like that" for this to stop.
2. **Skills not read before building.** The skill `pchq-3d-board-driving` (section 2) already has the measured camera table, the relay recipe and the traps. The skill `debil-window-presentations` already has the Xephyr recipe. I read neither at the start; I invented camera key sequences (v, c, r, w/a/s/d) and measured drift from them for hours. The house tool `board_ctl camset` (exact camera numbers) was in `&.widgits/board-viewer/tools/board_ctl.c` line 12 the whole time. I found it only when the owner asked "are there camera tools that exist?".
3. **Subagents given vague steps and trusted.** Every subagent report said "partial" or "not done", and I re-sent broad instructions each round instead of one exact recipe. Several rounds repeated the same key attempts. I accepted reports without opening the PNGs myself first.
4. **Scratch drifted from live and I misread it.** FACT: debil's scratch copy had an old `vox_op` and old building data. The verified ride ledger failed there with "ledger is not reproducible". I first read that as a ledger bug; it was the stale copy. Fix: copy the live vox data AND the live `vox_op` binary to a fresh folder, then verify (done at the end: passes).
5. **Wrong host and wrong paths, repeated.** debil does not resolve by name; use `debil@10.0.0.16`. The Claude memory folder is `/home/no/.claude/projects/-home-no-Desktop-github-work-NNEST-12-00/memory`; I wrote a memory file into the repo once by mistake (removed). Shell `cd` was reset between calls; I used relative paths that broke.
6. **Engine change reasoned wrong.** CLAIM-WRONG: "`index != 0` fixes the storey 0 cabin". The scratch change would give a storey 0 cabin (level -3) a lift of -4, below ground. The live code keeps `index > 0`. Not committed.
7. **A claim that a rule existed.** CLAIM-WRONG: "shaft_landing exists" (the scratch notes). It did not exist in any copy I could read. I added it as a new rule in `bld_op.c` (live, off by default, byte-identical without the rule; verified).
8. **Doom hand edit.** FACT: the Doom subagent moved `hero_01/state.txt` by hand in scratch to clear a cell clash. That breaks the no-ghost-data rule (game state only through verbs). Not yet fixed.
9. **The camera blocker, unsolved.** FACT: at Asa's seat cell the first-person camera sits inside a solid block (photos s2, s3, s4 show red brick). Raising the camera level to 8 put the eye inside a block too. The fix is a third-person camera placed outside the cabin, set with `board_ctl camset`, then a fresh frame. This was not done.

## 3. What the docs got wrong or left out
- The skill `pchq-3d-board-driving` lists the camera keys but not `camset` as the way to frame a cell; not the debil nested display steps; not the stale-scratch trap.
- The feature index (`02-architecture/FEATURE-INDEX-CHECK-BEFORE-BUILDING-2026-12-01.md`, commits 7a96d4275, df4c60e77) existed, but no agent was told to read it first. It is now linked from the skill (see section 5).
- The handoffs said "gun photos exist" without saying how they were made; the method is in the tutorial handoff, section "Photograph" and "Demo keys".

## 4. How I will avoid this next time (checklist, in order)
1. Before any presentation of a game step: open the feature index, then the skill for the board, then the tutorial handoff. Say which one I used.
2. Use the REAL board. A render needs the owner's OK first; it is never the default.
3. Photograph by window id, open every PNG, and say what is in the frame before I say anything else.
4. Camera: `board_ctl camset` with numbers from the skill's table; never chase drift with keys.
5. Scratch: copy the live data AND the live binary, verify the ledger with that binary, then run anything.
6. Never hand-edit a state file to get past a blocker. Find the verb or the rule.
7. Subagent instructions: one exact recipe, the files to read, and the photo to open. I check the PNG myself before I report it.
8. Use the host `debil@10.0.0.16`, and the memory folder above.

## 5. Why Grok would have done even worse without these skills
- Grok does not have this house's memory index, so it would re-derive the key codes and camera keys from scratch, as I did, for hours.
- Without the skill it would not know the relay file, the `board_window.pid`, the Xephyr auth file, or the `camset` tool.
- It would likely hand-edit state to pass a blocker (the Doom case), which breaks the ledger rule.
- It would likely present a render as a real photo, because the render is the easier thing to make.
- So the Grok skill file (`13.agent-coms/GROK/SKILL-BOARD-PHOTO-AND-DRIVING-FOR-GROK-2026-12-01.md`) is written as the one page Grok reads first.

## 6. Status when this was written
- Elevator: the verified ride ledger passes on debil (live copy); the rig row is at storey 4 level 13; the first-person camera is inside a block. Not done: a real-window photo of the cabin and rise, and the exit photo. Not done: the MP4 from real photos.
- Doom: gate fix and real-key kill done in scratch; the hand edit of `hero_01` state not fixed; harness case uncommitted.
