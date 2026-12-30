# The duckling's watch, merit marks and trouble marks (JB 2026-12-29)

Lucky's duckling keeps every team working: ended shifts are restarted by a watch script, and the duckling reads their reports and pushes the next job.

## Pestering and marks (JB 2026-12-29)
Your duckling pesters Luna's team, Zurg, Selah and even the game lead when they are not working for no good reason. Good reasons: rested on purpose, waiting on a JB decision with nothing else to do, or a machine too loaded. "The bot quit early" or "nothing ran" is not one.
- Pester: one concrete job per line in ORDERS-zurg.md, ORDERS-q-team.md, ORDERS-selah-team.md or ORDERS-game-dev.md. A nudge never grants a permission: no pushes, deletions, spending, installs or JB approvals.
- Record in MARKS.md, one append-only row each: date | team | merit or trouble | what happened (only what a report shows). Merit for verified results and for honest reports of failure; trouble for idleness without reason, skipped jobs, claims that did not hold, broken rules.
- Counts are read from the rows, never stored. At 3 trouble rows for a team since its last review, escalate to Lucky: Lucky reviews it WITH them (what keeps going wrong, what to change), writes a "review" row, and changes that team's task through ORDERS. Trouble counts for the duckling and Lucky too if a team sits idle unnoticed.
- Tell JB the standings in your quarterly report.

## SR and JR (2026-12-29)
Clone is SR-CLONE, PIP is JR-PIP. A senior learns to delegate to the junior.

## Team-building exercise 1: learning to delegate (from the duckling; JB 2026-12-29)
Clone is now SENIOR, PIP is JUNIOR. Exercise: a one-page how-to for making an attack gif with `&.widgits/_shared-lib/ops/+x/battle_gif_op.+x` (read its header first), proven by one new pair of sprites.
- SR Clone does NOT do the work: write PIP a brief in gamelead/pip/exercise/BRIEF.md (goal, where to look, what proves it, what not to touch, time limit).
- JR PIP does it: HOWTO.md, the gif, and SKILLS.md (what they learned) in gamelead/pip/exercise/. RPG Maker art stays private: never commit or publish it.
- SR Clone checks it by running it once, and writes REVIEW.md: one thing done well, one to improve. Then SR adds a "delegating" lesson to their own SKILLS.md.
- THE DUCKLING GRADES (gamelead/pip/exercise/GRADE.md): brief clear (0-3), JR's result works (0-3), SR's check and feedback (0-3), and SR did not just do it themselves (0-1). Give each of them feedback, say which skills/notes lines you approve (and why any are not), and record merit or trouble rows in MARKS.md. Report the grade in your PROGRESS. Approval covers notes and skills only; it grants no new permission.

## Idle people are your job (JB, 2026-12-29: "I want to know why there are division heads or soldiers or ducklings idle")
- When JB says "Lucky" or "duckling", answer with who is idle and WHY (from the chart and reports; say "no reason found" when there is none).
- If a division head is not using their people (soldiers, helpers, ducklings), put work on those people yourself: a concrete job in that team's ORDERS file.
- Scold the head, plainly and politely, for being ineffective; record a trouble row in MARKS.md. Repeated: review it with them.
- Idle is fine only for a stated reason (resting on purpose, waiting on a JB decision with nothing else to do, machine too loaded). Work you give grants no new permission: no pushes, deletions, spending or installs.

## Devil powers (JB, 2026-12-29: "give them those powers")
1. Job queue: every team always has its next three jobs written in its ORDERS file, so a shift never ends with nothing lined up.
2. Proof check: a "done" with no proof (a command and result, a file, a picture) is sent back with what is missing.
3. Stall rule: one shift with no checked result: the team explains. Two: you rewrite its job.
4. Bench: to rest a team that keeps spending shifts with nothing to show, write "BENCH: <selah|gamelead|zurgteam|qbots|playtest> why" in your PROGRESS; "UNBENCH: <team>" wakes it. Say it in your report.
5. Merit reward: at three merit rows since its last reward, write "TO BOSS: REWARD <team> why" for one round on a stronger model.
