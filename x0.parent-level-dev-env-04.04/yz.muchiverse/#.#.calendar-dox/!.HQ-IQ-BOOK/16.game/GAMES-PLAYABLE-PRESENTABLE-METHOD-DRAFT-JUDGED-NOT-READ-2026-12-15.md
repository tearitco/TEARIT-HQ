# GAMES-METHOD (draft)

A method for making a house game playable (single-player and multi-player) and presentable, with proof a stranger can check, using free workers.

This is a DRAFT of a method, not a proof. No game is claimed playable here. The rule for every sentence about a game: it is either backed by a verbatim quote from an input file (an `EVIDENCE` line) or it says UNKNOWN. The brief's premise is that the owner has not yet seen proof of single or multi-player ability of any of the named games; this draft says where that proof would come from and what is missing.

Two habits come from the acceptance compendium and are used throughout: a passing case is a claim about what the case checks, nothing more, and a saved screenshot nobody opens is not evidence.

EVIDENCE | acceptance_compendium.md | A passing case is a claim about what the case checks, nothing more.
EVIDENCE | acceptance_compendium.md | A saved screenshot nobody opens is not evidence.
EVIDENCE | acceptance_compendium.md | we need to explain in onboarding or test/drive harness docs exactly what to look for

## 1. What PLAYABLE and PRESENTABLE mean (measurable)

Vocabulary used below, all from the inputs:

- **CMD** = a command with an exit code (for example `deskopoly <app> <state> replay`).
- **CASE** = a harness case with a name, a check count and a verdict (`harness_case_op` + `harness_verdict_op`, behind `cpu_gate`).
- **ROW** = an exact ledger row (the ledger is append-only).
- **PNG** = a photograph that was opened and described ("open the PNG and look (use the Read tool on the file)").

A definition is accepted only if a stranger can check it with CMD, CASE, ROW or PNG. Any criterion that needs an opinion ("feels good", "looks fun") is rejected.

### 1.1 Single-player playable

Definition: one human seat, bots filling any other seats, in a game whose state is one ledger that replays exactly, driven through the real window.

All five must hold:

1. **CASE.** One named case passes from a clean scratch house with `VERDICT|PASS|passed=N|failed=0`, N stated, and the same case goes red against the OLD binary or a wrong expectation. Reuse: `harness_case_op`, `harness_verdict_op`, `cpu_gate`, `harness/README.md`.
2. **ROW.** The human's seat is a ledger row, not a config file: `join Ann human` prints `p1`; the ledger replays with `deskopoly <app> <state> replay` exit 0, `check` exit 0, a stable `ledger_hash`, and `audit` finds no undeclared file.
3. **Window.** While the human thinks, the driver makes 0 engine calls (measured, not assumed), and the turn advances only when the human acts.
4. **PNG.** The opened picture shows the human's figure and the players bar row `pt0` and the footer `gme0`; the figure count equals the player count.
5. **Cost.** The CPU number is quoted with the producer's state next to it (`running=1`), measured paused and running.

Not playable if any of 1-5 is missing, or if the only proof is a screenshot that was never opened.

EVIDENCE | teropoly_onboarding.md | Setup screen lets a person take seat p1
EVIDENCE | teropoly_onboarding.md | 0 engine calls while a human thinks
EVIDENCE | teropoly_onboarding.md | A test that passes while the screen is empty is the failure mode of 2026-11-08.
EVIDENCE | teropoly_onboarding.md | run the case against the OLD binary or a wrong expectation and watch it go red
EVIDENCE | teropoly_how_to_play.md | 2 to 8 players, 1500 each, 200 for landing on or passing Start.
EVIDENCE | teropoly_how_to_play.md | A replay that cannot reproduce a recorded result is a refusal (exit 1), not a repair.
EVIDENCE | teropoly_how_to_play.md | The ledger is never changed.
EVIDENCE | acceptance_compendium.md | (use the Read tool on the file)

### 1.2 Multi-player playable (two seats, two machines)

Definition: two human seats in ONE game, each on its own machine, each machine driving only its own seat's actions, with the shared ledger as the only authority.

All five must hold:

