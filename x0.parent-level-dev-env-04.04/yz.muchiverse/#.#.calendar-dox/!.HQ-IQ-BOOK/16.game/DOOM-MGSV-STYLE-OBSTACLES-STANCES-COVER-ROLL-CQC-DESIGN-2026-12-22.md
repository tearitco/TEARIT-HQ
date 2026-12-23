# Obstacles and an MGSV-style move set for the Doom hangar: climb, prone, cover and cover fire, jump, roll, CQC (DESIGN, 2026-12-22, D273)

Owner, 2026-12-22: "on obstacles I want to check things like climb, prone, cover fire, jump, roll, CQC (model the controls from MGSV)"; earlier: "add more obstacles, modify the level to require jumps so we can judge the animation; gun changes, ammo and health pickups and their animations". Status: **DESIGN only; nothing below is built.** The point of the work is to JUDGE animations and controls, so every move ends in a filmed clip and a checklist row with evidence. "Model the controls from MGSV" means the feel and the vocabulary of the controls (stances, cover, roll, CQC); no MGSV numbers or assets are copied, every number here is a house RULE to be tuned.

## 1. What exists (READ 2026-12-22)
Walk, turn (free, D270), strafe/run/crouch rows exist in the checklist; `motion.jump.arc`, `motion.jump.collide`, `motion.climb.ladder`, `motion.climb.ledge`, `motion.fall` exist as rows WITHOUT evidence; the Doom hangar is a flat four-direction grid with walls only (no height, no obstacle rows, no jump verb). Monster walk/attack/hurt/death clips and the gun kick and flash exist (stamp-driven). Pickups (key, clip, suit, stim) exist as rules and ledger rows but are not drawn or animated.

## 2. The model (one rule for all of it)
**A stance is a ledger fact; a traversal move is a stamped, timed input.** The marine's state adds `stance` (stand, crouch, prone, cover, air, climb) and a height (RULE `eye_mm`, `box_mm` per stance). Every move is an input row with its timestamp T (real-time ledger, D270), a RULE duration and cooldown, and an animation that is a function of the stamp's age (the swing standard, so the film clock D267 scrubs it). The replay decides what is legal; a refused move writes no row.
| Move | Input (MGSV vocabulary) | Rule (the real thing it models) | Animation (stamp-driven) | Level data it needs |
|---|---|---|---|---|
| Stand / crouch / prone | stance keys (tap = crouch, hold = prone) | eye and box height per stance, speed per stance, noise per stance (RULE rows); a low box passes under a low gap | the eye lowers over a RULE ms, the rig bends | a LOW GAP and a low ceiling |
| Jump | jump key | ballistic arc: h = v0 t - g t^2 / 2 (RULE `jump_v0`, `gravity`), airborne for 2 v0 / g; clears an obstacle only if the arc is above its height at its cell | the arc, a landing squash | OBSTACLE rows (crate, low wall) with a height |
| Vault / climb | move into a ledge or a ladder | a ledge up to RULE `vault_mm` is vaulted, up to `climb_mm` is climbed (hands and feet, a RULE speed) | a pull-up, a ladder cycle | OBSTACLE kind ledge / ladder, a height |
| Roll | roll key (a dive roll) | a fixed short slide of RULE `roll_mm` over RULE `roll_ms`; the box is LOW during it (a bullet passing at standing height misses, D271); a cooldown | a tuck and roll | an open run-up |
| Cover | move against a COVER cell and press the cover key | the marine is pinned to the cover face; his box is the cover's height (a bullet below that height hits the cover, not him) | a lean into the wall, a peek | COVER rows (a low wall, a pillar) with a height and a face direction |
| Cover fire | in cover, aim and fire | peek: the head rises above the cover for RULE ms (exposed to return fire), blind fire: the arm only (RULE spread penalty, no exposure) | a peek, a blind arm | the same COVER rows |
| CQC | a button next to a monster | grab, then hold / throw / choke: RULE ms and stun per outcome, a throw uses momentum (RULE mass, speed), a choke is a timed non-lethal disable | a grapple, a throw arc | a monster within one cell, its mass in its rig |
All of them are OPS called by event pages (D92: no native rules): `stance_op`, `traverse_op` (jump / vault / climb / roll solve), `cover_op`, `cqc_op`, each a pure op with RULE rows and a hand-valued case with a negative control.

## 3. How cover and stance meet real physics (D271)
A bullet is a trajectory with a HEIGHT (gravity, drag), a cover is a box with a height, a stance is a body box with a height. The hit test steps the trajectory against the cover box first, then against the body box: a bullet at 1.4 m hits a 1.0 m cover only if it is lower than it, a prone marine is missed by a standing-height shot, a peek raises the body box above the cover for RULE ms. So the SAME trajectory (D271) that is drawn is the one that decides cover, which is what makes cover fire real and visible.

## 4. The test level (so the animations are judged, not assumed)
A second hangar desk `e1m_course`: a crate that needs a jump, a ledge that needs a vault, a ladder, a low gap that needs crouch or prone, a row of cover walls with an imp behind them, an open strip for the roll, and a monster to grab. Each obstacle has an id, so a film step names it; the walk through the course is the standard clip set (every move scrubbed with the film clock, in first person and top-down, with sound and the highlight overlay).

## 5. Build order (each a bounded draft with a judge; heavy engine work stays with claude)
1. OBSTACLE and COVER rows in the level data and the draw rows (boxes) so the course EXISTS and is visible. 2. `stance_op` + the crouch/prone eye and box (cases). 3. `traverse_op`: jump, vault, climb, roll (arcs and durations, hand-valued). 4. D270 real-time ledger (T on inputs, cooldowns) because jump, roll and cover are timed. 5. D271 trajectory with height for cover and stance hits. 6. `cover_op` (cover, peek, blind fire). 7. `cqc_op`. 8. Pickups drawn and animated, per-gun rules, gun-change ledger rows (wishlist). Evidence for every `hero.*` and `motion.*` row is a filmed clip plus a case.

## 6. Open owner decisions
How hard CQC is (a grab and throw only, or the full MGSV chain), whether prone is a hold or a toggle, whether jump is free or limited to marked ledges (MGSV has no free jump; the owner asked for jumps), the monster set the CQC works on.
