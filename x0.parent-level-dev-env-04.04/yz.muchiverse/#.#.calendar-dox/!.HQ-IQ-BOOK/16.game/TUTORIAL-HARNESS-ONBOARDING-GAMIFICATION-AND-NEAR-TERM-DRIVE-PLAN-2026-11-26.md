# Tutorial harness, onboarding gamification, and the near-term drive/animation/possession fixes (2026-11-26)

Written 2026-11-26 from the owner's message of the same day. Branch `claude`, nothing pushed. Labels: **BUILT** = a harness name or a dated OBS backs it, **SEEN** = looked at on screen, **CHECKED TODAY** = I read the code today, **DESIGN** = nothing built.
Companion docs: `RMMC-RECREATION-PLAN-ASA-ON-THE-ISLAND-VOX-EVENTS-AND-THE-FRAME-FOR-FRAME-VIDEO-2026-11-25.md` (the island, the video pipeline, backup/alpha), `RMMC-PLAY-ON-THE-VOX-LEDGER-2026-11-25.md`, `02-architecture/STANDARD-RULES-AS-OPS-FOUNDATION-DESIGN-2026-11-18.md`, `17.ai/META-STRATEGY-ATTRITION-HARNESS-TOOL-USE-AND-CHEAP-BUILDING-2026-11-22.md`.

## 0. The owner's idea in one paragraph (his words, kept)

Every tutorial is done twice: first the harness (an FSM) drives the entity while on-screen words say what is happening, exactly like the video; then it hands over and the human does the same steps. The engine scores the human's input against the same steps; the tutorial is "checked" when done; a badge is stored in the user's account and can be viewed. Tutorials live as a list in the rpg-edit book/pages, are reusable events/layouts, accumulate like lessons in an online school, and are done at the user's own pace. If the human has trouble, the session is shown to me afterwards. "That is what stops this from being an abstract house." Because I present and then read the human's input, the tutorials double as UI/UX testing and debugging.

## 1. What exists today (observed, with where)

| Thing | State | Evidence |
|---|---|---|
| The island, vox ledger fold, verbs (walk, face, jump, mine, place, craft, give, bag, seat, eat, sleep...) | BUILT | harness `vox` 361/118/27, `rmmc_verbs` 51, `rmmc_seat` 47, `rmmc_project` 64, `rmmc_biomes` 45 |
| Asa as a skinned voxel rig, hands, trees as events, break cracks and chips | BUILT; skin SEEN; hand colour NOT seen live; chips NOT seen on screen | commits `be0e403b4`, `281b31af8` |
| Hotbar number keys 1..9, page flip 0 | BUILT (`rmmc_pick_op __slot`, `keys.pdl`) | commit `f858c54ef` |
| POV keys 1..4, alias keys `p`/`o` for first/third person | BUILT, verified with real keys | commit `13153dfbc` |
| Possession: Enter on an entity's cell (`key_possess_commit` 13), key `9` | BUILT (`bv_menu_input.c` 606-607) | CHECKED TODAY |
| **Shift switches possession between entities** | **NOT FOUND.** `bv_menu_input.c` reads Shift only for the camera keys W/A/S/D (line 966). I grepped `cycle`, `next`, `party_next`, `poss_next`: nothing. The owner may remember the `m` move/reorder mode (`HOW-TO-BUILD-M-MOVE-MODE-AND-REORDER-HANDOFF-2026-11-24.md`) or Esc releasing possession. So Shift-cycling is a NEW feature, not a regression | CHECKED TODAY |
| Release possession | Esc releases possession first, then leaves In (memory: project-esc-backs-out-one-level) | memory only; re-verify |
| Ava in the level / on the minimap | **NOT PRESENT.** `seed/events.txt` holds only Asa and 5 trees; `rigs/` has `rig_asa*.pdl`, no `rig_ava` | CHECKED TODAY |
| Animation | Two poses. `bv_rig.h` header: "Boxes cannot rotate in this raymarcher, so a swing is NOT an angle: the limb box is OFFSET along the facing axis, stepped". Walk = `(frame + (pattern==2)) & 1`, frame = wall clock / 140 ms; patterns 0 idle, 1/2 walk, 3 jump, 4 mine, 5 place | CHECKED TODAY |
| Tutorial videos (two languages), frame-for-frame director, narration as `.pdl` | BUILT, SEEN | `XO/31.Nov/nov-25/9.rmmc-user-tutorial-both-languages/` |
| Harness-drives-entity (FSM) | BUILT in pieces: `rmmc_driver`, `beats.pdl`, `shots*.pdl`, `rmmc_director` | harness `rmmc_beats` 39 |
| On-screen instruction text in the game, tutorial list in the book, scoring of human input, badges | **NOT BUILT** | DESIGN below |

## 2. Super near term (this sprint, in this order; the owner proves each before I move on)

**Gate rule (owner): do everything possible in the tutorial video, then STOP and let him do the steps. I do not start the next item until he says he has done the current one.**

1. **Human can drive the player (the proof tutorial).** Needs: one key to take control of Asa (today: park the cursor on Asa's cell and press Enter, or `9`; untested as a one-key macro), WASD/arrows walk, space jump, mouse/click mine and place, `1..4` POV, `p`/`o` first/third person, number keys pick a slot, Esc releases. Video `T01-drive-asa` shows the keys on screen; the human repeats it. Accept: the human's own session writes the same ledger rows as the video (section 5 scoring).
2. **Animation more like Minecraft ("under-rated now").** The cause is a hard limit: boxes do not rotate, so a limb can only slide in two poses. Options, best first (design-choice test, section 6):
   - **A. Data-driven pose table, more poses (recommended first).** A `rig_anim.pdl` of `POSE | pattern | step | part | dx | dy | dz` rows, 6 to 8 steps per walk cycle, arm and leg offsets following a sine, a body bob, head turn toward the target, an idle breathing bob, a swing with a wind-up and follow-through. No engine C change beyond reading the table; every number tunable as data, like the skin keys. Cheap, reversible, looks like stepped Minecraft limbs.
   - **B. True rotation: oriented boxes in the raymarcher.** One yaw/pitch per box, transform the ray into box space. Real swing angles, but a change in the shared GPU path (`BV_GPU_MAX_BOX 128` budget, shader cost on a weak CPU/GPU machine). Do only if A looks wrong after the owner sees it.
   - **C. Sheared limb stacks** (a limb is two or three boxes at offsets that fake an angle). Middle path if A is not enough and B is too costly.
   Accept: a walk of 8 steps in the harness (`rmmc_project` rows) plus a side-by-side video clip the owner approves. Existing mutant fixture `BV_RIG_MUTANT_LEGS_IN_PHASE` must still turn the walk check red.
3. **Add Ava to the level and the minimap, so the owner can find and possess her.** Ava is a woman, Asa a man (memory: project-asa-male-ava-female). Needs: `rig_ava.pdl` + `rig_ava.skin.csv` from her real sprite through `rig_from_charset_op`, a `rig:ava` row in the seed `events.txt` (on `rmmc-alpha` first, not the stable page), a minimap marker (the minimap click already honours `de_possessible`). Accept: she appears on screen and a click on the minimap possesses her.
4. **Release and switch possession.** Esc releases (verify). **Shift (and Tab as a second key) cycles to the next possessable entity** by the order of the book's party/entity list, one new KEY row `possess_next`, same shape as the alias rows I added (`KEY | possess_next | <code>`), read in `bv_menu_input.c`, writing `possessed_id` through the existing xelector path, never a second authority. Ask the owner before taking Shift (it is the camera's W/A/S/D modifier today).
5. **Tutorial 02 `T02-release-and-switch`** (release, find Ava on the minimap, possess her, Shift to cycle back). The owner does it; I read his session.

## 3. Mid term: the tutorial engine (one reusable system, not an rmmc feature)

### 3.1 Parts (all data + ops, no per-game C; D92)
| Part | Shape | Reuse |
|---|---|---|
| **Tutorial = a page** in a book `tutorials` (rpg-edit book/pages), made of ordered **STEP rows** | `.pdl` | any game, any app: a step names an op/verb, not a game |
| **STEP row** | `STEP | n | say | expect | hint | timeout` where `say` is the on-screen words (en + ja columns, same as `tutorial_narration.pdl`), `expect` is a ledger/state predicate, `hint` the nudge after a pause | the video and the in-game text read the SAME rows (one authority) |
| **Presenter** (the FSM that drives the entity) | an FSM page that issues the same verbs a human would (`vox_op walk ...`), with `say` shown as an on-screen caption entity | `rmmc_driver` already does this for Asa; generalise to "drive actor X by STEP rows" |
| **Hand-over** | one ledger row `TUTORIAL | id | HANDOVER | actor` then the human's input flows | possession/ledger already exist |
| **Checker op** `tutorial_check_op <steps.pdl> <ledger> <cursor>` | pure op: reads the ledger rows after the hand-over and answers `STEP n PASS/FAIL/WAIT` | a harness, an FSM node, an AI tool call and the engine can all call it (scorable reuse) |
| **Score and badge** | an append-only row in the user's own ledger `BADGE | tutorial_id | score | date | session` | viewable list |
| **Session recording** | the human's key/ledger stream is already files (`entity_menu_history`, ledger): keep it as the "show me the session" file, capped (RUNTIME-FILE-GROWTH-STANDARD) | I read it after |
| **Tutorial list UI** | a page in the rpg-edit book listing tutorials with done/not done from the BADGE rows, level order via `REQUIRES` rows (accumulates like school lessons) | same page type as any list |