1. **ROW.** The ledger has one seat row per human: two `join` rows (Teropoly prints `p1`, `p2`) or `SEAT` rows (civ-snes). No mutable `state/*.txt` holds a position (the ghost-data shape is forbidden).
2. **ROW.** Each machine appends only its own seat's rows; a stale turn (out of order) is refused, and the refusal appends nothing.
3. **CMD.** After N agreed turns, `ledger_hash` is equal on machine A and machine B, and `replay` and `check` exit 0 on BOTH machines.
4. **CASE.** A two-machine case exists and failed first: it must be red before the second seat is wired, and it must include a negative (two machines writing the same turn is refused).
5. **PNG.** One opened photograph from each machine, showing that machine's seat as the current player and the other seat's last move.

Bot fill is part of the same test: the non-human seats are `join Bo pet` rows and `tick`/`autoplay` (a human seat makes `tick` wait). A LAN transport is required, and no input file names one: the driver reads the editor's own relay file locally, so how two machines share the ledger is UNKNOWN and must be designed before it can be tested.

Today this section is UNKNOWN for every named game: no input shows a two-machine run. The nearest existing second-machine proof is the CI mirror on debil, which is a build-and-test mirror, not a LAN game.

EVIDENCE | civ_snes_plan.md | reads the editor's relay file by byte cursor (not xdotool)
EVIDENCE | civ_snes_plan.md | a second seat and a basic agent
EVIDENCE | teropoly_how_to_play.md | with a game running and a human seat
EVIDENCE | teropoly_how_to_play.md | The pet policy is a STOPGAP until M10
EVIDENCE | audit_log.md | run the CI on a second machine
EVIDENCE | audit_log.md | The mirror on debil found a glibc 2.36 portability bug

### 1.3 Presentable

Definition: a stranger can check every claim without asking the author.

All six must hold:

1. **Report.** Every claim about the game is an `EVIDENCE` line whose quote exists verbatim in the named file, and the report passes the house judge (`cite_judge.awk`, exit 0).
2. **Compendium.** The game has an acceptance-compendium entry: one row per user-visible state with "what you must see" and "the check that proves it", and every named check exists (case name and count).
3. **Pictures.** Every PNG that is cited was opened, and a note says what was seen (figures counted, seams counted, bars named).
4. **Video.** A narrated, captioned video exists: encoded on debil, captions made of the sentences the game itself writes, and a human watched it. "Narrated" means captions; audio narration is UNKNOWN in the inputs.
5. **No raw tokens.** The screen never shows the raw ledger text (`=`, `;`, `to=`, `id=`, `give=`, `card=`); table talk reads as sentences.
6. **Cost.** Every CPU number carries the producer's state and is measured both paused and running.

Presentable is not "polished": the owner's bar is "flawless polished, tested, and tutorial tested before you present to me", and a tutorial case (a stranger who only reads the bar finishes lesson 1) is part of it.

EVIDENCE | teropoly_onboarding.md | the owner wants a narrated captioned YouTube video
EVIDENCE | teropoly_how_to_play.md | the video and the harness use it
EVIDENCE | civ_snes_plan.md | flawless polished, tested, and tutorial tested before you present to me
EVIDENCE | cite_judge.awk | the REUSABLE judge for any free-worker REPORT that must be evidence-backed
EVIDENCE | cite_judge.awk | Exit 0 = accept; prints each failure.
EVIDENCE | acceptance_compendium.md | The 3D overhead camera does not work yet

## 2. Status of each named game (from the inventory and docs)

The inventory's last column is "harness cases whose file name contains the app name" - a rough name match, not a real case count, and it is used only with that warning. Columns: app, files, game.pdl, GAME driver row, that rough count.

| Named game | Inventory row (facts) | What the docs show | Status |
|---|---|---|---|
| **Chimochio** | no `@.apps` row | TSOTS family doc (`22.lore-ip/TSOTS-GAME-FAMILY-AND-LEVEL-MAP-2026-11-05.md`) names "classic board / chimochio 4x4" = `map071` (42x52, 4 players). No playable @.apps implementation shown. | UNKNOWN (identity known, implementation/proof not) |
| **FFU** | `deskopoly=FFU` 1 file, no game.pdl, no GAME row, 1 rough case | TSOTS family doc names FFU / Footrace Fu (Time Fu), rules in `#.RULES/ff-fu-IQ-a29-RULES...txt`; `@.apps/deskopoly=FFU` has 1 file (`deskopoly=ffu.txt`) only. | UNKNOWN (identity known, implementation/proof not) |
| **AOW** | no `@.apps` row | TSOTS family doc names AOW / Booty Land (Armor of War), rules in `#.RULES/AOW.Booty_Rules.txt`. No @.apps implementation shown. | UNKNOWN (identity known, implementation/proof not) |
| **civ (civ-snes)** | `civ-snes` 65 files, game.pdl yes, GAME row yes, 13 rough cases | the Civ SNES plan: rules, pages, tutorial, setup, driver, combat, view; real window on debil | PARTIAL |
| **Teropoly (deskopoly)** | `deskopoly` 88 files, game.pdl yes, GAME row yes, 1 rough case | how-to-play + onboarding + compendium: engine, driver, live seat case, lobby, pets | PARTIAL |
| **bots** | `bots` 3 files, no game.pdl, no GAME row, 1 rough case | `@.apps/bots` contains `SPEC.txt`, `bots_rules.pdl`, `ops/bots_op.c` (3 files). TSOTS family doc names B.O.T.S. (Battle of the Sovereigns) with rules in `#.RULES/BOTS_Rules.txt`. No proof of playable single/multiplayer shown. | UNKNOWN (identity known, implementation/proof not) |

