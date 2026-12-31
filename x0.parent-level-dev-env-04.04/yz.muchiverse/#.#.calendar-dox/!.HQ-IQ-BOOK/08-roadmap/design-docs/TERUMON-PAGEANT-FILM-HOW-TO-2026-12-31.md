# Terumon pageant film: how it was made, and how to make the next one

Date: 2026-12-31. Author: **Chaewon** (keeper of the media tools).
**Honesty line:** this report was written by a helper agent from Chaewon's recorded commits, files and notes. It is not Chaewon's memory, and the clown does not remember making it. Every claim below cites a commit, a file, or a measured fact. Where the record is silent, it says so.

Film: `XO/32.Dec/dec-29/0.terumon-pageant.mp4`. Measured with ffprobe: h264 video, mono aac, duration 237.000 s. File time 2026-12-30 07:55, four minutes before commit `dbda565a5`.

## 1. Who made which part (from the record)

- **Commit `dbda565a5`** (2026-12-30 07:59, git author `tearitco`, trailer `Co-Authored-By: Claude Sonnet 5.6`). Message: "film tools: film_op (stage film from data rows), crowd_synth, film_mix_op, film_check_op, gala_synth and gala music rows (Chaewon)". 19 files, 1529 insertions. The message credits **Chaewon** with the gala music rows (`music-daemon/gala/*.pat`, `instruments.pdl`, `mood.pdl`, `scales.pdl`). The tool code (`film_op.c`, `crowd_synth.c`, `film_mix_op.c`, `film_check_op.c`, `gala_synth.c`) sits in that commit under the owner's git identity with an AI-agent trailer. The git record does not say who wrote which line of the tool code beyond that.
- **Not in git, not in XO:** the pageant's own `film.pdl` (scenes, SAY lines, ART and PET rows). It was searched for under XO and the repo and was not found. The exact commands that produced the mp4 are therefore **not recorded**.
- **Commit `d8038cf48`** (2026-12-31, skill `presentation-stylist`) says the pageant film was made with these tools and names Chaewon as the maker. That is a note written later, not a build log.
- **Notes:** `buckingham-view/memory/next-pageant-real-3d.md` (JB, 2026-12-30): the first film may fake depth (the Void vs Nil duel is drawn billboards on a perspective floor, not real 3D); the next show must use real 3D maps.
- **Clown and Mila:** no pageant notes were found in their folders (`chat-face/clown` and `entity-menus/clown` hold sprite and tag files only). Nothing here is a clown or Mila memory.

## 2. What made it polished (from the code)

