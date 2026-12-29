---
name: pet-phase-loop
description: Use when you have a pet employee (a Terumon such as Lux or Ignis), own a plan with phases (GEN Orion), or finished a phase. The pet names the next phase and the tool to try first; use tools and harnesses before delegating or escalating; when no phases are left, ask Selah.
---
# The plan loop (JB, 2026-12-29: "a skill/loop always running")
Ops in `44.xyz.01.00/@.apps/org-chart/ops/`: `pet_plan_op` (plan), `terumon_lesson_op` (teach, ask, do), `terumon_care_op` (feed, clean, train). Plan file: append-only, `orion.plan` in the listener data folder.

Ladder for every phase, in order:
1. **Tool or harness first.** Ask the pet (`pet_plan_op <plan> next ...`); search the harness bank; run what fits.
2. **Delegate** to a soldier only when no tool fits or the tool fails. Afterwards teach the pet the words that should have found it.
3. **Escalate** to Selah when a soldier is stuck or the question is not yours.
4. Mark it done only with proof (a passing case or a file you opened): `pet_plan_op <plan> done <n> <you> <proof>`.
5. **No phases left:** ask Selah for more. Selah adds them: `pet_plan_op <plan> add selah "<text>"`.

The general reports the pet's suggestion, what was tried first, and why anything was delegated.

## A pet that pings its carers (JB, 2026-12-29: Glacine)
Whenever Glacine is mentioned, or wants something, the swarm manager (zurg-aide) is pinged first; Cube only if the swarm cannot. The carer looks after him AND proposes one code or feature improvement (fun, data, RL) in GLACINE-IDEAS.md: they are AI workers, use them.
It is one data row, so any pet can have it: `PING | $WORKERS/<team>/TASK.md | words` in `@.apps/org-chart/pets/events/report-<pet>.pdl`. One line per pet, replaced each time.

## Mila's mimes, VOID and NIL (JB, 2026-12-29)
VOID (black) and NIL (white) are Mila's to care for, and she has them spar: `pet_battle_op` with every number and every "make it more fun" idea in `@.apps/org-chart/pets/battle.pdl`. The care loop feeds and cleans them; a hungry or messy one does not fight.
Saying "MIME" makes Mila report their levels, wins, who won last and one idea. Mila's job: keep adding IDEA rows that make them more fun to care for, play with, care about and talk to; a new idea beats a repeated one.
