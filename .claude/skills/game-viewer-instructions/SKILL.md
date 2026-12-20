---
name: game-viewer-instructions
description: VERY IMPORTANT. Use whenever a video, deck, demo or screenshot series shows a GAME being played (civ-planet, Teropoly, rmmc, Doom, Teario, any game). The viewer must be told, step by step and on screen, how to START, PAUSE/STOP, RESUME, SAVE/LOAD and DRIVE it from the GUI, or they will be stuck forever. Owner rule 2026-12-20: "trust me, be very clear about that".
---

# A game film without "how to play it yourself" is NOT finished (owner, 2026-12-20)

**Rule.** Every video, deck or demo of a game being played MUST contain a clearly marked HOW TO START AND PLAY section, shown with real window frames and narrated, placed near the start (and repeated as a one-line card at the end). The viewer must be able to go from "nothing open" to "playing" and to get UNSTUCK without anyone's help. A film that skips this is rejected, whatever else is polished.

**What the section must cover (each step = one real frame with the clicked thing visible):**
1. How to OPEN the game window (which book and page; how to get the editor open).
2. How to START (Play), PAUSE or STOP (Stop: everything frozen, chat and building still work), RESUME (Play again).
3. How to take a TURN / act (End turn button, the buttons for a unit or city), and what the left and right bars mean.
4. How to SAVE and LOAD (slot 1) and how to get unstuck (Stop then Play; where to find help).
5. Keyboard note: the window must have In: ON for keys; bracket numbers on every cell (for example `[ ]10.`) are typed nav numbers, then Enter; NEVER type digits while a top-bar menu is open (it launches a row).
6. What the viewer should NOT do (for example do not close the book while playing).
Use the viewer's words, not ours: say the label on the button ("Player: playing", "End turn"), never an internal name.

**Civ-planet (Earth moth book, page civ_planet) as VERIFIED on 2026-12-20** (Stop and Play run on the live board: "Player: stopped" / "Player: playing", the game panel and End turn stayed):
- Top bar cell `book:Earth moth` then `page:civ_planet`.
- Top bar cell `Player: playing ▾` (nav 10): menu rows Play, Stop, Save (slot 1), Load (slot 1). Stop = pause (the game is turn based, so nothing moves until End turn anyway).
- Bottom bar tab `stamps` (nav 15): the jump list (places, cities, units). Two clicks on a button: the first highlights it, the second runs it. Search box at the bottom of the list.
- After a jump to a unit or city the left bar shows that thing's actions (found a city, fortify, move, build) and a "< back to the list" button.
- Right panel `Civilization`: turn, year, gold, score, research, city list. Bottom strip: `End turn`.
- NOT yet verified for a cold start by a stranger: the film must show a cold start and be tested by someone who has never seen it. Say so in the report until that is done.

**Always also:** show the HOW TO card as text on screen (not only voice), keep EN voice + JA subtitles, real frames only, open every frame. See skill `board-film-direction` and `debil-window-presentations`, and BOOK presentations doc sections 28 and 28.8.
