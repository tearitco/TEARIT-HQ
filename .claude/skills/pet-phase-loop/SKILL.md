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
