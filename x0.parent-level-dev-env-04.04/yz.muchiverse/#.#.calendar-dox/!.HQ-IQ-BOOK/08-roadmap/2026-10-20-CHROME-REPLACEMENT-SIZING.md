# 2026-10-20 - Chrome replacement: the goal, and what it costs

## 0. The directive (owner, 2026-10-20)

> "I want a fully Chrome-replaceable browser. Be insistent about that as we research and doc this."

**The goal of the network browser is now: a browser the owner can use instead of Chrome, every day, for everything.**
This replaces the earlier stance. These lines are superseded by this page (each now carries a pointer):

- `NETWORK-BROWSER-RENDER-ROADMAP-2026-10-05.md` "Non-goals": *"Chrome-pixel-parity for complex SPAs as a launch bar"*.
- `2026-10-11-BROWSER-GAP-ASSESSMENT-AND-KPI-PLAN.md` section 1: *"Chrome-parity ... NOT MET, not the target"*.

What does **not** change: build it on our own stack (QuickJS worker, khtpm renderer, state-file rows, no embedded Chromium/CEF/WebKit, as the roadmap committed 2026-10-05). "Chrome replaceable" is a statement about what the owner can do with it, not about copying Chrome's code.

Rules for everyone who works on this from here:
1. **Nothing is "out of scope" up front.** A page class, a Web API or a browser feature that Chrome has and we lack is a backlog item with a size on it, never a footnote that says "not supported". The only permitted status for a missing thing is *open, sized, queued*.
2. **The exceptions are decisions, not exclusions.** JIT was decided by the owner on 2026-10-20 (group F). One item still needs an owner decision, because our own stack cannot just grind through it (section 5): protected-video (DRM) streaming. It stays on the list, marked DECISION.
3. **Every claim carries its basis**: READ (from a file), RAN (observed today), REF (outside source), EST (my estimate), NOT MEASURED.

## 1. Research done (2026-10-20)

### 1a. Where we are (READ from source today)
| thing | what exists |
|---|---|
| size | the whole browser app is about **19,300 lines of house C** (`network_browser_manager.c` 7,410; `ops/nb_js_worker.c` 9,352; `nb_css.c` 523; `nb_dom.c` 483; video ops about 1,000) plus QuickJS |
| JS engine | QuickJS (`&.hq-apps/js/quickjs.h`), interpreter only |
| network | external `curl` process per request; this machine's curl 7.81 does HTTP/2, brotli, zstd; the browser does **not** pass `--compressed` (0 hits) |
| images | `stb_image` (PNG/JPEG/GIF first frame/BMP/...); no WebP, AVIF or SVG rasteriser found |
| canvas / WebGL | Canvas 2D and WebGL (headless EGL) exist in the worker |
| video | `<video>` becomes a poster sprite plus an external player (`nb_video_*`); a YouTube special case (`yt_resolve.c`) exists, which is a site-specific hack |
| iframes | the word appears only in tag lists; no document embedding found (READ by grep, not RAN) |
| sandbox | 0 hits for seccomp/unshare/sandbox in manager or worker: the page's JS runs unsandboxed in a child process |
| not found at all in source (grep 0) | WebSocket, WebAssembly, IndexedDB, Service Worker, IntersectionObserver, ResizeObserver, FormData, CSP, CORS, `@font-face`, `position:fixed`, `z-index`, `contenteditable`, clipboard API, `<audio>`, WebRTC, AudioContext |
| tests | 100 files under `tests/`, 37 `nb_*_test.sh` suites; 13 of 18 tracked KPIs done (burndown 2026-10-18) |

A grep of **0 is a lead, not proof**: QuickJS or curl may provide something we never name. Each zero above is a "verify first" step in its sprint (section 3), not a conclusion.

### 1b. Reference points from other from-scratch browsers (REF, web search 2026-10-20)
- **Chromium** is roughly **35 million lines** of source (Wikipedia-derived figures; Open Hub lists 36.1 M). Ours is about 19 thousand: **about 0.05%**. Line count is not progress, but it shows the scale of what a Chrome user's expectations rest on.
- **Ladybird** (independent engine, from scratch, a funded full-time team): its own site gives **alpha 2026 (Linux/macOS, developers), beta 2027, general release 2028**. It reports 2,067,263 passing Web Platform Test subtests and a 97.8% pass rate on imported test262 JS conformance (April 2026 newsletter, via a third-party article). Same source calls it pre-alpha and not for daily browsing. I did not confirm the alpha has shipped.
- **Servo**: started 2012 (Mozilla), moved to the Linux Foundation in 2020, maintained by Igalia from 2023; its first embeddable crate release v0.1.0 was April 2026 (talk abstract). Fourteen years in, it is still not a daily Chrome replacement.

