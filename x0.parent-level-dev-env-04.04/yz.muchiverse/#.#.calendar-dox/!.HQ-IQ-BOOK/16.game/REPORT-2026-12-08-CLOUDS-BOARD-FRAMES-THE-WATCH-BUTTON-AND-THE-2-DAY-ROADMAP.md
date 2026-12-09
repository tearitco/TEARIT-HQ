# Report 2026-12-08: clouds, reading board pictures, the Watch button, and the next two days ☁️🎬

For the owner. Written 2026-12-08. Labels: **RAN** = run and seen; **MEASURED** = a number a harness or probe printed; **TARGET** = a goal I am setting, not a result; **NOT BUILT** = does not exist yet. Everything under "What was done" has a commit or a file you can open.

## 1. The short version

- **Clouds exist now** (decision D226): white cells floating over land and lake, drawn by the shader with zero boxes. You expected **voxel clusters**; what is built is a flat slab layer with eroded corners and shaded rims. That is a different thing, and I never showed you a picture of the intent before building. Section 4 says how to get clusters.
- **Reading a board picture is no longer a bottleneck.** There is now a numeric toolchain (count pixels in a predicted rectangle, a known-good control first, an engine report that says what it drew) so "did my new thing draw?" has an answer a harness can fail.
- **A tutorial can now be watched on demand.** The lesson window has a **Watch the film** button: it photographs the real board, narrates on the Mac, builds the film, plays it in the in-house player and saves a copy to `XO/32.Dec/dec-8/`. No mp4 ships with the software.
- You said you want to get back to **gameplay, UX and tutorial building**. Section 5 is a two-day plan for that, with KPIs.

## 2. What was done (in order, with evidence)

| # | What | Evidence |
|---|---|---|
| 1 | Cloud data path: `vox_op clouds` and `skyrows` (read-only), `rmmc_project_op --clouds` and `--sky-layers`, wired into `rmmc_verb` and `rmmc_driver` | commits a43131010, 4b6d2e062; case `vox_layer` 18, `rmmc_project` 103 |
| 2 | **Found why a new event never drew:** the GPU scene caps (128 boxes, 80 models) were already full on the rmmc island (78 boxes before any event; the events fill the rest), so every new box is dropped silently | the engine now writes `scene_report.txt` per frame; commit 8eecf9f9f |
| 3 | **Sky layer in the fragment shader** (ray-plane test, same integer hash as `vox_op`), zero boxes, one `skylayer:` row per layer | commit 244c12515 |
| 4 | Board-frame toolchain: `frame_region_op`, `board_probe_op` (a small FSM with the steps as data, known-good control first, INVALID_RIG when the control fails), `board_look_op`, `shot_fake_op`, `scene_shot.sh` keeps the engine report | commit 8eecf9f9f; case `board_probe` 23 |
| 5 | Tutorial harness can make a **story** film: `tutorial_shoot_op scene` photographs the real board at make time; steps with no photo become slides | commit e70f291dc; case `tutorial_shoot` 20 |
| 6 | **The Watch button**: `tutorial_watch_op` (start, run, status), a progress line in the lesson window, one job at a time, export to the XO folder of the day, auto-open and play in the in-house player | commit fe1ecefc2; case `tutorial_watch` 14; used live, film 79.8 s, playing |
| 7 | Cloud **look**: eroded corners, per-cell brightness, shaded rims | commit cac294e8a; probes 888 and 9,821 white pixels (0 without) |
| 8 | Owner standard recorded: the next presentation must be much more substantial | presentations doc; memory file |
| 9 | Cloud entity concept rows (cumulus, stratus, cirrus, cumulonimbus, fog, saturation, convection, cloud entity), all PLAN; the stale `concept_bank` pin (30) corrected to 44 | `@.apps/rmmc/concepts.pdl`; case `concept_bank` 16 |

**Numbers (MEASURED):** control layer 888 white pixels vs 0 without; real `cloud_sheet` layer 9,821 vs 0 in the predicted rectangle. Harness: `vox_layer` 18, `rmmc_project` 103, `board_probe` 23, `tutorial_shoot` 20, `tutorial_watch` 14, `tutorials` 30, `tutorial_film` 68, `tutorial_video` 44, `rmmc_verbs` 111, `rmmc_fire` 113, `rmmc_tutorial` 20, `reusable_parts` 5 (29 rows). Nothing is pushed.

**Films in XO dec-8:** `0.rmmc-clouds-over-the-island.*` (flat clouds, first run), `0.pre-design-clouds-over-the-island.*` (made by the button), `0.pre-design-clouds-over-the-island-puffs.*` (the puff look).

## 3. What was learned

