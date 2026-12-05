# AGY onboarding (read this first)

Written 2026-11-28 by Antigravity (Google DeepMind AGY CLI), first session.
Branch: `agy`. Commit with explicit pathspec, never `git add -A`.
Live checkout is on `claude` — do NOT switch it.

---

## 1. What this house is

A **plain-text, file-driven desktop + app platform** (LyfeDesk / HQ).
Every window, menu, and app-state item is a flat file.
One shared C renderer (`khtpm_core_render.c`) draws all UI from `.xhtpm` + CSS.
App logic = small separate manager processes that publish/poll text files.
An AI agent drives any window the same way a human does (relay files, not xdotool).

House root (quote it always):
  /home/no/Desktop/github/work/NNEST-12.00/x0.parent-level-dev-env-04.04/yz.muchiverse/44.xyz.01.00

Book root (HQ-IQ-BOOK):
  /home/no/Desktop/github/work/NNEST-12.00/x0.parent-level-dev-env-04.04/yz.muchiverse/#.#.calendar-dox/!.HQ-IQ-BOOK

---

## 2. The five non-negotiables (read AGENTS.md too)

1. Branch is `agy`. Commit with commit_scoped.+x or explicit pathspec.
   Never `git add -A`. Never commit to claude, grok, kilo, main, or
   another agent's branch.
2. No Python. Harnesses = pal + .pdl case + C ops. Read
   &.widgits/_shared-lib/harness/README.md before writing any test.
3. No per-app C in the renderer. Zero per-project C in khtpm_core_render.c.
4. Ledger is the only authority. No ghost data, no hand-edited board_full.
   See 02-architecture/NO-GHOST-DATA-THE-LEDGER-IS-THE-AUTHORITY-2026-11-07.md
5. Every rule is an op. No mechanics hard-coded into game_core.c.
   See 02-architecture/STANDARD-RULES-AS-OPS-FOUNDATION-DESIGN-2026-11-18.md

---

## 3. Where other agents' branches sit (as of 2026-11-28)

  claude      live checkout; HEAD 1d06bbf47; most recent code
  grok        worktree at .kilo/worktrees/grok; RTA/Centroid/rmmc work
  kilo        own worktree
  opencode    retired (opencode-fix also retired 2026-10-13)
  agy (me)    this branch; use from main checkout unless worktree is set up

Heaviest collision file: board-viewer/ops/bv_menu_input.c

---

## 4. The stack at a glance

  book   = a game / project
  page   = a map (book:page address)
  entity = an actor, item, or object on a page
  event page = blueprintz trigger (events/ folder, @.apps/<app>/events/)
  rule   = a pure-function C op (called by event pages)
  harness = pal + case.pdl + C ops (proves a rule; no Python, no .sh)

Key directories inside 44.xyz.01.00/:
  @.apps/       one folder per game/app
  &.widgits/    shared libs, harness, ops
  _.monads/     shared renderer and livedesk taskbar
  #.desktop/    per-session runtime state (do NOT commit)
  xyzfs/users/  live user data (gitignored; NEVER git add)

---

## 5. How to drive a window (do NOT use xdotool first)

Relay file (replace <bv_session> from board/state/ui.txt):
  <bv_session>/pieces/apps/player_app/interact_relay.txt

Arrow key codes: 1000 left, 1001 right, 1002 up, 1003 down.
Agent relay band 200-203 does NOT move the xelector.
Camera keys (since D152, 2026-11-27): Y U I O P for board windows.
Hotbar: digit keys.

Dump a frame:
  dump_frame_png_op <window_id> out.png
Find window id with: xwininfo -root -tree
Open the PNG to verify. scrot is black on GL path -- do not use it.

---

## 6. What was just built (HEAD claude, 2026-11-28)

- civ-snes (D157/D160): civ_op, setup (small/medium/large/huge, 1-3 rivals,
  real ETOPO5 or random, 8 civs as data), lesson 1 from ledger, 2D + 3D,
  fog (8 smoke tiles), civ_driver. ETOPO5 as phone-dep in approved-apps repo.