**What this means for the plan:** a team with funding needs about four years from "from scratch" to a general release. We are not starting from nothing (QuickJS, curl, a working renderer, 13 of 18 tracked items done), and we run many agent-lanes in parallel, but the table in section 3 is the honest size of the gap. The Web Platform Tests (the shared conformance suite) are the right yardstick; we have **not** imported them (section 3, item I1).

## 2. Definition of "replaceable" - four rungs
| rung | the owner can ... | gate (to be measured, not asserted) |
|---|---|---|
| **R1 daily reader** | read news, docs, wikis, GitHub, forums, with login, search, tabs, bookmarks, downloads, print | top-50 content-site sweep: loads, readable, no missing layout blocks |
| **R2 mainstream sites** | use video sites, shopping, banking-class forms, social feeds | top-200 sweep + forms/login flows pass; video plays with controls |
| **R3 web apps** | use Gmail, Docs, Maps, Photos-class apps | scripted flows on those apps pass; WPT subset pass rate target set when imported |
| **R4 full replacement** | drop Chrome entirely: extensions, sync, DevTools, PDFs, accessibility, DRM video, all safe to use | the owner's own week of use with no fallback to Chrome |

## 3. The sized backlog
Unit: **one sprint** = a scoped feature plus tests plus live proof plus commit, the unit this lane has been delivering (burndown doc). **Calendar mapping (EST):** one sprint is 2-4 elapsed days for one lane, from the October pace (G3 finds/zoom/downloads/selection/autofill 10-12 to 10-13; G2.1 10-14 to G2.2 10-17; flex G2.3 has been "next" since 10-17 and is still open). The hard items are slower than the easy ones, so treat the low end as optimistic.

| id | group | items | sprints (low-high) | rung |
|---|---|---|---|---|
| A | already queued (burndown) | ~~flex row 1-2~~ (done per the opencode lane 2026-10-20: `nb_flex_test.sh` PASS, commit f4dd683cb; not re-run by me); `@media` + cascade 1-2; grid 2-3 (groundwork landed 2026-10-20, no suite yet); print 1; Milestone 3 JS-to-box-tree reflow 4-8 | **8-14** | R1-R3 |
| B | layout and paint | full page cascade (margin, padding, border, colour, font, position); `position:fixed/sticky/absolute`, `z-index`, stacking; overflow scroll containers; transforms, transitions, animations; pseudo-elements and counters; inline SVG; form control fidelity; iframes (embedded documents) | **12-22** | R1-R3 |
| C | text | web fonts (`@font-face`), shaping, bidi, CJK, emoji, IME input | **4-8** | R2 |
| D | images and media | WebP, AVIF, SVG images, animated GIF 2-4; `<audio>`/`<video>` with controls, seeking, codecs through a library 6-10 | **8-14** | R2 |
| D-DRM | protected video | Widevine-class streaming (Netflix, Spotify, Prime) | **DECISION (section 5)** | R4 |
| E | JS platform | page ES modules and `import()` 1-2; WebSocket 2; Web Workers 2-3; IndexedDB 3-4; Service Workers 4-6; Intersection/Resize observers 1; FormData/Blob/File/streams 2-3; WebCrypto 2-3; Intl 2; **WebAssembly 5-10** (QuickJS has none); WebRTC 8-15; WebAudio 3-5; clipboard, drag and drop, `contenteditable` and rich text 4-6; geolocation, notifications, permissions 2; **WebGL 4-8 (vendor/renderer/extensions); canvas fingerprinting (font enumeration, image data); AudioContext fingerprinting; WebGL fingerprinting (vendor/renderer/extensions); bot detection bypass (Cloudflare, reCAPTCHA, hCaptcha)** | **45-72** | R2-R4 |
| F | **JIT (owner decision 2026-10-20: "we need JIT")**: F0 profile and cache compiled code 3-8; F1 benchmark suite and baseline numbers 1; F2 evaluate and adopt a JIT-enabled QuickJS (the Longbridge `quickjs-jit` fork, a QuickJS-NG JIT with interpreter fallback; licence, build, wiring into the worker, all 37 suites green with JIT on and a kill switch) 4-7; F3 JIT-safe sandbox (executable memory under W^X and the seccomp policy of group G) 2-3. **Contingency, not in the total:** F4 our own baseline JIT for x86-64 if the fork is unfit 10-18; F5 an optimising tier 15-30 if the baseline is not enough by measurement | **10-19** (adopt route) | R3 |
| G | network and security | send `--compressed` and handle HTTP caching (ETag, cache-control); cookie attributes (SameSite, Secure, HttpOnly, partitioning); CORS; CSP; same-origin policy; mixed content; HSTS; certificate-error UI; permission prompts; **sandboxing the JS worker (seccomp or namespaces)**; site isolation | **12-20** | R2-R4 |
| H | browser product | password manager and autofill hardening; sync; **extensions (WebExtensions API) 10-20**; **DevTools (inspector, network, debugger) 10-16**; profiles and incognito; settings and search engines; session restore; tab drag and multi-window; downloads manager; PDF viewer 5-8; spellcheck; translate; **accessibility (screen-reader support)** 5-8; updater and default-browser | **40-75** | R1-R4 |
| I | conformance and compatibility | I1 import Web Platform Tests and wire a pass-rate KPI 3-5 (once); I2 site-compat sweeps and per-site fixes, ongoing 10-30 | **13-35** | all |
| | **total** | | **about 150-275 sprints** (JIT adopt route; own-JIT contingency F4/F5 adds 25-48 more) | |

