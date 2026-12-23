# Where health and hunger live (READ 2026-12-23, not installed)

`hud_op page` reads `@.apps/<book>/hud.pdl` and only `SOURCE` rows that are flat `key=value` files (`hud_op.c` lines 213-238, `read_state` lines 53-69). A missing key is full for a meter (`hud_op.c` line 9). No window was opened. No live file was edited. Claims are READ from the files named. Nothing here was RAN.

## rmmc (Asa)

DERIVED. There is no flat `hp=` or `hunger=` file.

- `rmmc_driver.c` lines 288-290 call `vox_op survival` and, when the line contains `survival=on`, `vox_op hunger <actor>`. They parse `hunger=%d max=%d` and ` hp=%d of %d` into the game-bar title. Display only.
- `vox_op.c` line 55: `Actor.hunger` and `Actor.hurt` are memory fields.
- `vox_op.c` lines 285-286: hp = RULE `hp_max` minus `hurt`. Both are folded. Nothing is stored. `hp_max` missing or 0 means health is off.
- `vox_op.c` line 327: a `HURT` ledger row adds to `hurt`.
- `vox_op.c` lines 351-359: a `TURN` row raises hunger by `hunger_per_turn`, caps at `hunger_max`, and can add starve damage.
- `vox_op.c` line 1257: the `hunger` verb prints the folded numbers. It does not write a state file.
- `vox_op.c` lines 244-245 and 311: while a `SURVIVAL | world | on` row is folded, rule `k` is read as `survival_<k>`.
- `rmmc/vox/rules.pdl` line 37: `hunger_max` 40. Lines 228-232: `survival_hp_max` 20, `survival_starve_dmg` 1, `survival_regen_hunger_max` 10.

No `hud.pdl` draft. A SOURCE row would need a new op that prints `hp=` and `hunger=` from that fold. That op was not written.

## cdda-planet

No health and no hunger in the code. DERIVED body temperature only.

- `cdda-planet/ops/planet_poc_op.c` lines 50-65: replay folds `spawned`, `x`, `y`, `steps`, `bumps`, `temp` from `state/ledger.txt`. A `MOVE` adds `walk_heat_mC` and subtracts shelter or open loss. There is no hp field and no hunger field.
- `cdda-planet/state.pdl` line 2: the ledger is the authority. Position and temperature are derived by replay. No flat stat file.
- `cdda-planet/state/ledger.txt` line 1 is one `SPAWN` row. No `HURT` and no hunger row.

No `hud.pdl` draft.

## Planet pages (the hero)

The cdda-planet and earth-moth globe pages do not have `pieces/hero_01/state.txt`. A search for `^hp=` under `earth-moth` state files returned no line.

The hero file that does exist on other boards is a flat file, not the planet survivor:

- `piececraft-hq/pieces/hero_01/state.txt` line 2: `hp=20`. No `hunger=` key.
- Same shape under `teario-play` (below). The planet books do not write it.

No planet-page `hud.pdl`.

## civ-planet

No possessed-entity health or hunger.

- `civ-planet/rules.pdl` lines 203-205: one citizen eats `food_per_citizen` 2 food per turn. The food box is city size, not a body. Comment says a negative box starves the city down toward size 1.
- `civ-planet/ops/civ_planet_op.c` projects city tiles from the ledger. It does not read `hp` or `hunger`.

No `hud.pdl` draft. City food is not the entity meter.

## teario-play

FLAT file exists. Hunger does not.

- `teario-play/teario-play-pchq/pieces/hero_01/state.txt` lines 1-2: `entity_type=hero`, `hp=20`. No hunger key. READ this session.
- The writer is the session copy `teario-play-pchq/pieces/sessions/1795409553-3043310/ops/pc_generate_chunk.c` lines 803-806: it writes `hp` 20 when it creates the hero. That is a typed start value, not a ledger fold.
- The same session's `pc_compose_frame.c` line 322 and `pc_hq_status_manager.c` lines 8 and 81 read that `hp` key back.

Draft: `hud_all_games/teario-play.hud.pdl`. Not copied onto the live book. Hunger is omitted as a key so a meter with key `hunger` would stay full (`hud_op.c` line 9). The draft includes that full-hunger row the same way Doom does, and says so.

## What was not drafted

rmmc, cdda-planet, the planet pages, and civ-planet have no flat `hp=` / `hunger=` file for the possessed body. Installing a `hud.pdl` with a SOURCE that does not exist makes `hud_op page` exit 3 (`hud_op.c` line 216).
