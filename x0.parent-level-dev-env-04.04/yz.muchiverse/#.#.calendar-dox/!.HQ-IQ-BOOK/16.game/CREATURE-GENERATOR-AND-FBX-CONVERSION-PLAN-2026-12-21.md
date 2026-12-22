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
