# rmmc_stats_op draft (2026-12-23)

Not installed. The live tree, `xyzfs/users`, and every window were left alone. Binaries were built under `/tmp/rmmc-stats-draft` through `cpu_gate`.

## What was RAN

Both sources compiled. `vox_op.c` printed the existing indentation warnings and still exited 0 (the case uses `-Wall` without `-Werror`, the same as `vox_health.pdl`).

Scratch ledger `/tmp/rmmc-stats-draft/led`, data dir `@.apps/rmmc/vox`:

- `move asa 3 3 3` printed `at=3,3,3`, exit 0.
- `survival on` printed `survival=on`, exit 0.
- `hurt asa 5 test` printed `hurt=5`, exit 0.
- `wait 4` printed `turn=5`, exit 0.
- `hunger asa` printed `hunger=4 max=40 starved=0 hp=16 of 20 deaths=0 last_death_turn=0`.
- `rmmc_stats_op` wrote `hp=16` and `hunger=4`, exit 0.
- A second `hurt asa 3 test` then a second stats write produced `hp=13` and `hunger=4`.
- No arguments: exit 2. Actor `nobody`: exit 3.

The pal harness did not run the `.pdl`. The commands in that file were run by hand and matched those lines.

## What was not run

The case is not registered under `harness/cases`. No editor window. No live ledger.
