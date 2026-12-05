# Sweep metrics schema v1 (browser compatibility yardstick)

Defines what a sweep baseline run should record. Runners may store results as JSON; this document is the normative field guide for v1.

## Run metadata (`run`)

- `schema_version`: `1`
- `suite`: `"sites_v1"` (or other named suite)
- `started_at`, `finished_at`: ISO-8601 timestamps
- `git_head`: commit SHA (and branch name if available)
- `runner`: script name/version or command used
- `browser`: how driven (e.g. relay `network_browser_request.txt` against running manager/renderer)
- `environment`: brief notes (host, network assumptions, whether live desktop/browser was running)
- `site_list`: path/name + version/hash of the curated site list used
- `notes`: freeform caveats (network variability, bot gates observed, partial run, etc.)

## Per-site result (`results[]`)

### Identity
- `id`: site id from list
- `name`: display name
- `url`: requested URL
- `category`: from list

### Outcome
- `status`: one of `loaded` | `timeout` | `error` | `skipped`
- `error_kind` (optional): e.g. `load_timeout`, `request_write_failed`, `status_read_failed`, `navigation_error`, `bot_gate_suspected`, `unknown`
- `final_url` (optional): URL observed after load, if available
- `page_status` / `status_line` (optional): browser status text (e.g. `Status: ready`, `Status: loading`, error status)
- `title` (optional): page title if available

### Timing
- `duration_ms`: total time spent on the site attempt
- `wait_ms` (optional): time waiting for ready/settle

### Content / health signals
- `content_count` (optional): projected/content row count if available from page/state/ui files
- `console_error_count` (optional): number of console error-like entries observed for this navigation (method must be documented)
- `console_error_samples` (optional): bounded sample (e.g. up to 5) with stable truncation
- `notes` (optional): e.g. "redirected", "interstitial text visible", "possible bot challenge", "blank/low content"

### Artifacts (optional but preferred)
- `artifacts`: object with paths or hashes for captured evidence, e.g.
  - `page_state_path` / `page_state_hash`
  - `ui_state_path`
  - `console_path` (or a per-site console snapshot path)
  - `frame_path` / `frame_hash`
- Artifact capture must be **identity-based** for the run (do not guess from "newest file on disk" in shared environments).

## Aggregate summary (`summary`)

- `total`, `loaded`, `timeout`, `error`, `skipped`
- `with_console_errors` (count) and/or error-class tallies (if measured)
- `duration_ms_total`
- `limitations`: explicit statement that sweep measures load/observable signals, not full correctness, interactivity, or visual fidelity

## Measurement rules

- **Do not claim correctness from load alone.** A `loaded` result with 0 sampled console errors is not proof of correct rendering or JS behavior.
- **Document console parsing:** if errors are inferred from console text patterns, record the patterns/heuristic in `run.notes` or runner docs.
- **Bound samples:** cap stored console samples/large text to keep reports readable.
- **Network dependence:** runs may vary by time/network/remote changes; compare like-for-like when tracking progress.
- **No secrets/runtime leakage:** do not commit captures containing sensitive data; prefer hashes or sanitized excerpts when committing reports.
