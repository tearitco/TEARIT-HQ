# Elevator cabin: how to build, ride, test and present it (reusable, 2026-12-01)

Read this before touching the elevator, the cabin, the shaft, or the building ride. It records what exists, the exact commands, the traps we hit, and what is still NOT built. Labels: RAN (run, output seen), READ (in code), NOT BUILT.

## 1. What exists (RAN)
| Piece | Where | Proof |
|---|---|---|
| Controller, 3 floors, NAND gates | `@.apps/nand-logic/netlists/elevator3.pdl` | harness `elevator3` 80/80 |
| Ledger of calls (CALL, FLOOR, CLEAR) | `@.apps/nand-logic/ops/elev_op.c` | harness `elev_ledger` 23/23 |
| Museum window (buttons = nav digits + Enter) | `@.apps/nand-logic/museum/elevator/window/` | photos XO 49, 50 |
| Game panel verb (floor 0, 1, 2 -> CALL) | `@.apps/rmmc/verbs.pdl` `panel`, `rmmc_verb.c` | harness `elev_panel` 4/4 |
| Cabin model 3x3x3 with 3 panel cells | rmmc vox rules (live, committed b67750453) | harness `cabin_panel` 7/7 |
| Door interlock (NAND) | `@.apps/nand-logic/netlists/door_interlock.pdl` | harness `door_interlock` 6/6 |
| Multiplexer (NAND) | `netlists/mux2.pdl` | harness `mux2` 8/8 |
| Shaft in the building generator | `@.apps/rmmc/vox/ops/bld_op.c` (rules `shaft_dx`, `shaft_dz`) | harness `rmmc_building` 90/90 |
| Walker ride up the shaft (bld ledger) | `bld_op lift <data> <ledger> <actor> <storey>` | harness `elevator_ride` 8/8 |
| Vehicle ride in the VOX ledger | `vox_op vlift <actor> <cabin> <storey>` | harness `cabin_lift` 10/10 |
| Popup marker for the panel | `rmmc_pick_op __panel_open|close|toggle` | harness `cabin_popup` 7/7 |

## 2. How the ride works (READ)
- Asa rides the cabin like a car: `door <cabin> door_l open`, `enter <cabin> passenger`.
- `vlift <actor> <cabin> <storey>` checks the rider, the storey, and that the cabin stands in the shaft (RULE `veh_lift_x`, `veh_lift_z`). It writes a `VLIFT` intent row, a `VPOS` row (new height = storey x RULE `veh_storey_h`), and a `RIDE` row per rider so the rider follows. Exit codes: 36 not riding, 37 no such storey, 38 not in the shaft.
- Derived rows are never trusted by hand: `verify` replays the intent rows and must reproduce the derived ones (`hit`/`VHIT` works the same way).

## 3. TRAPS (each one cost time today)
1. **Silent caps.** The vox loader had fixed arrays: 4 MODEL rows, 4 ENGINE rows, 48 PART rows. Rows past the cap were dropped with no message, so the 5th model had no engine and `vstate` said "missing PART or ENGINE rows". Fixed (16 models, 16 engines, 128 parts). RULE: every fixed array in a loader needs a warning when it overflows. Check with a case that uses the last slot.
2. **Harness args cannot contain a shell.** `RUN | printf ... > file` does nothing. Put the fixture in `&.widgits/_shared-lib/harness/cases/<name>.txt` and `COPY` it. A COPY source is relative to the house (`&.widgits/...`), NOT `$HOUSE/...`.
3. **A bar inside an expected value** must be written `\p`. A space in an expected value is compared literally: the ledger row is `RIDE | asa | ...` with spaces, so grep with `RIDE \p asa \p ...`.
4. **A new derived or intent row** must be listed in `is_intent` (intent) or `is_derived`, and must be written to the replay output by its intent branch. Missing this gives "ledger is not reproducible (hand-edited?)".
5. **Riders are not updated by the vehicle's own fields.** The ride writes a RIDE row per rider; `where` shows the actor's own stored cell, not the rider's height. Read the RIDE row.
6. **Two ledgers.** The walker ledger (bld_op: the building, the stairs, the ascend) and the vox ledger (rmmc: Asa, cars, the cabin) are separate. The building ride is a walker row; the cabin ride is a vox row. They are NOT joined yet.
7. **Coordinates.** `veh_lift_x/z` are the vox world coordinates of the shaft cell. The building shaft is `shaft_dx/dz` plus the building origin. They must be set to the same cell by hand; nothing checks this yet.
8. **Seeds.** `bld_op gen <data> <seed>` picks the wall materials from the seed. A test seed (7) is not the game's seed. Read the game's seed before comparing pictures.
9. **Pre-existing `-Werror` failures.** `rmmc_building_board` fails on `-Werror` in `rmmc_project_op.c` (unused W, misleading indentation). Not fixed; not caused by the ride.

## 4. How to test a new rule (the pattern, copy it)
1. Build the op from source in the case (`RUN | gcc | ... | $HOUSE/@.apps/.../x.c`).
2. Put every needed rule in a fixture rules file under `cases/` and `COPY` it to `data/rules.pdl`.
3. Run the success path, then a negative control per refusal code, each with an exact `EXPECT_EXIT`.
4. Re-run the neighbouring cases (`rmmc_vehicles`, `rmmc_turns`, `hit_points`, `elevator_ride`).

## 5. NOT BUILT (say so in every presentation)
- The cabin is NOT placed in the live game ledger (a ledger write; needs the owner's go).
- The live rules do NOT have the `veh_lift_*` / `veh_storey*` keys (test rules only).
- The rider's 3D pose in the engine, and the 3D point-of-view photos of the ride (needs the editor session).
- The exit-38 path (a cabin outside the shaft) is not covered by a case yet.
- The popup is not drawn in the game; only its marker exists.

## 6. Presenting it
- Real photos only from a running window; cell pictures (the section and floor plan from the generator's BUILD rows) are labelled RENDER, not photographs.
- Decks: `#.#.calendar-dox/!.HQ-IQ-BOOK/!.PRESENTATIONS-THE-ONE-PLACE-STYLE-TOOLS-AND-HOW-TO-2026-11-18.md`. Debil pipeline: `~/film-<name>/build.sh` (Kokoro, EN voice, JA subtitles, narrator face).