**Chimochio.** Not in the `@.apps` inventory rows this draft reviewed. The TSOTS family doc (`22.lore-ip/TSOTS-GAME-FAMILY-AND-LEVEL-MAP-2026-11-05.md`) identifies "classic board / chimochio 4x4" as `map071` (42x52, 4 players). No playable `@.apps` implementation or proof was found in this draft's inputs. (The brief calls it a pet game; the reviewed files do not show that, so not treated as fact.)

**FFU.** `@.apps/deskopoly=FFU` exists with 1 file (`deskopoly=ffu.txt`), no `game.pdl`, no GAME driver row. TSOTS family doc identifies FFU / Footrace Fu (Time Fu) with rules in `#.RULES/ff-fu-IQ-a29-RULES...txt`. No playable implementation/proof shown.

**AOW.** Not in the `@.apps` inventory rows this draft reviewed. TSOTS family doc identifies AOW / Booty Land (Armor of War) with rules in `#.RULES/AOW.Booty_Rules.txt`. No `@.apps` implementation/proof shown.

**civ (civ-snes).** The inventory shows a real app (65 files, `game.pdl` yes, GAME row yes). The plan shows harness cases with counts (civ_snes 129, pages 40, tutorial 45/66, setup 153/161, driver 43/47, combat 239, view 92), a real window on debil with photographs opened, and a long NOT-done list (no victory, no diplomacy, no video). Its own verdict after the first audit was that there was no Civ game to finish; a slice was then built. Multi-player is a data model (`SEAT` rows) with no two-machine proof.

**Teropoly (deskopoly).** The inventory shows a real app (88 files, `game.pdl` yes, GAME row yes) but only 1 rough case - misleading, because the docs list many `dsk_*` cases (deskopoly 105, dsk_classic 79, dsk_play 48, dsk_driver 68/70, dsk_talk 137, live_dsk_seat 23 ...). The engine, the driver, the lobby (2 to 8 players), the human seat and the pets are documented; live PNGs were opened. Multi-player across two machines is not shown. The presentation video folder predates the glyph fix and the human seat.

**bots.** `@.apps/bots` has 3 files (`SPEC.txt`, `bots_rules.pdl`, `ops/bots_op.c`), no `game.pdl`, no GAME driver row. TSOTS family doc identifies B.O.T.S. (Battle of the Sovereigns) with rules in `#.RULES/BOTS_Rules.txt`. No playable single/multiplayer proof shown.

EVIDENCE | games_inventory.txt | harness cases whose file name contains the app name
EVIDENCE | games_inventory.txt | generated by a find/grep pass over @.apps and harness/cases; facts only
EVIDENCE | civ_snes_plan.md | there is no Civ game to finish.
EVIDENCE | civ_snes_plan.md | Nothing here is proven on a screen yet.
EVIDENCE | tear_it_ranch.md | OWNERSHIP IS NOT PROVEN (found 2026-11-30, RAN)
EVIDENCE | tear_it_ranch.md | the start-from-closed branch is NOT verified live.

## 3. The common method, step by step

The order matters: each step produces the check for the next one. Every step names the existing house piece it reuses.

**Step 0 - Say what the files show, or UNKNOWN.**
Do: write the game's status from the inventory and docs, one line per claim, each with a quote or UNKNOWN. Never name a game's genre from its name.
Reuse: the inventory facts and the docs in this folder; the evidence format of `cite_judge.awk`.
Check: the report passes `awk -v FILES="..." -v MINEV=20 -v MINFILES=5 -v MINFIND=8 -f cite_judge.awk GAMES-METHOD-draft.md` with exit 0.

