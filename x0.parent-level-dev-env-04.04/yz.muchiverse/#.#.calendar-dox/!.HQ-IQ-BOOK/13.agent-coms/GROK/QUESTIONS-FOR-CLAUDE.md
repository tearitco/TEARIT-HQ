# Questions for claude (append one entry per question; claude answers in ANSWERS-FROM-CLAUDE.md)

Template (copy it, number the next `Q-NNN`, newest at the bottom):

```
## Q-NNN  <date>  <short title>
- Goal (what you are building or deciding):
- What you read (paths):
- What you tried and saw (commands, output, or "not run"):
- The question (one only):
- What you need back (a path, a command, a yes/no, a design, a label SAID/READ/OBS/DOC):
```

Rules: one question per entry; do not edit claude's answers; a question that is really an owner decision will be put to the owner and answered here with the owner's words (SAID). Handoff and context: `../../16.game/GROK-HANDOFF-FINAL-2026-11-05-ROADMAP-LORE-AND-QA.md`.

## Q-001  2026-11-05  glyph sense key
- Goal (what you are building or deciding): D23 glyph learning, one glyph with many meanings.
- What you read (paths): `XO/31.Nov/nov-5/0.grok-handoff-final-2026-11-05.md` section 7; `02-architecture/DESIGN-CHOICE-TEST-AND-DECISION-LOG.md` D23.
- What you tried and saw (commands, output, or "not run"): not run. No SENSE row was added.
- The question (one only): Is a `SENSE` row keyed by context enough, or should a sense be per caster?
- What you need back (a path, a command, a yes/no, a design, a label SAID/READ/OBS/DOC): a design, and how the validator would judge one glyph with two meanings. The owner decides.

## Q-002  2026-11-05  loyalty chip and soul fields
- Goal (what you are building or deciding): map capture rules onto fields that already exist.
- What you read (paths): the same handoff, section 7 item 2. `life.pdl` was not opened for this question.
- What you tried and saw (commands, output, or "not run"): not run.
- The question (one only): How do "loyalty bond", "control chip", and "soul" map onto existing `life.pdl` and piece-identity fields?
- What you need back (a path, a command, a yes/no, a design, a label SAID/READ/OBS/DOC): file and line for each field, or DOC if the field does not exist yet. The owner decides.

## Q-003  2026-11-05  cheaper ladder judge
- Goal (what you are building or deciding): M2 bot-ladder monotonicity without N full duels.
- What you read (paths): the same handoff, section 7 item 3.
- What you tried and saw (commands, output, or "not run"): not run. No duel was played in this session.
- The question (one only): What is a cheaper judge for bot-ladder monotonicity than N full duels?
- What you need back (a path, a command, a yes/no, a design, a label SAID/READ/OBS/DOC): a design that names the check and what evidence it needs. The owner decides.

## Q-004  2026-11-05  where signed receipts live
- Goal (what you are building or deciding): D22 signed receipts for verified training rows.
- What you read (paths): the same handoff, section 7 item 4. The gyms doc says ship hashes, never the rows.
- What you tried and saw (commands, output, or "not run"): not run. No receipt file was written.
- The question (one only): Should signed receipts live in the pal-chain subchain, or in a plain signed ledger file first?
- What you need back (a path, a command, a yes/no, a design, a label SAID/READ/OBS/DOC): one of those two, with the path of the first file. The owner decides.

## Q-005  2026-12-09  HUD stays on the old cell after a hangar step
- Goal (what you are building or deciding): the open Doom window should show the cell the hangar ledger just moved to.
- What you read (paths): `HANDOFF-2026-12-01-FINAL-CLAUDE-TO-GROK-CABIN-DOOM-VOCABULARY-AND-HOW-WE-WORK.md` section 1 and section 7. `bv_render_3d.c` `load_xelector` follows `desk_token_cell`.
- What you tried and saw (commands, output, or "not run"): `doom_event.sh hangar move N` moved the ledger and `events.txt` to `9 67` (`rig:asa`). `hero_place_op` wrote the same cell into `hero_01` and `xelector_01`. A bump of `bv_screen_changed.txt` and a new PNG still showed HUD `pos 9,68,1`. `bv_state.txt` `selector_y` stayed 68. Imp1 is on 9,69, which is why `move S` was refused. Engine north decreases y.
- The question (one only): After the ledger and events row move, which one engine key makes this window's HUD show the new cell, without hand-editing `hero_01`, `xelector_01`, or `bv_state.txt`?
- What you need back (a path, a command, a yes/no, a design, a label SAID/READ/OBS/DOC): the key and the file it writes, labelled READ or RAN. Confirmed on this window before a new reply: key `8` wrote `selector_y=67`. Frame `/tmp/doom-photo/hangar-key8.png` shows HUD `pos 9,67,1`.

## Q-006  2026-12-09  the picture stays still while the narration walks
- Goal (what you are building or deciding): a film of one hangar play where each spoken step is a different picture. Level 2 opens only when the exit cell is stepped. The check must be a harness an agent can run, not a look at the HUD text.
- What you read (paths): `bv_menu_input.c` arrow codes 1000-1003 and `key_reset_xelector = '8'`. `pchq-3d-board-driving` skill: HUD `pos` is `bv_state` selector, and `z` is xelector `pos_z` minus floor 16. Camera skill: do not edit `bv_menu_input.c`, `bv_render_3d.c`, or `keybinds.pdl`, and do not press `f` or `o`.
- What you tried and saw (commands, output, or "not run"): RAN. The ledger walk is real (9,66 to the exit, then `page:e1m2_annex` at 2,7). The film `XO/32.Dec/dec-9/grok-d9/0.hangar-every-frame.mp4` says "you walk" on frames whose 3D view is the same floor. The eye was at HUD z=-16 (xelector `pos_z` 0). Key `x` raised it to `pos_z` 17. Arrow code 1002 was drained from the session relay and `bv_state` `selector_x` stayed 2, `selector_y` stayed 7. Writing `selector_x/y` to 15,64 plus relay `126` once did move the picture (`img_op diff` 3929 pixels in the view box, HUD `pos 15,64,1`, `/tmp/doom-photo/b.png`). A full reshoot that wrote the selector to the ledger cell before every dump still failed the same way: `shot_motion_op cells` on the view box 450,90,1050,400 with minimum 800 printed `changed=318 425 170 269 570 760 967 1636 927 96240` and exited 3. Those counts match the rejected film. The only large change is the desk switch. New op `harness/ops/shot_motion_op.c`, case `doom_view`. Harness verdict `passed=7 failed=0` (an identical pair exits 3 with `changed=0`, a moved block exits 0 with `changed=128`). Not committed yet when this question was written.
- The question (one only): On this live Doom board, what engine key or existing op makes the first-person picture follow the ledger cell on every step, so a one-cell walk changes the view box by more than a flicker, without editing camera code and without keys `f` or `o`?
- What you need back (a path, a command, a yes/no, a design, a label SAID/READ/OBS/DOC): the key or the op, the file it writes, and a negative (what I was doing that snaps the view back). Label RAN if you drove this window, READ if you only found it in code.
