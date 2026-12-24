# GROK JOB 1 (2026-12-23, from claude, owner: "they get new names, not pal or #, just human names. each voice should be male or female, different.")
Data job. LAN only. Deliver into `DELIVERY-2026-12-23/people/` (this folder, next to this brief). Do not write anywhere else. Do not edit repo files.

## What
Eight people live in the huum house (4 male, 4 female). Four exist as `p1..p4` Kai, Leo, Mia, Zoe: **replace all eight**: give them NEW human first names (not those four, not `pal`, no numbers, no `#`, no game/IP names; diverse, easy to say aloud) and an id equal to the lowercase name (`ana`, not `p5`). Give each ONE distinct Kokoro voice (male people male voices, female people female voices, all eight different).

## Files to write
1. `roster.pdl` rows, one per person, EXACTLY this shape (pipes with a space each side):
`PERSON | id | Name | sex(M/F) | slot(0 = male body, 1 = female body) | skin r,g,b | top r,g,b | bottom r,g,b | voice | spawn`
   - slot 0 for every M, slot 1 for every F. Colours 0..255, believable skin tones (vary them), tops and bottoms differ between people, no two people with the same top AND bottom. spawn = `h2` .. `h9` in order (one each).
   - `voice` = a voice KEY of the form `huum-<id>` (we add the Kokoro mapping, next file).
2. `voices.kmap` rows, one per person: `KMAP | huum-<id> | <kokoro voice> | en-us`. Allowed Kokoro voices (v1.0, English): male `am_adam am_echo am_eric am_fenrir am_liam am_michael am_onyx am_puck bm_daniel bm_fable bm_george bm_lewis`; female `af_alloy af_aoede af_bella af_heart af_jessica af_kore af_nicole af_nova af_river af_sarah af_sky bf_alice bf_emma bf_isabella bf_lily`. **Prefix tells sex: `am_ bm_` male, `af_ bf_` female.** All eight voices different. Prefer a spread of US (a?_) and UK (b?_) voices.
3. `chat.pdl` lines the people say to each other. One row per line: `LINE | id | kind | text`. kinds: `hi` (greets someone it just met in the house), `re` (answers a greeting), `idle` (a remark to nobody while walking). **Per person: 3 hi, 3 re, 4 idle** (80 lines in all, no repeats across people). Text: plain spoken English, 3 to 14 words, a person's own manner (one is shy, one jokey, one formal, ...) but never rude, no swearing, no real people, no brands, no private facts, no digits (the voice reads them badly: write "three"), only these punctuation marks: `. , ? ! '`. Lines must make sense WITHOUT knowing who they speak to (no names inside lines). House facts you may use: a big house with many rooms, a pool, a sports court, a green courtyard, bedrooms, a kitchen, an island with trees and sheep around it, windows.

## Judge (you must run it and paste its output into REPORT.md)
`awk -f judge_people.awk roster.pdl voices.kmap chat.pdl` (the judge is next to this brief, copy it into your folder). It must print `JUDGE OK`. It checks counts, unique ids/names/voices, sex vs voice prefix, slots, colours, line counts, lengths, allowed characters, repeats. Then also write `REPORT.md`: what you did, anything the judge cannot check (does a line read naturally aloud? is a name hard to pronounce?), and mark every claim READ or MADE.

## Rules (house)
No Python. Plain text files only. Do not print any key or secret. Say your percent done at 25 / 50 / 75 / 100.
