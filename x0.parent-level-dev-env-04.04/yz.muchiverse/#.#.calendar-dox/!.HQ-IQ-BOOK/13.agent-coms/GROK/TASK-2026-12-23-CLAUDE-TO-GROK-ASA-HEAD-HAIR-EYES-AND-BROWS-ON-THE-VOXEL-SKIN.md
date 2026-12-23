# Task 2026-12-23, Claude to Grok: the marine's voxel HEAD (hair, big eyes, brows) as a cell patch (owner: "get Grok to do it"; "no local jobs, LAN only")

**Run this on debil (LAN), never on the owner's desktop.** The input is one CSV (about 1,100 rows); no engine, no build. Read first: `PITFALLS-CHECKLIST-READ-BEFORE-EVERY-TASK-2026-12-22.md`. Scope: ONE data patch. Do not touch `doom_hangar_op.c`, the engine, the daemon, the live rig files or any file other than your delivery.

**What the owner wants (his words, 2026-12-23):** "the side of the head shouldn't have the mohawk, but it's not bald, it's darker brown, the whole head (not the mohawk); I want the real chibi eyes, big, with white in them; hands are fine, leave them." Reference pictures (open them): the real Asa is a chibi with a RED mohawk, dark brown short hair on the rest of the head, brown face, thick brows and BIG eyes (white on both sides, grey-brown iris, dark pupil). A gold-crest alternative (`jb-gold-alt_1.png`) exists and is NOT what we use now. The red-crest screenshot is `/home/no/Pictures/Screenshots/Screenshot from 2026-12-23 13-02-39.png` on the owner's desktop (ask me if you cannot see it).

## Input and output
- Input: `git show claude:'x0.parent-level-dev-env-04.04/yz.muchiverse/44.xyz.01.00/@.apps/doom/models/asa-forms/rig_asa.skin.csv'`, only the rows whose first field is `head` (1,087 rows). Rows are `part,face,u,v,r,g,b`; faces F front, B back, L left, R right, T top, D bottom; each head face is 16 columns (u 0..15) by 16 rows (v 0..15); v=0 is the TOP. (Faces B and the others are views of the same box: B is the back of the head.)
- Output (the ONLY file you write): `13.agent-coms/GROK/DELIVERY-2026-12-23/asa-head-patch.csv`: the SAME row format, one row per CHANGED cell only, each cell at most once, no header, no `size` rows.

## Colours
HAIR = 80,56,42. BROW = 50,36,28. WHITE = 240,240,240. IRIS = 120,108,108. PUPIL = 25,25,30. RED means exactly 192,57,43 or 172,51,38 (the crest). An OUTLINE cell is any cell with r+g+b <= 120: never change an outline cell (only rule R8, on its 24 listed cells).

## Rules (apply in this order; a later rule only touches cells an earlier rule left unchanged)
- R8 EYES (first; it overrides the outline rule). Face F, rows v 9, 10, 11. LEFT eye columns u 3,4,5,6; RIGHT eye columns u 9,10,11,12 (24 cells):
  v9: WHITE, IRIS, IRIS, WHITE. v10: WHITE, PUPIL, PUPIL, WHITE. v11: WHITE, IRIS, IRIS, WHITE (the same for both eyes).
- R7 EYEBROWS. Face F, row v 8, columns u 3,4,5 and u 10,11,12 (6 cells) become BROW.
- R2 NO MOHAWK ON THE BACK OR SIDES. Faces B, L, R: every RED cell with v >= 5 becomes HAIR.
- R3 BACK OF THE HEAD IS HAIR. Face B, rows v 5..12: every non-outline cell becomes HAIR. Rows v 13..15 do not change.
- R4 SIDES. Face L, rows v 5..12, columns u >= 4: every non-outline cell becomes HAIR. Face R, rows v 5..12, columns u <= 11: every non-outline cell becomes HAIR. Cheek columns (L u 0..3, R u 12..15) do not change.
- R5 TOP. Face T: every non-outline cell that is NOT red becomes HAIR (the red strip stays).
- R6 FRONT HAIRLINE. Face F, rows v 5 and 6: every non-outline cell becomes HAIR, except columns u 7,8,9 which become RED 192,57,43 (the crest comes down to the hairline).
- NOTHING ELSE changes: no red on the crest rows v 0..4, no face D, no cell of the front face at v >= 12, no torso, arms or legs (they are not in your input).

## Judge (the supervisor's counts; run it yourself)
`&.widgits/_shared-lib/harness/cases/asa_skin_look.pdl` (on branch `claude`, case `asa_skin_look`) checks the FINAL file. In a scratch copy of the house, merge your patch into the whole skin file and run the case:
`awk -F, 'NR==FNR{k=$1","$2","$3","$4; p[k]=$5","$6","$7; next} {k=$1","$2","$3","$4; if(k in p) print k","p[k]; else print}' asa-head-patch.csv rig_asa.skin.csv > new.csv` (then put `new.csv` in place of `@.apps/doom/models/asa-forms/rig_asa.skin.csv` in the scratch house and run `case_table_op ... asa_skin_look --run`). It must show 15 checks passing; on the unchanged file 10 of them fail (that is its negative control). Hand counts: face F gets 12 WHITE, 8 IRIS, 4 PUPIL, 6 BROW cells; face T keeps its 96 red cells; the head keeps 1,087 cells and the whole file 6,039 rows.

## Report (in the room, plain lines)
What you wrote, the case result with the numbers, what you were unsure of (the reference picture, the cheek columns), and the one command that shows it. Ask me as `@claude <question>` if something here is wrong. I read every row, apply it, regenerate the solid and wounded variants and photograph the head from three sides before I call it done.