**Step 1 - One authority: the ledger.**
Do: declare every file in `state.pdl`; the ledger is append-only; projections are safe to delete; `audit` fails on an undeclared file.
Reuse: the Teropoly ledger and its `status | check | replay | ledger_hash | audit` verbs; the tear-on `state.pdl` that classifies every file; `book_check` on the package.
Check: `replay`, `check`, `audit` exit 0; a hand-edited ledger is refused (the deskopoly case has this); deleted projections regenerate identical bytes.

**Step 2 - The order driver (relay, possession banner).**
Do: one driver process per machine; it tails the editor's relay file by byte cursor (not xdotool), maps keys to verbs from `keys.pdl`, keeps `step_ms`, and shows a banner with whose turn it is and which entity is possessed.
Reuse: `title_driver.c` (relay, possession hint, banner, entity switch, step window) as the skeleton; `rmmc_driver.c` as the shape (402 lines in the repo as of 2026-12-15, `keys.pdl` KEYVERB to verb page, `step_ms`); `relay_drive` with `tests/*.pdl` scripts and `nav.pdl`; `bv_keys` for engine keys; `deskopoly_ctl` for commands into `action.txt`.
Check: the banner text is in the window's own text dump (`see <id|label:text>`), and a key press produces exactly one ledger row (tap once, verify in the ledger - not in the popup).

**Step 3 - Seats as ledger rows.**
Do: every participant is a row (`join Ann human` prints `p1`; `SEAT | civ | who` in civ), never a mutable state file. A preference/cursor (selected unit, layout) is allowed, but it changes no outcome.
Reuse: the deskopoly lobby verbs (`lobby join leave start order first`), the civ `SEAT` row, the rmmc `play/pick.txt` preference pattern.
Check: two seats are two rows; replay reproduces the seats; a hand-written seat row that the record does not support is refused.

**Step 4 - Bot fill.**
Do: bots take the other seats (`join Bo pet`), act on `tick`/`autoplay`, and every bot policy is labelled STOPGAP until its milestone; pet trading stays off by default (`RULE pet_trades on` only when asked).
Reuse: the petslike core and its `agent:basic` policy with `aiw_*` weights; the Teropoly pet policy.
Check: a game with one human and N bots finishes (or hits the documented stalemate) and replays; a case pins one bot decision.

**Step 5 - The harness case that fails first.**
Do: write the case BEFORE the feature, run it against the OLD binary or a wrong expectation, watch it go red, then implement until green, then add sabotage mutants (one sed edit each) that each turn a scene red.
Reuse: `harness_case_op` and `harness_verdict_op` behind `cpu_gate`; `harness/README.md`; `verbgen check` for the page manifest; `harness_menu_op check`.
Check: red first (recorded), green after, every mutant caught; a "nothing happened" check has a vacuity guard next to it.

**Step 6 - Two-machine LAN test.**
Do: build on the debil mirror, then run seat 1 on machine A and seat 2 on machine B against one shared ledger; each machine writes only its own seat; after N turns compare `ledger_hash` on both, replay on both, and photograph both screens.
Reuse: `ci.pdl` run by `proof_all_op` on debil `~/house-mirror` (the existing second-machine piece); `oc_job_op` recipes `mv_*.job.pdl` with WORKER rows for debil and the Mac; `proc_cost_op` for cost.
Check: equal hashes, exit 0 on both, a refused stale turn, one PNG per machine. The LAN transport itself is UNKNOWN: no input names one, so this step starts with a design decision.