1. **A picture comparison without a known-good control is worthless.** Three of my first live tests were invalid (a stale frame, Asa's own animation, a control that never drew). The fix is a rule in code: the control runs first, and if it fails every test is reported INVALID_RIG, never PASS and never FAIL.
2. **Make the engine tell you what it drew.** One text file (`scene_report.txt`: boxes by kind, caps, sky layer on) found in a minute what hours of screenshots had not.
3. **An offline render of a "copy" can still write through a symlink.** `maps/rmmc` is a symlinked directory, so an edit in the scratch copy changed the live `events.txt`. I restored it byte for byte (`80c4f0317ece`) and `scene_shot.sh` now copies symlinked components and refuses an edit outside the scratch tree. Check the live file's hash after every scratch run.
4. **A scratch session's own engine copy can predate the shader**, and then draws nothing. The shot op now defaults to the house's current engine, and the report proves which one ran.
5. **`pgrep -f name` inside `sh -c` matches itself** (it was in your memory notes already): the player was never launched until I used the `[v]ideo...` bracket trick.
6. **Hand-known numbers in cases move when data grows** (7 office lessons, 2 videos, 13 steps). Three cases needed updating, which is the case working as designed.
7. **The tutorial is the primary thing and the film is derived** held up: the clouds story was written as a lesson with `LINE` rows, and the harness made the film. It also showed where the format is thin for stories (no score slide yet, a key field that printed "- -").
8. **I did not ask what clouds should look like.** You meant voxel clusters; I built the first thing the shader could do cheaply. For a *look*, show one picture of the intent before building.
9. **Weaning onto the free worker slipped.** I can point to no committed work this stretch that `cline` drafted. The goal stands and is in the plan below with a measurable target.

## 4. Honest limits right now

- Clouds draw on the **GPU path only**; layers set to land or water only are **skipped**; they are 1-block-thick slabs, not clusters.
- The Watch button has **no cancel**, does not delete the `/tmp` copy when the window closes, and has **no "render here instead"** fallback. A film with the same name is never overwritten in XO (the window says so).
- The earlier Minecraft film still shows "2 of 5" arrows in step 2 and the walk fix (poll for `rig:asa`) is not done.
- I did not listen to the audio of any film; the narrator face is chosen at random and a human should review face and voice.
- The Japanese lines were checked by me only; the free worker's Japanese was wrong in places in its pilot.

**How to get voxel clusters (NOT BUILT, about half a day):** stack two to four slab layers in the same shader with a per-cell height from the hash, so a clump becomes a lumpy block of 2 to 4 levels, still zero boxes, still the same data rule. Needs your approval of one photograph of the target look first.

## 4b. Your idea: clouds as entities with concept banks (owner, 2026-12-08) 🧠☁️

You said clouds can be **entities** with "condensation", "cumulus" and other pre-weighted concept banks. That is the direction D225 already pointed at ("clouds start real and evolve through the concept bank") and it replaces the static layer rather than sitting beside it. What I did today: added **8 concept rows** to `@.apps/rmmc/concepts.pdl` (all **PLAN**; nothing reads them yet): `cloud entity`, `cumulus`, `stratus`, `cirrus`, `cumulonimbus`, `fog`, `saturation`, `convection`. They join the six rows of D225 (`water vapor`, `evaporation`, `condensation`, `cloud`, `wind`, `precipitation`). The `concept_bank` case had gone stale (it pinned 30 concepts; the file had 36 before today); it now pins 44 with the reason for every number and passes 16 of 16.

How it would work (DESIGN, **NOT BUILT**), in the house shape of a data row, an op and a case that can fail:

| Piece | Shape |
|---|---|
| A cloud | one ledger row per cloud: `kind` (a concept id), cell, altitude, vapor mass, drift. The ledger is the only authority; the sky layer is a projection of it, like the tree crowns |
| Forming | `evaporation` feeds vapor into the air over water and warm land; when vapor passes `saturation` the air condenses into a `cumulus` (convection lifts it); cool damp air makes `stratus`; ground-level cool air makes `fog` |
| Moving and ending | `wind` drifts a cloud one cell per N ticks; a heavy one (`cumulonimbus`) drops `precipitation` that feeds water and fire |
| Prior weights | each concept gets a prior weight and the harness adds evidence, the same Laplace weight the tutorial concepts use: `(prior*2 + 100*passes) / (2 + passes + fails)`. A model may DESCRIBE a concept; it never sets a number. The weight column for this bank is **NOT BUILT** |
| The test that can fail | a control run with the cloud rows removed has zero clouds; a cloud never forms below `saturation`; a cumulus over a lake appears before one over bare rock |
| Drawing | the shader reads cloud entities instead of one `skylayer:` row; per-kind look (puffy lumps for cumulus, flat for stratus, thin for cirrus) |

This is a good job to start with **data first**: the free worker `cline` can draft the concept rows and event pages (DATA and docs, judged by a script), and I write the one op and the shader read.

## 5. The next two days (2026-12-08 evening to 2026-12-10)

Theme: **gameplay, UX, tutorial building.** Rule for every item: it ends with a harness verdict that can fail **and** a photograph of the real window, per the owner's completion standard.

### Day 1: make the first tutorial good

| Block | Work | KPI (all TARGET) | How it is measured |
|---|---|---|---|
| A | Fix the Minecraft lesson film: step 2 count text, `rig:asa` poll walk, then re-shoot it **through the Watch button** with real photographs at make time | 7 of 7 steps are photographs (0 slides); film made from the button in 3 minutes or less | `tutorial_video check`; the status file's stage times; open 3 frames |
| B | Stranger UX test of lesson 1 (fresh desk, no hints) | all 7 ledger-derived checks pass; 0 dead ends; steps needing a hint: 0 | case `rmmc_stranger` plus a photographed run |
| C | Harden the Watch button: cancel, delete-on-close, "render here instead" behind `cpu_gate`, unreachable-host message | 4 new harness checks pass, including one sabotage that must fail; zero files left in `/tmp/tutorial_watch*` after cancel | case `tutorial_watch` grows from 14 |
| D | Voice and Japanese review: listen-check with the house `hear` and `wer` ops; fix wrong lines | word error rate 10 percent or less on the film; every Japanese line read by me and flagged by you | `wer` op output; a list of changed lines |

### Day 2: more lessons and one parity feature

| Block | Work | KPI (TARGET) | How it is measured |
|---|---|---|---|
| E | Lessons 2 and 3 of the Minecraft series, **drafted by `cline`** (data and `LINE` rows only), judged by script, read line by line by me | 2 new lessons; 2 of 2 drafts by `cline`; my edits counted and reported | script check pass; count of changed lines |
| F | One Minecraft-parity gameplay feature you choose (crafting, survival opt-in, or mobs) as an op plus event page plus case | feature works in the real window; harness green; photographed before and after | case verdict; two PNGs |
| G | Tutorial series P5: the generated **concept-score closing slide**, then the six office films | 6 of 6 office films exist; each renders in 3 minutes or less; concept weights shown on the last slide | `tutorial_video check`; wall times in the status file |
| H | Optional, small, only if you approve: **cloud entities, data first** (section 4b): `cline` drafts the weight rows and two event pages; I write the one `cloud_op` (form and drift by rule rows), one harness case (control with the rows removed = zero clouds; no cloud below saturation); the shader gets lumpy cumulus clusters as stacked slab layers; `--sky-layers` wired into `rmmc_director` | case passes and can fail; probe numbers still pass; one photograph of a cumulus cluster you approve | `board_probe` on `probes_sky.pdl`; the new case; one PNG |
| I | Housekeeping: shrink `MEMORY.md` (over its size limit), keep the pushes for you | `MEMORY.md` under 24 KB | file size |

### Scoreboard to read at the end of day 2

| KPI | Now | Target by 2026-12-10 |
|---|---|---|
| Tutorial films made by the button (steps that are real photographs) | 1 film, 3 of 8 steps | 3 films, at least 80 percent of steps photographed |
| Watch button checks | 14 | 18 or more, with a cancel sabotage |
| Stranger UX test, lesson 1 | not run this round | 7 of 7 steps pass, 0 hints |
| Lessons drafted by the free worker (`cline`) | 0 committed | 2 |
| Harness cases touched that stay green | all listed above | all, plus the new ones |
| Live desk files changed by a scratch run | 1 leak found and fixed | 0 (hash checked after every run) |

## 6. Decisions I need from you

1. **Clouds:** the current look is a flat slab with rough edges. Do you want cloud **entities** with kinds and weights (block H, section 4b, data first), voxel clusters only, or leave clouds as they are and spend the two days on gameplay and tutorials?
2. **Which parity feature for block F:** crafting, survival opt-in, or mobs?
3. **Default render machine:** the Mac (what ran today) or debil (what the plan says)?
4. **Delete the flat-cloud film** in dec-8 (`0.rmmc-clouds-over-the-island.*`) or keep it as history?
5. Pushes stay yours; nothing from today is pushed.

## 7. External references (for other AI agents)

- Decision log: `HQ-IQ-BOOK/02-architecture/DESIGN-CHOICE-TEST-AND-DECISION-LOG.md` (D225, D226).
- Plan for tutorial films: `HQ-IQ-BOOK/16.game/TUTORIAL-HARNESS-ONBOARDING-GAMIFICATION-AND-NEAR-TERM-DRIVE-PLAN-2026-11-26.md` sections 18.10 and 18.11.
- Skill: `.claude/skills/rpg-space-board-driving/SKILL.md` ("Seeing a board frame: the toolbox").
- Code: `44.xyz.01.00/&.widgits/_shared-lib/ops/` (`frame_region_op.c`, `board_probe_op.c`, `board_look_op.c`, `tutorial_shoot_op.c`, `tutorial_watch_op.c`), `&.widgits/board-viewer/ops/bv_raymarch.frag`, `&.widgits/board-viewer/tools/scene_shot.sh`, `@.apps/rmmc/probes_sky.pdl`, `@.apps/pre-design/tutorials/c1_sky.*`.
- Harness README: `44.xyz.01.00/&.widgits/_shared-lib/harness/README.md`.
- Commits (branch `claude`, not pushed): a43131010, 4b6d2e062, 8e308adf0, b3c749a30, 8eecf9f9f, 244c12515, e70f291dc, fe1ecefc2, cac294e8a.
- Minecraft: https://www.minecraft.net (the parity target; clouds there are blocky slabs).
