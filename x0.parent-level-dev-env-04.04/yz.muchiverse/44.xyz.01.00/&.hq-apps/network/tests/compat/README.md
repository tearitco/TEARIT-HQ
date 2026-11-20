# Network browser compatibility yardstick (v1)

Deliberate, reproducible measurement assets for browser compatibility baselines (site sweep + seed WPT subset). This is **measurement infrastructure**, not a pass/fail gate in `nb_all_tests.sh`.

## Placement / naming

- `tests/compat/` — checked-in harness config/docs and (later) runner scripts for compatibility yardsticks.
  - `sites_v1.json` — curated non-gated site list for sweep baseline v1.
  - `metrics_v1.md` — result/artifact schema and measurement notes for sweep v1.
  - `wpt_seed_v1.json` (planned, Task 3) — seed WPT subset manifest.
- Results/reports: write run outputs under `/tmp/opencode/nb-compat/` (or another explicit, non-repo path) unless/until a specific report is intentionally committed as a roadmap artifact. Do **not** commit runtime captures, browser state files, or bulk WPT vendor data by accident.

## Principles

- **Reproducible commands, saved artifacts:** every reported baseline ties to date, git HEAD, environment notes, and machine-readable results.
- **Honest metrics:** distinguish `loaded`/`timeout`/`error`, capture status/title/content signals and console error summaries; do not equate “page loaded / 0 JS errors” with full correctness or interactivity.
- **Non-gated bias:** v1 sweep prefers publicly accessible content/reference pages; login/CAPTCHA/DRM/bot-gated flows are out of scope and recorded as such when encountered.
- **No regressions:** `sh tests/nb_all_tests.sh` must remain **ALL TESTS PASS / RC=0**.

## Status

- Task 1 (this change): site list + metrics schema + placement decided.
- Next: implement sweep runner v1, run baseline, curate seed WPT manifest/harness, write gap triage (see `08-roadmap/2026-11-20-BROWSER-COMPAT-YARDSTICK-SPRINT.md`).
