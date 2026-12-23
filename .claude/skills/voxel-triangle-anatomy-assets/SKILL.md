---
name: voxel-triangle-anatomy-assets
description: Use BEFORE building or changing anything about how a body, creature, animal or the marine LOOKS or what is INSIDE it (voxel skins, baked voxel monsters, triangle meshes, MakeHuman, the anatomy and animals books, injuries, bleeding, a "hollow" body). The house already has much of it; this is the map, the ops, the harness cases, the licences and what is NOT built, so you search nothing twice.
---
# Voxel, triangle and anatomy assets (map written 2026-12-23 after a miss: I designed injury layers WITHOUT searching and the house already had the anatomy data)

**Rule: search first.** `git log --oneline -i --grep=<word> --all`, then `find`/`ls` in `@.apps/`. Counts on 2026-12-23: anatomy 17 commits, voxel 218, makehuman 29. Full map with paths, ops and cases: HQ `16.game/ANATOMY-Z-ANATOMY-HALF-BODY-AND-ANIMALS-PLAN-2026-12-20.md` **section 8**. Design of the forms: HQ `16.game/DOOM-MONSTER-RENDER-LEVELS-BOX-VOXEL-BAKE-AND-MESH-OPTION-2026-12-23.md` and decisions D258, D260, D276 (+addendum), D279, D280 in `02-architecture/DESIGN-CHOICE-TEST-AND-DECISION-LOG.md`.

## The three forms (every creature and the marine keep ALL of them; data row `RENDER | box|vox|mesh`, not built)
1. **L0 box rig with a mini-voxel skin** (`rig_<name>.pdl` + `rig_<name>.skin.csv`; ops `rig_from_charset_op` (keys `skin_res_head`, `skin_res_body`, `skin_empty`, `hair_style` 0/1/2), `rig_chibi_op`, `skin_sheet_op`; `bv_rig.h`; case `rig_skin_res`). Honest limit: **hollow**, six painted faces per part.
2. **L1 baked voxel** (real GLB monster baked per frame: `monster_bake_op`, `vox_bake_op`, `vanim_op`, `bv_vanim.h`; 11 monsters in `@.apps/doom/models/monsters/`; any DIM up to 64 per axis, about 1 s). Cases `monster_bake`, `vanim`, `vox_bake`.
3. **L2 triangle**: the GPU shader draws ONE static mesh per page (`pieces/mesh_01`, `mesh.bin` from `makehuman_grid_op build`). An animated skinned triangle creature does NOT exist.

## Bodies and insides
- **THE SPACEMAN (a PILOT in the code)**: `@.apps/0_the_title_screen/ships_and_pilots_library.pdl`, rebel_pilot_male and imperial_pilot_female as layered BOX rows: skeleton, organs, outer body/muscle, flight suit (the circulatory layer job `mv_vessels` was never delivered). The template for injury layers (D280). Search by what a thing could be NAMED (pilot, crew, human, body, vessels), not only by the owner's word.
- **MakeHuman** (`@.apps/make_clone/ops/makehuman_*_op.c`, case `make_human`): sliders, clothes, CC0 base mesh, data dep `makehuman-targets`.
- **Anatomy** (`@.apps/anatomy`): Z-Anatomy male body (CC BY-SA 4.0, two NC parts), pages default / male_complete / female_complete / skeleton / muscles / organs / nerves; `anat_split_op`. **Animals** book: frog, `frog_inside` (Berkeley organ masks), horse, fox, fish, duck... ; `obj_fit_op`, `vol_mesh_op` (voxels to triangles) in `@.apps/connectome/ops/`.
- Today's health and blood: `vox_op` hp (D220), hurt flash, blood plate (D260, case `doom_blood`). **Injury layers are BUILT on the data side (D280, 2026-12-23)**: `anatomy_op` (depth and bleed rule, case `anatomy`), `anatomy_skin_op fill|wound|variants` (a solid body and wound craters as skin `core,` rows read by `bv_rig.h`, case `anatomy_skin`), `hangar_events_op` names a wounded body `rig:<id>~<layer>` (case `anatomy_events`). Regenerate the derived desk files after any skin change: `anatomy_skin_op fill <skin> <table> humanoid <out>` then `variants <desk> <rig> <table> <species>`. NOT built: bleed drops, baked-monster wounds (`.vanim` MODEL rows are voxel models, a skin variant does not change them), head and limbs, triangle caps. A layer thinner than one voxel cannot be drawn (fat at skin_res 2).

## Traps
- A window on an OLD engine draws a new mini-voxel skin garbled (it ignores `size,` rows and empty cells): reopen the window.
- Licence: anything derived from Z-Anatomy that is published carries CC BY-SA attribution; never publish the NC parts. The marine's base mesh is CC0.
- Anatomy is a male adult; the marine is chibi: a fit is needed (D280 open question a).
- Mechanics are ops called by event pages, depth of a wound is DERIVED from ledger `HURT` rows (no stored state).
- Never click a live game canvas to test (it fires the gun); test in a scratch copy on debil.
