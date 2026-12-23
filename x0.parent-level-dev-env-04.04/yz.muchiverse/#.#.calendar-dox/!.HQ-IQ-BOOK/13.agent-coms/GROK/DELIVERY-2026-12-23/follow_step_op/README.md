# follow_step_op draft

Not installed. The case compiles `$HOUSE/@.apps/doom/ops/follow_step_op.c`. That path is not in the live house. The run below used a scratch house so the live tree was not edited.

## RAN

Scratch house `/tmp/follow-house` with `xyzfs` and a copy of this `.c` at `@.apps/doom/ops/follow_step_op.c`. Scratch harness `/tmp/follow-house/harness` held the case, the pal, and copies of `harness_case_op.+x` and `harness_verdict_op.+x`. Prisc was built from `system/prisc+x.c` to `/tmp/follow-house/prisc`.

`case_table_op /tmp/follow-house/harness follow_step_op --run --prisc /tmp/follow-house/prisc` printed `follow_step_op | PASS | 26 | 0 | -` and `SUMMARY pass=1 fail=0 nopal=0 noresult=0 stale=0`. Verdict file first line: `VERDICT|PASS|passed=26|failed=0|cases=/tmp/follow-house/harness/cases/follow_step_op.pdl`.
