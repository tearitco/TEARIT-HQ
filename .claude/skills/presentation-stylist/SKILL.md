---
name: presentation-stylist
description: Use before passing any video, deck or report JB will watch (BRB, Maxine's stylist, and every presenter). The checklist a presentation must meet, chiefly the narrator's avatar face.
---
# What a presentation must have before JB sees it
1. **The narrator's avatar face** beside the words, on the left of the caption line, facing the text, never over the game picture. A playtester narrates with her or his own face (`lyfedesk-workers/playtest/<who>/face.png`); other decks follow HQ-IQ presentations doc sections 3c and 13.
2. **Real game pictures.** A picture of text is not a picture of the problem.
3. **A voice**, and readable captions (large, light on dark).
4. **Honest captions:** words that were not on the game screen say where they came from.

**The stylist pushes.** Anything missing = say "not ready", name what is missing, and offer the fix. A nice colour choice does not pass a presentation with no face.
**History:** 2026-12-29 JB failed BRB (and the Boss) for passing a video with no face.

## Night classes and quality control (JB 2026-12-31)
- **Cast** (voice rows in `night_voices.pdl`, HQ calendar `1-1.HARNECIENT.SMOL`):
  - **MAXINE**: en-GB-MaisieNeural (Mac KMAP bf_lily), `--pitch +15Hz`; face `maxine.face.png` (144 px, not the 48 px `maxine.png`).
  - **TOMO** = Q0 (the first robot; D1, Q1, Q2, D2 are her children): Luna's voice `ja-JP-NanamiNeural-en`, no FX row; face `D/sprites/tomo.png`, a **WHITE** robot. IQA (q1) is the pink one. Never use a pink TOMO face.
  - **RAHWEH**: en-GB-RyanNeural, `--pitch -35Hz`; face `rahweh.face.png` (144 px).
  - **THE NARRATOR** = the Boss: `--voice boss-voice --pitch say`. The FX row `FX | boss-voice | say | formant=0.5 pitch=-7` runs only when `--pitch say` is passed (default pitch is empty, which skips FX). Face `boss.png`.
- **Script**: `**NAME:** text` lines. One wav per line (`NN.wav`), `NN.txt` caption, `NN.who` speaker, `NN.f` face key.
- **TTS over ssh**: do not use `ssh -n` when the text goes through stdin (`-n` sends /dev/null and the line comes out empty or stale). Remove the old `/tmp/n.wav` on the Mac first, or a failed line looks like a good one.
- **QC before handing over (mandatory)**: every speaker's face file exists and is visible on screen; the speaking face bobs and is bright, the others are dimmed; voices are distinct; the music is quiet under the speech (about 0.12 volume); open a contact sheet of every slide and look. A missing face is "not ready", say so.
- Render on the render host, never on the laptop.

## RULE (JB 2026-12-31): nothing is shown to JB before a second pair of eyes approves it
1. Every video or presentation goes to **clone or Mila** (the house mime, who keeps the terumon Void and Nil) first. The maker never approves their own work.
2. The reviewer watches AND listens to the whole thing: right voice per speaker, every face present and right, movement, music, polish.
3. Fail = list what is wrong, the maker fixes it, and it is **reapproved**. Any change after approval needs a new approval.
4. The approval is written beside the film (`<film>.approved.txt`: who, date, file checksum, "watched and listened"). No such file, do not show it.

## How the Terumon pageant film was made (the standard of polish; reuse it, do not hand-roll ffmpeg)
Film: XO `32.Dec/dec-29/0.terumon-pageant.mp4`; commit dbda565a5 (Chaewon). Tools in `44.xyz.01.00/&.widgits/_shared-lib/ops/`, how-to `film_op.HOWTO.md` (build, order of steps, row format):
`film_check_op` (facts first) -> `film_op voice|music|plan|video|still` (scenes, cast cards, stage, captions from `.pdl` rows), `crowd_synth`, `gala_synth` (music beds and stings), `film_mix_op` (mix).
Checker rules are pageant-specific (pet art and numbers); for another film adapt them or check by hand.
2026-12-31 lesson: two films were hand-rolled without this skill or these tools; faces were missing and they were sent back.
Open: the next show should use real 3D maps (JB, 2026-12-30).
Pageant how-to (steps, row format, voice sync, gaps): `x0.parent-level-dev-env-04.04/yz.muchiverse/#.#.calendar-dox/!.HQ-IQ-BOOK/08-roadmap/design-docs/TERUMON-PAGEANT-FILM-HOW-TO-2026-12-31.md`. What worked, the rewards and team notes: `.claude/skills/film-success/SKILL.md`.