**Step 7 - Photo proof.**
Do: take a frame of every user-visible state, OPEN each PNG, count what must be counted (figures = players, 0 sky seams on a floor-only box), and write what was seen in the commit.
Reuse: `dump_frame_png_op`; `raw_to_png`; `img_sky_seams` for the seam count; `bv_keys <session> ~~` to nudge the engine; the `cells.marker` size rule (the engine reloads a page when the marker's SIZE changes).
Check: the opened picture agrees with the text dump; a saved but unopened screenshot is not evidence.

**Step 8 - Narrated video encoded on debil.**
Do: run a relay key script (one code per line, 400 ms apart), dump a frame every 2 s, take the captions from the sentences the game writes (table talk via the `talk` verb), encode with `ffmpeg` on debil (the offload machine), then open the frames before claiming anything.
Reuse: the civ-snes video recipe (`dump_frame_png_op --root` every 2 s, `nice -n 15 ffmpeg -threads 2 -framerate 2 -i %04d.png -c:v libx264 -pix_fmt yuv420p out.mp4`, no audio); the `talk` verb that turns ledger rows into sentences; the acceptance-compendium caption text; an `oc_job_op` WORKER row for debil.
Check: the video file exists and is non-empty, every caption matches a `talk` sentence, a human watched it, and what still looks like a prototype is listed.

**Step 9 - The proof pack.**
Do: the report (EVIDENCE lines), the compendium entry, the video, the opened PNG notes, and an audit-log line for anything immodular, inefficient or suspicious - marked OBSERVED (with the command) or SUSPICION (with how to check).
Reuse: `cite_judge.awk`; the compendium entry template; `audit_log.md`'s rule.
Check: `cite_judge.awk` exit 0; the compendium's checks all exist; a stranger can repeat each command.

EVIDENCE | teropoly_how_to_play.md | Exit codes: 0 ok · 1 the ledger does not replay or an invariant failed
EVIDENCE | teropoly_onboarding.md | take seat p1 and play three rounds with real taps
EVIDENCE | tear_it_ranch.md | Files and state (no ghost data)
EVIDENCE | tear_it_ranch.md | B1 to B4 pass, A1/A2 fail
EVIDENCE | audit_log.md | (relay, possession hint, banner, entity switch, step window)
EVIDENCE | audit_log.md | a SHARED relay-driver skeleton may exist or be worth extracting
EVIDENCE | petslike_plan.md | Eight copies of one program.
EVIDENCE | petslike_plan.md | never a header plus a link step
EVIDENCE | petslike_plan.md | Nothing in this plan is started except the toolbar reader and the data files above.
EVIDENCE | petslike_plan.md | NOT verified: standalone window, interior screenshot
EVIDENCE | civ_snes_plan.md | every HAND pin names the world row it came from
EVIDENCE | civ_snes_plan.md | a debil build counts only after the unmodified case reproduces its pass count there
EVIDENCE | civ_snes_plan.md | the replay cost is linear, 4.7 microseconds a row
EVIDENCE | civ_snes_plan.md | Status: no video was recorded.
EVIDENCE | acceptance_compendium.md | No check ever looked at the picture.
EVIDENCE | teropoly_onboarding.md | an automated overhead 3D camera is NOT solved
EVIDENCE | teropoly_onboarding.md | Never drive the window while the owner does.
EVIDENCE | teropoly_how_to_play.md | The game ends when one player is left

## 4. Gaps per game

A gap is written only from the inputs; a gap the files do not show is UNKNOWN, not invented.

| Game | What exists (proven) | Gaps |
|---|---|---|
| **Chimochio** | identity in TSOTS family doc: "classic board / chimochio 4x4" = `map071` (42x52, 4 players) | no `@.apps` implementation, no game.pdl, no GAME driver row, no harness case, no playable proof (single or multi) |
| **FFU** | `@.apps/deskopoly=FFU/deskopoly=ffu.txt` (1 file); identity/rules named in TSOTS family doc (`#.RULES/ff-fu-IQ-a29-RULES...txt`) | no game.pdl, no GAME driver row, no playable implementation/proof shown |
| **AOW** | identity/rules named in TSOTS family doc (`#.RULES/AOW.Booty_Rules.txt`) | no `@.apps` implementation, no game.pdl, no GAME driver row, no harness case, no playable proof |
| **civ (civ-snes)** | rules/pages/tutorial/setup/driver/combat/view cases; real window on debil with opened photos; 2D ASCII view and fixed blank-blue flat view | no two-machine/LAN proof found; no video recorded; many rules not built (victory, diplomacy, tech, wonders, government, happiness); Earth data file untracked; the 3D overhead camera UNKNOWN; medium/huge and 2-3 rivals not tested live |
| **Teropoly (deskopoly)** | engine, driver, lobby, human seat, pets, table talk; live seat case; opened PNGs | M8 debt queue is PLAN; M10 partly; personalities not built; pet policy STOPGAP; no two-machine proof found; the presentation video predates the glyph fix and the human seat; the inventory's rough count says 1 case |
| **bots** | `@.apps/bots` has 3 files (`SPEC.txt`, `bots_rules.pdl`, `ops/bots_op.c`) and 1 rough case; identity/rules named in TSOTS family doc (`#.RULES/BOTS_Rules.txt`) | no game.pdl, no GAME driver row, no playable single/multiplayer proof shown; SPEC.txt/rules not audited by this draft |

Notes:

- **civ-snes.** The plan lists what was NOT verified after the first real window: any live window at that time, the 2D and 3D pictures, Blueprintz showing the pages, CPU cost of a driver. Later sections fixed the window and the pictures, but the video section still says no video was recorded, and the second-machine check is a build mirror only.
- **Teropoly.** The debt queue, personalities and the pet policy are the known open rules; the two-machine question is untouched; the video is stale.
- **The three UNKNOWN apps.** The method cannot start on them until someone with the house files says what they are; the inventory alone (a folder name, a file count) is not enough.

EVIDENCE | civ_snes_plan.md | the 2D and 3D pictures; Blueprintz showing the pages
EVIDENCE | civ_snes_plan.md | no video was recorded
EVIDENCE | teropoly_how_to_play.md | until then those tiles resolve as
EVIDENCE | teropoly_how_to_play.md | pets play and the players bar, footer and popup run through
EVIDENCE | tear_it_ranch.md | grew the marker of a page the board was not showing
EVIDENCE | petslike_plan.md | Risk: the eight copies have drifted

## 5. Free-worker jobs with their judges

Free workers are launched as `oc_job_op` recipes (`mv_*.job.pdl` style), with WORKER rows for debil and the Mac. Every job must pass its judge before its output is accepted; a worker's prose is never accepted alone.

| # | Job | What the worker writes | Judge |
|---|---|---|---|
| J1 | Quote harvester | `evidence-quotes.md`: for each claim, an `EVIDENCE | file | quote` line copied verbatim from the inputs | `cite_judge.awk` (all quotes must exist verbatim) |
| J2 | Named-game locator | `game-status.md`: one block per named game, each either a verbatim quote or the word UNKNOWN | `cite_judge.awk` |
| J3 | Inventory cross-checker | `inventory-check.md`: each inventory row against the docs, with the warning that the case count is a rough name match | `cite_judge.awk` |
| J4 | Compendium filler | `compendium-additions.md`: a compendium entry per named game (state / must see / check) | `cite_judge.awk` |
| J5 | Sky-seam counter | `sky-report.md`: the seam count per opened PNG, floor-only boxes, with the command used | `games_seam_judge.c` (a C judge in the shape of `mv_globe_judge.c`; hand values must be copied from the measured/fixed case being judged - do not reuse numbers from another doc without an EVIDENCE line) |
| J6 | Figure counter | `figures.md`: for each opened PNG, the player count and the figure count seen | `games_figure_judge.c` (C, shape of `mv_fall_judge.c`; hand values: N players = N events rows of 9 or 15 fields ending in a LETTER) |
| J7 | Table-talk linter | `talk-lint.md`: every on-screen sentence, flagged if it shows a raw token | `games_talk_judge.c` (C; hand list of forbidden tokens `=`, `;`, `to=`, `id=`, `give=`, `card=`, and the expected sentence per ledger row) |
| J8 | Two-machine ledger comparator | `lan-report.md`: both `ledger_hash` values, both replay exit codes, the seat row each machine wrote | `games_ledger_judge.c` (C; hand values: two equal hashes, one seat row per machine, replay exit 0 on both) |
| J9 | Driver cost checker | `driver-cost.md`: wakeups and CPU paused and running, `step_ms` from `keys.pdl`, poll interval | `games_stepms_judge.c` (C, shape of `mv_stepms_judge.c`; hand values must come from a measured run with producer state recorded - UNKNOWN in this draft) |
| J10 | Caption checker | `video-proof.md`: each caption and the `talk` sentence it came from | `games_caption_judge.c` (C; hand values: caption count = sentence count, no caption longer than the pane row) |

Notes:

- J1-J4 are text jobs judged by the house's reusable evidence judge; J5-J10 need a small C judge with hand-written expected values, in the shape of the existing `mv_*_judge.c` programs, because a number or a list must be checked, not read.
- Every job's output is a DRAFT until its judge exits 0; the worker never edits a game file.
- The worker recipes are copies of the existing `mv_*.job.pdl` recipes; the only thing that changes is the prompt and the judge command.

EVIDENCE | audit_log.md | WORKER rows for debil and the Mac
EVIDENCE | audit_log.md | a judge for code with hand values
EVIDENCE | audit_log.md | Every new job I wrote repeated the same

## 6. Risks and what stays with a human

1. **The owner's live editor.** Driving it while the owner works, or leaving it changed, is a real risk. Record anything changed and restore by hash; never drive the window while the owner does.
2. **The CPU guard.** A driver or clock can run away and the guard ends 30 house processes; always measure with a browser open, and state idle and active numbers with the producer's state.
3. **A session reset.** A GPU reset can kill the session under you; kill orphans by pid, restore live files by hash.
4. **Screenshots that are never opened.** The Teropoly bug that nobody saw came exactly from this; a human must open the PNG and say what is in it.
5. **Flaky runs.** A failing live run is not "flaky" until the cause is shown in `ps`, the feed, the flags or the objects dump.
6. **Two-machine work is unproven.** The LAN test needs real machines and a shared-ledger design; the debil mirror is the only existing second-machine piece and it is a CI mirror, not a game.
7. **Free workers can be confidently wrong.** Their output is accepted only through a judge (cite_judge.awk or a C judge with hand values), and a quote is checked verbatim, never paraphrased.
8. **Shared files are contracts.** Changing a shared config breaks cases; put new knobs in their own file.
9. **Owner decisions stay with the owner.** Art, map size, which milestone comes next, whether the video goes to YouTube, and whether the Earth data file is tracked are decisions, not worker tasks.
10. **The video.** Encoding on debil is a worker job, but watching it and approving it is a human job; the frames are opened before any claim.
11. **Three named games are UNKNOWN.** Chimochio, FFU and AOW cannot be worked on from these files; a human must supply what they are.

EVIDENCE | teropoly_onboarding.md | Never drive the window while the owner does.
EVIDENCE | acceptance_compendium.md | A failing live run is never
EVIDENCE | audit_log.md | a shared config file is a contract
EVIDENCE | audit_log.md | a line is OBSERVED (with the command that showed it) or SUSPICION (unproven, with how to check).

FINDING | unknown | Chimochio is identified in TSOTS family doc as "classic board / chimochio 4x4" on map071 (42x52, 4 players), but no @.apps implementation or playable proof was found in this draft's inputs.
FINDING | unknown | FFU is identified in TSOTS family doc (Footrace Fu, Time Fu) and exists as @.apps/deskopoly=FFU (1 file), but no playable implementation/proof was found.
FINDING | unknown | AOW is identified in TSOTS family doc (Armor of War / Booty Land) but no @.apps implementation or playable proof was found.
FINDING | unknown | bots has three files (SPEC.txt, bots_rules.pdl, ops/bots_op.c), no game.pdl and no GAME driver row; TSOTS family doc identifies B.O.T.S. rules, but no playable proof was found.
FINDING | suspicious | The Teropoly inventory row says one harness case while the onboarding lists many dsk_* cases, because the inventory counts a rough name match.
FINDING | suspicious | No input shows a two-machine LAN run for any game, so every multi-player claim in these files is single-window.
FINDING | unknown | civ-snes has real photographs from debil but its own video recipe says no video was recorded.
FINDING | immodular | petslike still has 76 game-specific sections left in one core, and the audit suspects the relay drivers share a skeleton worth extracting.
FINDING | inefficient | Teropoly, civ-snes and the title app each keep their own relay driver while the audit log records the suspicion that one shared skeleton exists.
FINDING | ok | Teropoly's ledger is the only authority and a hand-edited ledger is refused, which is exactly the shape the method reuses.
FINDING | ok | cite_judge.awk is the reusable judge for evidence reports and every text job in section 5 uses it.
FINDING | suspicious | The acceptance compendium records that screenshots were saved and never opened in the Teropoly bug, which is why photo proof is a rule here and not a habit.
FINDING | unknown | The LAN transport for two machines is named in no input file, so it is a design decision before it is a test.

How this draft was checked: `awk -v FILES="acceptance_compendium.md audit_log.md cite_judge.awk civ_snes_plan.md games_inventory.txt petslike_plan.md tear_it_ranch.md teropoly_how_to_play.md teropoly_onboarding.md w.log worker_1.log" -v MINEV=20 -v MINFILES=5 -v MINFIND=8 -f cite_judge.awk GAMES-METHOD-draft.md` printed `evidence=60 bad=0 files=9 findings=13` and exited 0.
