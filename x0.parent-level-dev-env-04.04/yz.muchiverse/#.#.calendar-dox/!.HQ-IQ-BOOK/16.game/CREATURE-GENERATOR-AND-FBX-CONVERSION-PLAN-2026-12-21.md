# Creature generator, rigs in OUR format, and the FBX plan (2026-12-21)

Owner order: make our own generators; demons RIGGED and in OUR format; if FBX is used, convert it to the house format; prototype a demon with free workers and REUSABLE tools.

## 1. What exists (BUILT, harness case `creature_gen`, 52 checks)
`@.apps/doom/ops/creature_gen_op.c`: `creature_gen_op <seed> <kind> <out_dir> [kinds_file]` (default kinds file `@.apps/doom/creature_kinds.pdl`, found beside the binary).
- Writes `rig_<kind>_s<seed>.pdl`: the house biped rig, schema 2 (same PART/RIG/ANIM/STATE/TRACK rows as `rig_imp1.pdl`, D140), plus extra bone boxes: jaw, eyes, horns, a second arm pair (`arm2_r/l`), back spikes, tail. At scale 1 and bulk 1 the torso/head/arms/legs rows equal imp1's.
- Writes `creature_<kind>_s<seed>.card.txt` (key=value: seed, palette, eye, every axis, height, bones).
- Deterministic (own xorshift32, no rand/time). Axes: body scale, bulk, horn count/length, arm count (2 or 4), tail, spikes, 3 palettes (ember, bone, void), 4 eye glows.
- Refuses with exit 2 and writes nothing: unknown kind, missing AXIS/GEOM/PALETTE/EYE, min > max, bad args.
- NOT built: a `.skin.csv` (the rig uses flat RIG colours; `doom_skin_op` can paint a skin for the six imp/demon parts later). NOT proven: that the live engine draws a generated rig (no render was made; see the report).

## 2. Add a kind or a variation by DATA (no C)
Rows in `creature_kinds.pdl`: `KIND`, `AXIS | kind | name | min | max | int|float|pair`, `GEOM`, `PALETTE | kind | name | skin | dark | horn`, `EYE`, and `ANIM/STATE/TRACK | kind | ...` (`{L}`, `{L+0.025}` placeholders; tracks for absent parts are skipped). A new palette or eye colour = one row. A new kind with the same part families (a biped with horns, arms, tail) = copy the demon rows under a new kind name. A new part FAMILY (wings, a second head) is C in the op, and needs its case rows.
How a free worker drafts rows: give it the pack, the kinds file copy and TASK.md (HAND values: min, max, 3 palettes); judge by the case (ranges, refusals) and read every row. Rows only, never C for a kind.

