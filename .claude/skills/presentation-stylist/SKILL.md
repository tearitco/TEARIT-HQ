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
