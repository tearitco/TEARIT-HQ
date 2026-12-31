---
name: office-video
description: Use BEFORE making any office or team video (the office party, the org chart in motion, a 2D or later 3D scene with speech bubbles). The framework: scene rows in a .pdl file, the office_film_op renderer, house voices and music, the render host, the review rule, and the traps found on 2026-12-31.
---
# Office video (2D now, 3D later)

**What it is:** a scene is a `.pdl` file of rows (actors, props, walks, speech bubbles, thoughts, gestures, camera, titles, music). `&.widgits/_shared-lib/ops/office_film_op.c` draws every frame (its own rasteriser, FreeType text, rgba sprites), mixes the speech and the music, and pipes the frames to ffmpeg. No Python, no shell script in the repo. Reference scene: `@.apps/office-video/scenes/party-test.pdl` (the 2026-12-31 New Year's party test, about 112 s).

## Files
| What | Where |
|---|---|
| The renderer (2D) | `&.widgits/_shared-lib/ops/office_film_op.c` (header = the row reference) |
| The scene (data) | `@.apps/office-video/scenes/<name>.pdl` |
| The harness case | `&.widgits/_shared-lib/harness/cases/office_film_op.pdl` (pal: `office_film_op.pal`; 23 checks, negative controls) |
| Voices | `@.apps/pet-trainer/voices.pdl` (KMAP = Kokoro voice, FX = the voice's own effect) and `&.widgits/listener/speakers.pdl` (the house name to voice) |
| Music | `&.widgits/music-daemon/ops/music_seq.c` + `music_synth.c` (data: `mood.pdl`, `instruments.pdl`, `scales.pdl`) |
| Faces (PRIVATE) | `~/.local/share/house-listener/sprites/<name>.<size>.rgba` (never in git, never sent outside the house) |

## Scene rows (fields separated by `|`, `#` starts a comment)
- `FILM | name | w | h | fps | seconds` (`auto` = the last thing ends + 1.5 s). w and h even.
- `FONT | file.ttf` (first = body, second = bold). `SPRITES | dir` (folder of `<name>.<size>.rgba`, sizes 16 20 28 36 48 72 96).
- `ACTOR | id | sprite | size | label | x | y | r|l | color|mono` (x, y = the FEET in world pixels; mono = black and white, for the mime).
- `WALK | t | id | x | y | dur`, `FACE | t | id | r|l`, `GESTURE | t | id | hop|dance|sway|slump | dur`.
- `SAY | t | id | text | audio/NN.wav` (bubble lasts the wav + 0.35 s). A silent SAY is refused: silence is `THINK | t | id | text | dur`.
- `CAM | t | cx | cy | zoom | dur` (zoom 0.6 to 2), `TITLE | t | dur | BIG | small`, `MUSIC | file.wav | level | t` (level at most 0.5; ducked under speech).
- `PROP | kind | x | y | w | h | arg` (kinds: wall floor window skyline stars desk monitor table cake balloon disco lights banner plant; arg = rrggbb, or the banner text).
- **Time:** a plain number is absolute seconds. `+0.6` means "the END of the last speech bubble plus 0.6 s". Use it for every line, so the rhythm follows the audio. `+1.8` after a line is an awkward pause you can hear.

## How to make one (in this order)
1. Write the lines first (original, one bubble = at most about 4 lines at 24 px, 360 px wide: split a long speech into two SAY rows of the same speaker).
2. Speech, on the Mac: `printf '%s' "$text" | ssh lfs.master@10.0.0.144 'T=$(cat); cd $HOME/house-tts-mac/tree && PYTHONPATH=$HOME/house-tts-mac/lib nice -n 10 python3 @.apps/pet-trainer/ops/pet_tts_local.py --voice <KMAP key> --text "$T" --write-media /tmp/x.wav; cat /tmp/x.wav'`. The Mac output is 24 kHz mono 16-bit. Then, for a speaker with an FX row, `&.widgits/_shared-lib/ops/+x/audio_fx.+x in.wav out.wav key=value ...` with the FX keys of that voice (the Mac runs no effects). Never double quotes or `$` in the text.
3. Music, on the render host: `music_seq --data <dir> --mood bright --tod day -o p.txt` with NO `--seed` (a new random song every time; never seed 42), then `music_synth --data <dir> -o part.wav p.txt`. One phrase is only 4 bars (about 9 s), so chain about 14 random phrases with ffmpeg concat to cover the film. The bed is quiet (level 0.12).
4. Build the folder on the render host: `scene.pdl`, `audio/`, `music/bed.wav`, `sprites/` (only the rgba files the cast uses).
5. `office_film_op scene.pdl --check` (facts first; exit 1 lists every FAIL). Fix every FAIL. `office_film_op scene.pdl --timeline` prints who speaks when: take the stills at those times.
6. `office_film_op scene.pdl --still <seconds> out.ppm` at the key moments, convert to png with ffmpeg, and OPEN them (one contact sheet is enough). Look for: every face visible, bubbles readable and attached to the right person, no bubble covering another face, no clipped sprite at the frame edge.
7. `office_film_op scene.pdl --render out.mp4 --mix out.raw` on the render host, niced. Build the contact sheet on the host and fetch only the png.
8. Review (see the rule below) before anyone sees it.

## Rules (owner, 2026-12-31)
- **Render only on the render host** (`jb@10.0.0.187`, `ssh -n -o BatchMode=yes`, work dir `lyfedesk-workers/r5/`). Never render video on the laptop. Stills are rendered there too.
- **Second reviewer first.** The maker never approves their own film. Name the output `*.DRAFT.mp4`. Only a reviewer who watched AND listened writes `<film>.approved.txt` (who, date, checksum). No approval file, nothing is shown to the owner (`presentation-stylist` skill).
- **Faces are private:** copy them into the build folder on the render host only. Never into the repo, a commit, a prompt or an outside service.
- **Original lines only.** Real work facts come from the handoff or the ledgers; invent jokes, not achievements.
- Commit the op, the scene, the case and this skill. Never the mp4, the wav, the faces, or the music bed.

## Comedy notes (for the clown, the mime and Mila)
Style: a mockumentary office, in the manner of the UK original (Ricky Gervais's *The Office*). Name it only here, never in a film. Think like that show:
- The Boss tries too hard. He is sure he is funny. The room is not.
- Awkward silence: a line, then `+1.8`, then a slow CAM push onto the face that has to answer. Hold it. Do not explain it.
- Deadpan: the reaction is a `sway` or `slump` gesture, not a shout. Understatement beats a punchline.
- Talking-head asides: a `THINK` from the mime, or a CAM onto one face while the others go dim, for the one true thing.
- The team is not mean. They are tired, polite and a bit lost. The joke is the gap between what they say and what they mean.
- One gag per beat, not three. Short lines. Let the silence do the work.

## Traps (found 2026-12-31)
- A stale binary read `+0.7` as absolute seconds and every check was wrong. After each edit: recompile, then check (`--check` must print CHECK OK).
- A bubble wraps to 5 lines: `--check` refuses it. Split the speech into two SAY rows.
- `WALK` past the frame edge: the sprite is 170 px tall and about 170 px wide. Keep feet x within 90 px of the edges.
- In a harness case RUN line, `|` is the field separator. Write a pipe inside an argument as `\p` (see `voice_say.pdl`).
- Not yet built: 3D (the scene rows would become a second projection of the same rows, one scene, two renderers: the 3D path must reuse the rows, not a second script); BB (orange Terumon) has no voice row; the game lead, Selah and Mila have no 2D sprite in the listener folder; the lip movement is a bob, not a mouth.