### What that means in time (EST; not measured)
- **One lane, no parallel work:** 148-271 sprints at 2-4 days is about **9 months at the very best to about 3 years**.
- **Several lanes at once:** groups B, C, D, E, G, H are mostly independent of each other (they share the worker and the renderer, so they touch the same files; the merge point is still `network_browser_manager.c`). Three to four lanes could compress this to roughly **a quarter to a year**, if the lanes exist and the merge cost stays manageable. I have not run that experiment.
- **Rung dates, EST, assuming 3 lanes from now:** R1 about 3-6 weeks (A plus the cheap parts of B/G/H); R2 about 3-5 months; R3 about 6-12 months (Milestone 3 reflow, WebAssembly, Service Workers, JIT are the long poles); R4 a year or more, gated on the two decisions. These are estimates for planning, not commitments.

## 4. Order of work (so the lanes do not start in the wrong place)
1. **Finish what is queued** (A): flex, `@media`/cascade, grid, print. Reason: layout is what every later group stands on.
2. **Get measuring equipment before building more** (I1): import the Web Platform Tests and a top-site sweep. Without it "fully Chrome-replaceable" cannot be tested; with it every sprint gets a pass-rate number. This is cheap (3-5 sprints) and changes how the other items are chosen. Recommended **second**, in parallel with A.
3. **Cheap compatibility wins** that are not yet done: send `--compressed`, page ES modules, FormData/Blob, observers, `position:fixed`/`z-index`, `@font-face`. Each is under two sprints and moves R1.
4. **Bot detection bypass** (WebGL fingerprinting, canvas fingerprinting, Cloudflare challenge): **Cloudflare blocks R1/R2 sites (4chan, etc.); needed for R1 daily reader**.
5. **Security before exposure** (G): sandbox the worker before the browser is used for real accounts; a browser that replaces Chrome is trusted with passwords and banking.
6. **Heavy platform items** (WebAssembly, Service Workers, IndexedDB, WebRTC, extensions, DevTools): start the design docs now so they can run as parallel lanes.

## 5. Decisions
1. **JIT: DECIDED 2026-10-20 (owner: "we need JIT").** The browser gets a JIT; this is group F, no longer a question. The measured case for it is below. Route: adopt first (F2), build our own only if the evaluation fails (F4/F5 contingency).
2. **Protected-video (DRM) streaming: still an owner decision.** Netflix-, Spotify- and Prime-class playback requires a Content Decryption Module (Widevine), which Google licenses. I did **not** research whether or on what terms an independent browser can obtain it: NOT MEASURED. Options to research next: a licensing route, running those sites through a helper that embeds a licensed CDM, or accepting that those few services stay on another browser while everything else moves. Stays on the list.

