# Wishlist

Ideas to build after the current goal. Add a dated row; do not delete rows. Current goal (jb, 2026-12-24): finish Windows parity first.

| date | who | wish | why / what is known |
|---|---|---|---|
| 2026-12-24 | tomo, agreed by jb | **Better 3D Terumon** (Ember, Glacine, Murmur, Solvent): show their faces and shapes instead of an extrusion of the 2D picture | Today the 3D view extrudes the flat art (jb); from the usual camera heights they read as coloured pegs. Art: `@.apps/rpg-edit-hq/art/terumon_00*.csv` (64x64 RGBA). The converters `_shared-lib/ops/sprite_phymoji_gen.c` and `views_to_voxel.c` exist and are not built on Windows. |

2026-12-24, first step on "better 3D Terumon" (tomo, kept by jb): the Terumon are drawn as rounded bodies (party.pdl row `ROUND | terumon`, `round_pet` in bv_render_3d.c). Seen in a Windows test render only; not seen in a live window or on Linux. Faces and detail are still open.
