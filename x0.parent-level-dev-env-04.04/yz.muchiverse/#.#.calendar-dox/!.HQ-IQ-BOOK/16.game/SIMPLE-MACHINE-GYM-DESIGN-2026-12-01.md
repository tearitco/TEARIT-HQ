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
