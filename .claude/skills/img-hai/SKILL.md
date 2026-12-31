---
name: img-hai
description: Use when a speaker, desk or character needs a portrait face (144 x 144) or any other picture for the house, and you are tempted to call an image model or an outside service. img-hai is the house image studio; this says how to make a face from parts with no model, what it cannot do, and the next steps toward other image types.
---

# img-hai: faces and pictures in the house (no tokens, no outside service)

## What it is

`img-hai` is the house image app, not a model. The window (`&.hq-apps/img-hai/`, x11-hq) drafts pictures from words on remote hosts (debil, the Mac). See `&.hq-apps/img-hai/docs/README.md` for that side. For a **face**, the house already has a composer that needs no model at all:

- **`img_face`** (`&.hq-apps/img-hai/ops/img_face.c`, built to `ops/+x/img_face.+x`). It reads a recipe of `CAST` rows, has the generator-hq composer draw each row from parts, and copies the 144 x 144 `face.png` to `<sprites>/<id>.face.png`. It never overwrites an existing face (`O_EXCL`; a second run prints `KEPT`).
- The composer is `@.apps/generator-hq/ops/+x/generator_cast_op.+x` (verb `cast`). Its parts: skin, hair style (`short long mohawk none masked clown`), hair, garment, trim, body (`0 slim, 1 normal, 2 broad`), mark. The row grammar is in `@.apps/generator-hq/events/gen_cast/cast.pdl`.

## How to make a face (the simplest route)

1. Add a row to `&.hq-apps/img-hai/faces/faces.pdl`:
   `CAST | <id> | <skin> | <hair_style> | <hair> | <garment> | <trim> | <body> | <mark>`
   Colours are `#rrggbb`. Pick them by eye from the speaker's own sprite (`~/.local/share/house-listener/sprites/<id>.png`). The `<id>` must be the sprite's name, because the face lands at `sprites/<id>.face.png`.
2. Run (paths are absolute in practice; the house root is `44.xyz.01.00/`):
   ```
   ./&.hq-apps/img-hai/ops/+x/img_face.+x  &.hq-apps/img-hai/faces/faces.pdl  <sprites dir>  <scratch work dir>  ./@.apps/generator-hq/ops/+x/generator_cast_op.+x
   ```
   Output: `WROTE <path> 144x144` or `KEPT <path>`. Exit 0 ok, 2 bad recipe or usage, 3 the composer refused a row (for example an unknown hair style), 4 a face is missing or not 144 x 144, 6 cannot write.
3. Open the picture (contact sheet: `&.hq-apps/img-hai/ops/+x/img_sheet.+x out.png 4 200 <files>`) and look. A picture nobody looked at is not proof.
4. Build the op once with `gcc -std=gnu11 -Wall -Wextra -Werror -Wno-format-truncation -O2 -o ops/+x/img_face.+x ops/img_face.c`. Binaries are ignored by git (`*.+x`).

Test: `&.widgits/_shared-lib/harness/cases/img_face.pdl` (9 checks: both faces written, 144 x 144, not the same picture, a second run keeps them, a row with no CAST is refused, a bad hair style is refused). Run it with `HOUSE=<house root> ./ops/+x/harness_case_op.+x cases/img_face.pdl` from the harness folder.

## Done so far (2026-12-31, start small)

- **boss** (Boss = SOL; sprite `boss.png`: silver hood and mask, blue suit, orange eye glow): `sprites/boss.face.png`.
- **lucky** (sprite `lucky.png`: purple hair, crimson and white clothes, red emblem): `sprites/lucky.face.png`.
- Both are in the house sprites folder (`~/.local/share/house-listener/sprites/`), not in git. They read as the sprites' colours at a glance; they are simple. The owner decides whether they are good enough.
- Not done: the other speakers that have no `<id>.face.png` (apprentice, buckingham, chaewon, emma, greybeard, hazel, iqa, jb, oz, orion, q0, qlu, tomo, zurg, and any chart desk without one). I did not check the org chart's desk list, so that list is a guess from the sprites folder. Add a row per id, run the same command, and look at the sheet.

## What it cannot do (read before you promise anything)

- It **composes parts**. It is not an AI image model. It cannot paint a new likeness, a real person or a new style. A face is only as good as the parts and the colours you give it.
- **No model weights were downloaded.** The owner's conditions: weights may be used only if they are small, licensed for this use, stored on jb@10.0.0.187 or the Mac (not this laptop, not git), and converted to human-readable text the way the house stores its own weights (tomom, IQABOD). I did not find a house precedent for that conversion in this session, so no weights are used. If one is adopted later, record name, source, licence and size here, and keep the converted text out of git unless it is ours.
- **Licence limits.** The parts here are our own shapes and colours (no RPG Maker assets). If you ever compose from `#.NNEST_ASSETS/rmmv-www-img/faces` or other RPG Maker art, do NOT publish those parts; keep them in the house only.
- Faces are 144 x 144, the portrait size the speaker windows use. Other sizes need a new op or a resize step.

## Next steps toward other image types

1. Sprites and tiles: `generator-hq` already composes character sheets (`cast`, `cast-sheet`) from the same rows. Use them for full-body art; `img_face` is only the head.
2. Pictures from words: the existing img-hai draft path (remote model, judge, accept) stays the route for free-form pictures. It costs remote time, not model tokens here.
3. Verification for any new picture type: a locked harness case with negative controls, plus a contact sheet opened by a person.

Related: `&.hq-apps/img-hai/docs/EXTENDING.md`, `&.hq-apps/img-hai/docs/OPERATIONS.md`, `@.apps/generator-hq/ops/generator_cast_op.c` (header).