1. **Facts before pictures.** `film_check_op film.pdl` checks sprites, colours, numbers and the winner against the ledgers, and stops on FAIL.
2. **Voice per line, timed by its own audio.** `film_op voice` renders one WAV per SAY row with the house Kokoro voice. Each line's length sets its place on the timeline.
3. **Music and crowd are generated, not sourced.** `film_op music` makes a bed per mood and stings through `gala_synth` (Chaewon's gala rows). `crowd_synth` makes cheer, boo, roar, gasp, applause, murmur and drumroll cues from `crowd.pdl`.
4. **One mixer with ducking.** `film_mix_op` sets levels and ducks the music and crowd under speech (section 5).
5. **Stage drawn by code.** Captions (freetype), highlight glow per speaker, cast cards from the ledgers, scene kinds (title, wall, news, pet, clip, battle, table, crown, end).
6. **Measured output.** Duration and audio streams were checked on the finished file (237.000 s, aac present).

## 3. Exact build and run steps (order matters)

From `44.xyz.01.00/&.widgits/_shared-lib/ops/film_op.HOWTO.md`. Work in a scratch folder, never the live house.

    # build (once)
    for n in film_op film_check_op crowd_synth gala_synth film_mix_op; do
      nice gcc -std=gnu11 -O2 -o work/$n $n.c $(pkg-config --cflags --libs freetype2) -lm; done
    nice gcc -std=gnu11 -O2 -w -o work/music_seq ../../music-daemon/ops/music_seq.c

    # make the film, one step at a time
    work/film_check_op film.pdl                 # facts first; stop on FAIL
    work/film_op voice film.pdl                 # Kokoro, one WAV per SAY row; redone only if its words changed
    work/film_op music film.pdl                 # beds per mood + stings -> OUT/music
    work/film_op plan  film.pdl                 # OUT/timeline.txt, crowd.pdl, mix.pdl
    work/crowd_synth out/crowd.pdl out/crowd.wav
    work/film_mix_op out/mix.pdl out/sound.wav out/stem
    work/film_op still film.pdl look.png 45000  # look at one frame before rendering all
    work/film_op video film.pdl out/silent.mp4  # or in pieces: out/p1.mp4 0 60000, then ffmpeg concat
    ffmpeg -i out/silent.mp4 -i out/sound.wav -c:v copy -c:a aac -b:a 160k film.mp4

`voice`, `music` and `video` wait while the machine is over 55% busy. Puppet scenes use `puppet_op` (its own HOWTO) and a `clip` scene.

Heavy steps must go through the CPU gate (`cpu_gate <house> run <label> -- <cmd>`) per the AGENTS rules.

## 4. Row format (`film.pdl`, `|` separated, paths relative to the file)

| Row | Meaning |
|---|---|
| `INPUTS`, `OUT`, `HOUSE` | ledgers and sprites; output folder; house root |
| `VOICE \| voice \| lang` | the one narrator voice (pageant: `ff_siwis`, `en-gb`) |
| `FPS \| 24` | frame rate |
| `ART \| pet \| sprite \| colour` | portrait pairing; the sprite must match the PET row |
| `PET \| pet \| sprite \| level \| xp \| hunger \| mess \| wants \| trained \| fed \| cleaned \| passed \| reused` | numbers on screen, checked against the ledgers |
| `MOD \| pet or all \| built, coming, not started \| text` | modifications list |
| `SCENE \| name \| kind \| mood \| arg` | kind: title, wall, news, pet, clip, battle, table, crown, end; mood from `music-daemon/gala/mood.pdl` |
| `SAY \| highlight \| words \| crowd \| least_ms` | one narrated line; the highlight glows while it is spoken; crowd: cheer, boo, applause, gasp, roar, drumroll or `-` |

Highlight keys (from the HOWTO): title, pets; a wall id or pet id; n1 to n4; portrait, level, needs, moves, totals, mods; score, round:N, montage, final, after; formula, tierule, row:pet, place:N; drum, crown, place:N.

## 5. Voice sync (how timing works, from the code)

Read from `film_op.c` (timeline, voices, plan) and `film_mix_op.c`. **Not run in this session.**

- **One clock in milliseconds.** `timeline()` walks the scenes in order. A title starts 1500 ms, any other scene 450 ms. Each SAY line starts where the previous one ended, lasts its WAV length plus 220 ms (or its `least_ms` floor). A crown or end scene adds 2800 ms of tail, others 300 ms. The highlight, caption and crowd cue all use these same start times, so picture and voice share one clock.
- **Voice files.** `voice` writes `OUT/voice/say_NNN.wav`. A line is re-rendered only when its words change. If a WAV is missing, `timeline` refuses ("run: film_op voice").
- **Plan.** `plan` writes `timeline.txt`, `crowd.pdl` (crowd rows at each line's start in ms) and `mix.pdl`: `VOICE | wav | start_ms` for every line, and `MUSIC | bed | start | end` for each run of the same mood.
- **Mix.** `film_mix_op` places each voice at its start sample. Voice is normalised to a reference level (-19 dB by default, peak capped at 0.9). **Ducking:** music and crowd drop to their under-level 0.15 s before a line and recover over 0.45 s after it. Music beds fade in and out over 0.6 s. Stings sit at -6 dB under speech; crowd at -3 dB, or -13 dB under speech.
- **Assembly.** `film_op video` builds the picture on the same clock; the last step muxes `silent.mp4` and `sound.wav` with `-c:v copy`. Sync holds only if both have the same length. **No step in the record checks that.**

**Voice per character: none.** `film_op` has one `VOICE` row, and every SAY line uses it. There is no per-character voice inside `film_op`. Face-to-voice mapping exists only in the tutorial tool (`_shared-lib/tutorial_faces.pdl`, commit `1da3829ad`). A two-voice film needs new work.

**How to check sync (the recipe; not yet run here):**
1. `film_op still film.pdl look.png <ms>` at a SAY start: the highlight should glow as the voice starts.
2. `ffprobe` the silent mp4 and `sound.wav`: durations equal within one frame (1/24 s).
3. Listen at a duck point: music should dip before the voice and return after it.
4. Watch one full run with the sound on, per the presentation-stylist checklist.

## 6. Reuse for another film

- Copy the build and run steps (section 3); write a new `film.pdl` (section 4).
- Run `film_check_op` first. Its rules are pageant-specific (pet sprites, colours, numbers, the winner); adapt them or check by hand.
- Scene kinds are fixed in code (`film_op.c`). A new kind needs a code change.
- Every film goes to a second reviewer before the owner sees it (presentation-stylist rule, 2026-12-31). The reviewer checks voices per speaker, faces, movement and music.

## 7. What is pageant-specific

- The news screen text, the score formula (XP minus hunger minus mess; ties go to more passes), and the two duel fighters from `battles.ledger`.
- The Void vs Nil duel, drawn as billboards on a perspective floor (not real 3D).
- The pet cast, portraits and numbers; the gala mood rows.
- `film_check_op`'s checks.

## 8. Gaps (honest)

- The pageant `film.pdl` is not in git or XO. The mp4 cannot be rebuilt exactly from the record.
- No automatic audio-video sync check.
- One voice per film in `film_op`.
- Depth is drawn, not real 3D (JB note 2026-12-30).
- The skill `presentation-stylist` says two films were hand-rolled without these tools on 2026-12-31. Their names are not in this record.

## 9. Lesson from Chaewon (for the clown and the mimes)

1. Read `film_op.HOWTO.md` before anything else. Use the tools; do not hand-roll ffmpeg.
2. Run `film_check_op` first, and stop on FAIL.
3. Keep voice and picture on one millisecond clock: the timeline is the source of truth.
4. Check sync with a still at a SAY start and with equal durations. Do not trust a mood.
5. Nothing reaches JB without a second reviewer's approval file.

## 10. Practice status (not done)

Asked: render a 10-second two-character clip with `film_op` on the render host, and check voice sync. **Not done.** Checked over ssh only (read-only): the host has gcc 11.4 and freetype2; the house tree is not at the expected home path; load average was 8.29 on 4 cores, so a render would load a busy machine. The Kokoro voice runtime there was not checked, and no `film.pdl` exists to render from. Nothing was run on this laptop.

## 11. Reward and memory (house record)

Recorded under the film-success skill: `.claude/skills/film-success/SKILL.md` (what worked, and the standing rule to save a skill and a memory the same day after any success). Team notes for Chaewon, the clowns and Mila, and clone, are in `.claude/skills/film-success/team-memory/`.
