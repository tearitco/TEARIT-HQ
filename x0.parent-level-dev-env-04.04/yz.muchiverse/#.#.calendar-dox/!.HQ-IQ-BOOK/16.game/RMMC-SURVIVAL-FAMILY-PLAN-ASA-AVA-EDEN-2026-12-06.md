# rmmc: the survival loop with Asa, then Ava, then a family (plan, 2026-12-06, decision D217)

Owner words (SAID, 2026-12-06): "for now minecraft will start using Asa (male) doing the minecraft survival loop. Once that is completed (tutorials complete for the human as well) we will introduce Ava (like Adam and Eve: they can trade, mate etc.; they are both controlled by either a DF-style taskboard or directly by player possession); later the player chooses male or female first (Ava or Asa); their children, and children's children, are also controllable through the board or possessable (but they have to be 70+ percent faith to be possessed). The world is seeded with animals etc. (can add more later, so leave that open), starting with basic Minecraft. Start the player in Egypt near the location of the Garden of Eden, the Euphrates etc., on the Earth map we already have; later custom setup from the start menu, so build the space for it immediately."
Labels: SAID = the owner's words; READ = read in the repo today; PLAN = not built; DECIDE = the owner decides. Nothing in this document is built except the data space in section 4 (which nothing reads yet).

## 1. Order (one phase done before the next; each phase has its test written BEFORE the work, per the owner's standards of 2026-11-28)
1. **Asa alone, the survival loop** on the Earth map: hunger and eating, a bed and sleep, crafting, mining and placing, a few animals. Tutorial complete for the human player (harness `rmmc_tutorial` extended, stranger test).
2. **Ava joins.** Ava is a second body of the same kind (Adam and Eve). They can TRADE and MATE. Either is controlled by a DF-style taskboard (tasks as rows the unpossessed body carries out) or by possession.
3. **The player chooses Asa or Ava first** at the start menu (`SETUP | character_choice | on`).
4. **Children and their descendants.** A child is a new entity row in the ledger with a parent pair. Every descendant can be run from the taskboard; it can be possessed only when its faith is at least 70 percent (`FAMILY | possess_min_faith | 70`).
5. **More of the world**: more animals and species as rows (the list is open), more start places, the custom setup from the start menu.

## 2. What exists today (READ in the repo, 2026-12-06; not re-run)
- Asa and Ava bodies: `@.apps/rmmc/rigs/rig_asa.pdl` (schema 2, idle animation as data, case `rmmc_rig_idle`), Ava on the island (`beats_ava.pdl`, cases `rmmc_ava_board` 33, `rmmc_ava_beats` 24; the human seat refuses an exit). Both are bodies today with no family, trade or mate rows.
- The Earth map: civ-snes samples ETOPO5 (`@.apps/civ-snes/rules.pdl`: `earth_lat_north 75`, `earth_lat_south -60`, 360 degrees of longitude, `earth_sub 3`, `earth_sea 0`, hill 600, mount 1800); the file is read through `@.apps/earth-moth` and is NOT in git. rmmc itself plays on the authored island `rmmc-0001` (`biomes.pdl`, heightmap, `terrain.pdl`). Putting rmmc on the Earth map is a PLAN: no op does it yet.
- The rest of the Minecraft-parity track is further along than older docs say (see `08-roadmap/ROADMAP-2026-11-28-...md` section 7 "RESUME HERE", and the git log of `@.apps/rmmc`): car use keys, fuel, wheels, glass, museum, building, elevator (cabin panel, ride, 3 x 3 shaft), rocket hop and orbit, helm, craft panel, guns and fire. Those are other tracks; this plan is the survival loop and the family.
- Survival today: `life.pdl` (mcl-hq copy of dsr-rpg): `enabled 0` by default, `hunger_ms` wall-clock, `starve_hp`, death modes. Not built: saturation, turns-based hunger, beds and the sleep skip, NPC schedules (the 2026-11-22 handoff `MINECRAFT-EVENTS-HANDOFF-FARMING-WATER-MOBS-DAYNIGHT-2026-11-22.md` is the design).

## 3. Rules every mechanic follows (house standards, do not skip)
Every rule is an OP called by event pages, numbers in RULE rows (D92); no mechanic in engine C. State is the ledger only (no ghost data): the family tree, faith, hunger, who is possessed are rows or derived from rows. A harness case that can fail sits beside each, with a sabotaged run. Time: the world clock is OFF by default (owner, 2026-11-18/22); time advances by a turn or a stated sleep. Faith, mating and trade are NEW stats and verbs: each needs its design-choice answers in the decision log before it is built.

## 4. The setup space (BUILT as data only, nothing reads it yet): `@.apps/rmmc/newgame.pdl`
A CONFIG file (hand-written, never written by the game, declared in `rmmc/state.pdl`). Rows: `SETUP` (character, character_choice, map, start_place), `PLACE` (named start places; `eden_egypt` has its latitude and longitude UNSET), `FAMILY` (possession threshold and controllers), `ANIMAL` (the open seed list), `PHASE` (the order above and its status). A later start menu edits exactly these rows (as new rows in the ledger of the new game, never by rewriting the file). The first reader will be a `newgame_op` that turns the rows into the first ledger rows (`IN | setup | ...`), with a case: that op is the next step after Phase 1 has a design, not before.

## 5. Open decisions (DECIDE, the owner)
1. **Faith**: what it is, how it is gained and lost, and whether "70 percent faith" means at least 70 or more than 70 (the file says at least 70). Faith does not exist as a stat yet.
2. **The start place**: "Egypt near the Garden of Eden, the Euphrates": the Euphrates is in Mesopotamia, not Egypt; I did not guess a coordinate. Name the latitude and longitude (or a cell of the Earth map) for `PLACE | eden_egypt`. How many metres one tile is on the Earth map also needs a number (`earth_sub 3` samples per tile today).
3. **Mating and trade**: what a verb does (a child row with two parents; items moved by a trade row), how long between, whether two of the same body type can mate (the first pair is Asa and Ava).
4. **Death and the family**: a dead body's items, whether the line continues after the last descendant dies, the death mode (`respawn | permadeath`).
5. **The taskboard**: the DF-style board is not in rmmc today; the house has Dwarf-Fortress-style boards elsewhere (`@.apps/df-hq`): reuse it or build a small one, to be checked first (do not write a second one before listing the existing ones).
6. **Animals**: the starting list is a suggestion (cow, pig, sheep, chicken); mobs that attack and farming come after Phase 1.

## 6. Tests (written before the work, one variable at a time, a control that can fail)
- Phase 1: hunger rises by turn, eating lowers it, starvation costs hp, a bed plus a sleep skip advances time by a stated number of turns and refuses when it is not night; each with a sabotaged number going red. Tutorial: a stranger run of the first twenty minutes.
- Phase 2: a trade moves exactly the named items and refuses when the bag is short; a mate row creates exactly one child with two parents and refuses without the owner's rule; replay of the ledger reproduces the family.
- Phase 4: possession of a child refuses below 70 and succeeds at 70, with a sabotaged threshold failing the case.
