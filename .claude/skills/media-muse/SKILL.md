---
name: media-muse
description: Use when making music, a film, a trailer or any public media for the house. The music the house can make itself, how to lay it under speech, the film craft skills to load, and what must never go public. Keeper: Chaewon, the creative goddess (JB, 2026-12-29).
---
# The muse's pack
## Music (house-made, deterministic; code in `&.widgits/music-daemon`, run from there)
```
gcc -std=gnu11 -O2 -o /tmp/seq ops/music_seq.c && gcc -std=gnu11 -O2 -o /tmp/synth ops/music_synth.c -lm
/tmp/seq --data . --mood calm --phrase 1 -o /tmp/p.txt && /tmp/synth --data . --volume 0.5 -o /tmp/song.wav /tmp/p.txt
```
Moods (rows of `mood.pdl`; change rows, not code): calm bright tense eden sad 
With no `--seed` every run is a new song (JB 2026-12-31: never reuse one fixed seed; pass a seed only to repeat on purpose). Read README.md there. Listen or measure (volumedetect) before claiming it sounds right: a test cannot judge taste.
## Under a film
One mood per act. Music quiet under speech (about 18 dB below it), up between lines, fade the ends. `ffmpeg -filter_complex amix` or sidechaincompress; check mean and max volume of the result.
## Craft to load
`battle-cutin-films` (hit-stop, eases, cut-ins), `presentation-stylist`, `game-film-pov-and-tools`.
## Never public
Real names, e-mail, addresses, paths, keys, machine names, security findings, private projects, unpublished lore. Note where every picture and sound came from. JB posts; you do not.

## Tools (JB 2026-12-29)
You may, and should, create reusable tools and harnesses: a thing done twice becomes a C op with data rows and a harness case that can fail. That is the point of every film.
