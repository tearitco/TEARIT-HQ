# DOOM4: a PvP arena shooter in a SANDBOX copy of Doom (owner order 2026-12-15)

> **CORRECTION 2026-12-21:** in Doom and piececraft the key `]` (possess_next) is NOT bound; only Enter (13) possesses and `9` releases (the book `keybinds.pdl` decides which keys exist; `]` exists in rmmc). Game and camera keys go through `bv_keys`. See HQ `13.agent-coms/GROK/HOW-TO-DRIVE-A-BOARD-WINDOW-SELF-CONTAINED-FOR-GROK-2026-12-21.md`.

Owner, in his words: "pvp shooting, click to control an entity, 4 panes or a 1 pane switch, pvp look, guns, rank ups, matchmaking, die and spawn, CTF, win and lose, every man for himself or teams, the options at a startup menu screen before the game like Mothra before Doom. DO NOT WORK ON DOOM: copy Doom and call it QUAKE, DOOM4, FORTNITE or something. As cool and fun as Fortnite. Grok should not personally spend its tokens: swarm the free workers. DOOM4 is the sandbox because Grok can make mistakes, so use the minimum tokens and use swarms to check it. Test Grok first: can it start, possess, do everything basic, BEFORE it is told to swarm."

This replaces nothing: the earlier Doom handoff (HANDOFF-2026-12-15-CLAUDE-TO-GROK-DOOM-MODERN-FPS-SWARM.md) stays valid for the real Doom; **you do not touch `@.apps/doom` in this job**.

