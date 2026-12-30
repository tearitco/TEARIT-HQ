# motivation: the duckling gets idle desks moving, with no model and no tokens
A desk runs a model (claude or other) for its boss. When it is idle the duckling may make it run this state machine instead.

    look (org chart) -> decide (ops/motivate_op) -> EVENT -> event page (events/<name>) -> verb (ops/motivate_act)

| To | Edit |
|---|---|
| change the grace time or the warning, turn it off, turn chores off | `rules.pdl` |
| add, remove or reword a move | `moves.pdl` |
| change who is reached and where their orders go | `teams.pdl` |
| add or remove a chore (any harness case that works in a scratch folder) | `chores.pdl` |
| change what HAPPENS on nudge, chore, win or lose | the page `events/<name>/` (blueprintz or by hand; `verbgen` never overwrites an edited page) |
| remove all of it | delete this folder and the one `tick` line in the duckling's watcher |

**The chore is a penalty.** A nudge gives a grace time to take initiative; still idle after it, the desk owes a chore until it has really run.

State: one ledger (append-only, trimmed to the last 2000 rows). Weights are derived from its rows every time, never stored.
Limits: "win" only means the desk lit up within the window, which can happen for other reasons. A chore is run by a script for the desk; it is not that agent's work.
Test: harness cases `motivate` (decisions) and `motivate_events` (the pages really run). Build: `scripts/build.sh`.
