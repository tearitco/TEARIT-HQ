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
- Diag2166 (saved orch+fo in /tmp, temp save debug removed, clean build restored): fo/200. `cp.rsc.err` stack `L (<script>:4:183106) <- qv (<script>:2:262808)`. qv has `switch(A3){...many cases...default:throw L(17114^(...),Error)}` at script:2:262808 - VM invalid-opcode/state guard; L returns `Error()` (empty). Root cause is wrong VM state/discriminant (QuickJS semantic divergence), not missing API. A temp switch-discriminant logger patch had C syntax errors and was reverted.
- C-level capture: `nb_worker_install_events_timers.c` now stores `window.__nb_last_cf_err` on challenge-platform XHR readystatechange errors (commit 18399bf68).
- SWD/SWT discriminant logger (validated compile, temp, reverted): logs `DBG|SWD|<switch(EXPR)>` for `throw ID(...,Error)` and `DBG|SWT|Error/te/new/rethrow` for other forms. Attempts 170,173-199,201,207,211: flakiness high (many runs no fo/); hits observed:
  - diag2170: `cp.rsc.err Error` at `rf (<script>:2:308675)`, guard `if(os[0])throw p(355424,Error)` (checksum, ID(...,Error) form - logger should catch but this hit predated broad logger).
  - diag2201: `cp.rsc.err Error` at `Bn (<script>:2:324168)`, guard `throw Error()` (plain) - SWT logger should catch; no SWT logged in that run (logger not active on 201? 201 was with SWD-only logger). 207: `cp.rsc.err Error` at `Wrb (<script>:2:198003)`, no literal throw near stack col, no SWT/SWD (broader logger active).
  - diag2211: `cp.rsc.err TypeError` at `UA (<script>:2:331801)`, no literal throw near stack col, no SWT/SWD - likely native QuickJS engine TypeError (not a source throw), i.e. semantic divergence.
  - diag2215 (enriched shim, temp/reverted): `Error` props=stack only, line/col undefined in QuickJS; stack cols not reliably mappable to source throw. Engine-thrown exceptions remain opaque.
