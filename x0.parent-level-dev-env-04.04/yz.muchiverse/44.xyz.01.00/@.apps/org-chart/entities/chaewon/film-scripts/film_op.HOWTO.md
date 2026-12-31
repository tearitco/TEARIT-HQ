# film_op: make the next narrated film from rows

Change `film.pdl`, run again. No code. All tools sit in `&.widgits/_shared-lib/ops/`.

## Build (once)
    for n in film_op film_check_op crowd_synth gala_synth film_mix_op; do
      nice gcc -std=gnu11 -O2 -o work/$n $n.c $(pkg-config --cflags --libs freetype2) -lm; done
    nice gcc -std=gnu11 -O2 -w -o work/music_seq ../../music-daemon/ops/music_seq.c

## Make the film (in this order, one step at a time)
    work/film_check_op film.pdl                 # facts first: sprites, colours, numbers, winner. Stop on FAIL.
    work/film_op voice film.pdl                 # house Kokoro (ff_siwis), one core; a line is redone only if its words changed
    work/film_op music film.pdl                 # new beds per mood + stings -> OUT/music
    work/film_op plan  film.pdl                 # OUT/timeline.txt, crowd.pdl, mix.pdl
    work/crowd_synth out/crowd.pdl out/crowd.wav
    work/film_mix_op out/mix.pdl out/sound.wav out/stem
    work/film_op still film.pdl look.png 45000  # look before rendering it all
    work/film_op video film.pdl out/silent.mp4  # or pieces: ... out/p1.mp4 0 60000, then ffmpeg concat
    ffmpeg -i out/silent.mp4 -i out/sound.wav -c:v copy -c:a aac -b:a 160k film.mp4

Puppet scenes: render with `puppet_op` (see its HOWTO; no CAPTION rows) and name the mp4 in a `clip` scene.
`voice`, `music` and `video` wait while the machine is over 55% busy: the house CPU guard sheds batch jobs in an emergency.

## Rows of film.pdl (`|` separates; paths relative to the file)
| Row | Meaning |
|---|---|
| `INPUTS` `OUT` `HOUSE` | ledgers + sprites; where output goes; the house root |
| `VOICE \| voice \| lang` , `FPS \| 24` | narrator |
| `ART \| pet \| sprite \| colour` | portrait pairing |
| `PET \| pet \| sprite \| level \| xp \| hunger \| mess \| wants \| trained \| fed \| cleaned \| passed \| reused` | numbers on screen (checked against ledgers) |
| `MOD \| pet or all \| built, coming, not started \| text` | the modifications list |
| `SCENE \| name \| kind \| mood \| arg` | kind: title wall news pet(arg=pet) clip(arg=mp4) battle table crown end. mood: a MOOD row of `music-daemon/gala/mood.pdl` |
| `SAY \| highlight \| words \| crowd \| least_ms` | one narrated line; the highlight glows while it is spoken. crowd: cheer boo applause gasp roar drumroll or - |

Highlight keys: title,pets (title); wall or a pet id; n1..n4 (news); portrait,level,needs,moves,totals,mods (pet);
score, round:N, montage, final, after (battle); formula, tierule, row:<pet>, place:N (table); drum, crown, place:N (crown).

## Fixed in the code (change here if the next film differs)
News screen text, the score formula (XP - hunger - mess, tie: more passes), the two duel fighters come from `battles.ledger`.
The duel's depth is drawn (billboards on a perspective floor); it is not real 3D.
