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