## 0. Rules that cost real hours (read before anything)
1. **Your own worktree and branch `grok`, explicit pathspecs, never the live checkout** (a branch switch can delete live user data). The owner's live editor and files are his: record, change nothing without asking.
2. **Do not spend your tokens on code.** You write TASK files and JUDGES (a C program with hand values, or an awk script), launch them through `oc_job_op.+x` on debil (`debil@10.0.0.16`, opencode v2.0.22: worker line = the WORKER row of `@.apps/0_the_title_screen/jobs/mv_lod.job.pdl`, flag `--auto`, NO `--dir`) or the Mac (WORKER row of `b_police.job.pdl`), and you READ the result. Model order that worked: `opencode/subq-savant-1.4-free` first. Up to 3 jobs run at once. Working examples with passing judges: `jobs/mv_fall.job.pdl`, `mv_stepms.job.pdl`, `mv_ux.job.pdl`, `mv_globe.job.pdl`.
3. **A judge must be able to fail**: run it first against an empty or original file and show the FAIL. Hand values are worked BEFORE the run. A worker may never edit the judge or loosen a tolerance.
4. **Never run heavy builds, renders or encodes on this desktop** (it overheated and ended the owner's session on 2026-12-15). Cases that compile three programs are heavy in bursts: run them niced, one at a time, or on debil. Never `pkill -f`. Wait with a real sleep or a background task.
5. **Every rule is an op** (decision D92), called by event pages, numbers in RULE rows, a harness case beside each; the ledger is the only game state (no ghost data). Read the skill `game-mechanics-are-events`.
6. **Human ease of use is a framework now**: `02-architecture/UX-FRAMEWORK-HUMAN-EASE-OF-USE-FROM-HOUSE-PRECEDENT-2026-12-15.md`. Esc never reaches a game; only GAMEKEY rows are forwarded; possession first (banner says Press ]); the driver tails the EDITOR relay `rpg-edit-hq/state/interact_relay.txt` (named by the book's GAME driver row); a silent key is a bug; short messages (about 20 characters a line). Use the working pattern in `@.apps/0_the_title_screen/ops/title_driver.c` (driver, banner, hint, entity switch) and its cases `title_driver` (23), `title_menu` (11).
7. **Family game**: cartoon arena, no gore spray, no real-money value (tears are the currency, never cash), no real brands.
8. **Report percent at 25 / 50 / 75 / 100 and a status line every 60 to 90 seconds while a job runs.**

## 1. THE SANDBOX (do first)
Create `@.apps/doom4/` as a copy of `@.apps/doom/` (20 MB) in YOUR worktree. A scratch app copy once hit the LIVE app by an absolute path in an event page (memory: scratch app copy hits live). Acceptance, each with a harness case or a script judge that can fail:
- no file in `doom4` names `@.apps/doom/` or the live house by absolute path (grep judge, print the count, must be 0);
- every state folder, ledger and relay of doom4 is its own (`state.pdl` rows declared, audit verb passes);
- the title says DOOM4, the old Doom is byte-identical (`git diff --stat` on `@.apps/doom` is empty).

## 2. COMPETENCE GATE (before the PvP swarm; report each line in the room with evidence)
G1. Read the UX framework; name three traps with their file evidence.
G2. Worktree made; `git status` of the live checkout unchanged by you (paste the count).
G3. Sandbox made and its three acceptance checks pass (paste the outputs).
G4. **Start, possess, move, fire, as a person**: in a SCRATCH copy (never the owner's window), drive the doom4 driver with relay lines `<key> <ms>` in `--once` mode: show the ledger rows for possess, 3 moves, a shot, a damage event, a death, a respawn. A key sent with no possession must say Press ] (banner/hint text), and must write nothing.
G5. One free-worker job launched by you through `oc_job_op` on debil, ACCEPTED by a judge that you first showed failing; paste the ACCEPTED line and the first FAIL.
G6. Your token use for G1 to G5, honestly, and anything you could not do. If G4 or G5 fail, STOP and say so: do not start the swarm.

## 3. THE PVP DESIGN (swarm it only after the gate; each line = one job with a judge)
**Startup menu screen (like Mothra before Doom)**: a menu page of cells you walk onto and press Enter (the pattern of `menu_base`, but designed): MODE (Every man for himself, Teams, Capture the flag), TEAMS (2 or 4), PLAYERS (1 to 4 humans, the rest bots), VIEW (1 pane or 4 panes), MAP, START. The choices are LEDGER rows (a MATCH row), never a file. M toggles back (Esc never arrives).
**Match flow (ops)**: spawn points per team, die and respawn with a delay and brief invulnerability, score rows (kills, deaths, flag captures), win and lose conditions (score limit, time limit, flag cap limit), end-of-match screen, rematch. Friendly fire per mode (rows).
**Guns**: a table of weapon rows (damage, rate, spread, ammo, range, reload) with 6 to 8 distinct guns incl. one melee; a pickup and switch verb (number keys = the hotbar precedent in rmmc `hotbar.pdl`); locational damage using layered bodies (skin, bone, organ) from `@.apps/0_the_title_screen/ships_and_pilots_library.pdl`, family friendly (colour change, parts fall away, no spray).
**Click to control an entity**: a click on an entity possesses it (the owner's wording); `n` cycles entities (the title driver does it); the editor's banner says what to press.
**4 panes or 1 pane**: a VIEW switch row; four seats each with their own possessed token and keys (the 4-seat precedent is the Teropoly seats and the rmmc seat rows); judge by ledger and by a photograph of each pane.
**Rank ups and matchmaking**: XP and rank as DERIVED values from match rows (never stored: the tutorial weights precedent), a rank ladder with names, matchmaking = pick opponents by rank from the ledger, bots fill empty seats (the bot brain is a RULE table, not a model).
**Look**: arena maps from the generators already in the house (worldgen, terrain, biome ops), team colours, a hit marker and a kill feed in the game bar.
**Proof**: a narrated MP4 (English voice, Japanese subtitles, encoded ON DEBIL) of a real match from real keys, with ledger numbers on screen.

## 4. What exists to reuse (verify, do not rebuild): the doom harness cases (25 PASS, 3 FAIL on 2026-12-15 per your own report: dead, hangar_imp2, hangar_start: fix those in doom4 first), rmmc seats and verbs, `title_driver` (entity switch, banner, possession hint), `kepler_op`/`gravity_op` (not needed here), `mv_*` job recipes, the colab room (the owner approves each message).

## 5. Ask the owner (through the room) before you decide: map size and pane layout, the exact rank ladder, whether bots may be called "players", and what "like Fortnite" means to him beyond the list above (building? a shrinking zone? a battle bus?). Do not guess these.

# PART 2 (owner order, later 2026-12-15): setup screen, real peer to peer, AI accounts, stakes
Owner: "doom title setup screen, real p2p in house network match making, a p2p ring network, run by AI running accounts and wallets, their own meta AI harnesses and concept banks, so we can play doom4 against intelligent AI with real accounts, cones, stakes. Keep pushing, swarming, proving, fixing."

## Hard rules for this part (do not negotiate)
1. **Stakes are IN-GAME currency only: tears and cones.** No cash value, ever, no real-money wording, no way to cash out (house rule: "tears are the game currency"; family game). A stake is escrowed by a ledger row and paid by a ledger row.
2. **No key, passphrase, token or wallet secret in any file, doc, log, message or commit.** Use the existing wallet code and store secrets only where it stores them; never print them. Never open a user's folder under `xyzfs/users`.
3. **An AI account is a real account in the house chain, not a flag**: a wallet identity whose rows are signed like a human's (see PAL-CHAIN-STANDARD and the web wallet design), so a match can check "who owns this seat" from the chain, never from a typed name.
4. **The AI that plays is a harness-driven agent, not an outside model**: its brain is RULE tables plus a concept bank, improved by harness verdicts (the harness verdict is the loss); a language model may only DESCRIBE in one fixed line and never sets a number; no call to Groq/OpenRouter/any paid or quota API in a test; a case must not touch the network beyond the two machines of the test.
5. **Nothing runs on this desktop that is heavy.** The real network test uses TWO REAL MACHINES: this desktop and debil (`debil@10.0.0.16`), later the Mac and jb. Same LAN, real sockets.

## What exists (reuse, verify, do not rebuild)
- Peer to peer: `palnet_peer.c` (copies in `041.pal-chain/ops`, `@.apps/TSC_ELO/ops`, `@.apps/myne-qrypto/qtc/ops`, `&.hq-apps/plus-phone/apps/true-swords-clash/ops` and more: FIVE COPIES OF ONE FILE is a modularity finding, see the audit log; reuse ONE and say which) and the harness `palnet_peer_net.pal`. Memory says it was hard-wired to 127.0.0.1 (same machine only): CHECK THIS FIRST, it decides job N1.
- Chain and accounts: `02-architecture/PAL-CHAIN-STANDARD-2026-12-13.md`, `&.hq-apps/tear-offline/ops/tear_chain_op.c` (the pet chain rules, signed rows), `16.game/TEAR-IT-WEB-WALLETS-HANDOFF-2026-11-30.md` and `TEAR-IT-WEB-WALLETS-KEYS-AND-ONE-SHARED-CHAIN-DESIGN-2026-11-30.md` (an owner is a KEY, signed rows, steward bot), `PHONE-TOKEN-EXCHANGE-BETWEEN-TWO-CHAINS-DESIGN-2026-12-11.md`.
- AI brains: `17.ai/META-STRATEGY-ATTRITION-HARNESS-TOOL-USE-AND-CHEAP-BUILDING-2026-11-22.md`, `17.ai/HARNESS-AS-GAME-BRAIN.md`, `17.ai/AI-ROADMAP-MICRO-AI-AND-IN-HOUSE-MODELS-2026-11-05.md`, the concept bank and tomom notes in `17.ai`, the hai pets and bots (`@.apps/*/bots`, harness `bots`, `brain`). The audit (2026-11-08) said the AI layer was designs with few callers: expect to wire, not to find a finished brain.

## SWARM JOBS (each with a judge that fails first; order matters)
- **N1 feasibility spike (parallel with doom4 jobs 1 to 3)**: two `palnet_peer` processes on TWO machines exchange one signed row over the LAN and each appends it to its own ledger; judge = the two ledgers hold the same row hash. If peer is 127.0.0.1-only, the job's output is the minimal change (a bind and connect address argument) and a case. Evidence: both ledger tails.
- **N2 ring**: N peers in a ring (each knows its next), a match announcement travels once around and every peer ends with one MATCH row; a dead peer is skipped; no duplicates (judge counts rows). Start with 3 peers: desktop, debil, and a second process on debil.
- **N3 accounts**: create an AI account through the chain's own verb, sign a MATCH_JOIN row, a verifier refuses a row with a wrong signature and a replayed row (two negative controls).
- **N4 stake escrow**: STAKE rows (tears or cones only) locked at join, MATCH_RESULT row releases them to the winner by the match rules; hand values for 2 players and for 4 teams; a player who leaves forfeits; a total can never be created or destroyed (judge sums the ledger before and after).
- **N5 AI opponent brain**: a RULE table plus a concept bank file; the bot chooses move, aim, fire, cover from the table; its improvement step is a harness score over many scratch matches (results rows), promoted only by a human-reviewed row, never automatically; judge = it beats a random bot over N seeded matches (a number you compute with the seed, shown failing for the random brain first).
- **N6 matchmaking**: pairing by derived rank from MATCH_RESULT rows (never a stored rank); judge = the same ledger always gives the same pairing; an AI and a human with equal rank can meet.
- **N7 setup screen (doom title)**: the menu page (pattern `menu_base` plus the title driver M toggle): mode, teams, players, view 1 or 4 panes, ONLINE or LOCAL, AI count and skill, stake (tears or cones, from a list, capped), map, START. Choices are ledger rows. Photograph it from the debil mirror (nested display) and open the picture.
- **Proof**: a narrated MP4 of a real match between a human seat on this desktop and an AI account on debil over the LAN, with the two ledger tails and the stake rows on screen. Do NOT claim it until both ledgers match and the picture is opened.

Report per job: ACCEPTED line, the judge FAIL shown first, a provenance table (cmp against the worker output), a 10-line diff summary. Keep the room short: files hold the detail.