### 3.2 Where the badge lives (ask the owner)
The owner said "stored in your user account". `xyzfs/users` is live data and I never touch it; a badge row needs a verb that writes it, not my hand-edit. DESIGN question for the owner, with my recommendation: **a `BADGE` row in the book's own ledger keyed by user id, mirrored later to the account by the existing save-data path**, so one authority per fact and no private data in code history.

### 3.3 Harness levels (so "we will know there are no bugs")
1. Pure op case: `tutorial_check_op` against a hand-written ledger (PASS/FAIL/WAIT), with a sabotage case that must turn it red.
2. FSM presenter case: the presenter completes the steps and the checker passes (the robot is the first student).
3. Live on-screen case: assert the caption text IS on screen (`relay_drive see`), open the PNG.
4. Human round: the owner does it; I read the session file and write down every deviation as a bug or a missing hint. This is the UX test.

## 4. Long term: what the owner asked to plan (reusable for other games)
- The tutorial engine above takes a **target app** as one row (`APP | rmmc`), so Teropoly, Teario and the editor get their own tutorial books without code.
- **Gamification** is only ledger rows: `BADGE`, `XP`, `LEVEL`, `STREAK` derived by a fold (never stored as a counter in memory; no-ghost-data rule).
- **Self-paced curriculum:** `REQUIRES | tutorial | other` rows give the school-like tree; a "next" button picks the first unlocked, not done tutorial.
- **Survival basics roadmap** (day/night, planting, animals, mobs, shelter, doors, lights, ores, furnace, recipe popup, break difficulty, health/hunger/death, chests, beds, water, fall damage) comes after the drive/possession tutorials: each feature gets its own tutorial in this engine, so every feature ships with its instruction video AND its in-game lesson. That roadmap's design note is a separate document (to write next) and builds on `rmmc-alpha`.
- Videos stay generated from the same STEP rows (Mac pipeline), so words in the game, the video and the test never drift.

## 5. How a human's input is scored
The checker reads **ledger rows**, not key presses: "walk to the tree" passes when a `MOVE`/`WALK` row puts Asa within 1 cell; "mine a log" when a `MINE` row for log exists after the hand-over. Key presses are kept only in the session file for my review. A step that needs a UI action with no ledger row (open a menu, change POV) uses a **preference or state marker row** written by the same op that did it (a verb row, `UI | pov | 1`), never a hand-edited file.

## 6. Design-choice test (five questions; also logged as D139)
Question: where does the tutorial/onboarding system live, and how does a presenter teach?
- **(A) Per-game scripted demo in the rmmc driver** (what exists).
- **(B) One generic tutorial engine: STEP rows + presenter FSM + checker op + BADGE rows, per-app only as data (recommended).**
1. One authority per fact: B (steps are one file read by video, caption and checker; the ledger decides pass/fail). A duplicates the steps in shots, narration and tests.
2. Modular: B (an op and data; no per-project C). A is a per-game script.
3. Scalable (the 10th consumer): B is one `APP` row. A is a new script per game.
4. Long term: B is where the roadmap points (harness verdict as the loss, an FSM drives, human-reviewed promotion).
5. House shapes: B is `.pdl` + op + event page + harness case + capped session file.
Cost and risk of B: a new op and a hand-over rule; first slice is small (3 STEP rows for T01).
**Recommendation: B, first slice = T01 `drive-asa` on `rmmc-alpha`.**

## 7. Risks and what is NOT verified
- Shift for possession cycling is unverified and may collide with camera Shift+W/A/S/D.
- Hand colours do not show live; chips never seen on screen.
- `rmmc-alpha` shares the vox rules/blocks/heightmap with the live page until the data directory is overridable (do that before any rule experiment).
- Oriented boxes (animation B) would touch the shared GPU path; not started.
- No harness case yet for skin keys, number keys or alias keys.

## 8. Order of work and gates
1. Doc, D139 row, index row (this commit).
2. T01 drive: confirm the one-key take-control, write STEP rows, make the video, **wait for the owner to do it**.
3. Animation option A as `rig_anim.pdl`, side-by-side clip, **owner approves**.
4. Ava on `rmmc-alpha` + minimap, **owner finds and possesses her**.
5. `possess_next` key (after asking about Shift), tutorial T02, **owner does it**.
6. `tutorial_check_op` + harness case; in-game caption; BADGE row; list page.
7. Survival-basics roadmap note and its tutorials.

## 9. Owner decisions 2026-11-26 (later the same day) and the robust part/animation data structure

**Possession key: Tab was NOT free, checked in code.** Tab (raw code 9) is already two things: (a) the engine's side-scroll POV 5 (`key_pov_5 = 9`, `bv_menu_input.c` line 630) and (b) the editor row `KEY | control_switch | 9  # Tab: INT drives the selected pet <-> the player` (`@.apps/rpg-edit-hq/keybinds.pdl:9`). So Tab already means "switch who INT drives" in the editor; the new `possess_next` must either REUSE `control_switch` (preferred: one authority, one meaning) or take another key. Decision pending the owner; Shift stays the camera modifier.

**Owner ruling: rotation and all animation live in `.pdl`, and the data structure must not paint us into a voxel-only corner** ("we get bit when we get far in game dev of voxel games and want other shapes the voxels cannot do; scaled voxels can represent spheres depending on resolution"). So the animation work (section 2, item 2) is no longer "more offset poses": it is a **node tree with transforms**, versioned, with the box slide as only the first renderer of it.

### 9.1 The model: PART nodes (a scene graph in rows)
`rig_<name>.pdl` schema 2 (a `SCHEMA | rig | 2` row; a file without it loads as today, every new key optional with the old behaviour, same rule as `rig_convert.pdl`):
```
PART | name | parent | shape | res | pivot_x pivot_y pivot_z | pos_x pos_y pos_z | rot_x rot_y rot_z | scale_x scale_y scale_z | alpha | material
```
- **parent**: relative position and rotation compose down the tree (head on body, hand on forearm, held item on hand); `-` = the actor root.
- **pos** in block units RELATIVE to the parent's pivot, **rot** in degrees (euler order fixed and written in the schema), **scale** per axis (squash and stretch, growth, "bigger Asa"), **pivot** so a limb swings from the shoulder, not its centre.
- **shape** is a name, not a hard-coded box: `box`, `voxel` (a model grid, the skin we have), `sphere`, `capsule`, `cylinder`. Analytic shapes are tiny in the raymarcher (a distance function each); `voxel` carries `res` = grid size per axis (8, 16, 32): **a sphere is `voxel` at `res` N with a filled-radius rule, or `sphere` exact; the same row either way**, so quality is a number (resolution) and a pdl edit, never a code change.
- **alpha** 0..255 per part (ghost, glass, fade-in on spawn, water). `material` is a name looked up in a small `MATERIAL` table (emissive for torches/lava, flat, leaf-dither), so lighting needs no new column later.
- Reserve columns now, even before the renderer reads them: a part whose row has fields the renderer does not know yet is **kept and ignored, never an error** (forward compatibility), and a `PART_EXTRA | name | key | value` row carries anything later.

### 9.2 Animation: tracks of keyframes over those channels
```
ANIM | name | length_ms | loop
TRACK | anim | part | channel | t_ms | value | ease
```
- channels: `pos_x/y/z`, `rot_x/y/z`, `scale_x/y/z`, `alpha`. Eases: `linear`, `sine`, `step`, `ease_in`, `ease_out`.
- A **state row** `STATE | actor | pattern | anim | blend_ms` maps the existing patterns (0 idle, 1/2 walk, 3 jump, 4 mine, 5 place, plus later eat, sleep, hurt, swim) to animations, so verbs and the ledger do not change. Blending two anims is a weighted sum of channels (data, not code).
- Minecraft feel = walk cycle `rot_x` on arms and legs as a sine of the walk phase, a head that looks at its target, a body bob, a swing with wind-up and follow-through: all of it TRACK rows.
- Procedural helpers (look-at, walk phase from speed) are ops that WRITE rows or per-frame channels from a rule row; they are not baked into the renderer.

