# MakeHuman in the house: port to C (handoff, 2026-12-20)

Read this first if you pick up the make_clone human. It is written so a new session can continue without the chat.

## 1. What the owner decided (2026-12-20)

- "real morphs": the sliders must move the real MakeHuman targets, not a stand-in shape.
- Data: YES to fetching the `makehuman-data` 0.0.2 pack, into a scratch folder OUTSIDE the repo.
- Board: YES to a triangle-mesh path in the 3D shader (the current shader only draws boxes, voxel models and simple shapes).
- Code: convert to C; the JS in `makehuman-js-master` is the REFERENCE, not the shipped code.
- Film and YouTube: later. "Dont even worry about video till we are showing human on screen."
- The board currently shows planet alpha / earth-moth. The make_clone book must open in a NEW rpg-edit window. Leave earth-moth alone.

## 2. Where things are

| What | Where | Notes |
|---|---|---|
| JS reference (makehuman-js 0.1.2, AGPLv3) | `/home/no/Downloads/makehuman-js-master/` (also `makehuman-js-master.zip`) | Read-only reference. Its `src/js/human/*.js` is the logic to port. Not copied into the repo. |
| MakeHuman data 0.0.2 (npm `makehuman-data`) | `/home/no/Downloads/makehuman-data-scratch/` (tarball `makehuman-data-0.0.2.tgz`, unpacked in `x/package/`) | ~89 MB tarball. Licence: MakeHuman AGPLv3-derived (data); README says outputs are CC0. NOT committed. |
| make_clone book (options, pages) | `@.apps/make_clone/options.pdl` in the house, and the book folder in rpg-edit | Committed earlier as `f506e3ce5` (249 sliders, 20 measures, 37 poses, 68 clothes). |
| This handoff | this file | |

Re-fetch the data if the scratch folder is gone:

    cd /home/no/Downloads/makehuman-data-scratch && npm pack makehuman-data@0.0.2 && mkdir -p x && tar xzf makehuman-data-0.0.2.tgz -C x

## 3. Facts that are VERIFIED (measured 2026-12-20)

- `public/data/targets/targets.bin` = 144,604,584 bytes = 72,302,292 Int16 values.
- 1258 targets x 19158 vertices x 3 components = 72,302,292. Remainder 0. (The mesh has 19,158 vertices.)
- Layout: target j, component i at `targetData[i + j*m]`, with `m = 19158*3`. Values are Int16.
- Target order: the sorted list of paths. The paths are the keys of `src/json/targets/target-list.json` (1258 `.target` paths, e.g. `data/targets/macrodetails/african-female-young.target`). Sort them, and the sorted index is the binary index. (JS: `targets.js` line ~229, `paths.sort()`.)
- Blend (JS `targets.js` `applyTargets`, ~lines 272-327): `dVert[i] = sum_j w_j * targetData[i+j*m]` (only where `w_j != 0`), then each vertex is `reference + dVert*1e-3`.
- The JS assertion `sum(targetData[3m .. 4m]) === 2952` is a free TEST ORACLE: the sum of target index 3 must equal 2952 (CORRECTED 2026-12-20: an earlier note said index 1; measured sums are index 0 = -462367, 1 = -490787, 2 = 382035, 3 = 2952, 4 = -3900, all by an independent node sum). Any C reader that reads the bin differently fails this.
- Base mesh: `public/data/models/human_full_size.json` is a three.js-style JSON (vertices, faces, uvs, normals).
- Gender: 0 = female, 1 = male (JS `factors.js` `setGender`, lines ~194-212). The JS starts at 0.5.
- The package has NO `.target` text files, only the compiled `targets.bin`. The `.target` text files are not needed.

The house has NO MakeHuman data. The 10 `*.target` files found in the house are unrelated harness proofs (`%.harnesses/harnecient-fsm/proof/...`). Do not use them.

## 4. What is NOT done

- No C code yet. Nothing committed for the port.
- The macro rule (gender, age, weight, muscle, height, race -> the macrodetails target weights) is not ported. Read `factors.js` `_setGenderVals` and the macro code in `human-modifier.js` (920 lines).
- The board has no triangle-mesh path. The shader (`&.widgits/board-viewer/ops/bv_raymarch.frag`) only draws boxes, voxel models and analytic shapes. Adding a triangle path is engine work and must follow the 3D-parity rule (one scene, 2D and 3D).
- The female default is not on screen. The earth board is still in front of the user.
- No harness case yet for the reader or the blend.

## 5. Plan (in order; each step ends in a check)

1. `makehuman_op` reader (C, in `@.apps/make_clone/ops/`): read `targets.bin` with `fread` into a buffer of `int16_t`, read the sorted path list, and expose `blend <weights-file>` that prints the mesh. CHECK: `sum(target 3) == 2952`.
2. Mesh export: base mesh JSON -> the blend -> an OBJ or a flat binary the board can read. CHECK: vertex count 19158; a zero-weight blend equals the base mesh.
3. Macro port: `factors.js` gender/age/weight/muscle/height/race -> target weights. CHECK: gender 0 gives the same weights as the JS (write the JS numbers as the fixture, computed by running the JS in a scratch copy).
4. Harness case `make_human` (pal + case .pdl + C ops, per house rules; NO Python, no new .sh).
5. Triangle-mesh path in the board shader, and a 2D projection of the same mesh (3D parity rule).
6. Open a NEW rpg-edit on make_clone, set gender 0, photograph (dump the window, open the PNG, describe what is on it).

Free workers: bounded drafts (the reader, the harness case) go to the free workers with the 2952 oracle as the judge. The engine shader stays with us.

## 6. Traps (seen in this session)

- Do not change `earth-moth` to show the human. Use a separate rpg-edit window.
- Do not commit anything under the MakeHuman data folder.
- Do not write any new Python. A stray `python3 -c` probe was run once while exploring; it did nothing, but the house forbids it.
- The make_clone book's 3D view stays empty until step 5 is done. A film of the sliders with no mesh change is not evidence of a body change.
- Check the board is on the make_clone book before a photo: the window title and the `book:` label, not the picture alone.

## 7. Open questions for the owner

- Licence of a C port: the JS is AGPLv3. The port is written from the logic, and the data stays under the MakeHuman licence. Owner said "yes" to converting; confirm this is accepted.
- AGENTS.md route table: a row for "MakeHuman / make_clone human" should point here. AGENTS.md must not be edited by an agent without the owner's OK, so the row is NOT added.
