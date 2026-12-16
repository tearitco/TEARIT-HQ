# Dope Wars on the +phone: final report and handoff for the next steps (2026-12-01)

Read first: `DOPE-WARS-PHONE-APP-DESIGN-AND-QUESTIONS-2026-12-01.md` (the design, the owner's answers in section 8, the status in sections 9 and 10).

## 1. What exists (RAN)
| Piece | Where | Evidence |
|---|---|---|
| Rules: every number as a row (RULE, CITY, GOOD, RECIPE) | `&.hq-apps/plus-phone/apps/dope-wars/rules.pdl` | read by the op |
| Op `dw_op`: show, price, replay, act; sim verbs realty and brew; screen verbs screen and ui | `.../dope-wars/ops/dw_op.c` | compiled with -Wall -Wextra -Werror |
| Ledger: the only state (BUY, SELL, TRAVEL, WAIT, PAY, REALTY, BREW rows) | `dope/ledger.txt` per phone instance | replay derives cash, debt, day, city, stock, property |
| State declaration | `.../dope-wars/state.pdl` | LEDGER + CONFIG |
| Phone app: manifest, text screen, style | `manifest.pdl`, `screens/game.xhtpm`, `screens/game.css`, `icon/` | opened on the phone; the screen showed the buttons |
| Harness: classic 18/18, sim 17/17, screen 12/12 | `&.widgits/_shared-lib/harness/cases/dope_wars*.pdl` | clean runs; sabotage and negative controls fail as they should |

Commits (branch `claude`): `7e0f5b224` (classic rules), `9cb75a3e3` (sim rules), `c62a4cbad` (phone app and screen), `f181afcaa` (sell prices on the screen).

## 2. What was seen on a real window (RAN, scratch house only)
- Four real window photographs: home (day 1, SF Dogpatch, $1000), after a real button press (buy 1 Weed, $966), after a real fly (day 2, New York, $716, debt $5100). Each was checked against the ledger.
- The buttons were pressed through the window's relay file (`#.desktop/entity_menu_history/<pid>.txt`), the first click often dropped, so each was repeated once.
- MP4: `34.dope-wars-on-the-phone-first-video.mp4` in XO nov-30 (28.9 s, H.264 + AAC, narration mean -23.5 dB). Source photos 35 to 37 and the manifest 38 are beside it.
- The video is from before the sell-price fix (`f181afcaa`). It shows sell rows with no price. A re-shoot is needed.

## 3. Where things run (for the next agent)
- The window test ran in a SCRATCH copy of the house: `/home/no/tearit-scratch/dw-house` (1.6 GB, copied without git history and without `xyzfs/users`). It still holds copies of the owner's phone instance folders and config. Delete it when no longer needed. The disk is 99% full (about 3 GB free).
- The owner's live desktop was not used for the test except that the scratch phone's window appeared on it. That window is closed (`phone_op close`, scratch instance 1).
- The photographs are in `/home/no/tearit-scratch/dw-shots/`; the deck is in `/home/no/tearit-scratch/dw-deck/`.

## 4. Known problems (open)
1. **The top bar covers the title.** The phone's chrome draws "main" over the top of the app. That is phone code, not the app. Fix in the phone's chrome, then re-shoot.
2. **The app's screen is written by the op, not the phone.** The op's projector launch writes the app's lines into the window's `ui.txt` and keeps the phone's own lines (`merge_screen`, same rule as stock+x). It works in the scratch run; it has not been tested with the owner's phones.
3. **Live owner phone not tested.** Nothing has been run on the owner's own phone or user data.
4. **Video is out of date** after the sell-price fix.
5. **Sim mode has no screen photos yet.** Realty and brew buttons only appear when mode is sim; the scratch phone ran classic only.
6. **Chemistry for new goods** is one recipe row (weed + coke to pills). The owner wants more chemistry later (the biotech idea).
7. **Icon** is a copy of the stock+x sprite (a placeholder).
8. **Debt rate** is 2% a day, a tuning choice I made, not confirmed by the owner.
9. **One unexplained failure:** the first classic run had one price row fail; three later runs passed. Not traced.
10. **A mistake of mine:** I started `python3 -` during an edit once. It hung and ran no code. The house forbids Python for this work.

## 5. Next steps (in order)
1. Decide: keep the scratch house or delete it (`/home/no/tearit-scratch/dw-house`).
2. Fix the top-bar overlap in the phone chrome (the owner decides whether that is in scope).
3. Test on the owner's phone, with his OK, the same way (launch, press buy, fly, check the ledger and the screen).
4. Add a sim-mode screen test: buy property, brew pills, and photograph both.
5. Re-shoot the video after the sell-price fix and the chrome fix: four to six photos, one caption each, narrated (EN voice, JA subtitles per the house rule), built with `make_presentation_video.py`.
6. Owner decisions: the debt rate, fictional goods (classic names for now), the scene labels' effect on prices (they are wired as price percentages only), and whether TEMPT comes first.
7. Later, per the design doc: avatars, 2D and 3D city views, Moon and Mars, stock, the WSR/WU merge, civ government.

## 6. Rules followed, and where I did not
- No Python in the test or build path (the one `python3 -` mistake is recorded above).
- No `git add -A`; explicit paths only; the commit tool used on every commit.
- The owner's `xyzfs/users` was not copied into the scratch house, and no phone of his was started.
- Presentation: real photographs of the live window (the house rule). No faked frames.

## 7. Update 2026-12-01 (sim round 2, RAN)
- Built: seeded market shocks in sim mode (spikes and gluts per city, good and day) and a second recipe, Tabs (Coke + Heroin, lab 90). Commit `aa9700f05`, corrections `follow-up` (case expectations).
- Harness now: classic 18/18, sim 26/26, screen 12/12.
- Still open: the phone screen for brewing Tabs; a real window photo of sim mode; the sell-price video re-shoot; the top-bar overlap in the phone chrome.
