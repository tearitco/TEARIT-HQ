# 🦅 Bird's-eye findings: lore, cities and planets, Chimochio, attrition, and DSR as the backbone (2026-12-27)

Written by Claude (Sonnet 5.5) for the owner. Labels: **RAN** = I ran it this session. **READ** = I read the file or commit message. **THEIR CLAIM** = a commit message by another agent that I did not re-run. **DOC** = my reasoning. Nothing here is a "works" claim without one of these.

---

## 0. The answers in ten lines

1. **win32 is pulled** (RAN): 51 new commits, 0 conflicts, 176 files, none under `xyzfs/users`. Merged locally as `272786ba5`. **Not pushed**: the permission layer denied my push, so `origin/claude` and `origin/main` do not have it yet. The live binaries were not rebuilt.
2. **The Chimochio work is not on win32. It is on `origin/opencode`** (READ): 75 commits, 2,846 files, not yet in `claude`. A rehearsal merge in a scratch worktree has **2 conflicts** (`HOUSE_CODE_PITFALLS.md` and `open_pchq_board.sh`) and 0 files under `xyzfs/users`. I did **not** merge it. It needs your yes.
3. **Yes, I see the secrets document.** Two of them: `16.game/TSOTS-SECRETS-VISION-SUMMARY-2026-11-05.md` (my summary of your 2015-2019 notes) and `16.game/SECRETS-BACKLOG-V2-2026-12-16.md` (opencode's built-versus-extract table, only on `origin/opencode`). Chimochio was built by following them.
4. **Is DSR being done properly by win32?** The engineering is careful and well tested (THEIR CLAIM: harness 177/177, a sweep of 4,728 actions with 0 bad). **But DSR is not yet the backbone of anything.** Nothing connects it to Chimochio, the pets, or the AI layer. The bridge is a design from 2026-10-10 that says "nothing here is built". See section 5.
5. **The biggest finding:** you have **three economies being built in parallel with no link**: DSR (market, companies, bankruptcy, taxes), Chimochio's own `chim_market_op` (prices, shipments, gasoline), and the title-game/terumon trade ops. They should share one price authority. Today they do not.
6. **Second finding:** Chimochio already contains the best in-house AI we have (FSM, attention scores, memory, learn, auto-play ops). That makes it a better "second host" for the pink-ghost test than the snake I picked on Dec 25. I have not read those ops yet. This is a decision for you.
7. **Cities and planets are real and strong; the generator side is the weakest link.** Each city or planet was a hand-run chain. The reusable-generator rule exists but is applied unevenly.
8. **Attrition is proven in small pieces** (free workers accepted 8 modules, 9 jobs, 18 attempts), **not yet as a chain** (no learned weights from verdicts; tokens are `na`).
9. **Lore is large and safe on disk, thin in the game.** 20 pillars exist as books; the game uses Lucky, Gem, Asa/Ava, Chimochio and a little Centroid.
10. **What I'd do next:** push win32 (your OK), decide the opencode merge, then wire ONE shared price authority between DSR and Chimochio before any more screens.

---

## 1. Part one: pulling win32, and what each branch contributed

### 1.1 win32 (the Windows lane): what the 51 new commits did
All READ from commit messages, plus RAN for the merge itself.

| Area | What landed | Evidence level |
|---|---|---|
| DSR market desk | bankruptcy (debt past the credit line sells holdings; net worth below zero ends the game), short selling and covering with borrowing limits and margin, LBO, company cash and stock ownership, merger, greenmail, tax-free liquidation, Who Owns What, antitrust suit, company sales, Market Share, interest rate swaps, Database Search (8 tests), stock splits, prepaid income tax, estimated quarterly tax, a File menu with 8 save numbers, Chart and Fill | THEIR CLAIM: harness 177/177 |
| Test discipline | `dsr_sweep_op.c` reruns every action in every game state and records it in `tests/COVERAGE.pdl`: 4,728 cases, 0 bad. It found blank report screens and a dead Spin-Off button | THEIR CLAIM; the file header says `RUN 2026-12-27 05:10 actions=197`, READ |
| Honesty labels | many commits say "not clicked in the desk", "our own figures", "not checked in the reference game". Amounts are checked only where the harness covers the rule | READ. This is the right standard |
| Windows lane | extra DSR window folders named by id; a closed DSR window no longer leaves its helper running; three new skills (`dsr-desk-building`, `dsr-test-coverage`, `house-app-build-standard`) | READ |

**What win32 touched:** 143 files in `&.hq-apps` (DSR), 18 book docs, 4 in `@.apps`, 3 in `&.widgits`. It does **not** touch the engine, renderer or lore. It is a clean, narrow lane.

### 1.2 opencode (the Chimochio lane): what it contributed, and it is NOT merged
READ from the branch listing and commit log. 75 commits ahead of `claude`, dated around 2026-12-15 and 16.

| Part | Size | What it is |
|---|---|---|
| `@.apps/chimochio/` | 605 files | the app: 38 files under `ops/` (29 ops per its own backlog), `rules.pdl` and `modes.pdl` (all numbers marked TO-TEST), ledger-only state, an observed-armies note (NW 21, NE 19, SW 13, SE 23 units on map071) |
| `@.apps/piececraft-hq/` | 1,972 files | board pieces and generated pages (bulk, not hand-written) |
| `&.hq-apps/tearit-web/` | 169 files | the Soul Pen web viewer, 35 maps and 600 events |
| `22.lore-ip` | 82 files | lore updated from the v1.01 meta docs (timeline and more) |
| Chimochio ops (names only, I have not read them) | | `chim_fsm_op`, `chim_ai_op`, `chim_ai3_op`, `chim_attention_op`, `chim_learn_op`, `chim_memory_op`, `chim_auto_op`, `chim_bank_op`, `chim_capture2_op`, `chim_law_op`, `chim_life_op`, `chim_market_op`, `chim_pet_op`, `chim_soul_op`, `chim_skill_op`, `chim_clock_op`, `chim_ladder_op`, `chim_chat_op`, `chim_platform_op` |
| UI work | | an in-canvas popup (Move, Capture, Skill, Trade) tied to the existing entity menu, unit sprites in the popup header, Kokoro voices for entity chat, a tutorial lesson and a film (kilo drafts, judged) |

**Honest gaps (READ):**
- The opencode backlog says the 20-beat **story mode is NOT BUILT**.
- Chimochio tests live in `chimochio/tests/act/` (app-local). I found **no case under the house harness** (`harness/cases/chim*`), so the house harness bank cannot score or find them yet.
- Every number in `rules.pdl` is "TO-TEST": nobody has tuned them by playing.
- 12 ranked backlog items remain, from the merchant-alive gate (S) up to online and lobby (L, design only).

**Merge rehearsal (RAN):** conflicts only in two files, so the merge is mostly additive. The risk is size (2,846 files, 1,972 of them generated board pieces) not complexity.

---

## 2. Part two: what the last session did (Dec 25 to 26)

All commits are on `claude`. Pushed to `origin/claude` and `origin/main` up to `915fbcb72`; `272786ba5` (win32) is local only.

| Thread | Result |
|---|---|
| Ten-minute terumon loop | five modules from free workers (terumon, mushrooms, rivals, terumon_op, trade_op), then 20 more mushrooms, the film beats and `rival_pick_op`. Cases: `terumon_loop` 22/0, `rival_pick` 7/0 |
| Free-worker accounting | `oc_job_op` now writes a JOBROW ledger line per attempt (`oc_job_jobrow` 10/0). Measured: iceman 7 accepted of 9 attempts, subq-savant 0 of 5. 9 jobs, 18 attempts, 8 modules accepted |
| Traps recorded | one global lock (the "3 slots" claim was wrong), the runner deletes an output named like an input, judges set their own field separator, a judge that cannot fail is useless |
| Reviews | Grok's sanitizer review: two real holes fixed (a 1,023-character line was silently dropped; a huge mushroom value printed `hp=1`) |
| Product vision | the drop-in AI entity framing, the pack contract v0, roadmap S1 to S8b, a skill, and a memory entry |
| NIGHT 84 | script plus a Mac-voiced mp3 in XO `dec-25` |
| Second host decision | the snake `turn` verb (now open again, see 4.3) |
| Earlier in the stretch | cars climb terrain, round wheels, NIGHT 83, GPU governor, the scorecard doc (still uncommitted: the classifier blocked it) |

---

## 3. Part three: the birds-eye map

### 3.1 Lore and IP (Soul Pen, the Centroid, clones)
- **20 pillars** of the franchise exist as source books, 8k to 103k words each. Most were read only at the opening (READ: the lore summary says so per pillar). The deep reads are Sol Pen, the T&T tabletop summaries and the first 100 lines of the Centroid screenplay.
- **The Centroid**: a school of the multiverse on an asteroid cluster orbiting a "shooting star"; Golden Ratio as the governing principle; Spiral Alley (orientation), Diagonal Alley (a shop quarter, **flagged for a rename** for legal reasons), the Soul Bank, a library, Soul Crafting with the Soul Pen, Tear It cards. For the game this is a skeleton for a university hub: orientation street, shop quarter, soul bank, library, classes with a creation skill tree.
- **Clones** are first-class lore (Gem is a clone, Lucky and Sol are time clones, Carcazods and clowns). In the secrets notes a clone factory is a territory building, loyalty is a capture stat, and a disloyal clone turns into a clown below about 30%. **This lines up exactly with the product vision: a clone is an AI agent entity.**
- **Where it stands in the game (DOC):** the lore is deep and unpublished IP, but the playable surface uses only a few threads: Lucky, Gem, Asa and Ava (the Bible bridge), Chimochio (the classic board), and Centroid University as an unbuilt hub. The gap is not lore volume. It is **lore to ops**: nothing yet turns "loyalty below 30% makes a clown" into a verb an entity pack can use. Chimochio's `chim_soul_op`, `chim_capture2_op` and `chim_life_op` may already do part of it. I have not read them.

### 3.2 The secrets document and Chimochio
- The notes describe an **MMO board game played in turns** (22-piece armies, timed games, chess-like rating, 4-player free-for-all) with a body per piece (hunger, stress, energy, illness), skills and jobs, an economy (commodities, luxuries, a market manager that floats every price per game hour), courts and crime (held by the piece, execution clears it), the lyfebook computer, and a 20-beat story.
- **Built (READ in the backlog):** two seats and four quadrants, two actions per turn with defend, the capture and trade verbs, an FSM, clocks, market, law, life, soul and skill ops, an in-canvas popup.
- **Not built (READ):** story mode, online and lobby, item slots 0 to 8 with per-unit wallets, day and night, most of the banker and lawyer completions.
- **Honest limit:** a verb existing is not a game being fun. All numbers are untuned. No one has played a full match under a stopwatch (RAN: none this session).

### 3.3 Cities, planets, the graphics engine
What exists (READ from skills and docs; I did not re-photograph this session):
- **City at human scale**: a real city cut (San Francisco Union Square, 2026-12-24) from lidar heights, with a painter, facade tiles and a walkable desk; `city_gen_op` and a skill for the next city.
- **Planets**: the earth-moth frontier (1,909 geometry rows: mall, hotel, cars, planes), the Moon copy at 1/512 scale, `planet_charlie` and `planet_delta`, plus `civ-planet`, `cdda-planet`, `df-planet`.
- **Relief and bodies**: Perlin relief (`terrain_relief`), the huum island and furnished interior, MakeHuman, voxel and triangle anatomy, baked monsters.
- **Engine**: the GPU raymarch daemon (about 17 fps live), fast board shots (`board_shot_op`, 150 to 300 ms).
- **Weak spots (DOC):** (a) the Moon copy is baked flat, not tilted to the ball; (b) the GPU draws the nearest 2,048 shapes while pages hold about 3,700; (c) each new city or planet cost many hand steps, so the "generators" are partly one-offs; (d) an engine fix reaches a window only through a new session.
- **Direction that matches your goal ("better graphical engine generators"):** one generator contract (data in, a page and a shots list out, a harness case that photographs it), with free workers writing the data and the judge being the photo plus `frame_ascii_op`. This is the same pipeline that worked for the terumon modules.

### 3.4 Attrition: offloading AI to local
The model (NIGHT 30): rules, then a local Gemma, then a free API, then paid; the harness is the loss; promotion is human-reviewed.

| Tier | State today |
|---|---|
| Rules and FSM | strong: Chimochio ops, the title-game ops, `rival_pick_op` (30 hand values), tutorial harnesses |
| Local model | the Mac Ollama exists; the entity chat uses a router plus concept bank; no measured case where local replaces a paid call |
| Free API workers | working: 8 modules accepted, JOBROW ledger live. The model order is data (iceman first) |
| Paid | this session only |

**What is missing for real attrition (DOC):** (1) **no learning from verdicts** (S3: the Laplace weights exist for tutorials but not for entity packs); (2) **tokens are `na`**, so no cost per accepted module (S7); (3) a free worker's output is judged by hand values, so a robustness hole needs a human read (found five this stretch).

---

## 4. Part four: DSR as the backbone

### 4.1 What you said
DSR is the backbone of everything; it feeds Chimochio, attrition and hai AI in and out.

### 4.2 What the files show (READ unless marked)
- DSR today is a **market desk**: `dsr_core.h` (838 lines, ledger replay), `dsr_manager.c` (611), `dsr_op.c` (268), `dsr_sweep_op.c` (188). State is a ledger, which is the house rule. It copies the reference game (the Windows machine runs the original) and **labels every figure it invented**.
- The **bridge design** (`08-roadmap/design-docs/DSR-WSR-PETS-BRIDGE-DESIGN.md`, 2026-10-10) says DSR city is where companies, population and pets live together, bridged by the 64-hex `entity_uid` that every living thing already has, with one authority per fact. Its status line reads **DESIGN. Nothing here is built.**
- **Link search (RAN):** a search of `origin/opencode`'s chimochio folder for "dsr" returned **nothing**. Chimochio has its own `chim_market_op` (stock prices, shipments 1 to 3 turns, gasoline per turn, derived from your notes).
- The DSR window has its own state folder, not a book on the pc-hq board; the bridge doc noted the same.

### 4.3 What this means
| Question | Answer |
|---|---|
| Is win32 doing DSR properly? | **Yes for what it covers.** Ledger-only, reference-labelled, swept for dead buttons. The weak point is that "photographed, not clicked" appears in many commits |
| Is DSR the backbone now? | **No.** It is a well-built island. The three economies do not share a price |
| What would make it the backbone? | one small contract: DSR publishes a price and company table as a **projection** (a file derived from its ledger); Chimochio's market and the title-game trade read it; an entity pack receives an observation row with the price and returns a verb. The entity UID is the key |
| What does attrition get from it? | a **gym with real consequences**: bankruptcy, taxes, margin calls are exactly the verdict signals an agent can be graded on. A pack that survives 100 simulated quarters is a measurable result |
| Risk | DSR copies a commercial reference game. The notes already label the figures as ours, but a public product built on its buttons and names needs the owner's separate legal read. You said outside concerns come later, so I only note it |

---

## 5. Part five: how it all fits the product (AI entities you drop in)

The product vision (Dec 25) says an entity is an agent with two modes: **play** (a PvP army, Chimochio) and **work** (a bounded task with a judge). Putting the layers together:

```
lore (clones, souls, Centroid)  ->  what an entity IS
Chimochio ops (FSM, attention, learn)  ->  how an entity PLAYS
DSR (companies, tax, bankruptcy)  ->  what an entity can EARN and LOSE
free workers + JOBROW + harness  ->  how an entity WORKS and is GRADED
attrition  ->  how each of those moves from a paid model to local rules
```

The **missing joint** is a single pack contract (S1) that every layer reads. Chimochio's ops already take a ledger plus a rules file and return one action. That is the right shape; it just has not been named a pack.

### 5.1 The second-host decision, reopened
On Dec 25 I chose the snake `turn` verb because Chimochio was not in my tree. Now that I can see Chimochio has an FSM, attention scores and an auto-play op **and an enemy-like opponent**, the pink-ghost test fits there better (a true opponent AI, in a game you own). The cost is that it lives on a branch with a 2,845-file merge. Options:
- A. Merge opencode, read `chim_fsm_op` and `chim_ai3_op`, use Chimochio as host two. Larger first step, better proof.
- B. Stay with the snake and prove the contract first. Smaller, weaker proof (the snake is the player, not an enemy).

---

## 6. What is left to do, ranked

| # | Item | Size | Needs from you |
|---|---|---|---|
| 1 | Push `272786ba5` (win32) to `origin/claude` and `origin/main` | trivial | your OK (the push was denied once) |
| 2 | Decide the opencode merge (75 commits, 2 conflicts, no `xyzfs`) | M | yes or no; I rehearse first either way |
| 3 | Read the Chimochio AI ops and write down which already match the entity pack contract | S | none |
| 4 | One shared price projection from DSR, read by `chim_market_op` and the title-game trade | M | pick the authority (DSR or Chimochio) |
| 5 | Put Chimochio tests under the house harness (so the bank can find and score them) | S | none |
| 6 | Entity pack contract S1: wrap `rival_pick_op`, keep 30 hand values | S | none |
| 7 | Learning from verdicts S3, and token counts (stop `na`) | M | decision: a tokens source |
| 8 | A single generator contract for cities and planets, free workers writing data, photo as the judge | M to L | none |
| 9 | Story mode (20 beats) and the Centroid hub | L | a design pass with you |
| 10 | Rebuild the live binaries after merges (gated), then photograph the new DSR in a new window | S | a quiet window |

**Security gates (not in the ranking):** the identity scrub of the old public repo and wallet-hash rotation stay as they were.

---

## 7. Questions only you can answer
1. May I push the win32 merge (local `272786ba5`)?
2. Merge `origin/opencode` into `claude` (I rehearse, resolve the 2 conflicts, report)?
3. Host two for the pink-ghost test: the snake, or Chimochio's opponent AI after the merge?
4. Which wins when prices disagree: DSR's price table, or Chimochio's `chim_market_op`?
5. The leftover untracked `*.monads/` folder in the live tree: delete?

---

## 8. External references (for other AI agents)
- This repo, branch `claude`; sibling lanes `origin/opencode-win32` (DSR) and `origin/opencode` (Chimochio).
- `16.game/TSOTS-SECRETS-VISION-SUMMARY-2026-11-05.md`; `16.game/SECRETS-BACKLOG-V2-2026-12-16.md` (on `origin/opencode`); `16.game/CHIMOCHIO-PLAYABILITY-DESIGN-DRAFT-2026-12-15.md` (opencode).
- `08-roadmap/design-docs/DSR-WSR-PETS-BRIDGE-DESIGN.md`; skills `dsr-desk-building`, `wsr-reference-game`, `windows-house-driving`.
- `17.ai/AI-ENTITIES-DROP-IN-PRODUCT-VISION-AND-ROADMAP-2026-12-25.md`; `17.ai/FREE-WORKERS-HARNECIENT-HACK-ATTRITION-AND-HAI-CLI-FOR-THE-ML-TEAM-2026-12-25.md`; `22.lore-ip/SOUL-PEN-LORE-SUMMARY-2026-11-05.md`.
- Skills `city-slice-human-scale`, `board-fast-driving`, `cline-free-worker`.
