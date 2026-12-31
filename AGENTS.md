# AGENTS.md

House rules for any coding agent working in this repo. Read before
starting work.

## START HERE: route by task (2026-11-08; read ONE row's documents before you touch anything)

Below the table the rules are in the order they were learned, not the order you need them. The table is the order you need them. Paths are in the HQ-IQ-BOOK (`x0.parent-level-dev-env-04.04/yz.muchiverse/#.#.calendar-dox/!.HQ-IQ-BOOK/`) unless they start with `44.xyz.01.00/`.

| Your task | Read first (in this order) | Then know |
|---|---|---|
| **Anything** | this file's "Commit discipline", "Concurrent agents", "Never report a number you did not observe", "Verification", and **"ALWAYS offload bounded drafts"** (if `.claude/skills/cline-free-worker/` exists: code, data and docs go to the free workers with the pack, you judge and read the diff); `ROADMAP.md` (what exists, with evidence) | a `[x]` or "done" in a doc is a claim until a harness name or a dated OBS backs it |
| **What the owner wants and what was already tried** (read before starting anything new) | HQ-IQ-BOOK `08-roadmap/OWNER-DESIRES-AND-ATTEMPTS-2026-12-31.md` | update its status row when you touch a desire |
| **Taking over the Boss job** (new agent, fresh session) | skill `boss-onboarding`, then `24.org-chart-chat/BOSS-ONBOARDING-AND-PITFALLS-2026-12-29.md` | check processes, loops and branches before believing any status |
| **Teropoly / `deskopoly` / the editor's Play button** | `16.game/TEROPOLY-ONBOARDING-HARNESSES-DRIVING-AND-CPU-LESSONS-2026-11-08.md`, then `06-testing/WHAT-TO-LOOK-FOR-ACCEPTANCE-COMPENDIUM-PER-PROJECT.md`, then `16.game/DESKOPOLY-CLASSIC-HOW-TO-PLAY-AND-DRIVE.md` (milestone table) | the game is data + ledger; the screen is a projection: assert what is ON SCREEN, open the PNG |
| **+phone, phone apps, the bar's `+` cell** | `16.game/PLUS-PHONE-LAYOUT-SPEC-2026-11-16.md` (the owner's layering, his words), then `16.game/PLUS-PHONE-PLATFORM-DEV-GUIDE-2026-11-15.md` section 8 (pitfalls) | one window per phone; use the standard click behaviour, do not invent one; identify a phone window by its instance; harness `phone_layers` |
| **Texting app, messages between phones, entity auto-reply, group chats** | `16.game/PLUS-PHONE-TEXTING-APP-DESIGN-2026-11-16.md` (what exists: hai phones, `phone_send_op`, `server_route_op`; the design; 4 open decisions), then `08-roadmap/design-docs/HAI-ROBOTS-PHONES-SERVER-DESIGN.md` sections 3 to 4 | DESIGN ONLY (nothing built); do NOT rebuild phones, send or the router (harness `pet_phones`); a chain message tx needs `PAL-CHAIN-STANDARD` changed first; never open another user's phone folder |
| **App Store, installing phone apps, the approved-apps repo, app dependencies** | `16.game/PLUS-PHONE-APP-STORE-AND-APPROVED-REPO-DESIGN-2026-11-16.md` section 9 (operating guide: what is built, how a customer installs, how the owner adds an app and moves the pin), then section 8 (dependencies) | the public repo is `github.com/tearitco/lyfedesk-approved-apps` (source only, pinned by a full commit in `&.hq-apps/plus-phone/store_sources.default.pdl`); NEVER push there without the owner, and its working copy lives in a SCRATCH folder, never beside the house (the 2026-11-16 outside clone was deleted 2026-11-19; its commits carry a personal identity until the owner runs the scrub in section 10 of that doc); the Bible text IS published as the separate `bible-verses` dep (owner OK 2026-11-16, commit 1204e7e); add nothing else of the owner's data without asking; harness `appstore_local`, `appstore_git`, `appstore_dep` |
| **LyfeDesk entities, cursword, the bottom bar, right-click menus, the hotbar** | `02-architecture/LYFEDESK-ENTITIES-INPUT-MENUS-BOTTOM-BAR-REFERENCE-2026-11-16.md` (input map, menu rows, how to drive and photograph, mistakes), then `16.game/PLUS-PHONE-CURSWORD-ENTITY-RESEARCH-2026-11-16.md`; on the phone: `16.game/PLUS-PHONE-CURSWORD-ENTITY-IMPLEMENTATION-SPEC-2026-11-16.md` section 11 (as built, harness `phone_entity`; NEVER test Close/Dir on the real cursword) | a plain left click on cursword ARMS it (right-click or a bottom-bar tap opens the menu); bottom bar: use typed nav numbers, not pixel clicks; never open the user's `xyzfs/users` cursword folder |
| **rmmc (Asa on the island), the in-game tutorial, first person, the hotbar, creative mode, "drive someone with the keyboard"** | `HQ-IQ-BOOK/16.game/RMMC-TUTORIAL-FIRST-PERSON-DRIVE-HANDOFF-AND-ROADMAP-2026-11-26.md` (what exists, the traps, the roadmap), then `16.game/TUTORIAL-HARNESS-ONBOARDING-GAMIFICATION-AND-NEAR-TERM-DRIVE-PLAN-2026-11-26.md` sections 14 to 16 | the ledger is the authority (grade, bag and world are derived from rows); creative mode is OFF by default (D142, `rmmc_mode_op`); first person is key `y` (camera keys are Y U I O P since 2026-11-27, D152; digits are the hotbar); relay keys only, never xdotool; an engine fix needs a NEW board session; `nice` does not cap ffmpeg threads (`-threads 2`); harness cases `rmmc_verbs`, `rmmc_tutorial`; **2026-11-28:** guns/fire/water (D158, D159, cases `rmmc_guns`, `rmmc_fire`), the car, the multi-story building and civ-snes (D157, D160) are tracked in section 10 of `16.game/HEAVY-SPRINT-PLAN-SHIPPABLE-TUTORIAL-AND-VEHICLES-2026-11-27.md` with the owner's completion standard (measured criterion + stranger UX test; a visual fix is not done until re-photographed) |
| **The top "?" cell, tutorials, lessons, check marks, concept weights, training an in-house agent on the harness** | `16.game/TUTORIAL-HARNESS-ONBOARDING-GAMIFICATION-AND-NEAR-TERM-DRIVE-PLAN-2026-11-26.md` sections 17 and 18 (formats, the menu demonstration, progress rows, the weight formula, traps; 18 = tutorial VIDEOS that film themselves from a recipe, render host, progress bar, in-house player), then `17.ai/META-STRATEGY-ATTRITION-HARNESS-TOOL-USE-AND-CHEAP-BUILDING-2026-11-22.md` section 8f | a tutorial is DATA (`@.apps/<book>/tutorials.pdl` + lesson `.pdl`), read by ONE op verb (`harness_menu_op tutorials`); completion and weights are DERIVED from append-only rows, never stored; a model describes and never sets a number; harness case `tutorials`; NEVER type digits into a top-bar menu that may be open (it launches a row) |
| **Network browser: YouTube, search, comments, Cloudflare, "when will it be a normal browser"** | `08-roadmap/2026-10-20-CHROME-REPLACEMENT-SIZING.md` section 8 (the 2026-12-06 state, sized paths B1-B4 and C0-C3, order, pending decisions), then its sections 2 to 4; ops `&.hq-apps/network/ops/yt_search.c` and `yt_resolve.c` | site ADAPTERS (our code calls the site data API) are the near road, the real page in our engine is the 6-12 month road; the yardstick (WPT + top-50 sweep) is still unbuilt; a worker-written fixture is not an oracle (count against a saved real response) |
| **huum, the MakeHuman test book, a MakeHuman body on a page, a Doom clone with a triangle body, nine humans, a furnished building, the huum left sidebar** | HQ `16.game/HUUM-MAKEHUMAN-TEST-BOOK-AND-BUILDING-INTERIOR-PLAN-2026-12-23.md` (what exists, the traps, section 7 = the controls clone with what is PROVEN and what is NOT, the one-static-mesh-per-page limit, the building and entity designs), then decision log D286 and D287 | huum is DATA ONLY plus `DOOM_BOOK=huum` and a game.pdl row `rules = doom`: never copy the Doom rules or event pages into it (the Doom title events start the LIVE game); engine arrow codes are 1000 to 1003 (the window relay uses 200 to 203); an input fix reaches a running window only through a NEW session or a rebuilt `bv_menu_input.+x` in that window's own session; never switch a window the owner is watching; harness `huum_stamps`, `huum_game`, `huum_keys`, `huum_input`; **2026-12-23 late:** the furnished interior is BUILT and walkable (doc section 9: data `@.apps/huum/interior/`, generator `huum_interior_op`, cases `huum_interior`, `huum_interior_play`); if an arrow does not move the human, compare the age of `&.widgits/board-viewer/ops/+x/bv_menu_input.+x` with its source FIRST (a stale binary was the cause twice; the launcher now rebuilds it, case `board_input_fresh`); animation of the MakeHuman is planned in section 9.1, not built; **rolling land (2026-12-23, D292, doc section 11b): the island is wavy Perlin relief with the house on a mountain top, made by the shared pure block `&.widgits/_shared-lib/terrain_relief.c` (+ `perlin_noise.c`, CLIs `perlin_op`, `terrain_relief_op`, case `terrain_relief`) from RELIEF/LAND rows in `@.apps/huum/interior/island.pdl`: change the NUMBERS there, never draw hills; animals are drawn via the engine's `animal:` token; `cells.txt event_lift=2` puts events on sunk land**; **sims-like life (needs, chores and jobs, day and night, aging, mating, fights, bikes, skaters) is DESIGN ONLY in section 10 and decision D290: REUSE `vox_op`, `rmmc_sun_op`, `civ_op`, the family plan and blueprintz event pages before writing any op** |
| **Saving tokens, delegating a draft, "can the free worker do it", `cline`, `opencode`** | skill `cline-free-worker` (the PACK + TASK-TEMPLATE: ALWAYS use them, the safe run recipe, the judging checklist, the percent-done notices at 25/50/75/100, the pilot numbers), then `17.ai/META-STRATEGY-ATTRITION-HARNESS-TOOL-USE-AND-CHEAP-BUILDING-2026-11-22.md` section 8g | a bounded, checkable DATA or DOCS draft goes to `cline` FIRST (installed, signed in, `$0.00`); scratch copies only, never the live repo or private data; a script judges, you read every line (its Japanese was wrong in the pilot), you commit; engine and renderer code stays yours |
| **A joystick / gamepad / the pad map, "which button is which", the sticks, L2 aim, R2 fire, MGSV-style controls** | HQ `08-roadmap/design-docs/joymap-legend-ps2.md` (EVERYTHING about the owner's pad is recorded there, buttons AND the 2026-12-23 stick axes; analog mode: left stick axes 0/1, right stick axes 2/3; digital mode: D-pad and a stick share axes 0/1), then skill `controls-checklist` section "The joystick / gamepad" (the layout, the capture recipe, the pad-less test), then `16.game/NU-CTRL-NEW-CONTROLS-PARADIGM-JOYSTICK-FIRST-2026-11-26.md` (MGSV table: what is built, what is not) | the map is DATA (`#.desktop/joystick_map.pdl`, read on every event); a game never knows a pad from a keyboard; never re-capture the pad: read the legend; a capture is `joy_dump_op` as a `run_in_background` task with NO `&` inside the command; the daemon is tested without a pad by `joy_feed_op` (case `joy_map`); the weapon stance is a ledger fact (`player aim`, case `doom_aim`) |
| **Drive or test any live window** | `21.drive-doc-fix/00-INDEX.md`, `06-testing/WHAT-TO-LOOK-FOR-ACCEPTANCE-COMPENDIUM-PER-PROJECT.md`, `44.xyz.01.00/&.widgits/_shared-lib/harness/README.md`, `02-architecture/AGENT-TOOLBOX-AND-CONTROLS.md` | relay_drive gentle mode and the `see`/`ensure`/`in` steps; no xdotool first; a null result needs a positive control |
| **Controls, cameras, "does X work in 3D", before building on a game, a vehicle or a build tool; filming a game; a tool you wish existed** | skill `controls-checklist` (93 checks: camera POVs, hero walk/jump/climb/fly/swim, dig, vehicles, xelector, build place/select/scale/copy/delete, feel numbers; run `controls_check_op ... gate <group>` before you build on a group; evidence is append-only, status is derived), then HQ `16.game/DOOM-FILM-CONTROLS-CHECKLIST-AND-TOOLS-HANDOFF-2026-12-22.md` (the full handoff: state, findings, next steps), then skill `game-film-pov-and-tools` (camera numbers that work, the tool framework tool_log / tool_score / tool_ab / work-intent bank, the token accounting) | **owner rule 2026-12-22: every film shows FIRST PERSON and TOP-DOWN**; build a tool, not a one-off ("we pay for tokens"); add a row to `44.xyz.01.00/&.widgits/controls-check/controls.pdl` or `wishlist.txt` the moment you lack a control or a tool; PASS needs an opened photo or a harness case, never a mood |
| **A presentation, a deck, a video, the tear-it / TSOTS / harnecient colours** | HQ-IQ-BOOK `!.PRESENTATIONS-THE-ONE-PLACE-STYLE-TOOLS-AND-HOW-TO-2026-11-18.md` (palettes, the two scripts, Kokoro narration, where decks go) | the ONE place; add presentation facts there, not in a new file; real photographs only |
| **Find a harness by keyword, launch it, see its weight; register a new case; "which test covers X"; route a repeated job to its tool (FSM / in-house AI too)** | HQ `08-roadmap/design-docs/HARNESS-BEHAVIOR-BANK-DESIGN.md` **section 6** (the three layers: harness behavior bank, work-intent bank, concept bank; every command; the measured gaps), then skill `game-film-pov-and-tools` section 4 (how to register a tool) | SEARCH FIRST: `harness_bank_op.+x find bank <words>` (harnesses) and `tool_score_op` (jobs) before writing a one-off; every case has a sidecar (`harness_bank_op seed cases bank`, 709 of 709 on 2026-12-23, 688 are auto-seeded keyword guesses); weights come from the results ledgers (`harness_bank_op update-all cases`); a human views harness rows in the `harnz` window (plugz-hq, Tools menu), which does not show the bank yet (wishlist); never write a new bash loop for a repeated job: a C op + case + bank entry (`colab_watch_op` is the worked example) |
| **Write a harness / test** | `44.xyz.01.00/&.widgits/_shared-lib/harness/README.md` | pal + case `.pdl` + C ops. NO Python, no new `.sh` |
| **CPU, load, "it is slow", a guard kill** | `03-pitfalls/CPU-OPTIMIZATION-PITFALLS.md` (35 items; 32-35 are the newest: bursts not averages; 34 = NEVER wait with `read -t` on /dev/zero, it spins a core and a cool-down loop built on it keeps the machine hot; 35 = `tail -s 0` or a wait loop that backgrounds a process per iteration froze the machine on 2026-12-08, wait with `run_in_background` or a Monitor until-loop with a real sleep; kill your stray scratch scripts; one subagent at a time; heavy work only on debil), `03-pitfalls/hq-cpu-safety.md` | measure children + wakeups; a CPU number needs the producer's state next to it; a guard kill is OUR finding; never loop `ffmpeg`/`awk` over pixels (use a C op) |
| **Rendering, 3D engine, board camera, a visual artifact** | `03-pitfalls/HOUSE_CODE_PITFALLS.md` (last entry: sky seams), `02-architecture/CENTROID_GOLD_STD.md`, skill `rpg-space-board-driving` | when one board shows it and its siblings do not, diff what each WRITES first; reproduce offline (`bv_gpu_seam_test`) |
| **How a body LOOKS or what is INSIDE it: voxel skins, baked voxel monsters, triangle meshes, MakeHuman, anatomy and animals books, injuries, bleeding, a "hollow" body** | skill `voxel-triangle-anatomy-assets` (the map), then `16.game/ANATOMY-Z-ANATOMY-HALF-BODY-AND-ANIMALS-PLAN-2026-12-20.md` section 8 (every op, case, licence, what is NOT built), then decision log D258, D260, D276, D280 | the house ALREADY has the anatomy data (`@.apps/anatomy`, `animals`, `vol_mesh_op`), MakeHuman and baked monsters: search git history before designing; three forms per body (box, baked voxel, triangle), all kept; injury layers are designed (D280) and NOT built; Z-Anatomy is CC BY-SA (attribute, never publish the NC parts) |
| **khtpm renderer, windows, menus** | skill `khtpm-house-standards`, `02-architecture/CENTROID_GOLD_STD.md`; **building or changing a window, a button, a scrubber or volume:** `02-architecture/XHTPM-WINDOW-BUILD-GUIDE.md` (copy the house control, never invent one) | shared renderer: zero per-project C |
| **Windows parity (branch `opencode-win32`), a new Linux-only mechanism (pty, inotify, fork, st_mtim, rename-over)** | `02-architecture/WINDOWS-PARITY-DEBT-FOR-LINUX-FEATURES-2026-12-23.md` (per feature: the Linux-only call, what Windows needs, what is portable; add your row in the same commit), then `09-appendix/WINDOWS-TASKBAR-PORT.md` | nothing there was run on Windows; put OS calls behind one small function with a `_WIN32` twin (the projector's `run_page_hooks` is the model); a Linux harness pass proves nothing about Windows |
| **Games / levels / characters / lore** | `22.lore-ip/00-INDEX.md`, skills `soul-pen-lore`, `tsots-game-map`, `16.game/00-INDEX.md` | the lore is unpublished IP; label SAID / READ / DOC |
| **A game mechanic, rule, enemy, pickup, power-up, win condition, any "what happens when" in a game (Teario, snake, chutes, any `game_core` app)** | `02-architecture/STANDARD-RULES-AS-OPS-FOUNDATION-DESIGN-2026-11-18.md` (section 17 FIRST: every verb models a real physical, anatomical or chemical process, named in the log and in the concept bank, deviations labelled GAME CONVENTION; the reusable standard: one rule = pure module + CLI op + registry row + harness case + event page), `16.game/TEARIO-MAKE-PLAY-LEVEL-EDITOR-AND-PLATFORMER-PLAN-2026-11-09.md` section 2 ("ALL MECHANICS AS EVENTS"), `02-architecture/EVENT-ARCHITECTURE-ONBOARDING-2026-11-05.md`, `02-architecture/PAL-VS-EVENTS.md`, then decision log D92 (`02-architecture/DESIGN-CHOICE-TEST-AND-DECISION-LOG.md`) | EVERY rule is an OP (owner 2026-11-18: no native rules, no exceptions, so harnesses and AI can score reuse in FSM / tool calls), called by EVENT PAGES (`@.apps/<app>/events/`, visible in blueprintz), numbers in RULE rows; a harness case beside each. NEVER hard-code a mechanic into `game_core.c` (D92: Teario's enemies/stomp/fireball were, and are a stopgap to be fixed). Answer the five design-choice questions in the log BEFORE you build, and read the plan section for the thing you are about to touch |
| **Make a new game / game foundation** | `16.game/GAME-FOUNDATION-GENERATOR-HOW-TO-AGENT-GUIDE-2026-11-09.md` (the 5-minute recipe, the three kinds, what is generated, what is NOT verified), then `44.xyz.01.00/&.widgits/_shared-lib/harness/ops/game_new_op.c` (header = usage) | `game_new_op <house> new <name> --title T --kind ledger\|realtime\|editor` makes the app from DATA templates on ONE shared binary `game_core` (no C per game, decision D62; but a RULE beyond the numeric RULE rows is an event page, see the mechanics row above and D92); case `game_new` (193); try it in a scratch house, never the live editor; the live Play half is unverified |
| **Git, branches, committing** | this file's commit sections, `01-orientation/BRANCH-STRATEGY.md`; commit with `44.xyz.01.00/&.widgits/_shared-lib/ops/+x/commit_scoped.+x` | explicit pathspec only; a file with someone else's uncommitted hunk is committed by index, not whole |
| **The meta strategy: reusable harnesses, tool-use scores, training hooks, cheap building, attrition (no outside model in the end), mech_new_op / tool_log / tool_ab / tool_score** | `17.ai/META-STRATEGY-ATTRITION-HARNESS-TOOL-USE-AND-CHEAP-BUILDING-2026-11-22.md` (vocabulary, built vs design, rules, build plan), then `17.ai/HARNESS-AS-GAME-BRAIN.md` and `17.ai/AI-ROADMAP-MICRO-AI-AND-IN-HOUSE-MODELS-2026-11-05.md` | the harness verdict is the loss; a model DESCRIBES in one fixed line and never sets a number; promotion is human-reviewed, never automatic; an outside model is a bootstrap tier that must graduate away; only harness-generated verified rows are training data |
| **An entity's LLM endpoint (chat, auto-reply by a model), the LAN Ollama on the Mac, ai_chat backends** | `17.ai/ENTITY-LLM-ENDPOINTS-HOW-TO-TEST-AND-USE-2026-11-16.md` (what exists, the rules, a live test recipe that RAN, the traps), then `17.ai/AI-BACKENDS-DISAMBIGUATION.md` | never call Groq/OpenRouter in a test (free quota), never print a key, nothing private in a prompt; a harness case must not touch the network |
| **Continue the grok line: the Doom hangar (2026-12-01, the current Grok job), or the older lines: "where are we", levels (ark-age), map controls** | `13.agent-coms/GROK/ONBOARD-GROK.md` section "START HERE: Doom hangar" (the reading order, the done and open lists, the proof standard), then `13.agent-coms/GROK/HANDOFF-2026-12-01-TARGETED-AGENT-HOW-TO-WORK-LIKE-THIS-SESSION.md` section 9 (the wisdom list). For the older lines: `HANDOFF-2026-11-16-WHERE-WE-ARE-AND-BACK-TO-LEVELS-AND-MAP-CONTROLS.md` | start from the `claude` tip; the Doom scope is the hangar only (not the elevator, not the dump-key chunks); the ark-age fixes are on every branch (an unexplained "I do not see them" is task 1); rpg-edit is NOT a phone app yet; `vis_new_op` is not built |
| **Audit, modularity, the AI / social / chain pipeline, "what is the real state of X"** | `02-architecture/CODEBASE-AUDIT-MODULARITY-AI-CHAIN-2026-11-08.md` (designed vs built vs tested per layer, ranked red flags, backup size), then `17.ai/AI-ROADMAP-MICRO-AI-AND-IN-HOUSE-MODELS-2026-11-05.md` | the AI layer has designs and no callers; chain and social are built and tested; fix a red flag by its row, do not write another design doc |
| **Shared data across entities/apps, data versioning, footprint (a base that many owners tweak)** | `02-architecture/TRUNK-AND-BRANCH-SHARED-DATA-STANDARD-2026-11-16.md` (trunk + branches of rows, 3 levels, 11 rules, op `trunk_op` to build; precedent: the per-book db layers) | do not copy a shared base per owner; check the standard before inventing a layer; first user is the Texting address book |
| **hai, pals, books, party order (master/slave), embodied agents, the hai-pal book, the pet in a world** | `02-architecture/HAI-AND-PALS-REUSE-AND-COMPATIBILITY-GUIDE-2026-11-24.md` (the contract, the audit with fix order, the compatibility map, the owner decisions), then `02-architecture/HOW-TO-BUILD-M-MOVE-MODE-AND-REORDER-HANDOFF-2026-11-24.md` (the `m` move mode, party reorder, test spec), then the hai repo `book/25` to `27` and `16.game/OPEN-A-PROJECT-AS-A-BOOK-IN-RPG-EDIT-EVENT-BASED-PAGES-AS-SESSIONS-2026-11-23.md` | one authority per fact: the party order is a ledger row, not a second file; rules are ops behind event pages; shared data is trunk + branch; the left bar follows the APP's party until the generic book-party rule exists; read it BEFORE adding a hai verb |
| **A game that exists on desktop (rpg-edit) AND web (HTML), e.g. Chimochio; "backend" / "front end"** | skill `one-game-two-programs` | one game, two programs: change and test BOTH, desktop first; same UI/UX; entity history on one shared chain when desired (not built yet) |
| **TEAR-IT Ranch, the Arena, tear-off, tear-on, wallet options per pet, the pet game on the web chain** | `16.game/TEAR-IT-RANCH-ARENA-TEAR-OFF-TEAR-ON-HOW-TO-USE-2026-11-24.md` (the three faces, how to open and play, what is NOT built); the rules live in `44.xyz.01.00/&.hq-apps/tearit-web/docs/chain.js` AND `&.hq-apps/tear-offline/ops/tear_chain_op.c` | change a rule in BOTH and regrade (harness `web_chain`, `tear_offline`, `tear_on`); the chain file is the only authority; the live editor is the owner's: record its state, never press Play over his running game without OK |
| **TEAR-IT web wallets, keys, signed rows, the shared chain, "who owns a pet", the steward bot, publishing tearit-web** | `16.game/TEAR-IT-WEB-WALLETS-HANDOFF-2026-11-30.md` (what was wrong, how it works, files, evidence, traps, publish procedure, what is NOT done), `16.game/TEAR-IT-WEB-TESTING-GUIDE-2026-11-30.md` (how to test it: player checklist, harness counts, the live two-player proof, the Chrome driver), then the design `16.game/TEAR-IT-WEB-WALLETS-KEYS-AND-ONE-SHARED-CHAIN-DESIGN-2026-11-30.md` (D200) | an owner is a KEY, never a typed word; a rule changes in `chain.js` AND `tear_chain_op.c` (parity case `tear_offline_signed`); the public repo is published FILE BY FILE from a scratch clone as `tear-it` (never the owner's personal git identity), the arena page stays unpublished; never a key or passphrase in a row, doc or log; harness `web_chain_signed`, `web_wallet`, `tear_offline_signed` |
| **A design choice (two ways to build it)** | `02-architecture/DESIGN-CHOICE-TEST-AND-DECISION-LOG.md` | answer the five questions, add a log row |
| **Game state / saves / ledgers** | `02-architecture/NO-GHOST-DATA-THE-LEDGER-IS-THE-AUTHORITY-2026-11-07.md` | the ledger is the only authority |
| **WU business simulation (the WGU Marketplace sim reconstruction), O-Qarbon rescue, new-company quarters** | `44.xyz.01.00/&.hq-apps/wu-web/design/README.md` (sources, the exact scorecard formulas, decisions, every assumption and how to replace it, results, gaps, test recipe), then `44.xyz.01.00/@.apps/wu/README.md` (the in-house op) | the web page https://jbro885wgu.github.io/wu-sim/ is the public face (edit `&.hq-apps/wu-web/docs/index.html`, copy to the scratch clone of `github.com/jbro885wgu/wu-sim`, push only when the owner says push); the in-house rules op is `@.apps/wu/ops/wu_op.c` (D172, harness `wu`); the +phone app design is `16.game/PLUS-PHONE-WU-APP-DESIGN-2026-11-29.md` (D182, a thin `wu_phone_op` over `wu_op`, read it before touching the phone side); demand response is an ASSUMPTION, everything else is READ or FITTED and labelled; the screens (+phone / editor) are NOT built yet |

**Docs known to lag the code (fix them when you touch them; date the fix):** `16.game/DESKOPOLY-CLASSIC-HOW-TO-PLAY-AND-DRIVE.md` milestone rows M10/M11 were written before the editor driver existed (corrected 2026-11-08); any doc that calls the floor "blue lines" unresolved (fixed 2026-11-08, `bv_gpu_seam`); any CPU figure for the clock daemon taken while In: ON was paused (pitfalls 28). **If you find a doc that contradicts the code, the code and a fresh run win; correct the doc in the same commit.**

**End of session checklist:** say which parts a free worker wrote (commit message) or why none could; commit only your paths (see below); put anything you learned that the next agent would otherwise re-learn into the ONE doc a row above points to (not a new file); add a row to that doc's index if you did add a file; if you changed what a human must SEE, update the compendium entry.

## Record learnings in the entity folders (REQUIRED, since 2026-12-31)

After any job, record what you learned with `@.apps/org-chart/ops/+x/entity_save.+x <entity> "<message>" [files it made]` (run from `44.xyz.01.00`). Scripts an entity made are OWNED by it (pass them as files); each entity folder is its own gitlet repo (the entity is the author). Harness case `entity_save`.

## Commit discipline (REQUIRED, unprompted)

- Never end a work block with uncommitted code. Uncommitted work is
  fire-able — the nb-js-worker step-6/7 set was lost exactly this way
  (2026-09-05).
- At the end of every session, commit scoped to ONLY the files you
  changed (git add `<path>` per file, never `git add -A`). Runtime
  state files (`module_parent.pid`, `*.pdl`, logs, `cli_io_state.txt`)
  are noise — never sweep them into a code commit.
- Mid-work snapshots may use `wip: <what>` as the message.
- Each tool commits to its OWN named branch (`opencode` for this agent,
  `claude` for Sonnet, `grok`/`kilo`/`hai` for theirs). Never commit
  to another tool's branch, `main`, or the old all-agents branch
  `chtpm-delete-per-app-c`. See HQ-IQ-BOOK `01-orientation/
  BRANCH-STRATEGY.md`.
- Never merge, cherry-pick across branches, push, or force-delete
  unprompted — leave that to the user.
- Match the repo's commit-message style (full thoughts in "Explain tracked code" tone:
  `fix:`, `docs:`, `scoped feature: ...`).

## Concurrent agents in one checkout (REQUIRED)

Two agents can now be live in this same worktree. That breaks the
branch rule above: they share one `.git/index`, so whoever runs
`git commit` first sweeps the *other* agent's staged work into its
commit. Observed 2026-09-26: a staged 254-file rename was committed
out from under its author with a message asserting the opposite.
Worse, `git reset` is shared too — a peer agent's `reset: moving to
HEAD` can destroy uncommitted work outright.

Rules while sharing a checkout:

- Stage ONLY your own paths, and commit ONLY your own paths. If
  something you did not author is already in the index when you go
  to commit, unstage it (`git restore --staged <path>`) rather than
  sweeping it in.
- Never `git reset` with anything staged that you did not stage.
  If you must reset, use `git reset -- <path>` on your own files.
- Never `git stash` — it is shared and the other agent loses its
  work.
- Before committing, run `git diff --cached --name-only` and read
  the list. It must be exactly your files.
- Safer primitive that skips the check-then-add race: commit with an
  explicit pathspec (`git commit -m ... -- <your paths>`) so other
  agents' staged files can never ride along even if the index changed
  under you. Two sweeps happened before this rule (2026-10-07).
- The same thing as one op: `&.widgits/_shared-lib/ops/+x/commit_scoped.+x <repo> --branch <your branch> --message-file <file> --trailer '<line>' [--push] -- <your paths>`: refuses the wrong branch, `.`/`-A`, no paths and `xyzfs/users`, commits by pathspec, leaves foreign staged files alone, adds the trailer once. Prefer it (2026-11-05).
- If a commit lands that you did not author, do not amend or rewrite
  it. Add a follow-up commit that states the correction, and tell
  the user.
- Heaviest-collision file at the moment: `board-viewer/ops/bv_menu_input.c`
  is the placer/camera-fix merge point; only touch it if you are doing
  placer or camera work.
- LANE SPLIT: **RETIRED 2026-10-13.** The `opencode-fix` lane no longer
  exists, so the split that named it is gone with it. It used to read:
  that lane owned `ops/` worker/fetch/driver code, `tests/worker_*`, the
  `nb_js_worker.+x` sides and the FETCH protocol, and led edits to
  `network_browser_manager.c`, while the `opencode` lane owned
  row-projection into the window (page-state, xhtpm, css) and avoided
  worker/fetch C files. None of that division stands now.
  **The `opencode` lane owns the whole network browser surface** -
  renderer, projection, manager AND `ops/nb_js_worker.c` - including the
  worker tick loop and the push protocol, which are P0/G1 in
  `08-roadmap/design-docs/2026-10-11-BROWSER-GAP-ASSESSMENT-AND-KPI-PLAN.md`
  section 1a. Every other rule here stands unchanged (own branch, explicit
  pathspec, never sweep another agent's staged files, never reset or
  stash); what is gone is only the reason to hesitate before editing
  worker code. `network_browser_manager.c` remains the handshake file
  between manager and worker.
- Driving the network browser: relay file
  `#.desktop/entity_menu_history/<pid>.txt` + reference at
  `08-roadmap/NB-DEBUG-QUICKREF.md`.
- Do not kill processes carrying the shared renderer for unrelated
  windows via the same guardian pattern; every `khtpm_core_render.+x`
  is checked by argv + chtpm path — see `button.sh`.

The real fix is one worktree per agent (`.kilo/worktrees/<name>/`),
each on its own branch, so no index is shared at all. Until that
exists, the rules above are the whole defence.

## After a reset, branch switch or bulk script (REQUIRED)

Run `git ls-files --deleted | grep -v /pieces/sessions/ | wc -l`. More than a few
dozen means the working tree was wiped (2026-10-05: 31,571 files). **Stop**: do not
`git add -A`, stash, clean or reset. Follow
`#.#.calendar-dox/!.HQ-IQ-BOOK/03-pitfalls/INCIDENT-2026-10-05-WORKING-TREE-WIPE.md`.
Compiled programs are in no branch: after a wipe, clone or branch switch run
`sh '$.crypts/button.sh' build`. `sh rezip-house.sh` makes a full local copy
(compiled programs included) and refuses to run on a wiped tree.

## User desk data is NOT in code branches (REQUIRED, since 2026-10-06)

`xyzfs/users/` (every user's entities, histories, phones, wallets) is no longer tracked by `claude`; it lives on local orphan data branches
`user/jb` (the owner), `user/<uuid8>`, `user/guest-<8>` (design: `08-roadmap/design-docs/USER-DATA-BRANCHES-DESIGN.md`, quest Q007). Other branches
(`opencode`, `kilo`, `grok`, `main`, ...) may still track those files until they are converted. The files are live user data, so:

- **Never `git checkout`, `git switch`, `git reset --hard`, `git clean` or fast-forward a live checkout from a branch that tracks `xyzfs/users` onto one that
  does not.** git deletes the tracked files from disk (reproduced on a test tree: all 1,725 files; the same mechanism deleted the owner's API key files).
  Merge in a scratch worktree (`git worktree add /tmp/x <branch>`), resolve and build there, and move the live tree only with a verified backup.
- **A merge that brings `xyzfs/users` files into `claude`: keep them deleted** (`git rm --cached -r xyzfs/users`, resolve modify/delete as deleted). Do not re-add them.
- **Never `git add` anything under `xyzfs/users`** (it is gitignored; `-f` would put private data and wallets into code history).
- **Never push `user/*` branches.** They hold `wallet.txt` and private chat history; they are local only.
- Data is committed by `sh '$.crypts/button.sh' save-data` (also runs automatically after `quit`/`reset`); plumbing only, it never touches your working tree.
- Before any bulk operation that could touch `xyzfs/users`, take a tarball + `sha256sum` list outside the repo and verify the file count.

## Our programs run alongside normal user activity (REQUIRED, since 2026-10-27)

The owner keeps a browser and other work open while the house runs, on a weak CPU. A feature that needs the whole machine is not
done. Launch heavy things niced (`nice -n 15`) and one at a time, keep idle cost near zero, say what a feature costs (idle and
active, measured with a browser running) in its commit, and treat a `cpu_guard` kill (`sh '&.hq-apps/proc-mon/guard.sh' status`)
as a finding in our own footprint, never as "the browser". Details: HQ-IQ-BOOK `03-pitfalls/hq-cpu-safety.md` section 9.

## Heavy work asks first (REQUIRED, since 2026-11-03)

The CPU guard reacts after the machine is hot (2026-11-03 00:54: it ended 31 house processes while a compile, the 3D engine and a screenshot loop ran next to a browser).
Start every compile, engine start/relaunch, nudge/screenshot loop and TTS/ffmpeg batch as `cpu_gate <house> run <label> -- <cmd>` (`&.widgits/_shared-lib/ops/+x/cpu_gate.+x`): When a 3D engine of this house is running, add `--stop-engines` (it ends that house's engine by exact pid, never another's; the board window respawns it).
**Do not wrap `sh '$.crypts/button.sh' reset` (or `run`) in `cpu_gate`** (2026-11-07 outage): they run their own gated build step, a second gate refuses while yours holds the one-heavy-job lock, the build counts as failed and `reset` leaves the desktop STOPPED. Build and check your own binaries first, then call `reset` plain.
it checks load, temperature and the house share, allows ONE heavy job at a time, and runs it niced. Never two relaunches back to back; never compile while an engine runs; stop the
engine daemon when you are not testing. New code is checked by `cpu_lint` (`CPU-LINT-BASELINE-2026-11-03.txt`: a file may only get fewer hits). A guard kill is a finding in our own
footprint, never "the browser". Details: HQ-IQ-BOOK `03-pitfalls/hq-cpu-safety.md` section 10.

## CPU work: read the pitfalls first (REQUIRED, since 2026-11-03)

Before any CPU optimization, load test or "the cpu is high" investigation read HQ-IQ-BOOK `03-pitfalls/CPU-OPTIMIZATION-PITFALLS.md` (22 pitfalls, each from a real failure that night: wrong sampler, wrong sensor, an unread producer, an orphaned clock, test loops that got the house killed, a `%` tab frozen by a dead writer). A number shown to the user needs a live writer; a producer is optimized only after finding who reads it.

**Never wait with `read -t N </dev/zero` (REQUIRED, since 2026-11-29).** It does not sleep: it spins a full core, and a "wait until the machine is cool" loop built on it keeps the machine hot (91 C observed, plus a guard kill the same day). Wait with `timeout N tail -f /dev/null` (never with `-s 0` or `--pid`, never backgrounded in a loop: that froze the machine on 2026-12-08, pitfalls 35), `run_in_background` and its completion notice, or a Monitor until-loop that really sleeps. A refused `sleep` means change the approach, not find another spelling. Kill your own stray scratch scripts by exact pid before you finish, run at most one subagent at a time while watching the temperature, and send every heavy step to debil (pitfalls 34, 35).

## Save tokens: draft with the free worker first (REQUIRED, since 2026-12-06)

Owner: "update our docs and skills to try to use cline when possible to save tokens." `cline` (a CLI agent on this machine, free model, `$0.00`) is the first tier for **bounded, checkable drafts of data or docs**; see skill `cline-free-worker` for the decision test, the recipe and the judging checklist. Rules in one place: scratch COPIES of public repo input only (it runs in yolo mode: never the live repo, `xyzfs/users`, keys, wallets or unpublished lore); one job at a time, never in a loop (free quota; weak CPU); a SCRIPT judges the result and you read every line before it goes in (its "verified" is not evidence; pilot: English good, Japanese wrong in places); engine, renderer and shared-C stay with you; say in the commit message what the worker drafted and what you changed; if it fails, report "RAN, FAILED" and do the job yourself. Never print `~/.cline/data/settings/providers.json`.


**ALWAYS offload bounded drafts, with the pack, and report percent done (REQUIRED, since 2026-12-09; the rule applies IF the skill folder `.claude/skills/cline-free-worker/` is present in your checkout: check with `ls .claude/skills/cline-free-worker/SKILL.md`; if it is absent, do not invent the procedure, say so and ask the owner).** Owner: the free models (`opencode/hy4-flash-free`, `opencode/seaglass-alpha-free`, `cline`) are more capable than the one-line prompts we gave them. For ANY bounded op, harness case, data file or doc draft: do not write it yourself first. Fill `.claude/skills/cline-free-worker/TASK-TEMPLATE.md`, hand the worker the compact `pack/` of that skill plus COPIES of the inputs, run it niced in the background, judge it with a script, read every line, install it, run its case. Proof it works: `rmmc_tree_op.c` + its case came back from hy4 in 215 s with 0 hand fixes. Give the owner a percent line at 25 / 50 / 75 / 100 (stages are defined in the skill). Code is offloaded too when a judge exists (a build, the existing harness cases, a photo): the worker edits a SCRATCH COPY and returns a diff you read and apply (skill section "WIDENED 2026-12-09"). Keep live-file work, decisions, the HAND VALUES, reading every line and the commit.
## NO Python: harnesses and tools are pal + cases + C (REQUIRED, since 2026-11-04)

The owner does not allow Python in this repo ("we really dont allow any python"). A test or verification harness is **pal + a case file (.pdl) + compiled C ops**, exactly like the 120+ existing ones:
`&.widgits/_shared-lib/harness/` (README there: verbs `RUN`, `SPAWN`, `EXPECT_*`, `WAIT_HAS`, `NEEDENV`, ...), playthrough tables `harness/play/phases/*.phases.pdl` for game verbs, scratch house under `/tmp`, never the live house.
Read `harness/README.md` **before** writing any harness; if something you need is missing (an ssh step, an image check), add a small **C op** or a verb to `harness_case_op.c`, do not reach for a script.
What a language is allowed here: C (ops), pal (assembly for the prisc VM), pdl (data). Not Python, and not new `.sh` either.
Enforced: `harness/py_lint.pal` fails when a tracked `*.py` is not in `harness/py_baseline.txt`; the baseline may only shrink (never add a row to cover a new file). Run it before committing anything that adds files.
Why this exists: on 2026-11-04 I wrote six Python harnesses (window driver, clock/lamp checks, two-machine network test, guard test) in one day without opening `harness/README.md`; the owner had to correct it twice. Two of the six duplicated a pal harness that already existed (`palnet_peer_net.pal`).
Calling an outside program from a case is fine (`RUN | ssh ...`, `ffmpeg`, `git`); writing our own logic in Python is not. A model runner that is itself Python (Kokoro on debil) is an external service, not our code.

## Never report a number you did not observe (REQUIRED)

Three wrong conclusions in one session traced to this, all from my own
instrumentation rather than the code under test:

- **`grep -c` on a file that does not exist prints nothing**, and an empty
  count reads as "0". A lazily-written artifact read as a clean result
  produced an entire invented theory. **Confirm the artifact exists before
  trusting its count.**
- **A surprising constant may be historical.** Counters that were never reset
  made a page that never overflowed report drops it inherited from an earlier
  one. Check whether a number is per-frame or cumulative before building on it.
- **Verify a passing assertion can actually fail.** Negative-test it once.

Corollary: read artifacts by identity (our own pid), never "newest on disk" —
with two clones running that is another window's file.

## GOLDEN RULE: never just trim, always compact (REQUIRED, owner 2026-12-29, for EVERYTHING)
Owner: compact with "an agent, haiku or free or w/e, not trimmed, or we can't get AI data from it. Never just trim, always compact."
A cap still applies to every runtime file, but what leaves the live file is **kept first** (an archive file), then **compacted**: a short digest by a cheap agent beside the raw data zipped. Deleting or overwriting old rows without keeping them is a bug, even when a cap demands a smaller live file.
Private data (mic speech, chats, user desks) is compacted only by the house's own tier (Haiku, no tools) or a local model, never a third-party free service, and never goes into the repo. Worked example: `voice_ear.c` keeps rows in `heard-archive.txt` before shortening `heard.txt` (harness `voice_ear`). Existing trimmers that only delete are debt: fix one when you touch it.

## Memory is dynamic or hybrid, never a big fixed array (REQUIRED, owner 2026-12-30)

Owner: "all in house mem should be like that, especially high graphic stuff; hybrid at least." A buffer whose size depends on content (text, pixels, lists) is `malloc`/`realloc`, or hybrid: a small inline part for the common case and a heap part that grows, with a stated maximum. Never enlarge a fixed array inside a struct that exists many times (`Elem`, ~32 KB each today). Worked example: a `<text_area>`'s text (`kh_ta` in `khtpm_render_core.c`). Known debt, measured 2026-12-30 with `nm -S --size-sort` on the renderer: `g_kh_vars` 64 MB and `g_pool`/`g_pool_next` 33 MB each are reserved (real use per window was 10 to 46 MB); move their big fields out one at a time, with a harness case.

## Runtime files must have an enforced cap (REQUIRED, since 2026-11-02)

Anything the house writes while it runs (frames, logs, ledgers, relays, snapshots) needs a cap enforced on disk, an independent second guard, and a row in
HQ-IQ-BOOK `03-pitfalls/RUNTIME-FILE-GROWTH-STANDARD.md`. A trim that skips an oversize input is a bug: 1.68M frame files / 7.6 GB piled up for three weeks
because the renderer's trim returned early on a big `index.txt`, in a gitignored folder nobody looked at. A commit that adds a writer states its files or
bytes per hour. `cpu_guard`'s `hygiene_sweep()` is the second guard; add new folders to it.

## Every process the house starts is registered in a file (REQUIRED, since 2026-11-02)

"If it's not a file, it's a lie" applies to processes. A process the house starts must be recorded before it does any work, by the shell funnel (`&.widgits/_shared-lib/kh_spawn.sh`) or by running
the op `&.widgits/_shared-lib/ops/+x/proc_reg_op.+x <house> register ...` (plain fork/exec, no header; registry `#.desktop/proc_registry.pdl`), and a long-lived one must exit when
its owner is gone (default lifetime `owner`; `keep` only by an explicit `keep_running` setting). Do not write a new `setsid nohup X &` or `fork`+`setsid()` outside the funnel;
the harness case `spawn_lint` fails on it. The 150 existing unregistered sites are listed in
HQ-IQ-BOOK `08-roadmap/design-docs/PROC-REGISTRY-BASELINE-2026-11-02.txt` and are being converted (plan: `PROC-REGISTRY-STANDARD-AND-REFACTOR-PLAN-2026-11-02.md`); the
list may only shrink. The CPU guard ends house processes when no LyfeDesk window exists for 120 s (`hq-cpu-safety.md` 8b).

## Product name: LyfeDesk (2026-10-15)

The product is **LyfeDesk** (written "LyfeDesk"), formerly "livedesk", renamed to avoid a future trademark conflict. Anything a user
sees (window titles, labels, banners, launchers, icon, docs prose) says LyfeDesk. Internal identifiers still say `livedesk` on purpose
until the deep rename (directories, file names, `livedesk:` command prefix, constants, WM_CLASS, user-data paths): do not rename those
piecemeal, and do not write new user-facing text with the old name. The plan and checklist are in `04-bugs/bug_bounty.md`.

## Reports to the owner (REQUIRED, since 2026-11-04)

A report for the owner is personal and emoji-friendly, states goals/calls/decisions, and has an "external references" section (repo paths + outside URLs) so other AI agents can
pick up context. Save it as `.md` and `.html` in `/home/no/Desktop/github/work/XO/<month>/<nov-N>/` as `0.<name>` (docs only; see the XO rule below). Example:
`XO/31.Nov/nov-4/0.personal-report-2026-11-04.md`.

## XO is the owner's folder, not for code (REQUIRED, since 2026-10-25)

**Films are kept (owner 2026-12-23): never delete a film, .srt or film README without his words; copy every film you make into the day's `1.edits-keep-until-owner-agrees-to-delete/` folder in XO and add its row to the index there (HQ-IQ-BOOK presentations doc section 32).**

`/home/no/Desktop/github/work/XO/` is where the owner exfiltrates learnings (docs, mp3, mp4, PNG presentations) to other AI tools. Every owner item there is
named `<pre>.<name>` (`0.LLMUD_BIZ`, `$.Brainstorm`, `29.marathon-sprint-drive`). Do not put code, scripts, binaries, game data (`.pdl`), logs, scratch trees or
"safekeeping" copies there, and do not create unprefixed items in it. Scratch work goes in `/tmp` or the session scratchpad; a frozen reference binary is rebuilt
from its git tag. 2026-10-25: 333 agent items (15,685 files) were moved out to `XO-quarantine/` (next to `XO/`, with `MANIFEST.tsv`; nothing deleted).
Refresh a copy of a book doc there with `&.widgits/_shared-lib/ops/+x/xo_export.+x <source> <subfolder> <pre.name>` (docs/media only, never overwrites the owner's edits without `--force`); the book file is the one authority (2026-11-05).

## Two ways to build it? Ask the design-choice test first (REQUIRED, since 2026-11-05)

Owner: "which is more modular / scalable, long-term wise and spiritually aligned with the best practices of the house? ALWAYS ASK THAT. DOC IT." Before choosing between shapes, answer in order: one authority per fact? modular (data / one small shared piece, no per-project code in shared files)? scalable (the 10th consumer)? long term (where the roadmap points)? the house shapes (text-include / op+IPC / `.pdl` / marker files / a harness that can fail / capped runtime files)? cost and risk of the better one? Recommend one with the deciding reason and add an entry to HQ-IQ-BOOK `02-architecture/DESIGN-CHOICE-TEST-AND-DECISION-LOG.md`. A quick stopgap is fine only when labelled with its removal condition.

Agent tools and board controls on one page: `02-architecture/AGENT-TOOLBOX-AND-CONTROLS.md` in the HQ-IQ-BOOK (2026-11-05): start there when you drive, test or commit.
Lore and IP (what TSOTS means, the Soul Pen franchise, the Centroid): chapter `22.lore-ip/00-INDEX.md` in the HQ-IQ-BOOK (2026-11-05): read it before designing any level, character or quest; the source folders are outside the repo and have a newline in a name (see its index).


## No ghost data: the ledger is the only authority for game state (REQUIRED, since 2026-11-07)

Owner: "never do things that create ghost data by circumventing the ledger." A fact about a game or world lives in ONE place: an append-only ledger row written through a verb the game already knows.
Everything else on disk is a **projection** (derived by a named verb, safe to delete, rewritten byte for byte), a **config** (an input, never written by the game) or a **preference** (a user's window choice that never changes an outcome).
A file that carries a fact the ledger lacks is **ghost data**, a bug.

- To change game state, append a row through a verb. Never write a state file to change behaviour, and never hand-edit a live state file (set a scenario up in a scratch house, or with a row that says who and why).
- Never keep behaviour-deciding state only in memory (a counter, a cache): derive it from the ledger with a byte cursor. A driver change (who plays a seat) is a row.
- Never read a projection back as input. Every game with state declares its state folder in `state.pdl` (`FILE | name | kind | writer | regenerate_with`, kind LEDGER, PROJECTION, CONFIG or PREFERENCE); an `audit` verb fails on any undeclared file.
- A game with hard state ships four tests that can fail: replay reproduces it and a hand-edited ledger is refused; files beside the ledger change nothing; the audit finds a stray file; deleted projections regenerate identical bytes. Worked example: harness case `deskopoly` (`&.widgits/_shared-lib/harness/cases/deskopoly.pdl`, cases `replay`, `ghost`, `seats`).
- Scratch-only `PUT` / `INIT` in a harness phase table stays allowed (say why in a `NOTE` row); it never runs in the live house.
- Many existing games (the petslike family keeps pet positions in mutable `state/*.txt`, mcl-hq's bank digest hangs on an in-memory counter) predate this rule: new work follows it now, the retrofit plan is in the standard. Do not treat the old pattern as precedent.
Standard, evidence and retrofit plan: HQ-IQ-BOOK `02-architecture/NO-GHOST-DATA-THE-LEDGER-IS-THE-AUTHORITY-2026-11-07.md`.

## Source of truth

Full house conventions live in the HQ-IQ-BOOK:
`x0.parent-level-dev-env-04.04/yz.muchiverse/#.#.calendar-dox/!.HQ-IQ-BOOK/`
- 03-pitfalls/OPERATIONAL-LANDMINES.md — operational rules (#10 is the
  commit rule).
- 02-architecture/CENTROID_GOLD_STD.md — renderer/manager standards.

## Verification

Never report "fixed/done" without a fresh build + fresh run + real
evidence (diff, screenshot, state file). A clean compile is not
evidence.

### Test the OUTCOME the owner expects, in the state the owner is in, before saying "works" (REQUIRED, since 2026-12-23)

Owner: "you need to check all cases like this before telling me it works. it is very wasteful." What happened: I was asked why the third-person key (`u`) did not show the full body. I sent `u` straight to the engine key file, saw `camera_mode` change 1 to 2, and told the owner "the keys work". They had pressed `u` on their own window and saw a wall close-up and no body: the mode changed, the PICTURE was wrong (the page's first-person eye level 3 also raised the third-person eye to 10 cells, with the look-down at 6 degrees, so the marine was below the frame). I had checked the MECHANISM (a state value) on a different path (engine file, not a real key press) and in a different state (a fresh window, not theirs) and never opened the picture.

Rules:
1. **Verify the outcome the user expects, not the mechanism.** For anything the user SEES, the proof is a photo I opened that shows what they asked for (here: the whole body in third person). A changed state value, a ledger row or a passing case is not that. Say what is on the photo.
2. **Reproduce the user's own state and path before answering.** Take a dump of their window first, use the same input path they used (a real key press with In on and focus, not the engine file), the same camera, cell and page, and check each variant they can reach (every camera mode, a narrow place and an open one, first and third person). If a variant is untested, say "untested" in the answer, never "works". Only after that may the answer say it works.

## Onboarding for the game and harness work: read the Teropoly handoff (REQUIRED, since 2026-11-08)

Most new work is Teropoly (internal name `deskopoly`) played inside the rpg-edit-hq editor, driven by harnesses. Before touching the game, the editor's Play button, the clock daemon or any harness that drives a real window, read HQ-IQ-BOOK `16.game/TEROPOLY-ONBOARDING-HARNESSES-DRIVING-AND-CPU-LESSONS-2026-11-08.md`: the harness list with counts (`live_dsk_seat`, `dsk_driver`, `lc_clock_burn`, ...), how to drive the real window like a person (gentle `relay_drive`, `@.apps/deskopoly/nav.pdl`, STEP scripts in `tests/`), how to measure CPU with children and wakeups (CPU-OPTIMIZATION-PITFALLS 23-27), and the open owner decisions. The user-visible name is **Teropoly**; identifiers keep `deskopoly`.

Testing and driving: read HQ-IQ-BOOK `06-testing/WHAT-TO-LOOK-FOR-ACCEPTANCE-COMPENDIUM-PER-PROJECT.md` first. A case that passes on ledgers and files while the screen is empty is a failed test (Teropoly, 2026-11-08: no 3D players, no side menus): assert what is ON SCREEN (`relay_drive` step `see`), open the PNG and look, never call a failing live run "flaky" without showing the cause, and write the producer's state (`running=1`?) next to any CPU number.

## Agent model note (2026-12-15, owner SAID)

Owner switched this OC session from the "iceman" model to Muse Ember and that was the real fix for the tsots 3D-tiles day (stale Oct binary, missing `mk_side_place.h`, asset paths — full entry in HQ-IQ-BOOK `03-pitfalls/HOUSE_CODE_PITFALLS.md`, "OC-agent day on debil (2026-12-15)"). Reminder for future sessions and for the owner choosing a model: use Muse Ember for live-window, engine and shared-C debugging; use weaker/free models only for bounded drafts behind a judge (cline-free-worker skill). If a session loops on restarts without new evidence, suspect the model/session before the code — and check binary-vs-source mtimes first.
