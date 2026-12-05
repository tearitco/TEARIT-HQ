# 2026-11-20 — Browser compatibility baseline + gap triage (v1)

**Status:** initial baseline recorded (local WPT seed + curated site sweep) with prioritized gaps.
**Branch:** `opencode`
**HEAD:** `bb9db21ebb121228d7e68597c4fbcee2878a7448`

## Baseline artifacts (reproducible runs, /tmp)

Measurement infrastructure: `x0.parent-level-dev-env-04.04/yz.muchiverse/44.xyz.01.00/&.hq-apps/network/tests/compat/` (`sites_v1.json`, `sweep_v1.py`, `wpt_seed_v1.json`, `wpt_run_v1.py`, `metrics_v1.md`, `README.md`).

### 1) WPT seed v1 (local, served from untracked `wpt-import/wpt`)

- Run: `/tmp/opencode/nb-compat/wpt_seed_v1_20261120T200013Z/` (`results.json`, `summary.md`, per-test artifacts)
- Manifest: `browser-wpt-seed-v1` v1 (12 plain `.html` tests, capability-aligned)
- Result: **1 pass / 7 fail / 0 timeout / 4 unknown / 0 error / 0 skip** (pass rate 8.33%, 42.1s)
  - Pass: `encoding-bom-handling`
  - Fail (assert/failure signals): `dom-element-tagname`, `dom-node-nodename`, `dom-comment-constructor`, `dom-text-constructor`, `dom-document-createcomment`, `dom-document-createtextnode`, `dom-node-textcontent`
  - Unknown (no clear projected pass/fail signal): `url-a-element`, `url-a-element-origin`, `console-timing-logging`, `console-count-logging`
- Notes: detection is heuristic from console/projected page-state signals (Pass/Fail/assert/Harness markers); unknown does not imply pass or fail. Earlier smoke (`wpt_seed_v1_20261120T195217Z`) confirmed heuristic capture from page-state results.

### 2) Site sweep v1 (curated non-gated list, live network/browser)

- Run: `/tmp/opencode/nb-compat/sweep_v1_20261120T200351Z/` (`results.json`, `summary.md`, per-site artifacts)
- Suite: `browser-compat-sites-v1` v1 (30 sites)
- Result: **22 loaded / 6 timeout / 2 error / 0 skipped**, 4 sites with sampled console errors (406.3s)
  - Loaded: 22 (incl. Wikipedia, web.dev, WHATWG/W3C/RFC/Python/Rust/Go/Node docs, kernel/gnu/arch, NPR/Reuters/APNews/lite.cnn, textfiles/info.cern/httpbin links+html, etc.)
  - Timeout (`load_timeout`, status often stuck `loading` or `script aborted - partial page`): `example`, `iana-example` (final observed `example.com`, `loading`), `mdn-js`, `mdn-css`, `debian`, `example-org`
  - Error (non-ready/aborted): `mdn-html` (`script aborted - partial page`, content projected), `bbc-news` (`script aborted - partial page`)
  - Console error signal (loaded but with sampled JS errors): `wikipedia-main`, `wikipedia-article`, `archwiki`, `wikipedia-text` all sampled `LOG|TypeError: cannot set property 'innerHTML' of undefined`
  - Bot/challenge/interstitial notes (heuristic): `ietf-rfc-http`, `go-dev`, `nodejs`, `apnews` (APNews title/content indicate "Just a moment..." interstitial despite `loaded` status)
- Notes: network- and environment-dependent; `loaded` reflects observable ready/status/content signals, not full correctness/interactivity/visual fidelity.

## Prioritized gap triage (3–5 concrete fixes, evidence-backed)

### G1 (P1) — DOM core spec/behavior mismatches (tagName/casing, constructors, basic node APIs)

- **Evidence:** WPT seed fails: `dom-element-tagname` (e.g. expected `"I"` got `"i"`; SVG/namespace/document-adoption cases), `dom-node-nodename`, `dom-comment-constructor`, `dom-text-constructor`, `dom-document-createcomment`, `dom-document-createtextnode`, `dom-node-textcontent` (many assert errors; pass/fail/assert signal counts recorded per test in artifacts).
- **Symptom:** Fundamental DOM getters/constructors/factory methods and text/node semantics diverge from expected behavior/casing rules.
- **Suspected area:** DOM implementation (element/node name casing by namespace/document context, constructor/property semantics, create* factories, `textContent`/CharacterData behavior).
- **Why first:** Core DOM correctness underpins most page scripts and frameworks; fixing these improves broad compatibility and WPT signal.

