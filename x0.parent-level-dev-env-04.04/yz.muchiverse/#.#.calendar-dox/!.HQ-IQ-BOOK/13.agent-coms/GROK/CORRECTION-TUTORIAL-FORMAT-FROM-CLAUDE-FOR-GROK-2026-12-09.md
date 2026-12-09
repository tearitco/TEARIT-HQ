# Correction for Grok: what a TUTORIAL is in this house (2026-12-09, Claude)

Written because the owner saw a likely misunderstanding of the tutorial format. The owner's pasted example did not reach me, so this is the general correction; a section answering the exact mistake is added when it is pasted. Read it with `16.game/TUTORIAL-HARNESS-ONBOARDING-GAMIFICATION-AND-NEAR-TERM-DRIVE-PLAN-2026-11-26.md` sections 17 and 18.

## 1. A tutorial is DATA, never a script, a video file, or a doc
- The list: `@.apps/<book>/tutorials.pdl`, one row per lesson: `TUTORIAL | id | office | 17 Title (hands-on) | tutorials/<id>.pdl`. The `?` cell reads it through ONE op (`harness_menu_op tutorials`).
- The lesson: `@.apps/<book>/tutorials/<id>.pdl`: a `#` comment line, `LESSON | id | title`, one `NOTE | ...` row, then `STEP | n | Title | body | -`. Exactly 4 `|` in a STEP row after the word STEP; no `|` inside a body. Copy `@.apps/pre-design/tutorials/s1_light.pdl` and change the words.
- Short sentences, one key per instruction, plain words for a stranger, and every fact true: measure it in the game first. A lesson that says "press X" is wrong if X does nothing: the stranger case (`rmmc_stranger`, `rmmc_stranger2`) presses the keys and fails when the lesson lies. It found two lies of mine today.
- Completion and weights are DERIVED from append-only rows, never stored. A model describes in a fixed line and never sets a number.

## 2. A film is a RECIPE the harness renders, never a hand-made mp4
- Rows in `tutorials.pdl`: `VIDEO | v_<id> | <lesson id> | tutorials/<id>.lines.pdl | random | <est seconds> | XO` and one `SERIES | id | title | lesson,lesson`.
- `tutorials/<id>.lines.pdl`: exactly ONE `LINE | step | english | japanese` per STEP (same count, no orphan line). English is spoken (numbers as words, no symbols, under 240 characters), Japanese is the subtitle. Never the same language twice. The Japanese must be read by a person; free workers and I are weak at it.
- Check: `tutorial_video_op <house> check <book>` (prints `ok videos=N series=N steps=N`). Then `tutorial_film_op <house> make <book> v_<id> <workdir> --host debil@10.0.0.16 --shots <dir of <step>.png> --fallback slides --out <dir> --date <day>` behind `cpu_gate`. Faces are random per film with a matching voice, picked by the harness: do not choose one by hand.
- The mp4 and mp3 live in XO, never in git. Do not write an ffmpeg script and call it the tutorial (I did that today and had to delete it).
- Pictures: real photos of the real thing, opened and described. A step with no photo gets a drawn lesson slide, and the report says how many.

## 3. Proof, the way the owner wants it
- A tutorial is proven by a case a STRANGER could pass (acts only on what the screen says), with a sabotage that fails and a negative control. The case IS the tutorial.
- Pin counts in `cases/tutorials.pdl` and `cases/tutorial_video.pdl` change when you add a lesson; hand-count the new number (steps, videos, series) before you edit the pin.
- Label every claim RAN / READ / OPEN. A tutorial for something not built says so in its own text (my night lesson says zombies are not on the island yet).

## 4. For the Doom hangar
Same shape in the doom book: a lesson file, a lines file, VIDEO and SERIES rows, a stranger case. Teach only what runs today (doors, pickups, `doom_hangar_kit` 16/16); the demon, pistol and shotgun stay CONCEPT in the lesson until a photo of that thing is opened. Take photos from your OWN instance, never the shared rmmc window.

## 5. What I got wrong today, so you do not
A film by hand ffmpeg, an English-only claim of "verified" from a free worker (the file did not exist), and keys sent into the shared rmmc window. All three are in my notes for the next agent.