### 9.3 How the renderer gets there without a rewrite (honest limits)
Today `bv_rig_boxes_ex` returns axis-aligned boxes and `ADDBOX` takes min/max corners; the raymarcher can scale a voxel grid to a box but cannot rotate a box (`bv_rig.h` header). Three stages, each shippable:
1. **Stage 1 (data first, no engine change):** the node tree, tracks and states are parsed and **evaluated on the CPU** to world transforms; rotation is approximated for the existing renderer by a chain of 2 to 3 offset boxes (option C of section 2); scale and alpha-as-threshold work today. The data is already final.
2. **Stage 2 (engine, shared path, owner approves first):** add an optional per-box orientation (a 3x3 or a quaternion) to the GPU box record; the raymarcher transforms the ray into the box's local frame (a box and a voxel-model grid both work the same way). `BV_GPU_MAX_BOX 128` is the budget: a rig of 12 parts x a few actors must be counted and measured on the weak machine, never guessed.
3. **Stage 3:** analytic `sphere` / `capsule` / `cylinder` primitives and real per-part alpha blending (alpha needs a second pass or an ordered march; costly, so it is behind a rule and off by default).
Harness: an op `rig_pose_op <rig> <anim> <t_ms>` prints the evaluated world transforms; cases check a known pose (arm at 45 degrees at t = quarter cycle), a parent move carries its children, schema-1 files load unchanged, and the old mutant (legs in phase) still turns the walk check red.

### 9.4 Why this shape (design-choice test, folded into D139)
One authority: the rig file is the only place a part's geometry is stated, the skin CSV only fills a `voxel` part's grid. Modular: transforms, tracks and states are data; the renderer only reads the evaluated list. Scalable: the 10th creature (sheep, creeper, spider) is a new rig file and animations, no C. Long term: sphere/capsule/alpha/rotation arrive as stages without a file-format break because the columns exist from day one. Cost: a parser, an evaluator op and a harness case first; the engine orientation change is gated on the owner seeing stage 1.

## 10. Owner answers 2026-11-26 (asked in chat)
- **Next-entity possession keys:** `[` and `]` (previous / next), as `KEY | possess_prev | 91` and `KEY | possess_next | 93` rows. Tab keeps its meaning (editor `control_switch`, engine POV 5).
- **Take control:** keep Enter on the entity's cell, and ADD "Enter anywhere" (possess the selected/nearest entity). Which one is active is a `.pdl` KEY/RULE row, not code.
- **Release:** both Esc and a dedicated key for now; the owner will pick. Note (READ, not run): `9` is the engine's release key (`key_possess`), but rmmc's `GAMEKEY | slot9 | 57` is the same code and GAMEKEYs are consulted before the release handler, so with Asa possessed `9` most likely picks hotbar slot 9 and does NOT release. Verify with a real key before relying on it.
- **Badge:** a `BADGE` row in the book ledger, mirrored to the account later.
- **Captions:** English by default with a switch (Japanese one setting away); both live in the same STEP rows.
- **Ava while unpossessed:** a small, customizable FSM (data-defined) that will also carry reinforcement-learning features later (rows in, harness verdict as the score; promotion human-reviewed per the meta strategy).
- **Animation order: OPEN.** The owner wants to SEE the `.pdl` and understand how real rotation aligns with or deviates from the engine's principles, and whether anything hinders making more AAA-like games, including physics-style scaled simulation. Answer given in chat: the rows stay data and ops stay the rule owners; real rotation adds one orientation to the shared GPU box record (a bounded change to a shared path, needs owner OK and a measured frame cost); voxel/primitive scenes scale to Minecraft/Teardown class bounded by the box budget; mesh/skinned characters would need a different render path; physics fits as an op that WRITES pose channels (pos/rot/scale/alpha) into the same rows, so the renderer never needs to know.

## 11. DECISION 2026-11-26: animation goes to real rotation (option B); stage 1 is only a stepping stone (D140)

Owner: "b sounds like the option since this should evolve into a robust game engine, however does it respect our in-file truth and house design?" then "then that's what we must do now. explain all of that in the doc before we continue." This section is that explanation. Nothing below is built yet.

### 11.1 The two options in plain words
- **How the picture is made today:** a GPU raymarcher shoots a ray per pixel and asks which box it hits first. A box is two corners (min, max), so it is always lined up with the world axes. A skinned limb is a small grid of coloured cubes stretched to fit one box. There is no angle anywhere in a box description, which is why Asa's arm cannot tilt.
- **A, stepped poses (the stepping stone):** a limb stays upright and moves in 6 to 8 small steps. Looks like a toy soldier; cheap; no shared-engine change. A tilt can be faked with 2 to 3 offset boxes per limb, but that eats the 128-box budget (`BV_GPU_MAX_BOX 128`), so A has a hard ceiling. A cannot do a head that tilts toward a target, a sword arc, a creeper lean, spider legs, an opening door.
- **B, real rotation (chosen):** each box gets an orientation; the raymarcher rotates the ray into the box's local frame and tests the same axis-aligned box there. A voxel skin works the same way, so the grid rotates with the limb. Looks like Minecraft; costs more maths per box per pixel (NOT measured on this machine; the live GPU path was about 17 fps, so a slowdown would show there); touches a shared render path.
- **Same data either way:** `rot_x/y/z` are in the `PART` rows from day one. In stage 1 the evaluator turns a 35 degree arm into the nearest offset boxes; in stage 2 the same row becomes a real rotation. Nothing is thrown away. The one thing that would break this is storing positions instead of angles in the file, which we do not do.

### 11.2 Does B respect "in file truth" and the house design? (checked against the rules, a design conclusion, nothing run)
A rotation angle is not a game fact. It is a pure function of three things: the rig rows, which animation the ledger says is playing, and the clock. A pure function of file truth is a **projection**, not ghost data: the same status as today's 140 ms wall-clock step.
| House rule | B |
|---|---|
| One authority per fact | Yes if the rig `.pdl` is the only place a limb's geometry and angles are stated; the skin CSV only fills a `voxel` part's grid |
| Ledger is the only state authority | Yes: the ledger and event rows say WHICH animation plays (`pat`, `STATE`); the angle at time t is derived, never stored as state; the rules hash is untouched |
| No ghost data | Yes for time-driven animation. CAUTION physics: see 11.4 |
| Every rule is an op, nothing hard-coded in the engine (D92) | Mostly: the evaluator is pure maths (rows in, transforms out); the renderer only draws what it is handed and holds no game rule |
| No per-project code in shared files | Yes: orientation is generic; an unrotated box stays byte-identical |
| Sharing C: text-include for pure code, never header plus link | Needs condition 1 below |
| Marker-file change detection, capped runtime files | Yes: B adds no runtime file and no polling |
| A harness that can fail | Yes if built as 11.3 |

### 11.3 The four conditions (B is only accepted with all four)
1. **One evaluator, not two.** The renderer and the test op `rig_pose_op` use the SAME pure C file, text-included into both (the house pattern for pure shared code). Two implementations would be two authorities and a test could pass while the screen drifts.
2. **Identity by default.** A box with no orientation row renders exactly as before. A harness case compares frames against the current engine to prove it; the existing mutant `BV_RIG_MUTANT_LEGS_IN_PHASE` must still turn the walk check red.
3. **Schema versioning, forward compatible.** `SCHEMA | rig | 2`; unknown columns are kept and ignored, so stage 3 (sphere, capsule, alpha) never breaks old files.
4. **Physics writes through rows** (11.4).

### 11.4 Cosmetic versus state (physics, ragdolls, vehicles)
- **State** = anything that changes WHERE a thing is or what it can do (a pushed crate, a thrown item, a vehicle, a ragdoll that ends up on a cell). It must go through ledger rows, or be a deterministic fold of them, otherwise replay cannot reproduce it: that would be ghost data.
- **Cosmetic** = purely visual (a swaying branch, a cape, a tail, breathing). It may stay a projection computed from rows plus the clock, never written back.
- A scaled-simulation op may write pose channels into the same `TRACK`/channel format; the renderer never needs to know it is a simulation. That is why the data format matters more than the renderer.

### 11.5 What B changes, honestly
- The shared GPU box record gets an orientation field (a change to a shared path). Other boards use that path.
- Open board sessions keep their old `bv_render_3d` copy until relaunched (known quirk), so an engine fix reaches an open window only through a NEW session.
- Cost on this weak machine must be MEASURED, offline first (`bv_gpu_seam_test`-style tooling) before any live window; heavy builds go through `cpu_gate` and one at a time with the temperature checked.
- Alpha (per-part transparency) is a separate, costlier job and stays off by default.
- The 128-box budget is shared with trees, items, cracks and chips. Rotation adds no boxes, but more actors do: count and measure, never guess.
- Not in this plan: skinned meshes/skeletal deformation (would be a different render path). Voxel and primitive scenes scale to Minecraft/Teardown class, bounded by the box budget.

### 11.6 Revised order of work (replaces the animation lines in section 8)
1. Data: `SCHEMA | rig | 2`, `PART`, `ANIM`, `TRACK`, `STATE` parser plus the pure evaluator file (condition 1), and op `rig_pose_op <rig> <anim> <t_ms>`; harness case first (a known pose, parent carries children, schema-1 files load unchanged, a sabotage that must fail).
2. Stage 1 renderer path (offset boxes) so the owner can SEE the data format running.
3. Stage 2: orientation in the GPU box record and the ray transform; offline seam-style test, identity-frame comparison, then a measured frame cost; owner approval before the live engine changes.
4. Stage 3 only on request: analytic sphere/capsule/cylinder, real alpha.
Gates: the owner sees each stage before the next starts. T01 "drive Asa" is not blocked by this; its captions and keys are separate.

