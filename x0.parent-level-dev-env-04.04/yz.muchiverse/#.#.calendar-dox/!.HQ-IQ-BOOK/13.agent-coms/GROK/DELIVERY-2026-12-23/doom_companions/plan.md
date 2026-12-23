# Doom companions: dog follows marine, duck follows dog

Scratch draft only. Nothing installed. Claims are READ unless marked GUESS. Nothing was RAN (no window, no compile).

## Reuse choice

Use a new pure op `follow_step` called from a Doom event page. Do not hard-code the chain into `doom_hangar_op.c` or `hangar_events_op.c` (D92).

Why this one, and not the others:

- Hai party order (HQ `02-architecture/HAI-AND-PALS-REUSE-AND-COMPATIBILITY-GUIDE-2026-11-24.md` items 10 to 12) is the left-bar roster: `SYSTEM|PetParty` slots, first living actor is the leader. It does not step a cell toward another actor. READ.
- `animal_op` WANDER (`@.apps/rmmc/ops/animal_op.c` header) steps N/E/S/W at random inside a radius of the spawn, hashed from id and turn. A companion must step toward a moving leader, so wander is the wrong verb. READ.
- Hangar events (`hangar_events_op.c` near the flight stretch) move a projectile along a shot, not a follower. READ.
- `monster_bake_op` (`@.apps/doom/ops/monster_bake_op.c` header) turns a glb spec into a `.vanim` plus `MODEL` and `CLIP | state | state` rows. There is no dog or duck glb in `@.apps/doom/models/monsters/` (those eleven files are the graded monsters). Do not bake a companion until a glb exists. READ.

Chain: one call with leader = marine and follower = dog, then one call with leader = dog and follower = duck. Two rows, one op. A third animal is another row.

## Assets (READ)

- Duck page mesh: `@.apps/anatomy/anatomy-pchq/pieces/system/maps/animals/duck/mesh.txt` is 10 lines (pos, scale 0.6, yaw 90, colour 240 210 60) plus `mesh.bin`. It is a fitted page prop, not a rig. Reuse the colour later. Do not point a hangar `MODEL` row at `mesh.bin`.
- Anatomy animals folder has duck, fox, horse, frog, and no dog. Fox `mesh.txt` is the same 10-line header shape (colour starts 220 120). Nearest quadruped prop, still not a rig.
- `@.apps/pets/pieces/dog/` is `methods.pdl` plus `event_pkg`. Methods open the event editor, a mock, and an inventory folder. No mesh.
- Hangar box rig shape to copy: `piececraft-hq/.../e1m1_hangar/rig_imp1.pdl`. `SCHEMA | rig | 2`, `PART`, `ANIM | idle | 2400 | loop`, `ANIM | walk | 800 | loop`, `STATE | 0 | idle`, `STATE | 1 | walk` and `STATE | 2 | walk`, `TRACK` sines. The `MODEL | demon-horned.vanim` block at the bottom is the baked monster (D258), not the box. Box clips are the `ANIM` rows. Baked clips are the `CLIP` rows.
- `.vanim` files that exist are the monster bakes only (`zombie.vanim`, `demon-horned.vanim`, and the rest under `@.apps/doom/models/monsters/`).

Drafts `rig_dog.pdl` and `rig_duck.pdl` in this folder are box rigs in that shape, idle and walk only. Part sizes and colours are GUESS. No `MODEL` line, because there is no vanim.

## follow_step (spec, not built)

One op. Inputs are integers: leader x, leader y, own x, own y, gap (cells, Chebyshev). Output is one line `x=<n> y=<n> clip=<idle|walk>`. It does not write a file.

1. If max(|lx-ox|, |ly-oy|) <= gap, print own cell and `clip=idle`.
2. Else step one cell on the axis with the larger absolute delta (tie: step x). Sign follows the leader. Never step more than one cell.
3. Print the new cell and `clip=walk`.
4. Exit 0 on four integers plus gap >= 0. Exit 2 on usage. Exit 3 if gap is negative.
5. The event page appends the MOVE row. The op never appends.
6. Dog page calls it with the marine cell. Duck page calls it with the dog cell from the row just written, so the duck does not use a stale dog cell.
7. Floor test stays in the event page (refuse a W cell, keep the old cell, still idle). The op itself is pure.
8. Gap 1 means the follower stops on a neighbour. Gap 0 means it steps onto the leader cell. Doom should pass gap 1 for the dog and gap 1 for the duck.
9. Same inputs always print the same line (no clock, no random).
10. Clip name is only idle or walk, matching the two ANIM rows.

Harness cases the op needs once it exists:

- `stay`: leader 5,5 own 6,5 gap 1 prints `x=6 y=5 clip=idle`.
- `step`: leader 8,5 own 5,5 gap 1 prints `x=6 y=5 clip=walk`.
- `chain`: dog step from marine, then duck step from that dog cell, both gap 1. Duck must not land on the marine if the dog has not.
- `tie`: equal |dx| and |dy| steps x, not both.
- Negative control: the stay case with leader x changed from 5 to 9 must print `clip=walk` and a different x. A harness that still expects idle has failed.

## Stow and summon (design only)

Do not build this.

A companion is either ON the board or STOWED. One ledger row per change: `STOW | <id> | <who>` or `SUMMON | <id> | <x> | <y>`. The board piece is a projection of the last row. Stowed means no piece and no follow call. Summon places the animal on the leader's gap-1 neighbour (the same `follow_step` with gap 0 is wrong: that would share the leader cell) and the next tick resumes follow. Inventory is a list of stowed ids, derived from those rows, not a second file. The pets dog `METHOD | Inventory` opens a folder. That is a file browser, not this ledger. Do not copy it.

## claude note 2026-12-23 (owner: "fox is fine")
The DOG is a FOX. Look: orange `220 120 40` (anatomy `animals/fox/mesh.txt`), duck yellow `240 210 60` (`animals/duck/mesh.txt`). Both anatomy models are real free meshes fitted to a 128-cell page grid (`mesh.bin` ~1.9 MB), which a moving entity cannot use today (entity model grid cap `BV_GPU_MDL_DIM 32`, see the monster render levels doc section 5). So the FIRST version is the box rigs in these colours (idle and walk), the rig file named `rig_dog` stays the id; the real fox/duck shapes arrive with the triangle form (decision D276). Install step: set the `RIG | ...` colours in rig_dog.pdl to 220 120 40 (body, with a lighter 240 220 190 chest if wanted) and rig_duck.pdl to 240 210 60.
