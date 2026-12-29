# Are the agents learning? The scoreboard (2026-12-28)

JB asked for skills, documentation and real records of whether the agents are learning.

## What is built
- `_shared-lib/ops/bench_op.c`: `add`, `list`, `trend`, `md`.
- `_shared-lib/bench/scoreboard.pdl`: one row per run: date, learner, benchmark and version, held-out set hash, n, correct, baseline and its score, judge, backfill or live, proof, note. Capped at 2000 rows.
- `_shared-lib/bench/SCOREBOARD.md`: made from the rows.
- `_shared-lib/harness/bench_op.pal`: 32 checks.
- Skill `.claude/skills/agent-benchmarks`.

## What the first records say
**Nothing yet shows an agent learning.** Two rows: gemma3:270m picking among 7 made-up tools, 9/24 then 10/24 with two different example sets, against 3/24 with no examples. The step from 9 to 10 is noise. Examples in the prompt are not training, and the tools are not house tools. The baseline says that examples help; it is not a bar for giving the model a job, because no rule router was measured on that set.

## Past runs left out
| Run | Why |
|---|---|
| gemma3:270m with no examples (3/24) | It is the baseline of the two rows; it has none of its own |
| Attrition router, sets of 62, 124 and 93 requests (2026-12-28) | The report gives numbers, but the test sets and answers are not on this machine, so the set cannot be hashed or the score recounted |
| gemma3:270m on the 62 house requests | Same reason |
| Work router, 36 of 40 (2026-11-22) | Only a comment in the case file states it; no per-item answers or baseline found |
| Free-worker grades and concept-bank weights | Not a held-out test with a baseline (not examined row by row) |

The attrition runs are the most useful ones to add. Copy their `r2` folder here, then backfill them.

## Limits
- The chain in each row catches an edited, removed or reordered row, not rows cut off the end. Git does that.
- Someone who rewrites the whole file with fresh hashes is not caught.
- The hash proves which set was named, not that the learner never saw it.
- "Judge" is what the writer of the row typed.
- The noise reading is a rough 95% bar on two counts. It ignores that both runs used the same items.
- Not built or tried on Windows or the Mac.