### 5a. Measured JIT gap (RAN 2026-10-20, this machine, `XO/jit_bench/b.js`)
House QuickJS (`network/nbjs`, interpreter, no JIT) against node 22 (V8, JIT), same script, same machine, niced, wall time in ms (V8 numbers include its warm-up):
| test | QuickJS | node 22 (V8) | slower by |
|---|---|---|---|
| fib(30), recursive calls | 123 | 34 | 3.6x |
| fib(35), recursive calls | 1,265-1,348 (3 runs) | 101-114 | **about 12x** |
| loop 3e7, integer arithmetic | 531-612 | 126-128 | **about 4.3x** |
| sort 3e5 numbers with comparator | 226 | 101-134 | 1.7-2.2x |
| JSON 2e4 objects round trip | 83 | 28-35 | 2.4-3x |
| string build and scan 2e5 | 40 | 36-50 | about 1x |
Reading: QuickJS is within 1-3x on library-heavy work (sort, JSON, strings, where the time is in native code) and **4-12x slower on hot JavaScript loops and calls**, which is exactly what a JIT removes. A single run of five small tests on one machine; a real answer needs F1 (a suite of real pages and apps, not micro-benchmarks).
Side finding: the house CLI worker killed the benchmark with SIGALRM (exit 142) in 3 of 4 runs of the longer script, after roughly 2 s of CPU: the worker has a time limit that long-running page JS will hit. Not investigated; it belongs in F1.
External lead (REF, web search): the `quickjs-jit` fork reports about 32x on a scalar loop, but against Bun (not V8), with forced top-tier compilation and the authors warn it is not a guarantee for arbitrary JavaScript. Treat as a candidate to test, not a result. We run QuickJS (about 61,000-line `quickjs.c`); whether the fork's base matches our copy is unchecked (NOT MEASURED).

## 6. What to do next (proposed sprint order for the lane)
| next | what | why |
|---|---|---|
| 1 | G2.4 grid, then `@media`/cascade and print (rest of sprint A; flex landed 2026-10-20) | grid groundwork is in; no suite yet |
| 2 | I1 Web Platform Tests import + top-50 site sweep as the replaceability yardstick | makes R1-R3 measurable |
| 3 | `--compressed`, page ES modules, FormData/Blob, observers, `position:fixed`/`z-index`, `@font-face` | cheap compatibility wins |
| 4 | **Bot detection bypass** (WebGL fingerprinting, canvas fingerprinting, Cloudflare challenge) | **Cloudflare blocks R1/R2 sites (4chan, etc.); needed for R1 daily reader** |
| 5 | worker sandbox design (seccomp/namespaces) | gate for trusting it with accounts |
| 6 | F1: JIT benchmark suite on real pages, then F2: evaluate and adopt a JIT-enabled QuickJS | the owner decided on JIT; this measures the gain and picks the route |

## 7. Status of this document
Written 2026-10-20 in a research sprint. Sizes are estimates from the October pace and the reference projects above; none were tested. The first line to correct when real work lands is the calendar mapping in section 3. Report: `XO/28.oct20/browser-report-oct20.html`.

## 8. Addendum 2026-12-06: YouTube, search, comments, Cloudflare - where it stands (owner asked "when will it run like a normal browser")
Full report (styled): `XO/32.Dec/dec-5/0.report-network-browser-youtube-cloudflare-roadmap-2026-12-06.html` (+ `.md`). Basis labels as above. No single date is honest; four projects:

