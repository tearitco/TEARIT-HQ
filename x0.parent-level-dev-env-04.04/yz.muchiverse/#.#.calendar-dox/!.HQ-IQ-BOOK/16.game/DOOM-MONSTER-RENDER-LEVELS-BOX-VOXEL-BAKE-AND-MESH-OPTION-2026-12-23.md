# Monster render levels: box rig, baked voxel, full triangle mesh (design, 2026-12-23)

Owner 2026-12-23: "i see the demon is rendered as voxel only; is this because we did not switch all things to the planet-charlie engine yet?", then "have an option to draw the demon as voxel or as full 'charlie' level triangle or whatever", then "oh, i thought it had a real monster design for it?". STATUS: FINDINGS AND DESIGN. Nothing here is built except what section 1 says exists.

## 1. What exists (READ and RAN today)
| Level | What it is | Where | State |
|---|---|---|---|
| L0 box rig | a biped of boxes (Minecraft proportions, D140), colours from a charset | `rig_<name>.pdl` (PART rows) in the page folder, `creature_gen_op` for generated demons | in use: imp1, imp2, asa |
| L1 BAKED VOXEL | a REAL monster mesh (GLB, textured) rasterised into a voxel grid with its animation clips (idle walk attack hurt dead) | `@.apps/doom/models/monsters/<name>.monster.pdl` + `.rig.pdl` + `.vanim` (D258, op `monster_bake_op`, `vanim_op`); 11 monsters: demon-horned, demon-flying, ghost, ghost-skull, orc-bruiser, pink-block-demon, pink-slime, skeleton, squidle-flyer, zombie, plus `src/` | built; the hangar `rig_demon_big.pdl` has `MODEL | orc-bruiser.vanim` (a test row: "delete these rows to get the old box figure back") |
| L2 TRIANGLE MESH | the GLB drawn as real triangles with its texture | nothing | NOT BUILT: the 3D engine (`bv_render_3d`) is a voxel ray-marcher; there is no triangle pass for creatures |
So the owner's memory is right (a real monster design exists) and so is the observation (it is drawn as voxels): the real design is baked INTO voxels at a fixed grid (the horned demon bake is `DIM 16 32 16`, 4167 vertices, 86 joints). It is not a missing engine switch: the planet pages use the same engine.

## 2. The option the owner asked for: a render level per creature
One data row per creature kind (the monster `.rig.pdl` or the page rig file): `RENDER | box|vox|mesh` and, for `vox`, `DIM | x | y | z` (the bake resolution). Cheapest first:
1. **Higher-resolution bake (no engine change):** `monster_bake_op` already takes a spec with `DIM`; a "charlie" level voxel demon is the same GLB baked at 32x64x32 or 64x128x64. Cost is the ray-march time per creature (measure; the weak CPU rule applies) and file size (the 16x32x16 horned bake is 55 KB; a 64x128x64 bake is about 64x bigger before compression).
2. **Switch per creature in data:** `RENDER | box` removes the MODEL row (the old figure), `vox` keeps it. This is the rig-file toggle that already exists as "delete these rows", made a named row.
3. **True triangle pass (new engine work, design first):** rasterise the GLB triangles into the frame after the voxel march with a depth test against the voxel depth buffer, skinned by the same clip data. It is the only way to get real mesh quality, and the only part that is large; it needs the design-choice test (five questions) and a measured CPU budget before any code.
Design-choice test: one authority per fact (the creature's own file declares its level); modular (the level is data, the engine reads it); scalable (every creature, every game: Doom, civ, rmmc animals); long term (L2 is where the roadmap points for hero-quality characters); house shape (data row + a harness case that fails when RENDER names an unknown level). Recommend 1 and 2 now, 3 after a CPU measurement.

## 3. Owner decisions
1. Do step 1 first (bake one demon at higher resolution and photograph it next to the 16x32x16 one)?
2. ANSWERED 2026-12-23: every creature, and both forms are kept (section 4).

## 4. OWNER DECISIONS (2026-12-23, later the same day)
- Decision 2 is answered: **triangle meshes for ALL the enemies**, and "it is good to have both": every creature keeps its voxel form AND gets a triangle form; `RENDER | box|vox|mesh` chooses per creature (and later per player setting), nothing is deleted when a mesh is added.
- **The same levels apply to the player's marine** (the MakeHuman base mesh, `makehuman_right` in `models/SOURCES.tsv`, CC0): the marine rig (`rig_asa.pdl`, L0 boxes today) gets an L1 baked-voxel form and an L2 triangle form, chosen by the same `RENDER` row. This also serves the first-person arm work (D275 addendum 4): the real arm and weapon are parts of whichever form is selected, so the arm in first person is the same mesh or voxels as the body.
- Consequence for the plan: the L2 triangle pass is no longer optional or hero-only. It is a roadmap item that needs (1) the design-choice test and a CPU measurement on the weak machine, (2) a skinned-mesh path driven by the existing `.vanim` clip data or the GLB joints, (3) depth-correct compositing with the voxel march, (4) a harness case per level that fails on an unknown `RENDER` value. Step 1 (higher-resolution bake, photographed beside the 16x32x16 one) stays the first, cheap, no-engine-change step.

## 5. MEASURED 2026-12-23 (RAN) and a CORRECTION to section 2 step 1
Bakes of `demon-horned.glb` (scratch, niced, `monster_bake_op`): 16x32x16 (the shipped one) 54,852 bytes; **32x64x32 216,474 bytes (4x), 1.2 s**; **64x64x64 878,268 bytes (16x), 1.4 s**. The op bakes any grid up to 64 per axis in about a second, so bake time and file size are NOT the obstacle.
**The obstacle is the engine:** the GPU ray-march stores each model in a fixed local grid, `BV_GPU_MDL_DIM 32` voxels per side (`bv_gpu_raymarch.h` line 29, depth 16), and the horned demon is already 32 tall. So the 32x64x32 and 64^3 bakes do NOT fit; only x and z could go from 16 to 32 (a 2x gain in width, none in height). Section 2's "step 1 needs no engine change" was WRONG for anything above the current look.
Corrected order: (a) a 32x32x32 bake is the most the current engine shows (small gain, free); (b) raising the cap means raising `BV_GPU_MDL_DIM` and every shader array and per-slot memory with it (8x per model at 64: measure on the weak machine first); (c) the TRIANGLE pass (L2) avoids the grid cap altogether and is where the owner's "charlie-level" quality lives. Recommendation: go to (c) with a design-choice entry and a CPU budget measurement; do not spend effort on (b).