## 12. OWNER RULING 2026-11-26: effects tiers, "big machines and smol" (D141)

Owner: "we will optimize for machines depending on their ability and be flexible; that's the one thing I would say when doing intense. Let's give fx to big machines and small. Doc that and go."

**Rule:** no feature may assume a strong machine. Every costly effect (real rotation, many poses, alpha, analytic spheres, voxel resolution, shadows, particles such as break chips, animation step rate, actor count) has a **cheap form** and a **rich form**, chosen by DATA, per machine. The same rig and animation files run on both; only the tier changes how much of them is used. A weak machine must always still work (this one is weak and shares a browser: AGENTS.md "our programs run alongside normal user activity").

**Shape (DESIGN, nothing built):**
- `fx.pdl` rows: `TIER | name | description` and `FX | tier | key | value`. Two tiers to start, `small` and `big`; a third can be added later as rows, never as code. Example keys: `rig_rotation` (0 = stage-1 offset boxes, 1 = real oriented boxes), `rig_anim_steps` (poses per cycle), `voxel_res_max` (cap on a part's `res`: 8 / 16 / 32), `alpha` (0/1), `analytic_shapes` (0/1), `chips` (0/1 and count), `box_budget` (<= `BV_GPU_MAX_BOX`), `anim_hz` (update rate), `view_distance`.
- **Which tier a machine uses is a PREFERENCE, not game state** (it never changes an outcome, so it never touches the ledger or the rules hash): a one-line file `fx_tier.txt` (user override, wins) and, when absent, an `fx_probe_op` that reads cores, load and the measured frame time of the last frames and writes a RECOMMENDATION row; it never changes a tier silently while a window is open and never exceeds the owner's choice. Frame-time based downgrade (a "frame guard") is a later, optional rule.
- **Same truth on every tier:** the ledger, the rules and the replays are identical on `small` and `big`; only the drawing differs. Harness: the same ledger projected on both tiers gives the same event rows, and the tier file is the ONLY difference (a ghost-data check).
- **Defaults:** `small` is the default until a probe or the owner says otherwise (safe on the weak machine); a missing `FX` key means the cheap value.
- **Each stage names its tier behaviour:** stage 1 (offset boxes) is the `small` form of rotation; stage 2 (oriented boxes) is the `big` form and may be allowed on `small` after it is measured cheap. Stage 3 alpha and analytic shapes are `big` only until measured.
- **Measuring:** a tier's cost is measured with a C op and written next to the producer's state (CPU pitfalls 30 to 32), on this machine with a browser open, before any tier is called cheap. No number is quoted that was not observed.
- **Offload:** heavy tasks (video, builds, TTS) still go to the Mac/debil, one job at a time with the temperature checked; the tier system is for the RUNTIME picture, offload is for the production work.

Applies to everything planned here: Ava's FSM and RL features (decision frequency per tier), mobs and day/night (entity count and update rate per tier), tutorial captions (cheap text only), and the survival roadmap.

## 13. Progress log
- **2026-11-26, section 11.6 step 1 BUILT (data + the ONE evaluator + the test op), NOT on screen yet:** `&.widgits/board-viewer/ops/bv_rig_anim.h` (pure parser and evaluator: `SCHEMA`, `PART` tree with pivot / pos / rot / scale / alpha, `ANIM`, `TRACK`, five eases, loop, parent composition, world AABB per part; unknown row types and extra columns ignored), `rig_pose_op.c` (prints the evaluated pose, no writes), harness `rig_anim` (case `cases/rig_anim.pdl`, `rig_anim.pal`): **28 passed, 0 failed** (observed, run through `cpu_gate`). Expected numbers were worked out by hand from the geometry (a 90 degree roll about the shoulder, a one-block lift carried to the child, a sine ease midpoint = 0, a loop wrap, t 1000 in an 800 loop = t 200). Controls: `-DBV_RIG_ANIM_MUTANT_NO_PARENT` compiles and its output LACKS the on-shoulder arm position (so the parent check can fail); an unknown parent, an unknown channel, an unknown animation and a missing file are refused (exit 4, 4, 3, 2); the real schema-1 `rig_asa.pdl` loads as `schema=1 parts=0` (old rigs keep working).
- **Not done, so not claimed:** the renderer does not include the header yet (nothing changes on screen), no real `rig_asa` schema-2 file exists, no stage 1 offset-box path, no stage 2 rotation, no effects tiers file (D141) beyond the doc. The eval is plain C maths, but its cost on this machine is unmeasured.
- **Next:** author `rig_asa.pdl` as schema 2 (body, head, two arms, two legs, with walk, idle, mine and place animations as TRACK rows), then the stage 1 renderer path behind `fx.pdl` tier `small`; owner sees it before stage 2.

## 14. T01 "drive Asa": what is BUILT and SEEN on 2026-11-26, and the steps for the owner (the gate: he does them before I continue)
Owner answers applied: switch `[` and `]`; take control = Enter on the cell AND Enter anywhere (`KEY | possess_enter_anywhere | 1`); release = Esc AND `u` (`possess_release_alt`); badge in the book ledger; English captions with a switch; Ava a small FSM with RL features later (NOT built); animation: real rotation chosen (D140), stage 1 built.
Commits (all local): `1efea67c1` possession keys, `efb58e3e2` renderer (rig2 hook + minimap markers, only my hunks), `309a8f18a` driver / desks / rig data / harness, `52c6524f2` evaluator, `42248d342` D141 tiers.

**SEEN on screen (frames opened):** the alpha page appears in the page list as `rmmc-alpha-iterate` and opens with textured terrain; Asa and Ava both stand on the plain; both have a 5 px minimap marker in their own colour (Asa red-orange, Ava pink); a held walk pose shows legs spreading and closing, arms swinging opposite, torso bobbing across 8 frames (limbs SLIDE, they do not tilt: stage 1).
**RAN with the engine key relay (the same codes the window writes):** `]` and `[` cycle Asa and Ava (possessed_id, cursor, SEAT rows human/harness both ways); `u` releases; space made Asa jump (ledger MOVE rows); code 1001 walked him east; Player > Play started `rmmc_driver` (lock, game bar feed, hotbar with counts); Player > Stop and the `stop` verb set flag_running 0.
**Harness:** rig_anim 41, rmmc_follow 30, rmmc_seat 47, rmmc_beats 39, rmmc_verbs 84, rmmc_project 64.
**NOT verified (do not assume):** a PHYSICAL keyboard press (my synthetic `xdotool key` presses did not reach the board; they went to whatever window had focus: that was my mistake, a few Right and space presses, harmless but wrong); Esc releasing possession; arrow keys through the real window (the director's `xkey:` path worked earlier in this session, the engine relay path worked today, the last hop is yours); hand colours; break chips; the T01 video and in-game captions (not made); `Stop` does not pause `rmmc_driver` (it ends only when the editor window ends or I kill it); the vox rules directory is shared by both pages.
**Things I broke and fixed today:** I killed the running engine with SIGTERM; the board's `loop_guard` read that as the board dying and ended the dispatch loop, so the editor stopped redrawing; I relaunched the board with `@.apps/rpg-edit-hq/button.sh run` (the supported replace). Lesson: never SIGTERM a board engine, let it idle out. The relaunch reset `In:` to off; I turned it back ON, put the page back on rmmc-0001, possession none, game stopped, no camera override.
**Known trap (design):** with the board ENGAGED (`[^]` on the In cell) the Enter key goes to the board, so with `possess_enter_anywhere=1` Enter takes the next token instead of opening a menu. Turn In: off to use a menu with Enter, or click.

### T01 steps for the owner (about 3 minutes)
1. Click the `page:` cell, choose `rmmc-alpha-iterate` (arm it with a click, then Enter). Turn `In:` ON.
2. Player cell > `Play`. The bottom hotbar appears and the left panel says `Player: playing`.
3. Press `]` : Asa is possessed (HUD `poss rig:asa`, the bar says `seat human`). Press `]` again for Ava, `[` to go back.
4. Walk with the arrow keys, jump with Space, mine with `b`, place with `g`, pick a hotbar slot with `1` to `9` (`0` flips the page), craft with `c`.
5. Camera: `p` first person, `o` third person, `1` to `4` as before, `f` resets.
6. Release with `u` (or Esc). Player > Stop when done.
What to look for: the walk swing, Ava's pink marker on the minimap, the seat flipping in the game bar. Tell me which key did nothing.

## 15. Owner philosophy, 2026-11-26 (his words first, then what it means for the build)
**15.1 The debug console (long term).** Owner: "the hud feed is just a debug. it's fine because it proves we can render text in game, but long term i'd rather make a 'debug' console like browsers. it just outputs everything that we ask it to 'print' like console log, to hud or some side bar, collapsible or something."
- The game bar feed (`state/game_ui.txt`, `gmt_N_text` rows) is a stopgap. It proves in-game text renders; it is not the design.
- Target: ONE console, like a browser's: anything (a driver, an op, an event page, a harness, an FSM node) can `print` a line to it; it is a PROJECTION of an append-only log (no ghost data), capped on disk (runtime-file standard), shown in a collapsible side bar or on the HUD, filterable by source and level. Nothing in it decides game state.
- Until it exists: a driver says what it did with every key, in the feed (`key right (1001): walked to 143,100` / `key right: refused, step up 3` / `Play is off, press Play`), so a silent key is never possible. Design-choice test and decision-log row (D142) still to write before building the console.
**15.2 Verify yourself; do not hand the owner instructions.** Owner: "stop telling me instructions cuz its unverifiable. make the tutorial test it urself. don't bother me till then." A tutorial step is DONE only when the harness (engine key relay, window relay, ledger rows, PNG opened) has run it end to end; the owner is invited once it passes, not before. Never `xdotool` (relay only; see memory `feedback-relay-not-xdotool`). A report names the input path that produced each piece of evidence.
**15.3 The hero_01 placeholder is retired in the editor (commit 634508537).** What it solved, kept for `rig:` tokens: a body the cursor and camera follow (8), a way back to the last controlled one (9), a body the ability keys act on. Flag `PCHQ_NO_HERO=1`; other boards unchanged.
**15.4 Professional gate before a tutorial.** The board must start in a state where the first thing the human tries works or says why not (Play off, blocked step, no character). A silent no-op before a tutorial is a bug in the product, not in the tutorial.

### 15.5 Found by running it (owner: "arrows never moved asa", "8 did nothing", "camera stuck"), 2026-11-26, input = engine/editor key relay, no xdotool
1. **Play was off** (`flag_running=0`, no `rmmc_driver`); possessing does not start it. Still open: possess should start the driver or the screen must say "Play is off".
2. **Digits are hotbar slots while a token is possessed** (`GAMEKEY slot1..9`, `8` = 56 is forwarded to the game). So `8` (snap) and `9` (jump back) cannot work while possessed; `f` (view reset, clears the follow-camera offset) does. `8` also clears the offset now when unpossessed.
3. **Asa was in a 3-deep hole** (all four arrows refused `step up 3`); the game rule is right (step up 1, jump 1). Put back with the `spawn` verb (a ledger row; backup of the ledger before: `tear-live-backups/2026-11-25-claude/ledger_rmmc0001.before_respawn.txt`).
4. **The picture never refreshed on game moves**: only the engine's own key handler appended to `bv_screen_changed.txt`, so a walking Asa left a frozen view for minutes (frame file 02:28:05 vs now 02:30). `rmmc_driver` now appends that one byte after each handled key (session read from the editor board's ui.txt). Measured: 3 relay keys, ledger / xelector / frame hash each changed, and the same cell gave the same frame hash back.
5. **Key trace**: the game feed line 2 reads `key right -> refused: step up 3` / `key left -> walk (...)`, so a silent key cannot happen again (until the debug console of 15.1).
6. **Session ops copies**: an open board runs `<session>/ops/+x/*`, not the master; a fix to `bv_menu_input` reaches it only by copying the binary into the session (done, backup `session_bv_menu_input.before_8_pan`).
7. **Default view**: pitch 6 is ground level and unreadable; the view is now pitch -25 (left after my `r` test). Decide a data default (`default_pitch` in arrow_config) before T01.

## 16. Lesson 1 video made 2026-11-26 (XO `31.Nov/nov-26/1.lesson-1-drive-asa/`), and how it was made so it can be redone
**Result:** two 44 s videos from the same footage (English voice with English captions; English voice with Japanese subtitles), the narration mp3, and `0.what-to-watch.md` with the weak spots. Footage = 190 real photographs of the editor window (about 4 a second) while the lesson was driven through the engine key relay (`]`, `u`) and the editor key relay (arrows, space). No xdotool.
**Pipeline (scratch scripts, not in the repo, recipe so it can be redone):** (1) `pet_tts_local.py --voice en-US-AnaNeural` per line (offline Kokoro, niced); (2) a recorder loop dumping the window with `dump_frame_png_op` into `frames/f_<ms>.png` while a driver script presses keys and writes scene marks `<scene> <ms>`; (3) per scene an ffmpeg concat of the frames (each held until the next, gap capped 0.7 s, last held to max(real span, narration + 0.8 s)), scaled to 1280x876, Tear-it strip below (bg 3a245c, gold ffd75a text, red c82030 rule, Actor1 second top-row face at the left), Noto Sans CJK for Japanese; (4) concat of the six scene clips. Mean level -25.6 dB. It should become a harness verb (a tutorial runner) so lesson N is data, not a script: plan sections 5-9.
**Found by recording (all fixed, all committed):** the camera hung above Asa (level not followed), drifted ~33 cells in a fresh session (pan default = cursor cell), `u` was a toggle and could re-possess, the reason a key failed was hidden under the pals widget, the possessing look (yellow feet ring, not a cube), `YOU CONTROL ASA`. **My own mistake:** a framing test left `cam_z_level=-2` and take 3 had no Asa in frame; restored with `cc`.
**Not done / not proven:** physical keyboard; Japanese VOICE version; a clean-looking edge-of-island scene (Asa sits low, hotbar covers his legs); lessons 2+ (mine, place, hotbar, camera keys, switching tokens); in-game text tutorial; step checker, badges. `hero_01` is still in the shared template for other boards.

## 17. THE OFFICE TUTORIALS (the top "?" cell): the standard, built and seen 2026-12-06 (D218)

Labels: **RAN** = run and seen today; **NOT SEEN** = not verified. The rmmc in-game lesson (sections 14 to 16) stays as it is; this section is the **how-to-work-in-the-house** tutorial for humans and agents, shown from the top bar. Owner words: "? is meant to be tutorials associated with the office page"; "the demonstration should be part of the tutorial harness, and there should be concept weights, so the modular harness can be reusable and trained by local in-house AI agents".

### 17.1 What exists (all DATA, one reader)
| Piece | Where | Notes |
|---|---|---|
| The list of a book's tutorials | `@.apps/<book>/tutorials.pdl`: `TUTORIAL \| id \| page \| label \| lesson file` | `page` = `*` or one page id; a book with none shows the office ones (`pre-design`, page `office`) |
| A lesson | a `.pdl` of `LESSON`, `STEP`, `NOTE`, `OPEN`, `CONCEPT` rows | `STEP \| n \| heading \| text \| command` (the command is shown as `$ ...`, run by the READER); `NOTE \| text` |
| The only reader | `&.widgits/_shared-lib/ops/harness_menu_op.c`, verb `tutorials` | the same op that owns the Tools list (one authority); verbs below |
| The window | `&.hq-apps/tutorial-hq` (one xhtpm + one css, no script, no per-project C) | three columns: left = which lesson, middle = the text, right = TRY IT and PROGRESS; the op rewrites `state/ui.txt` whole and atomically |
| The cell | the manager builds the dropdown from `tutorials list` and runs `tutorials show` on a pick (`khtpm_taskbar_manager.c`) | the `?` cell is id `strip-cell-19`; see the traps |
| The case | `&.widgits/_shared-lib/harness/cases/tutorials.pdl`, 30 checks, sabotage-proven | wired as the office tool `tutorials_check` |

Verbs: `tutorials list <house> <book\|-> <page\|-> <out>` (`label<TAB>id`, `[x] ` in front of a finished lesson) | `show <house> <book> <page> <id>` | `open <book> <page> <id> <index> <pkg> <house>` (a button; the window appends `<pkg> <house>`) | `mark <book> <page> <id> done\|reset <pkg> <house>` | `concepts <house> <book\|-> <page\|-> <out>`.

### 17.2 Buttons (`OPEN` rows) and the demonstration
`OPEN | label | path | arg` starts ONLY the file the lesson names, inside the house (no `..`, no absolute path, a one-word arg, default `run`). `OPEN | label | menu:<cell id> | <word>` is the **menu demonstration**, a reusable harness step:
1. **Search** the menu with the harness: the manager's `--dump-menus` index (`cell|row|label|command`) finds the row (toys: `rpg-edit-hq` is row 45 of 58).
2. **Close every dropdown first**: send Esc until no dropdown window is left (an ARMED search field eats the first Esc, so it takes two). **Refuse to type any digit if one is still open.** A typed number inside an open menu is a ROW index and launches that row (2026-12-06: my stray keys started cdda-hq and a spoken line on the owner's desktop; closed by pid).
3. **Open it like a person**: through the bar's relay file type the cell number, then Enter (`KEY_PRESSED: 49`, `50`, `13` for 12).
4. **Click the `search:` row** (relay `MOUSE_EVENT: 1 120 <height-22> 1/0`, the height read from the real dropdown window): the field is armed ONLY by a click, by design ("do not take the keyboard on open: arrow and number nav both die if it is armed"). A relay click works; no xdotool.
5. **Type the query one key at a time, make ONE deliberate typo, fix it with Backspace** (`KEY_PRESSED: 8`), then finish. Leave the single match for the user to click; the op never launches it.
6. **Measure** with the dropdown's height (45 px a row): 1530 (33 rows) → 1485 → 585 → 315 → 90 px = the match plus the search row. The numbers are the evidence.
RAN 2026-12-06: `rpg-edit` narrowed the toys menu from 33 rows to 1 in about 14 s, starting even from a menu left open with old text in the field.

### 17.3 Check marks and reset (no ghost data)
Completion is NOT a flag. Append-only rows in `@.apps/<book>/state/tutorial_progress.txt` (git-ignored): `DONE | <lesson> | <what> | <epoch>` and `RESET | <lesson> | - | <epoch>`. A lesson is done when its LAST row is DONE; a reset keeps every row and just ends the streak. The window has **Mark done** and **Retake (reset)**; a button that worked records DONE itself. Capped: past 32 KB the file keeps its last 200 rows.

### 17.4 Concept weights (the part an in-house agent trains on)
Three kinds of fact, all data, in this order of authority:
1. **PRIOR** (authored): `CONCEPT | <concept id> | <prior 0..100> | <what it teaches>` in the lesson file. A starting belief. A model may propose a concept and its sentence; it never sets a number.
2. **EVIDENCE** (measured by the harness): `SCORE | <lesson> | <concept> | pass\|fail | <a> | <b> | <epoch>` APPENDED to `@.apps/<book>/state/tutorial_scores.txt` (cap 64 KB, then the last 400 rows). `a` and `b` are the numbers the harness SAW (for `menu_search`: the dropdown height before and after, 1530 and 90). Today the menu demo writes three: `menu_search` passes when the list ended SMALLER than it opened, `backspace_fix` passes when taking the typo back made the list GROW, `relay_typing` passes when the menu opened at all.
3. **WEIGHT** (derived by replay, never stored): `weight = (prior*2 + 100*passes) / (2 + passes + fails)`, integer. The prior counts as two observations; no evidence means the prior. This is the HOUSE Laplace weight `(reward+1)/(reward+punish+2)` of the presentations doc section 14 as the special case prior 50, so the two never disagree. RAN (first version, strength 4, replaced the same day): one live pass moved `menu_search` 60 → 68, `backspace_fix` 40 → 52, `relay_typing` 50 → 60; with strength 2 the same evidence gives 73, 60 and 66. `tutorials concepts` prints `lesson, concept, prior, passes, fails, weight, text`.
This follows `17.ai/META-STRATEGY-...` (the harness verdict is the loss; a model DESCRIBES, never sets a number; promotion is human-reviewed; only harness-generated verified rows are training data) and `@.apps/rmmc/concepts.pdl` (the concept bank, whose `weight` and `bias` rows were "not built"; this is the first built weight, for tutorial concepts).

### 17.5 How to add a new tutorial, a new demonstration, or train on it
- **A lesson**: write `tutorials/tNN_name.pdl`, add one `TUTORIAL` row, add its `CONCEPT` rows (priors only), run the case. Every command in it must have been run; label the rest NOT BUILT.
- **A new measured demo**: make it a step kind of the op (like `menu:`), measure with a number the harness can read (a window height, an exit code, a ledger row count), append `SCORE` rows through `tut_score`, and add a case that checks both the pass AND a fail (sabotage) before you trust it.
- **Drafting a lesson or its `LINE` file is a job for the free worker first** (skill `cline-free-worker`): hand it a COPY of the lesson and the output format, run the script checks (one row per step, length limits, input unchanged), then read every line yourself; the pilot gave good English and wrong Japanese in places.
- **An in-house agent**: reads `tutorials concepts` as a table (low weight = least proven or most failed), may DESCRIBE a better sentence for a concept in one fixed line, and is scored by the harness on the SCORE rows it produces (tool_log / tool_score in the meta-strategy). It never writes a prior or a weight; a human promotes a changed prior.

### 17.6 Traps found while building it (each from a real failure today)
- `khtpm_show_text` only queues text into an ALREADY RUNNING entity (the book-stack tile); with none on the desk nothing appears. Use `tutorial-hq`.
- The renderer lays a page out only with BOTH a `<sidebar>` and a `<panel>`; a repeat's `bind` name must equal the key prefix and the keys start at **0**; an HTML comment containing `<angle brackets>` made the body vanish (keep comments to plain words).
- The manager accepted header click codes only up to `4000 + KTB_STRIP_N_CELLS + 1` (16 cells), so a click on cell 19 was dropped silently; fixed with `ktb_is_header_cell()` (the global count stays 16 so bottom-bar tab numbers do not shift).
- A dropdown that closes stays as an UNMAPPED window: look at Map State, never at existence. The first relay click is sometimes lost: verify with a measurement (the dropdown height), then retry.
- A dropdown window is tall (300 x 1530 here): do not filter by a small size. Photograph by window id.
- Do not run a whole-tree grep over `/mnt/c` or type into an unknown menu state: close, verify, then type.

### 17.7 NOT SEEN
A person clicking the TRY IT button in the window (the op was run from the shell and its effect photographed); the demo on Windows/WSLg; a second book with its own `tutorials.pdl`; an agent actually proposing a concept and being scored; the typed badge number of `?` (16) vs a click (19), see the bug bounty entry of 2026-12-06.

## 18. TUTORIAL VIDEOS THAT FILM THEMSELVES (owner 2026-12-06; D219). SPEC: nothing here is built except the pieces named in 18.2
Owner: "we will be making a string of tutorial series videos, these are self filming videos that can make themselves using the harness, so they don't take up space on the user's computer, but they can view the video during the tutorial (voice over, avatar, etc.); we will use their preferred machine and give a progress bar if videos take long to make. We have a video player in the house, videos can use it to play for the user when loaded."

### 18.1 The idea in one paragraph
A lesson ships a **recipe, not a video**. When the user presses **Watch** the harness plays the lesson's own steps on a render machine (the user's preferred one), photographs every step of the REAL window, adds a voice-over and a narrator face, assembles the film, and hands it to the in-house video player. The recipe is a few KB of data; the film is made on demand, lives on the render machine and in a capped temp file, and is not kept on the user's computer. A progress bar shows while it renders, and the lesson text stays readable meanwhile.

### 18.2 What already exists (reuse, do not rebuild; each was found 2026-12-06)
| Need | Existing piece | Where |
|---|---|---|
| Play the steps like a person | relay keys and relay clicks into the real window; the lesson's own `OPEN`/`STEP` commands | section 17; `relay_drive`; skill `lyfedesk-taskbar-driving` |
| A shot list as data | `SHOT \| id \| seat \| action \| camera \| frames \| delay \| caption \| view` | `@.apps/rmmc/shots_tutorial.pdl` (the rmmc user tutorial, 24 shots) |
| The words as data, two languages | `LINE \| shot \| english \| japanese` | `@.apps/rmmc/tutorial_narration.pdl` |
| Film a real window, every press | `live-walk.sh ... film` writes `shots.tsv` + PNGs | `/home/no/house-scripts/` (glue kept OUT of the repo: no new `.sh` in the repo) |
| Narrate, assemble, face, subtitles | `film-make.sh <shots-dir> <name> [face]`: Kokoro EN voice, JA subtitles, the face cropped from the RPG Maker faces sheet and MIRRORED | `/home/no/house-scripts/film-make.sh`, runs the heavy part ON debil |
| Filming a real window with no desktop on the render box | a nested Xephyr inside debil's X session, the house mirrored there | skill `debil-window-presentations` |
| Language rule | one voice, the OTHER language as subtitles, never both; the voice matches the face | presentations doc 3b, 13e |
| The narrator face per talk and its log | `FACELOG` rows | presentations doc 3c, 13, 13b |
| Heavy work on debil or the Mac, not the desktop | the standing rule | presentations doc 13d; `cpu_gate` for anything local |
| Play the finished file | `&.hq-apps/video-player-hq`: a queue, played IN its own window; an append-only `video_player_action.txt` (an `add` row) read by cursor; the drop handler is `ops/+x/video_player_op.+x` | `&.hq-apps/video-player-hq/README.md` |
| Score what the film proved | the concept-score meta report at the end of a harness presentation, the Laplace weight `(reward+1)/(reward+punish+2)`, bank entries for routing | presentations doc section 14; `&.widgits/_shared-lib/harness/bank-work/*.behavior.pdl`; section 17.4 here (same weight, prior 50) |
| The hosts | `#.desktop/ai_backend.pdl` (key=value hosts) and the LAN notes (debil at 10.0.0.16 by address, the Mac) | memory `reference-lan-hosts`; presentations doc 13d |

### 18.3 The recipe (DATA, next to the lesson; the lesson stores no video)
- `@.apps/<book>/tutorials.pdl` gets `VIDEO | id | lesson | lines file | face | est_seconds` rows. The recipe's STEPS are the lesson's own `STEP`/`OPEN` rows (one authority: the case is the tutorial, presentations doc 14 rule 1); there is no second shot list to drift.
- `tutorials/<lesson>.lines.pdl` holds `LINE | step id | english | japanese` rows (the same shape as rmmc `tutorial_narration.pdl`), so editing a sentence is a data edit and a re-render, no code.
- A **series** is an ordered `SERIES | id | title | lesson ids` row; the first series is the six office lessons ("getting around LyfeDesk"), the second is the rmmc lessons (sections 14 to 16).
- Cache key = a hash of the lesson file + its lines file + the recipe row. A changed recipe is a different key, so an old film can never be served for new words.

### 18.4 The make pipeline (stages and WHERE each runs)
1. **Film** (render machine): play the steps in the nested Xephyr mirror of the house with relay keys only; photograph after every step; append SCORE rows for every step the harness measured (section 17.4), so the film is also a test run. A step whose measurement FAILS stops the film and says which step (a film of a broken lesson is not made).
2. **Narrate** (render machine): Kokoro TTS per LINE, English voice, voice matched to the face, Japanese lines as subtitles (wrapped by hand every 17 characters: libass does not wrap Japanese, a lesson already learned 2026-11-29).
3. **Assemble** (render machine): ffmpeg; the face mirrored toward the text; captions; the closing slide is the generated concept-score report (18.7).
4. **Deliver**: the file is copied to ONE capped temp file on the user's machine (or streamed if a viewer exists), an `add` row is appended to the player's action file, and the player plays it. **Deleted when the lesson window closes** (decision below).

### 18.5 Preferred machine
A PREFERENCE (a user's choice that never changes an outcome), one row: `RENDER_HOST | debil | mac | this`, default debil, in a house settings file next to `ai_backend.pdl` (same key=value convention). If the host is unreachable the window SAYS so and offers "render here instead" (niced, behind `cpu_gate`, one heavy job at a time); it never silently falls back. A machine with no render host at all works but slowly, and the window shows the estimate before it starts.

### 18.6 Progress bar
The render job writes ONE small status file on the render machine (overwritten, never grows): `stage=<film|narrate|assemble|deliver>`, `pct=<0..100>`, `eta_s=<n>`, `msg=<one line>`. Stage weights are MEASURED on the first renders, not guessed (placeholders 40, 30, 25, 5). The lesson window polls it through one op (an ssh read, no shell string from data) every two seconds and rewrites its `state/ui.txt`; the renderer re-reads it. The right-hand column (section 17) shows `Watch` -> a text bar, the stage, the ETA and a **Cancel**; the lesson text stays readable while it renders. A cancelled or failed render leaves no partial file on the user's machine.

### 18.7 Scoring and the meta report
Every measured step appends SCORE rows (same file, same weight as 17.4). The film ends with a generated report slide per presentations doc 14 rule 3: the case and its checks, the sabotages caught, the concept weights (Laplace) of the concepts the lesson touched, where it ran, the wall time, and what is NOT covered. Until `presentation_meta_op` exists (documented there as not built) the slide is built from `tutorials concepts` and the harness verdict, and says so. Only harness-measured numbers appear.

### 18.8 Build order (each step ends with a harness verdict that can fail)
| Step | Done when |
|---|---|
| P0 data | `VIDEO`/`SERIES`/`LINE` rows parsed and validated by a verb (`tutorials videos`), a case with refusals (missing lines file, a step with no line, a language twice) |
| P1 one film | BUILT 2026-12-06 as `tutorial_film_op` (two films by 2026-12-07: t3_see and the Minecraft lesson l1_drive with 4 old real photos and 3 slides; end-to-end harness `tutorial_video_make`) (frames, narrate, assemble, deliver, make) and run on the Mac for lesson t3_see (28.6 s, in XO dec-6; case `tutorial_film` 25). NOT yet: played in `video-player-hq`, narrator face, report slide, a live-window film |
| P2 status + bar | the status file and the window bar; a case that fakes a status file and checks the bar text; a cancel test |
| P3 deliver + cache | one capped temp file, deleted on close; a case that proves no file is left after close and after cancel |
| P4 host preference | `RENDER_HOST` honoured, the unreachable-host message, the local fallback behind `cpu_gate` |
| P5 series + report | the six office films, the generated report slide, the concept weights shown after |

### 18.9 Open decisions (recommendation first) and risks
1. **Storage**: delete the temp film when the window closes (recommended: nothing accumulates), or keep the last N MB on the render host keyed by the recipe hash so a second viewing is instant (the render host's disk, not the user's). Recommendation: the render host keeps the film by cache key (capped, oldest removed), the user's machine keeps nothing.
2. **Default host**: debil (recommended, already the heavy-work host) with the Mac as the second choice.
3. **First series**: the six office lessons (recommended: they exist and are measured) before the rmmc series.
4. **Narrator**: one consistent narrator face and voice per SERIES (recommended for learning), the random-per-deck rotation kept for presentations (owner 2026-11-23, "just for fun"); voice always matches the face (13e).
5. **Risks, NOT verified**: debil reachability and ssh keys from the user's machine; the freshness of the debil house mirror (a stale mirror films an old UI); TTS time on a weak machine; a Windows user's render host; whether the player plays a file that was just copied; the licence of the faces sheet. A human reviews every face and voice choice.

### 18.10 Owner decisions 2026-12-06 (later) and the build slice they fix
- **Tutorials are the primary artifact; a video is DERIVED from a lesson's own steps** ("moving away from raw video presentations and synergizing them with tutorials"). No video has a shot list of its own: the lesson is the recipe (18.3). Raw decks stay only for presentations that are not lessons.
- **Output location is part of the recipe and the user designates it (owner 2026-12-06: "in .pdl is fine or arg / cli-io, as many options is good")**: three places, the later wins: the `VIDEO` row `out` column (`-` = none, `XO`, or any absolute folder), a command-line `--out <dir>` (`tutorial_video_op dest`, BUILT, case `tutorial_video`), and a text field of the lesson window that passes the same argument (NOT built). `out = XO` means a COPY is delivered to `/home/no/Desktop/github/work/XO/<month>/<day>/` as `0.<name>.mp4` (docs and media only, XO rules unchanged; never overwrite an owner file without `--force`). The narration mp3 and the report slide go beside it.
- **A "Make video" row in the lesson window** (beside Watch) runs the make pipeline once and honours `out`; Watch plays the cached film. NOT BUILT: today there is no such button (checked 2026-12-06: only the hand scripts `live-walk.sh` and `film-make.sh` exist).
- **Pipeline test film (owner: "we will still generate a video to test the pipeline")**: the first film is the rmmc lesson of 7 steps (take walk jump mine pick place reset), made by P0 + P1 + the `out = XO` copy, so the pipeline is proven BEFORE the survival steps (slice H4: eat, sleep, die, pick up) are added; a second film of the extended lesson follows. Done when: the case for `tutorials videos` passes with its refusals, the mp4 exists on the render host, `ffprobe` shows its duration and streams, a frame is OPENED and looked at, the XO copy has the same sha256 as the render-host file, and the report says what was NOT covered.
- Build order unchanged (18.8); this addendum only fixes what P0/P1 must include: the `out` column, the XO copy, and the Make-video row.

## 19. The SHOOT stage, run live on the rmmc editor (2026-12-07, for the next agent on Minecraft parity)

What RAN: `tutorial_shoot_op` (plan, collect, run; harness `tutorial_shoot` 13/13) drove the real rmmc editor and produced 7 real photographs; the film is `XO/32.Dec/dec-7/0.rmmc-1-drive-asa.mp4` (32.2 s). Recipe that worked:
1. Launch: `cpu_gate <house> run <label> -- sh @.apps/rpg-edit-hq/button.sh run` (opens on the LAST book, e.g. doom: Grok's work, do not drive it). Wait about 20 s, then read `bv_session=` from `@.apps/rpg-edit-hq/board/state/ui.txt`.
2. Switch book and page like a person: `sh @.apps/piececraft-hq/ops/pchq_board_action.sh <session> load-map rmmc`, then `... desk rmmc-alpha`, then `@.apps/rpg-edit-hq/ops/+x/rpg_edit_hq.+x play`, then `desk rmmc-alpha` AGAIN (the driver follows the desk named after it starts; the first `desk` alone left its seat rows in `ledger.txt`).
3. Back up `@.apps/rpg-edit-hq/state/games/rmmc/game/ledger.txt` and `ledger_alpha.txt` first; the ledgers are append-only, so every shoot leaves rows (SEAT rows at least). Say so in the report.
4. Stop only your own pids by exact number (rpg_edit_hq, rmmc_driver, the board's khtpm_core_render, pchq_board_projector, bv_render_3d); never a pattern kill.

TRAPS found (each by a real run):
- **Which character is selected decides who `]` drives.** After `desk` the left list can show `> ava (not controlled)`; the director's `SEAT | human` verb and the `]` key then act on ava, and arrow keys only move the camera and selector (HUD `pos` changes, NO `MOVE` rows in the ledger). A HUD `pos` change is not proof Asa moved: read the ledger for `MOVE | asa`.
- **Selecting Asa works with a click on the left list cell** (`SHOT ... | click:90,275 | ...` in a 1365x934 window capture; verified: the HUD then reads `asa (not controlled)`, i.e. selected). The `plan` op does not yet emit this click, and after it the `]` seat toggle still did not take in my last run (HUD stayed `Press the ] key to drive Asa. 1/7 press ]`; the ledger ended `SEAT | asa | harness`). OPEN: order of SEAT verb, click and `]`; likely the SEAT row should come after the click, or step 1 should send the real `]` key (`xkey:bracketright`) instead of `none`.
- **Step 2 "refused: step up 3"** in the first shoot: the Right walk hit a 3-block rise; Left from the spawn cell looked clear but is UNPROVEN because of the selection trap above. The lesson HUD counts `moves` from the ledger, so "2 of 5" after the shoot was the old 2026-11-25 count.
- A scene check needs the ledger and a PNG; the HUD text alone fooled me twice.

Next steps for parity work: teach `plan` to emit the select-asa click and the real `]`; choose a walk direction with 5 open cells; add a case that fails when a shoot leaves no `MOVE | asa` rows; add a FACELOG row per film (done for 0.rmmc-1-drive-asa).

**Update 2026-12-07 (second live try): the left-list click is a TOGGLE, not "select asa".** I added a `pre` SHOT (`click:90,275`) to `plan`; on a fresh launch it left ava driven: the ledger got `SEAT | asa | harness`, `asa human`, `asa harness`, `SEAT | ava | human`, then every `MOVE`, `MINE`, `DAMAGE` row was `ava`. The click cycles the selected character, so it selects Asa only when ava was selected. I reverted the `plan` change (the shipped op and case `tutorial_shoot` 13/13 are as in bf42e5072) rather than ship a click that is right half the time. To make this deterministic the shoot must READ the selection first (the HUD line `asa (not controlled)` / `> ava`, or the `Pals` ledger) and click only when it says ava, or the director needs a `select asa` verb. Also open: whether `SEAT | human` (rmmc_verb) and the `]` key are two different switches (the verb writes the ledger, the key is what the lesson HUD checks). Rule for parity work: after ANY shoot, grep the alpha ledger for `MOVE | asa` and `MINE | asa`; a film whose rows say ava is not a film of Asa.

**Update 2026-12-07 (third live try): the feed row is not the selection.** `rmmc_director` now has an act `selasa` (click the left list cell only when `party_0_label` in `@.apps/rpg-edit-hq/state/game_ui.txt` names ava). Live: the director logged `selasa: first party row not ava -> none`, yet every `MOVE`/`MINE`/`PLACE` row afterwards was `ava`. So `party_0_label` is NOT the selected character. The HUD cell itself (`> ava`, captured in the window PNG) was the only thing that ever showed the truth. OPEN: find the real selection source (grep the driver for what the cell click writes) before another live try; until then verify with `MOVE | asa` rows and do not trust `selasa`.

## Owner wishes for Minecraft parity, not built (2026-12-07)
- **Clouds:** white/clear voxel clouds in the sky, above land and water especially (owner, mid-session). Design-choice test first (D-log row): clouds are scene data drawn by the shared 3D engine for 2D/3D parity (`feedback-3d-must-have-2d-parity`), not a per-game branch; they must not block the camera or the picking ray.
- **Clouds, owner rule (2026-12-07):** "ultimately the clouds will evolve to be real, so use concept banks". So every cloud behaviour hangs on a concept row (`@.apps/rmmc/concepts.pdl`: water vapor, evaporation, condensation, cloud, wind, precipitation, all PLAN) and any non-physical step is labelled GAME CONVENTION with the row that will replace it (AGENTS.md route: "every verb models a real process"). First cut: static white voxels at one altitude over land and water; then vapor from water cells, condensation, wind drift, rain.

**Update 2026-12-07 (fourth and fifth live tries): the selection is `possessed_id=` in `@.apps/rpg-edit-hq/rpg-edit-hq-pchq/pieces/xelector_01/state.txt`** (found by a read-only subagent, then checked: `rmmc_driver.c` line 269 reads it, `rig:asa` or `rig:ava`; the `game_ui.txt` party row is NOT it). `rmmc_director` act `selasa` now reads that line and clicks the left list cell (a toggle) only when it says `rig:ava`, then waits 1.5 s. RESULTS: (a) once the file said asa already, `selasa` did nothing and the lesson ran as Asa: `SEAT | asa | human`, then `MOVE | asa` rows (the first honest Asa rows). (b) on a launch that opened on ava the click DID switch the possession (`SEAT | asa | human` appeared), yet the next 7 `MOVE` rows still said `ava`: the actor of a MOVE lags the possession. OPEN: wait until `MOVE`s follow, or read `possessed_id` again after the click and wait for `rig:asa` (a poll loop, not a fixed sleep) before the first step. Walk directions measured as ava from 148,102: Up and Down gave 5 clear moves each; Left from 147..143 gave 5; Right from the Asa spawn (142,100) was blocked after 1 cell (`step up 3`), so use Left for the film's step 2 once the actor is Asa. Never hand-edit `possessed_id`: the click is the person's way, and the file is a projection the engine owns.

### 18.10 Story films with PHOTOS TAKEN BY THE HARNESS AT MAKE TIME (built 2026-12-08, D226; owner: "the harness drives, grabs the frame, builds the video when done; we do not ship mp4")
A recipe can be a story, not only a how-to. `tutorial_shoot_op scene <house> <scenes.pdl> <shots-dir> <app_dir>` takes one photograph per `SCENE | step | scene_shot args` row with `scene_shot.sh` (an OFFLINE render of a copy of the live board session; the live window is untouched), then `tutorial_film_op make ... --shots <dir> --fallback slides` turns steps with no SCENE row into text slides. Worked example: `@.apps/rmmc/tutorials/c1_sky.pdl` + `.lines.pdl` + `.scenes.pdl`, VIDEO `v_c1_sky` ("Clouds over the island", 8 steps, 79.8 s, English voice, Japanese subtitles, made on the Mac in about 2 minutes; XO `32.Dec/dec-8/0.rmmc-clouds-over-the-island.*`). Case `tutorial_shoot` (20) covers the verb with a stub shooter.
Traps found making it: (1) the `scene` verb defaults `SHOT_BIN` to the house's CURRENT engine, because a session's own engine copy predates new shaders and silently draws nothing (the engine report `sky_layer_on=` in `<png>.report.txt` proves which engine ran); (2) `scene_shot.sh` `edit:` used to write THROUGH a symlinked directory (`maps/rmmc` in the rpg-edit-hq pc-hq folder) into the LIVE desk's events.txt: it now copies each symlinked component into the scratch tree and refuses an edit whose real path is outside it (restored the live file byte for byte, md5 80c4f0317ece); (3) a text slide with key `-` prints a stray "- -" (open, cosmetic).

### 18.11 The WATCH button is wired (built and used live 2026-12-08, D226)
The lesson window (`&.hq-apps/tutorial-hq`) has a **Watch the film** button (TRY IT column, badge 5). `harness_menu_op tutorials show` hands the window `watch_args=<book> <video id>` (`- -` when the lesson has no VIDEO row); the button runs `tutorial_watch_op start <book> <video> <pkg> <house>`, which refuses IN WORDS in the window (no film, no render machine, a job already runs) or starts ONE worker through `kh_spawn.sh` under `cpu_gate`. The worker: photographs the real board (`<lesson>.scenes.pdl`, `APP` row + `SCENE` rows), frames, narrate on the render machine, assemble, deliver, then opens the in-house player when it is not running and plays the film. The window's status line shows `Film: [###-------] 30%  <stage text>` at every stage (seen RAN); a status file `#.desktop/tutorial_watch/<book>.<video>.status` and a log are overwritten per run.
**Where the film goes:** the VIDEO row `out` field decides the export: `XO` (the default for the house's films) = a COPY in the owner's XO folder of the day (`XO/32.Dec/dec-8/0.<book>-<title>.mp4/.mp3/.script.md/.ja.srt`, never overwritten), `-` = none. The /tmp copy (`/tmp/tutorial_watch/`, one film, cleared before each delivery) is only what the player plays, and `/tmp` is used because the film op accepts only plain path characters (the house paths carry `#` and `&`). RENDER HOST is a per-machine PREFERENCE, `#.desktop/render_host.txt` (`RENDER_HOST=user@host`, git-ignored); with none the window says so and nothing falls back silently.
Built from this plan: P2 (status file + window bar; cancel NOT built), P4 (host preference, the unreachable-host message is the failed-stage line; the "render here instead" fallback NOT built). NOT built: deleting the /tmp film when the window closes (it is replaced by the next film), the generated concept-score closing slide (P5), the six office films. Cases: `tutorial_watch` (14: window arguments, refusals in words, a running job is not started twice), `tutorials` (30), `tutorial_shoot` (20), `tutorial_film` (68), `tutorial_video` (44). Traps found: (1) `pgrep -f video_player_manager` inside `system()` matches its own `sh -c` line (use `[v]ideo_player_manager`); (2) the lesson is in the OFFICE book (`pre-design`, the `?` list) because a book with its own `tutorials.pdl` would hide the office lessons; the clouds recipe lives next to the other office lessons; (3) the first relay click on a window button is often dropped: confirm by the status file, then retry.
