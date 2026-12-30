# Learnings and pitfalls, 2026-12-29 (the night the chart turned out to be mostly lights)
Onboarding steps: skill `boss-onboarding`.

## What was fake, and what fixed it
| Looked like | Was | Fix |
|---|---|---|
| desks busy | flags set by hand, never cleared | marker files from real processes (`BUSYFILE` rows, `busy-truth.sh`) |
| orders, favours, commands | lines appended to a text file | `dispatch_op order`: ordered, running, delivered, accepted |
| a team at work | its loop was paused | `keep.txt`: a listed loop is restarted and logged |
| game lead shipping | commits left on the Mac branch | compare branches; his first task is to land them |
| a queued swarm | the dispatcher was never started | a heartbeat loop in `keep.txt` |

## Pitfalls (each happened)
- A helper script marked "busy" after an ssh launch that did not return until the job ended: `cd X && setsid ... &` keeps ssh open. Use `cd X || exit 1; setsid ... &`.
- `oc_job_op` cuts a recipe row at space-pipe-space: inside a JUDGE write `a|b`. All three models "failed" on a judge cut in half.
- The harness also splits on `|`: put rows with pipes in fixture files.
- `realpath` into a short buffer crashes; rereading state without clearing it double-counts.
- Killing a loop can leave its sleeping child holding the lock; the restarted loop exits silently.
- A free model can fail with a server error once and work an hour later. Retry before judging it.
- A test order's words go to a free outside service: never private text.

## Free models that answered on the Mac (opencode 1.19.6, tested 2026-12-29)
`opencode/` + `deepseek-v4.1-flash-free`, `flint-v1.1-free`, `hy4-flash-free`, `iceman-free`, `mimo-v2.6-flash-free`, `muse-ember-1.1-free`, `nemotron-3.5-lightning-free`, `nemotron-3.5-super-vl-free`.
Names differ by machine: list them there (`opencode models opencode`) before using. Binary: `~/.opencode/bin/opencode`.

## The dispatcher
`@.apps/dispatch` (op `dispatch_op`, case `dispatch`, live data in `live/`, not in git). Queue rows `TASK | id | desk | machine | recipe | who uses it`. `loop-` tasks come round again. `SWARM | desk` lets one desk fill the machine's slots. Free models only; a recipe naming another is refused.

## The hai-term loop
`hai-loop.sh`: the swarm writes test sentences, the words hai does not know are counted (`zurg/hai-scores.tsv`), the swarm defines them, they are loaded. It measures words known, NOT understanding.

## Code debt from this night: NOT in the house standard (reviewed 2026-12-29)
| Piece | State | Wanted shape |
|---|---|---|
| `busy-truth.sh` (watcher and keeper in one) | shell, outside git, edited by inline scripts, no harness | two C ops (probe, keeper), rows in `.pdl`, one case each |
| `hai-loop.sh` | shell, outside git, no harness | FSM step rows (load, score, queue) over small ops, a case that can fail |
| `dispatch.sh` | 4-line shell heartbeat | pal loop calling `dispatch_op tick` |
| `dispatch_op.c` | C with harness `dispatch`, but one file doing queue, orders, intake, news | split by job; event pages so it shows in blueprintz |
Rule until replaced: do not edit the running scripts; build beside them, pass the cases, then switch.
