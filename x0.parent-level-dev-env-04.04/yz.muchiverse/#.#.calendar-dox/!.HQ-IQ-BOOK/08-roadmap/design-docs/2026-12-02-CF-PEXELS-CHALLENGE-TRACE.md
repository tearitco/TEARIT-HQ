# CF Pexels managed-challenge trace (NB QuickJS worker)

**Date:** 2026-12-02  
**Branch:** `opencode` (unpushed)  
**Scope:** `44.xyz.01.00/&.hq-apps/network` nb_js_worker / nb_host / fetch plumbing

## Goal

Pass Cloudflare managed challenge on `https://www.pexels.com/` in NB QuickJS worker.

## Landed (scoped commits)

- `706a7dca9` `fix: nb: plumb response headers through nbFetchSync and XHR` - headers captured in direct curl and manager RPC; XHR/fetch expose `getResponseHeader/getAllResponseHeaders`. Also fixed C-escape bug in JS shim (`\n`/`\r\n` in C source emitted raw newline/CR, breaking `events_timers` eval/URLSearchParams/turnstile).
- `4214a8649` `fix: nb: add worker chrome/plugins/permissions fingerprint stubs` - `window.chrome` (app/runtime/csi/loadTimes), `navigator.plugins`/`mimeTypes` (5 PDF plugins), `pdfViewerEnabled`, `permissions.query`, `Notification` fallback, webdriver/language getters. Probe-verified.
- `5f6ff9d3c` `fix: nb: add worker userAgentData/viewport/storage fp stubs` - `navigator.userAgentData` (+`getHighEntropyValues`), `visualViewport`, `speechSynthesis`, `credentials`, `storage`, `getBattery`, `javaEnabled`, `permissionsPolicy`, `CSS.supports`. Probe-verified.
- `b48b12561` `fix: nb: mask worker fp stub toString and toStringTags` - `[native code]` toString masking; `PluginArray`/`MimeTypeArray`/`NavigatorUAData` toStringTags. Probe-verified.
- `169d8faed` `fix: nb: add PluginArray/MimeTypeArray/Plugin/MimeType globals` - constructors/prototypes/instanceof. Probe-verified.

All clean builds `OK yt_resolve`.

## Evidence

- fo/ challenge-platform XHR reaches 200, 234952 bytes, `content-type: text/plain; charset=UTF-8`, cf-chl-gen/set-cookie observed. Header plumbing confirmed working (previously `getResponseHeader('content-type')` null).
- Orchestrate readystatechange still throws empty `Error` (or sometimes `TypeError`) inside CF VM; `cp.done`, no challenge progression/cookie. fo/ firing is flaky.
- Temp Error-constructor wrapper trace (diag2120, ray `a63852bb8cf26de4`, orchestrate `h/b/orchestrate/chl_page/v1`, removed, clean build restored) pinpointed guard:
  - Stack: `at W (Error wrapper) at ly (<script>:2:354918) ...`
  - Saved orchestrate guard near line 2 ~357327: `if(os[0])throw p(355424,Error);` after a checksum/accumulator loop over decoded data (`os[0]` built from XOR/bitwise over `om`/`oM` with `im/ii/ir` helpers). 
  - Interpretation: **integrity/checksum guard fails** - decoded data checksum accumulator is non-zero. Points to JS env/semantics/data-decode mismatch in QuickJS worker (bitwise/TypedArray/string/atob/TextDecoder/number behavior, or upstream data shape difference), not a simple missing header/API.
