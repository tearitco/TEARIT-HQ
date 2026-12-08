# Simple-machine gyms: one machine per museum page, a tutorial, and an entity that runs it (owner idea, 2026-12-01)

Status (updated 2026-12-06): the LEVER gym is BUILT as data + op + case (decision D221, `@.apps/simple-machines`, harness `simple_machines` 40/40); NOT built: the museum page window, the tutorial, the entity that runs it, the pulley and the other machines. Original status: IDEA from the owner, NOT BUILT. Labels: IDEA (owner's words), PLAN (our reading), NOT BUILT.

## The owner's shape (IDEA, verbatim intent)
- Each simple machine (lever, pulley, inclined plane, wheel and axle, screw, wedge, and so on) gets a "gym": a museum page with ONE machine on it.
- The gym has a tutorial that explains the machine.
- An entity runs the machine: the player watches or drives it, and the entity (Asa or Ava) operates it in the sim.

## What it would reuse (PLAN, to be checked before building)
- The museum page pattern already used by the NAND elevator window (`@.apps/nand-logic/museum/elevator/`): one machine, one window, one ledger.
- The ledger rule: each run is an append-only row through a verb. The machine's numbers live in RULE rows, and the physics (lever, pulley, plane) is one op called from an event page, as the house standard says (D92).
- The tutorial pattern from the rmmc tutorial (`RMMC-TUTORIAL-FIRST-PERSON-DRIVE-HANDOFF-AND-ROADMAP-2026-11-26.md`).
- The entity pattern: an actor runs a verb, like a rider runs a vehicle verb in the vox ledger.

## Decisions for the owner (DECIDE)
1. Which machines first (the lever and the pulley are the smallest gyms).
2. One museum page per machine, or one page with a switch between machines?
3. Does the entity run the machine by its own AI, or by the same keys the player uses?

## Order if approved (PLAN)
1. The lever gym: one page, one op, one tutorial, one entity run, with a harness case that can fail.
2. Then the pulley, reusing the lever's pattern.

## Owner decisions and the honest status, 2026-12-08
**Status RAN today:** the LEVER gym is data plus one op plus a case (`@.apps/simple-machines`: `lever_op.c`, `rules.pdl`, `concepts.pdl`; harness `simple_machines` **40/40**, re-run 2026-12-08). **There is no picture of it**: there is no gym page, no window, no scene to photograph (owner, 2026-12-08: "I don't see a picture for the gym"). Concept bank of the app (10 rows): lever BUILT, torque BUILT, mechanical advantage BUILT, conservation of energy BUILT, friction loss BUILT, fulcrum PARTIAL, `simple machine` PARTIAL; **pulley, inclined plane, wheel and axle are PLAN only; wedge and screw have no rows at all.** NOT BUILT: every gym page, the tutorial, the entity that runs a machine.

**Owner decisions (2026-12-08):** (1) a gym is a PICTURE, not an op: each machine gets a museum page you can see (the NAND elevator window `@.apps/nand-logic/museum/elevator/` is the pattern). (2) ONE tutorial shows all the gyms. (3) **Each gym's lesson makes its own video** through the tutorial harness (the Watch button, plan 18.10 to 18.11): a lesson per machine, a `VIDEO` row with `out | XO`, `SCENE` rows so the pictures are real photographs of the gym page, and a `SERIES | gyms` row; no mp4 ships.

**Build order per machine (DESIGN):** RULE rows + the op + concept rows with priors (the free worker drafts the concept rows and the lesson and `LINE` text, judged by `cline_judge_op`; the op and the page are mine) -> the gym page (a desk plus event rows; the entity runs it) -> the lesson and `SCENE` rows -> the film by the Watch button -> a harness case that can fail, with the photograph checked by `board_probe_op` (a known-good control first). Six machines: lever (op BUILT, page next), pulley, inclined plane, wheel and axle, wedge, screw.

**Proposed schedule (an ESTIMATE, not a commitment; it needs the owner's OK and is NOT in the 2-day plan of the 2026-12-08 report):** day 1: the lever gym PAGE plus its lesson and film (this sets the pattern); day 2: pulley and inclined plane (ops, cases, pages); day 3: wheel and axle and wedge; day 4: screw, the all-gyms tutorial series and the six films. KPIs (TARGET): each gym has a passing case, a photograph, a concept row set with priors, and a film made by the button in 3 minutes or less; at least half of the lesson and concept text drafted by the free worker and passed by its judge; the free worker's repaired pass rate per job type read from the ledger.

## The gym is a 3D machine in the rmmc world that Asa or Ava operates and a user can BUILD (owner, 2026-12-08) — DESIGN, nothing of this is built
Owner: "it should be the real 3D demonstration of the lever, including Asa/Ava if necessary (probably is). It's a user tutorial: they can use and build with simple machines." This REPLACES the text window of the first slice (commit 0d2479184, a stand-in: keep it as the numbers panel, not as the picture).

**Shape (reuses the car/vehicle family, D161 to D215; read `vox_op.c` section "The 4 verbs" and `@.apps/rmmc/vox/rules.pdl` lines 91 to 190 first):**
1. A lever is ROWS, like a car: a `MODEL | lever | length | width | height` (the bar, in cells), parts (bar cells, ONE fulcrum cell, a plate at each end), a `MATERIAL` per part (plank, iron). Nothing about arm lengths is stored: `lever_op` DERIVES the effort arm and the load arm from WHERE the fulcrum cell sits along the bar times `veh_cell_um` (derived on every read, like the car's top speed). Move the fulcrum cell and the physics changes: that is how a user builds and learns.
2. The load is a real thing on the load plate: its mass is MATERIAL density x volume of the placed blocks (a stone block, a crate). The effort is the actor: Asa or Ava stands on or pushes the effort end; their force is a RULE row (body mass x gravity), not typed.
3. New verbs in the vox ledger, each an op with a refusal list like `door enter exit drive`: `lever_build` (place a part, through the existing place verb and a recipe, D210), `lever_board` (an actor steps on the effort plate), `lever_push` (one row: actor, effort, lever_op solve -> the load lifts N cells, or it does not: `balanced=` decides), `lever_load` (put or take a block on the load plate). Every push is a ledger row; the picture is a projection (the board draws the bar tilted by the derived angle; the tilt is a view, the rows are the fact).
4. Real process, named in the log: torque balance (effort x effort arm = load x load arm), mechanical advantage, work conserved up to pivot friction (RULE lever_eff_pct = 95, the GAME CONVENTION already labelled). The bar being rigid is a GAME CONVENTION.
5. Asa/Ava: a MACHINE is operated by an actor already in the world (the same seat/board idea as `enter`), so the tutorial film shows the real character stepping onto the plank and the block rising. The user can drive the same keys (`relay keys only`).

**Tutorial (all gyms in ONE series, each lesson its own film):** lesson "lever": steps are real photographs of the 3D board (scene rows through `scene_shot.sh`, edits injected by `edit:` into a SCRATCH copy): 1 the empty bar and the pivot; 2 a stone block on the short arm; 3 Asa steps on the long end (the block rises); 4 move the pivot (the same push now lifts less or more); 5 build your own: place a plank and a pivot yourself. A `VIDEO | v_lever | ... | XO` row, a `SERIES | gyms` row; no mp4 ships. The text window of the first slice is the numbers overlay.

**Order (PLAN, estimate; needs the owner's OK before building):** (a) design-choice answers and D229 (done below); (b) `lever_op` gains `from-cells <fulcrum_cell> <bar_len> ...` so the arms come from cell positions (small, a case with hand numbers); (c) the vox rows and verbs `lever_build/board/push/load` with refusals and a replay-exact case (the ledger rule: `replay` reproduces it, a hand-edited ledger is refused); (d) the projection draws the tilted bar; ONE photograph of the whole thing, opened and looked at; (e) the lesson and its film by the Watch button; (f) the stranger test: someone builds a lever from the lesson alone. Then pulley, inclined plane, wheel and axle, wedge, screw reuse (b) to (e). Honest size: (c) and (d) are the heavy part (engine caps: 128 boxes / 80 models are FULL on the island, D226 addendum 2, so the bar and plates must be voxel cells or a scratch desk, not new boxes: check with the engine report before promising a picture).