### G2 (P1) — Script aborts / partial-page loads on real sites

- **Evidence:** Site sweep `mdn-html` (error, `script aborted - partial page`, content 514), `mdn-js`/`mdn-css`/`debian` (timeout, `script aborted - partial page`), `bbc-news` (error, `script aborted - partial page`, content 690). Pages project partial content/title but do not reach clean ready state.
- **Symptom:** Script execution aborts mid-load, leaving partial content and preventing ready completion.
- **Suspected area:** JS engine/runtime compatibility and error handling for site scripts; missing/incorrect DOM/Web APIs used by these pages causing fatal script failures and abort state.
- **Why:** Recurring across major content/doc sites; blocks "loaded and usable" outcomes and inflates timeouts/errors.

### G3 (P1) — Repeated `innerHTML` null-target runtime errors on loaded pages

- **Evidence:** Site sweep loaded pages with sampled console errors: `wikipedia-main`, `wikipedia-article`, `archwiki`, `wikipedia-text` all report `LOG|TypeError: cannot set property 'innerHTML' of undefined` (ready, substantial content projected).
- **Symptom:** Page scripts throw when setting `innerHTML` on missing elements; pages still reach ready but with runtime errors (potential broken dynamic behavior).
- **Suspected area:** DOM query/selection or element lifecycle/availability differences (`getElementById`/selectors returning null/undefined where scripts expect nodes), or related DOM mutation/timing issues.
- **Why:** Common, repeated failure signature on high-value content sites; targeted fix may clear a class of script errors.

### G4 (P2) — Load-completion / status lifecycle stuck in `loading` despite content

- **Evidence:** Site sweep `example`, `example-org` (`timeout`, `page_status=loading`, title/content present), `iana-example` (`timeout`, final observed `https://example.com/`, title `Example Domain`, `loading`) — consistent with earlier smoke probes. Pages appear to have fetched/projected basic content but never transition to ready.
- **Symptom:** Navigation settles with content available but status remains `loading`, causing timeouts in readiness-based flows and misleading state.
- **Suspected area:** Load lifecycle/finalization (subresource or script completion tracking, navigation/redirect completion, ready-state signaling) in manager/worker integration.
- **Why:** Affects even simple pages and measurement reliability; may also mask true load completion on other sites.

### G5 (P2) — URL/console WPT seed tests: environment mismatch and/or undetected results (unknown)

- **Evidence:** WPT seed `url-a-element`, `url-a-element-origin`, `console-timing-logging`, `console-count-logging` all `unknown` (loaded/ready, 0/0/0/0 detected tokens, `console_delta_chars=0`).
- **Artifact investigation:** `console-timing-logging.html` and `console-count-logging.html` depend on WPT WebDriver BiDi/testdriver infrastructure (`testdriver.js?feature=bidi`, `test_driver.bidi.log.entry_added`) not present in this environment — pages load but produce no standard testharness Pass/Fail UI, so "unknown" reflects harness/environment mismatch (seed selection issue) rather than a measured browser result. `url/a-element.html` and `url/a-element-origin.html` load with minimal projected content and no detected testharness result markers despite required resources being served; unclear whether tests executed/reported outside current projection/heuristics or hit compat/runtime issues silently.
- **Suspected area:** Seed curation (exclude/replace testdriver-BiDi-dependent console tests for this runner) and targeted investigation of URL `<a>` parsing/origin tests (artifacts, script execution, result rendering/projection).
- **Why:** Improves seed signal quality and may reveal real URL API compatibility gaps once observability is resolved.

## Recommended next steps

1. **Investigate artifacts for G5** (distinguish "not detected" vs "not passing/running") and refine harness signals only if evidence warrants; then target URL parsing/console API gaps if real.
2. **Tackle G1/G3 in DOM/runtime layer** with focused fixes validated against the seed tests and affected site console errors.
3. **Diagnose G2/G4** via per-site console/page artifacts and load lifecycle traces (script abort causes, stuck-loading conditions) to separate engine-missing-API issues from lifecycle bugs.
4. **Re-run baselines** (seed sweep + site sweep) after fixes to track deltas; keep results as saved artifacts tied to HEAD/date (commit curated summaries when useful).

## Caveats

- Baseline artifacts are in `/tmp/opencode/nb-compat/` and may be ephemeral; summaries above capture key outcomes. Re-run via `tests/compat/sweep_v1.py` and `tests/compat/wpt_run_v1.py` for fresh evidence.
- Pass/fail/site-loaded counts are **signals**, not conformance or full correctness claims.
