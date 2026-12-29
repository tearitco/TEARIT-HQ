---
name: agent-benchmarks
description: Use when you benchmark an agent, bot, router or model, or are asked whether the agents are learning, improving or getting worse. Says how to write the pass bar, keep a held-out set, record the run with bench_op, and read a trend without overclaiming.
---

# Agent benchmarks

Records live in `44.xyz.01.00/&.widgits/_shared-lib/bench/` (`scoreboard.pdl`, `SCOREBOARD.md`, `sets/`, `proof/`). Run the commands below from `_shared-lib/`.
Build once: `sh ops/build_hash_op.sh` (builds `ops/+x/bench_op.+x` too).

## Before the run
1. Write the pass bar in a PREREG file.
2. Keep a held-out set the learner never sees, one item per line (`#` lines do not count), from a writer who did not build the thing being tested. Save it as `bench/sets/<bench>-<version>.<ext>`.
3. Measure a baseline on the SAME set: what does the job today (rules, the hand router, or the same model with no examples). Name it exactly.

## After the run
Keep the per-item answers in `bench/proof/`, then:

    ops/+x/bench_op.+x add bench/scoreboard.pdl --date 2026-12-28 --learner NAME --bench ID --version v1 \
      --set bench/sets/FILE --n 24 --correct 10 --baseline "rules" --baseline-correct 8 \
      --judge WHO --prov live --source "bench/proof/FILE" --note "what changed"
    ops/+x/bench_op.+x md bench/scoreboard.pdl bench/SCOREBOARD.md

`list <ledger> [bench]` shows rows, `trend <ledger>` shows each series.

## Rules
- No held-out set or no baseline: no row. Do not make one up; say the run cannot be recorded.
- Changed set, scoring rule or task: new `--version`. (The op enforces the set and n; a changed scoring rule is on you.)
- `--prov backfill` = copied from old files. `live` = written by the run. Never write "verified" for a run you did not rerun.
- Never edit or delete a row. A wrong row: add a corrected run with a note saying which row is wrong.
- Read "within noise" as "not shown to have changed". A better score after you picked the prompt by looking at this set is not learning; use a fresh set.
- No private text in sets or proof: no real requests from the owner, no passwords, no paths under `xyzfs`. These files go into git.
