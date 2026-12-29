---
name: battle-cutin-films
description: Use BEFORE making an attack clip, battle cut-in, hit effect or a film of a game fight (bat attacks skeleton, Tmojio matches). The house tools, the clown's storyboards and effect table, and the effect code, so nobody rediscovers them. "Trade secrets, but not secrets": anyone in the house may use this (JB, 2026-12-29).
---
# Attack clips and battle cut-ins
JB liked the bat-and-skeleton clip and the Tmojio match films. This is how they are made.

## 1. A transparent attack gif, in one command (RAN 2026-12-29, reproduces the clip)
Run from the house folder (`44.xyz.01.00`); art is the house's RPG Maker pack (`#.NNEST_ASSETS/rmmv-www-img`, two levels up).
```
gcc -std=gnu11 -Wall -Wextra -O2 -o /tmp/bg '&.widgits/_shared-lib/ops/battle_gif_op.c'
A='../../../#.NNEST_ASSETS/rmmv-www-img'
ffmpeg -y -i "$A/animations/Hit1.png" -vf crop=iw:192:0:0 -frames:v 1 /tmp/hit.png      # first row only = the effect strip
/tmp/bg "$A/characters/Monster.png" 0 "$A/characters/Monster.png" 5 /tmp/hit.png bat.gif
```
`0` = bat, `5` = skeleton (sheet order: 4 across, 2 down). A stands left, B right. Optional last number = scale. Test: harness case `battle_gif`.
Other effects: `animations/Fire1.png`, `Slash.png`, `Thunder1.png`, `Cure1.png`.

## 2. What makes a hit fun (the clown's work; weights are guesses until a playtest)
- `archive/film-fx.md`: per hit: lunge, 4-frame freeze, target flashes white, something pops off; one line per attack type. A silent quiet hit makes the next loud one land.
- `archive/cutin.md`: cut-in storyboards with millisecond beats (two big faces slam in, hit-stop, snap back). Cheap first: hit-stop + squish + shake.
- `archive/fx-map.md`: which game event gets which effect.

## 3. Effects inside a game film (from the clone; a SNAPSHOT, not maintained here)
`archive/fx.pdl` (event -> effect rows), `archive/tmojio_fx_op.c` (ledger -> timeline), `archive/capture_fx.sh.txt` (frame capture; set the film folder), `archive/painter-fx.patch` (opt-in overlay pictures, NOT applied to the house), `archive/REPORT-anim.md` (what passed and what did not).
Status on 2026-12-29: the clone's effect commits are unpushed on the Mac; the house tree does not build from these files by itself.

## Before JB sees a film
Skill `presentation-stylist`: narrator face, real game pictures, a voice, honest captions. Open the frames yourself. Never delete a film without his words.