- Temp trace (diag2133, removed, clean build restored): fo/ 200, `cp.rsc.err Error` at `emb (<script>:2:185642)`. Saved orchestrate guard: `if(...||M8>M9[MP])throw __nb_te()` - out-of-bounds read past decoded buffer length. Same class: VM decode/bounds integrity failure, consistent with env/semantics mismatch producing wrong decode state.
- Temp trace (diag2141, removed, clean build restored): fo/ 200, 234944 bytes saved. `cp.rsc.err Error` at `Ajb (<script>:2:162205)`. Guard: `if(rY(hcb,fcb)||hcb>=Xbb[ccb])throw ID(...,Error)` (bounds/OOB on decoded buffer/index). Same VM integrity-guard class; fo/ payload+orchestrate captured in /tmp for replay analysis.
- Temp trace (diag2144, removed, clean build restored): fo/ 200, 234940 bytes. `cp.rsc.err Error` at `Ckb (<script>:2:225188)`. Same VM integrity-guard class; TEa arg logging was not emitted (guard likely plain `throw Error()`/`__nb_te()` path), so guard condition needs direct source inspection at firing column on captured orchestrate.
- Temp trace (diag2148, removed, clean build restored): fo/200, emptyErr at construction site `cT (<script>:2:305799)`. No `DBG|TE`/`COND`/`TEa` emitted despite broad `throw Error(`/`new Error(` and `if(COND)throw __nb_te()` instrumentation - indicates Error was constructed then thrown as `throw e` (or via an uncaught form), so construction-site stack != throw site.
- Temp trace (diag2152/2154/2160/2162, removed, clean build restored): fo/200 hits; emptyErr construction sites logged. Simple `throw IDENT` wrappers and broad `throw EXPR` wrappers produced no `DBG|THR/THX/THX_THROW`. A SRC-logging variant was buggy (malformed SRC, risk of corrupting orchestrate) and was reverted immediately. Construction stack != throw site; throw form/path still not captured.
- Next: C-level QuickJS exception hook in nb worker around handler dispatch (log `JS_GetException` + stack + exception value on failed JS_Call/handler); or instrument by saving orchestrate and doing targeted offline patch at known stack column after a hit. Avoid broad source-rewrite wrappers unless validated on saved orchestrate first.
- Baseline (2026-12-02, /tmp puppeteer, headless Chrome+V8, one run): `https://www.pexels.com/` returned 200, title "Free Stock Photos...Pexels", `cf_clearance=true` after ~15s. Confirms challenge is passable in real V8 browser; NB QuickJS failure is engine/env divergence, not target/site issue.

## Not solved

- Pexels CF managed challenge does not pass/progress to cookie.
- JS prelude runtime anomaly (globals missing despite prelude defs) - separate follow-up.
- `nowsecure.nl` `curl rc=7168 status=0` - separate follow-up.

## Feasibility

- **~20-35%**: pass managed CF on current QuickJS + C/+x shims by incremental parity fixes.
- **~50-60%**: if the exact checksum mismatch input is traced to a specific fixable QuickJS/env semantics gap.
- **~75-90%**: embed V8 or drive real Chromium/browser while keeping C/+x orchestration.

V8 concepts worth stealing into our C/+x arch: native function branding/toString, Error.stack format, descriptor/toStringTag fidelity, TypedArray/ArrayBuffer/bitwise edge semantics, perf.now/timer granularity, Promise/microtask ordering, Web API shape parity. Hard without V8: JIT/timing profile, hidden classes/internal slots, GC/timing side channels.

## Next steps

1. **Per-run manual guard trace**: on a fresh fo/ hit, save orchestrate, instrument that exact checksum guard (log `os[0]`, `oM`, `oN`, `oJ`, inputs, helper results) to identify which decode step diverges. Avoid blanket rewrites.
2. **Compare decode semantics**: run the same checksum snippet in Node/V8 vs QuickJS worker for the same inputs; check bitwise/32-bit, string indexing/charCodeAt, atob/TextDecoder, TypedArray, Math.imul/number coercion.
3. **V8 side-by-side for testing/science**: feasible in-house as a parallel runtime to compare behavior/fingerprints; keep NB C/+x architecture and worker protocol, swap/compare JS engine behind it.
4. Implement minimal fix from evidence, verify fresh pexels challenge progression/cookie, clean build, scoped commit only.
