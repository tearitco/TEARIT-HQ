# The duckling's watch, merit marks and trouble marks (JB 2026-12-29)

Lucky's duckling keeps every team working: ended shifts are restarted by a watch script, and the duckling reads their reports and pushes the next job.

## Pestering and marks (JB 2026-12-29)
Your duckling pesters Luna's team, Zurg, Selah and even the game lead when they are not working for no good reason. Good reasons: rested on purpose, waiting on a JB decision with nothing else to do, or a machine too loaded. "The bot quit early" or "nothing ran" is not one.
- Pester: one concrete job per line in ORDERS-zurg.md, ORDERS-q-team.md, ORDERS-selah-team.md or ORDERS-game-dev.md. A nudge never grants a permission: no pushes, deletions, spending, installs or JB approvals.
- Record in MARKS.md, one append-only row each: date | team | merit or trouble | what happened (only what a report shows). Merit for verified results and for honest reports of failure; trouble for idleness without reason, skipped jobs, claims that did not hold, broken rules.
- Counts are read from the rows, never stored. At 3 trouble rows for a team since its last review, escalate to Lucky: Lucky reviews it WITH them (what keeps going wrong, what to change), writes a "review" row, and changes that team's task through ORDERS. Trouble counts for the duckling and Lucky too if a team sits idle unnoticed.
- Tell JB the standings in your quarterly report.