- Takeaway: CF VM hits multiple guard classes (checksum/ID(...,Error), plain Error(), native TypeError). Many are engine semantic divergences, not missing APIs. Flaky fo/ makes systematic capture expensive.
- V8 replay attempt (2026-12-02, puppeteer/Chrome, saved orch+fo from diag2215): orchestrate and fo served with interception, fo fetched 3x, no `cf_clearance`, title stayed "Just a moment...". Inconclusive - fo payloads are session-bound/non-replayable; static replay cannot confirm parity. Live A/B (same flow, two engines) or a V8 side-by-side worker is required.
- V8 side-by-side worker prototype (2026-12-02, `/tmp/opencode/nb_js_worker_v8.mjs`, Node 18 V8): speaks framed NB protocol (LOAD/EVAL/QUIT/STATUS), runs page.js in vm with browser stubs, direct-curl nbFetchSync/script src. v1-v6: protocol/fork/env stubs, DOM tree, Web APIs. v7: wrapMiss Proxy instrumentation; fixed children getter recursion; removed duplicate simple stubs clobbering v6. v8: nbFetchSync logs challenge-platform requests. v9: realistic navigator.plugins/mimeTypes, canvas 2D/WebGL/toDataURL stubs. v10: performance.timing, richer chrome/userAgentData/mediaDevices/Notification/speechSynthesis/visualViewport/screen.orientation. v11: Intl, trustedTypes, OffscreenCanvas, iframe contentWindow.self; Chrome-vs-V8 fp diff captured. v12: document.all oddity, clientInformation, AudioContext/OfflineAudioContext, RTCPeerConnection/webkitRTCPeerConnection. v13: isSecureContext/crossOriginIsolated, AudioContext.createBuffer. v14: Function.prototype.toString returns `[native code]` for marked key stubs. v15: Navigator.prototype.webdriver descriptor; expanded Chrome-vs-V8 fp diff. v16: _cf_chl_opt probe (exists, obfuscated keys, no __nb_last_cf_err). v17: WebGL SwiftShader-like params/extensions/version, canvas 200x50 PNG stub (not rendered hash). v18: chrome.runtime absent, document.fonts/navigator.mediaCapabilities stubs; expanded fp diff. v19: unhandledrejection/window.error/process unhandledRejection observability, Error.prepareStackTrace cleanup, _cf_chl_opt value-type probe. v20: C/+x A/B integration plumbing - `NB_JS_WORKER` env override in `network_browser_manager.c`, `ops/nb_js_worker_v8.c` launcher (execs node script via `NB_V8_WORKER_SCRIPT`), `build.sh` builds `ops/+x/nb_js_worker_v8.+x`; smoke-tested through nb_probe. v21: real NB manager-path A/B (temp house, NB_JS_WORKER+NB_V8_WORKER_SCRIPT): manager loaded pexels, page.state=`Just a moment...`, status ready, no cp.req/fo/rsc/pat/chl, no cf_clearance - confirms protocol integration not the blocker. v22: deterministic canvas op-hash PNG/getImageData in V8 prototype; no cp.req change (diag335). v23: broad native Function.prototype.toString coverage for common builtins; no cp.req change (diag336). v24: Function/eval instrumentation hook (no signal observed, diag337). v25: headless Chrome+puppeteer control (same machine) got pexels 200, real title, `cf_clearance=true` via jsd/oneshot (no managed 403 interstitial) - confirms CF risk decision differs by env/fingerprint; V8 worker still receives 403 managed challenge and does not reach fo/rsc/pat/chl. v26: easy fp parity (navigator cookieEnabled/deviceMemory/hardwareConcurrency/maxTouchPoints, fontsSize, screenOrient/perfTiming/tzOff fields, fetch toString no longer forced native) no cp.req change (diag338). v27: prototyped a puppeteer-backed NB worker (`/tmp/opencode/nb_js_worker_chrome.mjs`, scratch) speaking the same framed protocol; replaying a captured 403 challenge at real origin in real Chromium produced `challenge-platform` requests (orchestrate, fo POST 200, turnstile, pat GET 401, ci GET 200, hagen/i 204/reqfail) but no `cf_clearance` (diag343) - confirms V8/QuickJS blocker is env/fingerprint/VM parity, not no-network; replayed frozen snapshot likely breaks auth/timing. v28: live navigation via same framed protocol + chrome worker (`nb_probe --worker /tmp/opencode/nb_js_worker_chrome.mjs`, empty pageJs, href https://www.pexels.com/) returned real Pexels title, jsd main+oneshot 200, no "Just a moment" (diag live, `/tmp/opencode/cf_live_diag.out`). Standalone puppeteer confirmation on same machine after 12s: `cf_clearance` HttpOnly cookie present, real title, no interstitial. **CF managed challenge passes in real Chromium behind the framed NB protocol; cf_clearance is HttpOnly (document.cookie probe misses it).**

v29: promoted chrome worker to managed repo files: `ops/nb_js_worker_chrome.c` (C/+x launcher, `NB_CHROME_WORKER_SCRIPT`/`NB_V8_WORKER_SCRIPT`), `ops/nb_js_worker_chrome.mjs` (framed protocol, puppeteer/Chromium, live-nav on empty pageJs or CF challenge), `build.sh` builds `ops/+x/nb_js_worker_chrome.+x`. nb_probe live-nav pass still holds with managed worker. Real NB manager temp-house test (`NB_JS_WORKER`=chrome launcher) still published CF "Just a moment..." page state - **integration gap**: manager fetches URL itself (gets 403), publishes its own parsed page state; browser worker needs to own navigation/fetch for CF-challenged pages (or manager must adopt worker-owned navigation result). QuickJS worker remains default when NB_JS_WORKER unset.

Live pexels 307-338: V8 orchestrate executes; no fo/rsc/pat/chl, no `cf_clearance`. Remaining V8-path diffs: real rendered canvas/audio hashes, docAll typeof quirk (V8-unfixable), fonts/CSS/layout, WebRTC/permissions details, navigator/screen getter semantics, timing/native-function coverage, possible CF-internal VM detection.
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


## Status update (2026-12-03, opencode)

- **Browser-owned manager path landed**: `NB_JS_WORKER` override plus `NB_BROWSER_WORKER_AUTO`/`NB_BROWSER_WORKER_DOMAINS` policy in `network_browser_manager.c`. For allowed http(s) GET/POST/multipart, manager skips curl/extract, lets chrome worker live-navigate, merges worker RENDER (URL/TITLE/TEXT/LINK/IMG), adopts final URL, exports cookies to `NB_CURL_COOKIES_FILE`, and falls back to curl on worker failure. Multipart file uploads supported via chrome worker (Node builds multipart body; falls back to curl on worker failure).
- **Dependency**: default NB worker is QuickJS (`nb_js_worker.+x`) and does **not** require V8/Chromium. The CF-passing/browser-owned live-nav path uses `nb_js_worker_chrome.+x` + `nb_js_worker_chrome.mjs`, which **requires Node + Puppeteer + Chromium**; it is opt-in/auto-domain, not default.
- **Framing hardening**: manager ignores spurious empty worker frames and waits 100ms for optional trailing frame delimiter to avoid empty-length-line desync.
- **Chrome worker richer RENDER**: live nav emits URL/TITLE/TEXT/LINK/IMG; always emits RENDER even if CF interstitial title unresolved.
- **Verified**: temp-house pexels AUTO+domains browser-owned ok; example.com excluded from pexels-only domain; bad worker falls back; browser-owned POST echo returns correct method/body; example.com extraction includes TEXT/LINK; local IMG test becomes MEDIA sprite through normal pipeline.
- **Commits (opencode, unpushed)**: `78ca76b07`, `ebd03cf64`, `6f557125c`, `193970b55`, `cc660bc71`, `1a77ad0a1`, `d671acb66`.
- **Still open**: richer form/control/DOM state and interactive parity for browser-owned pages; richer form/control/DOM state and interactive parity for browser-owned pages; default-policy/cost/stability measurement and docs; exact empty-frame producer if it recurs.

## Status update (2026-12-04, opencode)

- **Manager parity hardening**: worker TITLE is authoritative on browser-owned RENDER merges (prevents stale titles after nav/click). Empty-frame frames are ignored; 100ms drain for trailing frame delimiter; unknown frames drain. EVENT promotion reloads curl-loaded http(s) pages into chrome worker before dispatch (`g_browser_worker_loaded_url` tracking). Promotion now preserves POST/multipart method/body.
- **Chrome worker interaction/DOM**: EVENT supports `click` (selector + text/aria-label fallback, nav wait + settle, emits RENDER), `input/change` (text/select/checkbox/radio), `focus`, `blur`; SCROLL/KEY/TYPE commands added; EVAL emits RENDER. Manager `click:` now carries optional value (`click:<selector>:<type>:<value>`). RENDER extracts TEXT/LINK/IMG/INPUT/HIDDEN/BUTTON/SELECT/SELECTEND, including same-origin iframe + open shadow DOM; cross-origin iframe extraction via frame eval. Same-page clicks skip nav wait when URL unchanged.
- **Verified (fresh temp-house, browser-owned, 127.0.0.1)**: select extraction + select change via `click:#c:input:r`; shadow DOM extraction/click (`inside-shadow`, `shadow-clicked`); same-origin iframe extraction (`frame-text`/`frame-link`); same-page click fast path; navigation click updates page.
- **Cost signal (local, 2026-12-04)**: chrome worker framed LOAD of a tiny local page took ~2.6s to STATUS/RENDER and ~75MB RSS (`VmRSS`) in temp run; confirms keep-default-QuickJS / opt-in-auto-domain policy.
- **Commits (opencode, unpushed, scoped)**: `609f41cc0`, `8216d7dfa`, `1e346a982`, `162e42354`, `be7f7d221`, `23b94ca1e`, `380fb4c1f`, `27d17d58a`, `ddadf9110`, `f5f051793`, `435e3df21`, `c100b41fb`, `3edd511fc`.
- **Still open**: richer keyboard combos/modifier coverage and submit semantics beyond native click; browser-owned do_fetch handles allowed http(s) POST/multipart loads via worker (curl remains fallback on worker failure / non-allowed domains); Chrome default/rollout policy decision (measurement suggests opt-in); empty-frame producer root cause still not isolated (worker now skips empty payloads).
- **Update (same day)**: frame-scoped event selectors added (`frame=<name|url-substr|index>|||<selector>`); verified same-origin iframe button click via manager.