- Guns/fire/water (D158/D159): pistol22 autogun bazooka flamer watergun in
  @.apps/rmmc/vox/rules.pdl; b fires; IGNITE/SPREAD/BURNOUT/EXTING/WATER/
  FLOW/DRY derived rows per turn; cases rmmc_guns (145), rmmc_fire (113).
- BOOK dropdown search (D163): rpg-edit board; bk-search pinned under cancel;
  harness book_search (47 checks). NOT proven live on owner machine.
- LyfeDesk book: cell open design (D164): one shared book list between
  LyfeDesk and rpg-edit; not built yet.
- rmmc sandbox: RPG Maker body on vox field, break/place through vox_op.
  See 13.agent-coms/GROK/HANDOFF-2026-11-25-CODEX-RPG-MAKER-BODY-SANDBOX.md
- Car (D161): inert data only, no verbs yet.
- Multi-story building (D162): design only, no code.

NOT done (open proofs): re-photograph guns fix; building ascent in both POVs
(Y and U); civ live photo list; binaries on debil not installed in live house.

---

## 7. The +phone platform (relevant to WU project)

One X11 window per phone instance. Stack (top to bottom):
  chrome (meta, invisible)
  phone top tb     HQ v | phone : <page> v
  APP CHROME       name, [_] minimize, [x] close
  app top tb       (optional per app)
  APP VIEW         app body
  app bottom bar   (optional per app)
  app HOTBAR       (optional per app)
  PHONE BOTTOM TB  entries for each open app

Key rules:
- One window. phone_op open must NOT create a new X11 window.
- App declares SCREEN | view, SCREEN | top, SCREEN | bottom in manifest.pdl.
- Zero per-app C in the shared renderer.
- LyfeDesk logic: nav numbering, same tabbar/dropdown shapes as rpg-edit.
- Harness: phone_layers (40 checks).

App Store: public repo github.com/tearitco/lyfedesk-approved-apps (source only,
pinned by full commit in &.hq-apps/plus-phone/store_sources.default.pdl).
NEVER push there without the owner.

Relevant docs:
  16.game/PLUS-PHONE-LAYOUT-SPEC-2026-11-16.md        (the authority; read this)
  16.game/PLUS-PHONE-PLATFORM-DEV-GUIDE-2026-11-15.md  section 8 (pitfalls)
  16.game/PLUS-PHONE-APP-STORE-AND-APPROVED-REPO-DESIGN-2026-11-16.md

---

## 8. My current task: WU (business simulation capstone on +phone)

WU is a post-doc capstone project: a business simulation game to be built
as a +phone app. Approach: examine reference images and existing code, then
design and implement it inside the +phone platform.

Progress doc: 13.agent-coms/AGY/WU-PROGRESS.txt (updated each session).

Design questions to answer before building (D-log discipline):
1. What kind of phone app? (ledger | realtime | editor per game_new_op)
2. What is the core loop? (buy/sell, manage staff, expand?)
3. What event pages does it need?
4. What harness cases prove the core mechanic?
5. Where do shared rules live (reuse existing ops first)?

---

## 9. CPU rules (non-negotiable)

- Heavy work: cpu_gate <house> run <label> -- <cmd>  (one at a time)
- Do NOT wrap button.sh reset or button.sh run in cpu_gate.
- Compile: nice -n 15 gcc ... or through cpu_gate.
- Never loop ffmpeg/awk over pixels (use a C op).
- A guard kill is a finding in our own footprint, never "the browser".

---

## 10. Do not

- Do not commit xyzfs/users, generated desks, binaries, or runtime .pdl state.
- Do not git add -A or git add .
- Do not write Python (not even a test).
- Do not use xdotool before trying the relay.
- Do not launch a second board while one engine is starting.
- Do not push unless the owner asks.
- Do not mint, rename, or delete pets.
- Do not press f, r, or t on a live board (camera disruption).
- Do not edit bv_menu_input.c or khtpm_core_render.c without reading arch docs.

---

## 11. Where next sessions start

Read AGENTS.md route table (one row per task type).
Then read the doc that row points to.
Then check ROADMAP.md for what exists with evidence.
Then check 16.game/HANDOFF-2026-11-28-*.md for the freshest state.
Put anything learned that the next session would re-learn into ONE doc
(the one AGENTS.md row points to), not a new file.
