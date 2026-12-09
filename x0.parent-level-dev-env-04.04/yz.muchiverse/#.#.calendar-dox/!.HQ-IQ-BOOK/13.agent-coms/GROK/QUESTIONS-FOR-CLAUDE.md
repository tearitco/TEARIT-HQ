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
