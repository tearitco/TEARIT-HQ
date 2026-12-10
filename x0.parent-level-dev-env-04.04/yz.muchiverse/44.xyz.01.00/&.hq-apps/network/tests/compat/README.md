# Network browser compatibility yardstick (v1)

Deliberate, reproducible measurement assets for browser compatibility baselines (site sweep + seed WPT subset). This is **measurement infrastructure**, not a pass/fail gate in `nb_all_tests.sh`.

## Placement / naming

- `tests/compat/` — checked-in harness config/docs and runner scripts for compatibility yardsticks.
  - `sites_v1.json` — curated non-gated site list for sweep baseline v1.
  - `metrics_v1.md` — result/artifact schema and measurement notes for sweep v1.
  - `sweep_v1.py` — sweep runner v1 (drives live browser via desktop request/state/console files, emits schema-aligned `results.json` + `summary.md`).
  - `wpt_seed_v1.json` — seed WPT subset manifest (capability-aligned, small).
  - `wpt_run_v1.py` — WPT seed runner v1 (serves local WPT root, runs manifest tests, emits heuristic pass/fail/timeout/skip/unknown results).
- Results/reports: write run outputs under `/tmp/opencode/nb-compat/` (or another explicit, non-repo path) unless/until a specific report is intentionally committed as a roadmap artifact. Do **not** commit runtime captures, browser state files, or bulk WPT vendor data by accident.

## Sweep runner v1

Requires a running network browser/manager for the target house so relay/state files are live.

```bash
# smoke run (selected sites)
python3 x0.parent-level-dev-env-04.04/yz.muchiverse/44.xyz.01.00/&.hq-apps/network/tests/compat/sweep_v1.py \
  --ids example,example-org --timeout 30 --stop-before-go --label smoke

# full v1 site list
python3 x0.parent-level-dev-env-04.04/yz.muchiverse/44.xyz.01.00/&.hq-apps/network/tests/compat/sweep_v1.py \
  --timeout 45 --stop-before-go --label baseline-v1
```

Outputs: `/tmp/opencode/nb-compat/sweep_v1_<UTC>/results.json`, `summary.md`, and per-site artifacts/snapshots. Use `--house` to override house root; see `--help` for options.

## WPT seed runner v1

Requires a running network browser/manager and a local WPT checkout (expected at repo `wpt-import/wpt`, untracked) to serve tests from.

```bash
# smoke run (selected seed tests)
python3 x0.parent-level-dev-env-04.04/yz.muchiverse/44.xyz.01.00/&.hq-apps/network/tests/compat/wpt_run_v1.py \
  --ids dom-element-tagname,dom-node-nodename --timeout 20 --settle 2 --label smoke

# full seed manifest
python3 x0.parent-level-dev-env-04.04/yz.muchiverse/44.xyz.01.00/&.hq-apps/network/tests/compat/wpt_run_v1.py \
  --timeout 30 --settle 2 --label seed-v1
```

Outputs: `/tmp/opencode/nb-compat/wpt_seed_v1_<UTC>/results.json`, `summary.md`, and per-test artifacts/snapshots. Pass/fail detection is heuristic (console/page-state signals, e.g. Pass/Fail/assert/Harness markers in projected page state), so results are **signal**, not a full WPT conformance report. Use `--wpt-root`/`--manifest`/`--house` to override paths; see `--help`.

## Principles

- **Reproducible commands, saved artifacts:** every reported baseline ties to date, git HEAD, environment notes, and machine-readable results.
- **Honest metrics:** distinguish `loaded`/`timeout`/`error`, capture status/title/content signals and console error summaries; do not equate “page loaded / 0 JS errors” with full correctness or interactivity.
- **Non-gated bias:** v1 sweep prefers publicly accessible content/reference pages; login/CAPTCHA/DRM/bot-gated flows are out of scope and recorded as such when encountered.
- **No regressions:** `sh tests/nb_all_tests.sh` must remain **ALL TESTS PASS / RC=0**.

## Status

- Task 1: site list + metrics schema + placement decided.
- Task 2: sweep runner v1 implemented (`sweep_v1.py`) and smoke-validated (local fixture load reported `loaded/ready`; external runs are network/browser-state dependent and recorded as-is).
- Task 3 (this change): seed WPT manifest (`wpt_seed_v1.json`) and runner (`wpt_run_v1.py`) implemented and smoke-validated (local WPT tests served/loaded; heuristic detection captured fail/pass/assert signals from projected page state).
- Next: run/record reproducible baseline artifacts as environment allows and write gap triage (see `08-roadmap/2026-11-20-BROWSER-COMPAT-YARDSTICK-SPRINT.md`).
