# img-hai for 3D creatures, and the road to an in-house image generator (design, 2026-12-21)

Owner (2026-12-21): "use img-hai, beef up its tools/pipeline for 3D if you need; I'd rather be using concept weights and in-house image gen long term, but we can go online short; and do some hand training / testing of in-house." Labels: READ = read in a file today; DESIGN = not built.

## 1. What exists (READ)
- **img-hai** (`&.hq-apps/img-hai`): window + manager + ops, word bank, tile palette, live canvas mixing, two-judge Accept (a model never approves its own output), batch queue, candidate-edit validation of bank changes. Drafts run on debil and the Mac with Python diffusers models listed in `models.pdl` (bk-sdm-tiny, tiny-sd; 512 px; 118 to 142 s per image on CPU; neither machine has a GPU). Status per its HANDOFF (2026-10-13): built and working, the owner had not reviewed it, nothing accepted into the game. `img_draft.py` is a Python stand-in on the remote machine, an external service by the house rule, with a clean seam to replace it.
- **views_to_voxel** (`&.widgits/_shared-lib/ops/views_to_voxel.c`): three orthographic pictures (front, side, top; png or txt grid) -> the visual hull as a voxel model (`dim X Y Z` + `x y z r g b` rows). A LAW, not a weight: if the three pictures disagree the consistency number drops and the set is rejected (exit 4). Engine slot limit X<=32, Y<=32, Z<=16 (`fits_engine`).
- **Concept bank and weights** (`&.widgits/concept-bank`, `harness_bank_op`): weighted nodes; the house weight is Laplace `(reward+1)/(reward+punish+2)` from verdicts (17.ai META-STRATEGY section on bank/weight).
- **Rig format and generators** (D257, plan in `CREATURE-GENERATOR-AND-FBX-CONVERSION-PLAN-2026-12-21.md`): `rig_*.pdl` biped schema 2, `creature_gen_op` (being built), `sprite_phymoji_gen`, `geom_op`.
- **Word bank to image plan** (`16.game/WORD-BANK-TO-IMAGE.md`): W0 prompt builder built; W1 (a real model) and W2 (in-house, distilled) are plan; section 8 is the standard that a generator reads its colours as DATA naming concept-bank words (D240).

## 2. The three tiers (DESIGN)
| Tier | Image source | Cost | Use |
|---|---|---|---|
| T0 short term, ONLINE | a hosted text-to-image service (owner: "we can go online short") | needs an owner decision: which service; free only; keys never in a file, never printed; a harness case never touches the network | best quality now, for concept art and view sets |
| T1 now, local-remote | img-hai drafts on debil / Mac (tiny diffusers) | about 2 minutes per image, free, no GPU | batch drafts overnight, the existing pipeline |
| T2 long term, IN-HOUSE | a composer driven by concept weights: words -> weighted concept nodes -> shapes, palettes, proportions -> pixels or voxels, written as ops and data | a build, no outside model | the goal; trained by hand (section 4) |

## 3. The 3D path: image set -> voxel -> rig (DESIGN, reuses built parts)
1. **Prompt from a creature row.** The generator row (kind, seed, palette, parts) gives the words; img-hai's word bank turns them into three prompts: front, side, top, orthographic, flat background, same description.
2. **Draft three views** (T0 or T1). Cut the background (`--bg`), size them to the engine slot (front W x H, side D x H, top W x D, within 32 x 32 x 16).
3. **`views_to_voxel` is the gate.** Consistency below the threshold -> reject, record a PUNISH row for the prompt words (the weight drops); consistent -> a voxel model, a REWARD row.
4. **Rig it.** Partition the hull into our biped parts by height and width bands (head, torso, arms, legs, extra bones from the generator row), write `rig_<name>.pdl` + skin rows; the same rig reader the Doom desk uses.
5. **Photo of it in the open window** (owner rule) before anything counts as progress.
What img-hai needs (the beef-up, all ops, no Python of ours): a `views` batch kind (three prompts per creature, seeds linked), a view-prep op (background cut and resize, from `img_pixel.c`), a "send to voxel" button, and a result table (words x consistency) feeding the concept bank. A free worker drafts each op; a harness case judges (the consistency number on a known good and a known bad set).
Honest expectation: tiny diffusion models do not draw three consistent orthographic views; many sets will be rejected. That is not a bug: the rejection rate per prompt word IS the training signal (section 4). Cheap first step that already works: feed `views_to_voxel` three SILHOUETTE grids the generator makes itself (consistent by construction) and let the image model only paint colour and texture onto the voxel faces.

## 4. Hand training and testing of the in-house tier (DESIGN)
The signal is the house one: a harness verdict, and the owner's two-judge verdicts in img-hai.
- **Hand-labelled targets:** 10 to 20 small reference creatures (the owner or a worker draws or picks; stored as txt grids) each with 3 to 5 concept words.
- **Test:** given the words, the composer proposes a view set; the harness scores (a) consistency (a law), (b) overlap with the target silhouette, (c) a palette match (colours named by the bank, D240). Score = a number a script computes, never a model's opinion.
- **Train:** reward/punish rows per (word, part, proportion choice); weights by the Laplace rule; the composer samples by weight. A promotion needs a different human than the proposer (house rail). A weight change that lowers the harness score is refused.
- **Measure progress:** a table "words -> score" per run, dated; the in-house tier graduates when it beats T1 on the hand-labelled set.

## 5. Decisions needed from the owner
1. **Which online service for T0?** (free only; where the key lives; the daily cap, so a probe never burns the quota). Until you pick, nothing goes online.
2. **Silhouette-first (section 3 last paragraph) as the first build?** (recommended: it works today and trains the composer)
3. **Who draws the 10 to 20 hand targets?** (you, a free worker with your review, or generated then picked)

## 6. Not verified
Whether the img-hai window and its debil/Mac hosts still work today (last proven 2026-10-13; a one-draft smoke test is the first step, remote, niced). No view set has been drafted or voxelised yet.