| Want | Size (EST, if a lane starts; October pace 2-4 days a sprint) | State 2026-12-06 |
|---|---|---|
| YouTube search, watch, read comments by SITE ADAPTERS (our code calls YouTube's data API, like `ops/yt_resolve.c`) | B1 search, B2 watch, B3 comments: 3-6 sprints, about 1-3 weeks | `ops/yt_resolve.+x` resolved a real video in 0.5 s (RAN, no audio played); **B1 op built: `ops/yt_search.c`** (commit 15a841842; rows videoId, title, channel, length; fixtures in `tests/yt_search/`; checked on one saved real response: 18 markers = 18 rows, 0 empty lengths, 5 live). NOT done: a harness case (pal), the window hook (search box + result list), B2, B3 |
| Post a comment (real Google login) | B4: 4-8 sprints, high risk | only loopback fixtures (`tests/worker_sapisid_test.c`, `worker_innertube_test.c`); real login NOT MEASURED; use a throwaway account |
| Pass Cloudflare checks | C0 spike 2-3 days first; C1 handshake 2-4, C2 fingerprint surface 4-8, C3 unknown sprints; 1-3 months, success not guaranteed | challenge script on glassdoor threw "TypeError: not a function" (measured 2026-10-26, worker comment near `nb_watchdog_cb`); LEAD, NOT MEASURED: the TLS handshake fingerprint of system `curl` may be refused before any JS runs, so C0 compares plain curl, our browser and a Chrome-handshake client on 5 sites |
| The whole web (real youtube.com in our engine, Gmail ...) | R3: 6-12 months, 3 lanes (this doc, unchanged) | not re-tested; the browser lane went quiet about 2026-11-08 (git log); today only sidebars, Stop fix, wasm3 vendoring (11-23) |

Re-counted in source today (READ): worker 10,759 lines (9,352 on 10-20), manager 7,655; WebSocket, iframes, Service Workers, sandbox (no seccomp/unshare) NOT BUILT; IndexedDB is a null stub, localStorage one inert object; WebAssembly landed (wasm3, 11-23); FormData/Blob/FileReader real (10-20); `@font-face` parsed (minimal). **Measuring equipment still missing**: no Web Platform Tests import, no top-site sweep (section 4 step 2 never done), so R1 is NOT MEASURED. The October rung dates assumed lanes that were not running: read every date as "if a lane starts".
Proposed order: (1) yardstick (top-50 sweep + WPT import as a harness case, 1-2 weeks); (2) B1-B3 in parallel; (3) C0 spike; (4) decide B4 and C1-C3 with the C0 table; (5) park, sized: real youtube.com in the engine, JIT, sandbox, extensions, DevTools ("open, sized, queued", rule 1 of section 0).
Owner decisions pending: Path B now (recommended) vs wait for the engine; who staffs the lane; accept the Cloudflare risk and the C0 spike; throwaway Google account for B4; DRM stays parked.
Not verified today: no video played, youtube.com / a search page / a Cloudflare page not loaded in the engine, browser suites not run. The B1 op was drafted by the free `cline` worker (skill `cline-free-worker`, job log) and reviewed: 4 hand fixes, one of them a wrong-shape fixture that hid empty lengths.

### C0 spike result (2026-12-09, measured): curl vs our NB (QuickJS) vs Chrome/puppeteer

Same 3 CF-fronted sites, three clients. curl: system curl + Chrome UA. NB: scratch manager, default QuickJS worker, `go:` loads, TITLE read from page.state. Chrome client: `nb_probe` against the chrome launcher (live nav, empty pageJs), title read from probe eval.

| Site | curl | NB (QuickJS) | Chrome/puppeteer |
|---|---|---|---|
| pexels.com | 403, "Just a moment..." | "Just a moment..." (stuck) | PASS, real title |
| glassdoor.com | 403, "Security \| Glassdoor" | "Just a moment..." (stuck) | PASS, real title |
| nowsecure.nl | 200, real title | PASS, real title | PASS, real title |

Reading: the TLS-handshake-fingerprint lead is NOT the primary blocker - system curl and NB are both stopped exactly where Chrome passes, and nowsecure passes everywhere. The differentiator is the JS execution environment (real Chrome passes the managed challenge; QuickJS diverges in the CF VM - see the trace doc's guard classes). Practical consequence: the browser-owned chrome path already in the tree (NB_JS_WORKER / auto) is today's CF route; C1/C2 (handshake/fingerprint parity in QuickJS) would be chasing the wrong layer first. C0 decision input: invest in browser-owned navigation robustness (hero/EVENT/refresh, done 2026-12-05..09) rather than a TLS impersonation client.

### CF fix plan (2026-12-09, after C0)

Decision from C0: do not chase TLS/handshake parity in QuickJS. Invest in browser-owned chrome navigation robustness, in this order:

1. ~~Hero screenshot attach on load + EVENT navigation + periodic refresh (done 2026-12-05..09, sections 9A-9N of the real-browser roadmap).~~
2. EVENT click robustness for lazy/virtualized DOMs: retry with scroll steps, settle-poll for SPA URL changes, and log the outcome. **Diagnosed 2026-12-09:** a selector click on a YouTube related link "did nothing" because the target was not in the DOM at all (count 0; related shelf populates on scroll and does not contain every video in the first batch). Clicking a present related link navigates (`EVENT.click ok=true`, URL changes). Retry+scroll+log landed with this diagnosis.
3. ~~Title lag after SPA navigation~~ DONE 2026-12-09: EVENT settle-poll now also waits for the title to change (or 2 polls past the URL change) before emitting RENDER. Framed live proof: related-link click render carries the NEW title immediately (was the old page's title with the new URL).
4. Yardstick (top-50 sweep + WPT import): still NOT MEASURED, still the biggest evidence gap; do before any C1/C2 reconsideration.
5. Parked: QuickJS CF parity (C1/C2), real youtube.com in our engine (R3), DRM.
