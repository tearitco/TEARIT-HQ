---
name: wsr-reference-game
description: Use before looking anything up in the reference market game on the owner's Windows machine, or before changing the DSR trading desk. Where the menu screenshots are (so you need not drive their computer), how to drive the game if you must, and the DSR desk rules. Written 2026-12-24 from real runs.
---

# The reference game and the DSR desk

## Look first, drive only if the picture is missing
Screenshots: `C:\Users\jbro8\OneDrive\Desktop\XO\12.Dec\dec-24\wsr-menu-archive\` (local, not in git):
01 settings, 02 file, 03 desk (game 50), 04 research (person), 05 research (general), 06 buy/sell, 07 government bonds, 08 commodity desk,
09 gold physical, 10-11 gold futures, 12 management (person), 13 my corporations, 14 financing (company), 15 management (company),
16 research (company), 17 offer accepted notice. 05-16 are half size.
Button lists and effects: `yz.muchiverse/#.#.calendar-dox/!.HQ-IQ-BOOK/16.game/MARKET-SIM-BUTTONS-AND-MENUS-CATALOG-2026-12-24.md`.
Also 20-77 (see `INDEX.md`, which has click points): 67-77 are the research menu, credit info, holdings diagram,
industry summary, portfolio with tax basis, futures, options, recall search, the database search screen and my news.
Misc Menu is `g6-comcast-misc.jpg`. NOT captured yet: the stock chart.
On 2026-12-27 the Chart and Misc Menu buttons did nothing on game 50 (cause not found).
Starting it from the shell works; it shows a quote box (OK), then a title picture (`PIX.EXE`, needs its own access
grant) and after a load `QM.EXE` comes to the front (grant it too). Quit with File, Exit, then Yes: nothing is saved.

## If you must drive it
- Tell the owner before taking the screen: they cannot type while it is held. Release it the moment they type.
- The window does not answer background capture (`target_hung`). It needs full-screen control.
- Never use Cheat. Never Save or Save As. Check Settings shows `AutoSave: Off`. Copy `Desktop\WSR\GAME*.DAT` aside first.
- Load: File, Restart, then File, Open Saved Game, Yes (offers the last slot). 10, 20, 30, 40, 50 are one campaign; 50 is the richest.
- Stop the ticker first (TICKER button until it reads START TICKER), or time runs and offer notices pop up.
- A click that does nothing: press with mouse down, wait 0.4 s, mouse up; or click the title bar first.
- Company Financing and Management need an active company: My Corporations, click a row, OK.
- Commodity desk: `-> FUTURES` / `-> PHYSICAL` switches mode. Close forms with their CLOSE button; do not press GO, BUY or SELL.

## DSR desk (our game, `&.hq-apps/dsr/`)
- Keep the house nav numbers visible and drive by number (skill `windows-house-driving`). Never hide them.
- Use the real button names; do not invent ones. Mirror only what you have seen; otherwise ask or look.
- Taller button rows: `<row class="toolbar tall-cells">` with `.tall-cells { height: 30px; }`. Windows text size needs a `px-<face>` font family.
- The renderer draws a `<canvas>` only in the first panel.
- Build: `gcc` of `ops/dsr_op.c` and `ops/dsr_manager.c` into `ops/+x/` (`.+x` and `.exe`). Check: harness `cases/dsr_market.pdl` (43 pass).

## How time passes (watched 2026-12-24, new game)
- Time moves only while the stock ticker runs. The game says so on its start screen. TICKER ON/OFF starts and stops it.
- Settings > Ticker speed opens a box: 1 (slowest) to 100 (fastest). Archive pictures 18 and 19.
- Rough rate, one short run each with click delays included: speed 1, about 16 game days in 60 s; speed 50, about 17 days in 30 s.
- Earlier in-house play: popups (offers, notices) interrupt a running game. A new game with `Suppress Popups: On` ran without any.
- To work in the game without interruptions: stop the ticker first. With it stopped the date held still.
- Other Transactions and Misc Menu did not open on a new game with no company selected (cause not checked).

## Answer rule questions without the screen
Order: (1) `16.game/MARKET-SIM-WSR-RULES-FROM-THE-GAME-TEXT-2026-12-25.md`, (2) search
`XO\12.Dec\dec-24\wsr-game-text-extract.txt` (made with `strings -n 25 WSR.EXE`; local, never commit it),
(3) the pictures above (`INDEX.md` in that folder), (4) only then drive the game, and save every new
picture there with the next number. Text order in the extract does not prove which prompt a line belongs to.

## Already in house (read, do not rebuild)
- Earlier port: `44.xyz.01.00/014.wsr-pal*/` (`wsr-pal-final-handoff.txt` first). Its price formula comes from old
  open C source; its R&D, marketing, growth and dividend effects are invented.
- Desk progress per button: `16.game/MARKET-SIM-DSR-DESK-PROGRESS-2026-12-24.md`.

## What the owner has already answered (do not ask again)
- Goal: learn the game they know before building a richer simulation. Same layout, colors, button names and
  behaviour; our own names and art. Bigger window is fine, legibility later.
- No cheats ever. Never guess a rule: watch, read, then write it down.
- Keep house nav numbers. Put "Windows only" in the code on Windows changes; do not change Unix behaviour.
- How they play: general database search for companies near book value, flip them, trade cyclical bonds and
  commodities, then start a bank or a startup and buy with it. They use every quick-search button often, and
  step through owned companies on Sell Stock to see percent up or down.
- Wanted next: management in depth, options for how many starting companies; later governments, lawsuits, wars.

## Turns (seen 2026-12-25)
Each player has a few transactions per turn; the last one hands over to the computer players. "No change made" and
cancelled boxes did not use one; firing managers did. A small notice box must be dismissed before anything else.
`QM.EXE` (in the game folder) can come to the front and then needs its own access grant.