## 3. Where the pictures come from (corrected 2026-12-21: a text-to-image pipeline DOES exist)
`&.hq-apps/img-hai` (window, `img_hai_manager.c`, ops, `models.pdl`, word bank; drafts run on debil and the Mac through `img_draft.py`, small SD-1.x models; docs in `img-hai/docs`: README, HANDOFF section 2 status table, USER-GUIDE, EXTENDING). Status per HANDOFF (2026-10-13): window, drafts, batches, two-judge verdicts proven; image quality limited (a wheel works, many parts do not); the owner has judged none. Also `16.game/WORD-BANK-TO-IMAGE.md` and the reference `#.ref/2.diffusion.fast.../#.real-diffusion.md`; decision D257 states this. I did NOT run a draft (remote machines, quota).
The path: img-hai makes CONCEPT images and palettes -> a human pick feeds a generator ROW (a PALETTE row from the image's colours, proportions, the part list) or a future converter -> house rig rows. An image cannot be rigged itself. "House generators" today: `creature_gen_op` (rigs), `sprite_phymoji_gen`, `worldgen_op`, `doom_skin_op` (skins), img-hai (concept art).

## 4. FBX / OBJ to the house rig: NOT BUILT, the plan
1. Read the file in C (ASCII FBX or OBJ + a bone list; binary FBX needs a parser, or convert once with an outside tool to glTF/ASCII).
2. Map source bone names to our parts by a DATA table (`mixamorig:Head` -> head, `LeftArm` -> arm_l, extra bones -> extra parts with an attach bone).
3. Per bone compute a box: size from the bone-weighted vertex extent, pivot at the joint, pos relative to the parent, scaled so the stack height matches a stated block height (1 block = 16 px, 32 px = 1.8 blocks).
4. Write `RIG` colour rows (average vertex colour or texture sample per part) and PART rows in schema 2; reuse the ANIM/STATE/TRACK rows from `creature_kinds.pdl` (our walk/idle are sine swings of limbs, not the FBX clips).
5. A case compares the output to a HAND file; the live engine draws it (one photograph).
To decide first: which bones we keep (a box rig loses fingers, cloth); whether FBX animation clips are converted (needs keyframe sampling per part) or replaced by our tracks; licence of any downloaded model (owner: ignore for the prototype); a MakeHuman/anatomy body (`MAKEHUMAN-C-PORT-HANDOFF-2026-12-20.md`, in progress) as a LATER source of bone placement, not a dependency.

## First-person hand and held weapons (owner 2026-12-22)
The first-person view should show the player hand holding the gun. TODAY the engine draws it from boxes (`bv_draw_hand`, camera mode 1, `<window root>/pieces/system/held.txt`: item, shape, skin, sleeve); an empty hand is acceptable when nothing is held. LATER (owner decision): the arm comes from the **MakeHuman anatomy** body (rigged, our house rig format, D140) and the guns are **real downloaded gun models** converted at the border (FBX/OBJ to house format, D257), replacing the box-built viewmodel. Until then do not spend time polishing the box hand. A held item must be written to EVERY window root that shows the book (fixed in doom_event.sh write_gun 2026-12-22; an editor window opened second is an instance with its own root).

### BUILT 2026-12-22: a real gun model in the hand (first step of the swap)
1. Downloaded CC0 models (33, Grok, manifest with source, author, licence, sha256; 12 of 15 source pages spot-checked as CC0 by Claude): kept OUTSIDE the repo, only the converted boxes and `@.apps/doom/models/SOURCES.tsv` (attribution) are committed.
2. `@.apps/doom/ops/obj_boxes_op.c` (drafted by a free worker, read by Claude; harness case `obj_boxes` 13 checks): `obj_boxes_op <in.obj> <out.pdl> [--grid N] [--length F] [--rgb r,g,b] [--flip]` voxelises the surface and merges it into `BOX | x0 | x1 | y0 | y1 | z0 | z1 | r | g | b` rows (longest axis = barrel = z). Put the result at `@.apps/doom/models/guns/<name>.boxes.pdl`.
3. `held.txt` gets `model=<name>` (doom_event.sh gun writes `model=m1911` for the pistol): `bv_draw_hand` (bv_render_3d.c) draws those boxes instead of the hand-built gun; no file or no line = the old boxes (negative control photographed). Photo: XO dec-22 `0.claude-doom-real-m1911-model-in-hand.png`.
4. NEXT: convert the other weapons (rifle AK-47, shotgun, RPG-7, knife, grenade) the same way and add their `model=` rows; colour per part (the converter paints one colour); a muzzle position per model; then the MakeHuman arm replaces the box arm. If a muzzle points backwards use `--flip`.

### BUILT 2026-12-22 (second step): a MakeHuman ARM in first person
`held.txt` may carry `arm=<name>`: `bv_draw_hand` draws `@.apps/doom/models/arms/<name>.boxes.pdl` in the arm frame instead of the skin and sleeve blocks (sleeve colour on the shoulder half, skin on the hand half, cross-section scaled 1.5 so it reads). `makehuman_right.boxes.pdl` = the neutral MakeHuman base body (`makehuman_mesh_op obj <human_full_size.json> - out.obj`, needs the published dep `makehuman-targets` or the scratch copy), right arm cropped as the vertices with x > 2.4 (a scratch one-off, NOT yet an op: make an `obj_crop_op` before the next body part), run through `obj_boxes_op --grid 44 --length 0.66`. doom_event.sh gun writes `arm=makehuman_right`. Seen on screen: a hand with knuckles gripping under the pistol. NOT yet good: only the hand half is on screen (the shoulder end is below the frame), no fingers wrapped round the grip, one skin tone, the crop is by a coordinate threshold and not by the rig bones.
