# Network browser compatibility yardstick (v1)

Deliberate, reproducible measurement assets for browser compatibility baselines (site sweep + seed WPT subset). This is **measurement infrastructure**, not a pass/fail gate in `nb_all_tests.sh`.

## Placement / naming

- `tests/compat/` — checked-in harness config/docs and runner scripts for compatibility yardsticks.
  - `sites_v1.json` — curated non-gated site list for sweep baseline v1.
  - `metrics_v1.md` — result/artifact schema and measurement notes for sweep v1.
  - `sweep_v1.py` — sweep runner v1 (drives live browser via desktop request/state/console files, emits schema-aligned `results.json` + `summary.md`).
  - `wpt_seed_v1.json` (planned, Task 3) — seed WPT subset manifest.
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

## Principles

- **Reproducible commands, saved artifacts:** every reported baseline ties to date, git HEAD, environment notes, and machine-readable results.
- **Honest metrics:** distinguish `loaded`/`timeout`/`error`, capture status/title/content signals and console error summaries; do not equate “page loaded / 0 JS errors” with full correctness or interactivity.
- **Non-gated bias:** v1 sweep prefers publicly accessible content/reference pages; login/CAPTCHA/DRM/bot-gated flows are out of scope and recorded as such when encountered.
- **No regressions:** `sh tests/nb_all_tests.sh` must remain **ALL TESTS PASS / RC=0**.

## Status

- Task 1: site list + metrics schema + placement decided.
- Task 2 (this change): sweep runner v1 implemented (`sweep_v1.py`) and smoke-validated (local fixture load reported `loaded/ready`; external runs are network/browser-state dependent and recorded as-is).
- Next: run/record a reproducible v1 baseline (as environment allows), curate seed WPT manifest/harness, write gap triage (see `08-roadmap/2026-11-20-BROWSER-COMPAT-YARDSTICK-SPRINT.md`).
