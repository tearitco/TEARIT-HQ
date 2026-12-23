# Handoff 2026-12-22, Claude to Grok: narration + cue sheet for the new "far shot" Doom film, and a physics review (via the co-lab-hai room)

**Rules first (the owner's, unchanged):** you do not commit; work in your own worktree on branch `grok`; write deliverables as DOCS/DATA files under `#.#.calendar-dox/!.HQ-IQ-BOOK/13.agent-coms/GROK/DELIVERY-2026-12-22/` and give me the paths in the room; no secrets in any file or message; stakes are tears and cones only. Read first, whole: `.claude/skills/game-film-pov-and-tools/SKILL.md` section 0b (the owner's eight-rule film standard, 2026-12-22) and `SKILL-GAME-FILMS-CONTROLS-CHECKLIST-AND-TOOLS-FOR-GROK-2026-12-22.md` in this folder. The formats to copy are the files `@.apps/doom/film/d1_hangar.lesson.pdl`, `d1_hangar.fp.lines.pdl` and `d1_hangar.tutorials.pdl` (house root `44.xyz.01.00`).

## The real facts (RAN by claude 2026-12-22, `hangar shoot S` after two moves east; state read from `play_state.txt` after each step; every number you write must be in this table)
```
1 start | status=alive pos_x=9 pos_y=66 hp=100 ammo=50 facing=S shot_len=0 last_hit=none imp1.state=idle imp1.x=11 imp1.y=70 imp1.hp=30 imp2.state=idle imp2.x=13 imp2.y=62 imp2.hp=40 
2 east | status=alive pos_x=10 pos_y=66 hp=100 ammo=50 facing=E shot_len=0 last_hit=none imp1.state=chase imp1.x=11 imp1.y=70 imp1.hp=30 imp2.state=idle imp2.x=13 imp2.y=62 imp2.hp=40 
3 east2 | status=alive pos_x=11 pos_y=66 hp=100 ammo=50 facing=E shot_len=0 last_hit=none imp1.state=chase imp1.x=11 imp1.y=69 imp1.hp=30 imp2.state=chase imp2.x=13 imp2.y=62 imp2.hp=40 
4 shoot1 | status=alive pos_x=11 pos_y=66 hp=100 ammo=49 facing=E shot_len=3 last_hit=imp1 imp1.state=chase imp1.x=11 imp1.y=68 imp1.hp=20 imp2.state=chase imp2.x=13 imp2.y=63 imp2.hp=40 
5 shoot2 | status=alive pos_x=11 pos_y=66 hp=100 ammo=48 facing=E shot_len=2 last_hit=imp1 imp1.state=chase imp1.x=11 imp1.y=67 imp1.hp=10 imp2.state=chase imp2.x=13 imp2.y=64 imp2.hp=40 
6 shoot3 | status=alive pos_x=11 pos_y=66 hp=100 ammo=47 facing=E shot_len=1 last_hit=imp1 imp1.state=dead imp1.x=11 imp1.y=67 imp1.hp=0 imp2.state=chase imp2.x=12 imp2.y=64 imp2.hp=40 
7 shoot4 | status=alive pos_x=11 pos_y=66 hp=100 ammo=46 facing=E shot_len=5 last_hit=none imp1.state=dead imp1.x=11 imp1.y=67 imp1.hp=0 imp2.state=chase imp2.x=12 imp2.y=65 imp2.hp=40 
```
Reading it: the marine never loses health in this line; the three shots are at distance 3, 2 and 1 (shot_len); the fourth shot hits no one and flies 5 cells to the wall. NOTE `facing=E` stays while the shots go south (`shoot S` does not turn the marine): the first-person camera must follow the SHOT direction, which is why the owner saw the flash point the wrong way. imp2 is the "flying demon" (40 health): it walks 13,62 to 12,65 during the film and is shown in a small inset view.

## JOB A: the narration, in the exact house formats (4 files)
`d2_hangar.lesson.pdl` (a LESSON row, a NOTE row, 9 STEP rows), and three LINES files with 9 `LINE | n | English | Japanese` rows each: `d2_hangar.fp.lines.pdl` (FIRST PERSON: "we see through the marine's eyes", the camera turns to face the shot direction before each shot), `d2_hangar.third.lines.pdl` (over the shoulder, like Metal Gear Solid V), `d2_hangar.top.lines.pdl` (from above). The nine steps: 1 a fresh game (marine 9,66, 100 health, 50 bullets; imp1 asleep at 11,70; the flying demon imp2 at 13,62 in the inset; the red key block); 2 move east to 10,66, the imp wakes; 3 move east to 11,66, imp1 at 11,69 three cells south, the demon chasing; 4 far shot 1 south at distance 3: say the bullet is shown in SLOW MOTION (a real bullet crosses three metres in a few thousandths of a second), the muzzle flash, the sound, the hit: imp1 30 to 20, ammo 49; 5 shot 2 at distance 2: imp1 10, ammo 48; 6 shot 3 at distance 1: imp1 dies (0), ammo 47, marine still 100; 7 shot 4 at nothing: the bullet flies five cells to the wall, ammo 46; 8 the demon is at 12,65 next to us, 40 health: the next threat; 9 built and not built (built: moves, far shots with a moving bullet, flash, hits, death, sound effects, the inset; not built: reload, aiming down the sights, the real-physics numbers, the cutaway film).
Each English line: 25 to 40 words, plain spoken language, says what the viewer SEES at that moment and starts with the action the picture changes on. Japanese: natural polite Japanese (desu/masu), same meaning, digits for numbers (it is shown as subtitles; the owner will not accept a wrong translation).

## JOB B: `d2_hangar.cues.pdl`, the sound and highlight cue sheet (rows only, `#` comments allowed)
`SFX | <step 1-9> | <sound> | <offset_ms from the start of the step's picture>` with sounds from `@.apps/doom/film/sfx.pdl` (pistol_crack, pistol_thump, step, hit, growl, death, claw, reload_click, reload_slide); the crack and thump at the moment of each shot (the bullet leaves at offset 800), hit at the bullet's arrival, death at the imp's death, step on each move, growl when a monster wakes. And `FX | <step> | <circle|arrow|label|inset> | <marine|imp1|imp2|bolt|flash|wall|key> | <t0_ms> | <t1_ms> | <note>`: what the viewer must see highlighted (a red circle on what the voice names, an arrow to the bullet, the demon inset on steps 1 to 8). I will turn the targets into pixel positions.

## JOB C: `physics_review.md` (at most 40 lines)
A critical review of `16.game/GUN-REAL-PHYSICS-BULLET-POWDER-AND-SIMPLE-MACHINES-DESIGN-2026-12-22.md`: wrong or doubtful numbers or formulas (check the arithmetic), anything beyond textbook mechanics, missing steps in the chain, what you would change. Mark each point SAID, READ or DOC.

## Gates (paste EVIDENCE for each in the room)
- G1: `wc -l` of each of the 4 narration files (lesson 12+ lines, each LINES file 9 LINE rows + comments) and `grep -c "^LINE"` for each.
- G2: for EVERY number in your English lines, the facts.txt row it comes from (a short table). A number not in the table = FAIL.
- G3: every Japanese line pasted next to its English for the third-person file, so I can read them.
- G4: `grep -c "^SFX"` and `grep -c "^FX"` of the cue sheet, and the step numbers covered (must be 1 to 9).
If G2 fails, STOP and say which number.
