# 2026-11-20 — Browser compatibility yardstick sprint (plan)

**Status:** planned (deliberate start).
**Branch context:** `opencode@c33f09dee` (local).
**Baseline:** fresh build `BUILD_RC=0`, unified `tests/nb_all_tests.sh` **ALL TESTS PASS / RC=0** (`/tmp/opencode/nb_all_tests_unified_final.log`). Tracked G-KPIs from `2026-10-18-BROWSER-BURNDOWN.md` (incl. G2.3/G2.4/G2.5/G2.6/G3.4) are wired and green per current audit.

## Why this sprint

`2026-10-20-CHROME-REPLACEMENT-SIZING.md` sets the goal as a Chrome-replaceable browser and calls for measurable yardsticks (WPT + site sweeps, I1) and cheap compatibility wins. `2026-10-27-NETWORK-BROWSER-HANDOFF.md` (2026-11-02 notes) recommends measurable progress on non-gated pages over further CFVM/API-hunt work. With the G-KPI suite green, the next long-haul need is a **repeatable compatibility baseline** to prioritize work by evidence.

## Existing (untracked) baseline assets — inventory, not committed

Present in working tree as untracked (`wpt-import/`): prior sweep scripts (`test_sweep.py`, `top50_sweep*.py`, `full_sweep.py`), `run_wpt_test.py`, `SWEEP_REPORT.md`, `top50_results.json`/`top10_results.json`, `sweep_log.txt`, and a large `wpt/` tree. These contain hardcoded absolute paths and ad-hoc metrics (e.g. prior report: 42 sites “loaded”, 0 JS errors) and should be treated as **prior exploratory artifacts**, not the source of truth. This sprint formalizes what is worth keeping, with reproducible, checked-in tooling/config and explicit metrics/limitations.

## Sprint goal

Establish a small, repeatable compatibility yardstick (curated non-gated site sweep + seed WPT subset) that produces saved, inspectable artifacts and a prioritized gap list, without regressing the existing test suite.

## Deliverables

1. **Curated non-gated site sweep v1 (reproducible)**
   - Checked-in, versioned site list (target ~25–40 R1 “daily reader/content” sites; exclude login/CAPTCHA/DRM/bot-gated flows) with rationale/categories.
   - Runner (or curated evolution of existing scripts) driven via browser relay/request/state/console files that records per site: outcome (loaded/timeout/error), elapsed time, final URL/title/status, console error summary/classes, basic content signal (e.g. projected/content row count), and artifact references (state/frame snapshot paths/hashes as feasible).
   - Committed baseline report: machine-readable results + short markdown summary, tied to HEAD/date/environment and stating scope/limitations (network-dependent, no interactive/login flows unless added).

2. **Seed WPT subset + pass-rate harness (I1 start)**
   - Manifest of a small capability-aligned subset from `wpt-import/wpt/` (DOM/core, URL/encoding, selectors/events, safe fetch basics, etc.) with skip reasons for out-of-scope tests.
   - Local-serve + run + collect harness emitting pass/fail/timeout/skip counts and per-test results in a machine-readable file.
   - Summary of current pass rate and top failure categories (signal, not a full fix pass).

3. **Gap triage**
   - Short prioritized list of 3–5 concrete compatibility fixes suggested by sweep/WPT evidence (failing site/test, observed symptom, suspected area). Feeds next sprint.

## Out of scope

- Full WPT integration/pass-rate chase (I1 is multi-sprint).
- Cloudflare/`cf_clearance`/fingerprint bypass, `Worker` runtime, DRM (fingerprint-grade/decision items).
- JIT (group F), worker sandbox implementation, extensions/DevTools.
- Unscoped engine/layout rewrites.

## Task breakdown

| # | Task | Output / evidence |
|---|---|---|
| 1 | Inventory/formalize: define metrics schema, site list, and handling plan for `wpt-import/` assets (what to commit as harness/config vs keep external/untracked) | checked-in list/schema + notes |
| 2 | Implement sweep runner v1 and produce a reproducible baseline run | results JSON + markdown report + artifacts |
| 3 | Curate seed WPT manifest and implement pass-rate collection | manifest + results JSON + summary |
| 4 | Analyze and write prioritized gap triage | triage doc with evidence |
| 5 | Verify no regression; document run commands | fresh `nb_all_tests.sh` **ALL TESTS PASS / RC=0**; reproducible commands recorded |

## Verification / definition of done

- Sweep and WPT seed runs repeatable from documented commands with saved artifacts/reports tied to HEAD/date.
- Scope/limitations stated explicitly; no overclaim from “page loaded/no JS errors” alone.
- `sh tests/nb_all_tests.sh` remains **ALL TESTS PASS / RC=0** on sprint HEAD.
- All commits scoped on `opencode` (explicit pathspecs); no accidental inclusion of `wpt-import/` vendor data, runtime state, or unrelated files.

## Risks / notes

- **Network variability/bot gates:** prefer stable content sites; record environment-sensitive outcomes.
- **WPT fit:** seed subset must match current capabilities to yield signal.
- **Runtime:** keep curated sets bounded; lightweight artifacts.
- **Measurement discipline:** artifact-verified, identity-based reads (per house rules).

## Immediate next bite (deliberate)

Start with Task 1 only: define the v1 site list + metrics schema and decide harness placement/naming in-repo (small, reviewable change), before running long network sweeps.
