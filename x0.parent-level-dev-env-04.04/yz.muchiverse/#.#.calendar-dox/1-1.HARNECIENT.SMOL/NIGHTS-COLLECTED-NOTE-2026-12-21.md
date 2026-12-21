# Night scripts: what was collected into this folder (2026-12-21, claude)

**Owner request 2026-12-21:** "collect all the other night scripts and move them in house." This folder (`1-1.HARNECIENT.SMOL`) is now the one home of the NIGHT scripts (`.txt`; the three .md ones below are as they were found). Spoken versions (`.mp3`) are NOT kept in git: they go to the XO folder, and `audio-book/` here is untracked.

## Collected on 2026-12-21 (byte-identical copies, sha256 checked, no overwrites; the originals were left where they were)

| Night | File in this folder | Found at (outside the house) |
|---|---|---|
| 31 | `NIGHT_31_ONBOARDING_THE_OUTSIDE_MODELS.txt` | `XO/10.kilo-attrition/NIGHT_31_ONBOARDING_THE_OUTSIDE_MODELS.txt` |
| 32 | `NIGHT_32_TWENTY_NINE_MARKETS.txt` | `NNEST-12.00/.kilo/worktrees/attrition/x0.parent-level-dev-env-04.04/yz.muchiverse/#.#.calendar-dox/1-1.HARNECIENT.SMOL/NIGHT_32_TWENTY_NINE_MARKETS.txt` |
| 33 | `NIGHT_33_OPENING_THE_TERMINAL.txt` | `XO/11.timemachine-git-repo/NIGHT_33_OPENING_THE_TERMINAL.txt` |
| 34 | `NIGHT_34_THE_GRAVEYARD_AND_THE_GHOSTS.txt` | `XO/12.head-ff-summary/NIGHT_34_THE_GRAVEYARD_AND_THE_GHOSTS.txt` |
| 47 | `NIGHT_47_THE_TRAINER_AND_THE_SIX_TII_MONSTERS.txt` | `XO/19.phypet/NIGHT_47_THE_TRAINER_AND_THE_SIX_TII_MONSTERS.txt` |
| 49 | `NIGHT_49_THE_MARKET_GAME_AND_THE_PETS.txt` | `XO/21.blackjain/NIGHT_49_THE_MARKET_GAME_AND_THE_PETS.txt` |
| 50 | `NIGHT_50_THE_HOUSE_OF_MONSTERS.txt` | `XO/22.rpg-pet/NIGHT_50_THE_HOUSE_OF_MONSTERS.txt` |
| 56 | `NIGHT_56_THREE_PICTURES_MAKE_A_CREATURE.txt` | `XO/30.rpg-dust-work/oct-28/NIGHT_56_THREE_PICTURES_MAKE_A_CREATURE.txt` |
| 62 | `NIGHT_62_THE_PROOF_THAT_HAD_TO_BE_PLAYED.md` | `XO/31.Nov/nov-23/2.night-62-the-proof-that-had-to-be-played/NIGHT_62_THE_PROOF_THAT_HAD_TO_BE_PLAYED.md` |
| 63 | `NIGHT_63_TEARITIZATION_AND_THE_AGENT_THAT_LEARNS_YOUR_WORDS.md` | `XO/31.Nov/nov-23/4.night-63-tearitization-and-the-agent-that-learns-your-words/NIGHT_63_TEARITIZATION_AND_THE_AGENT_THAT_LEARNS_YOUR_WORDS.md` |
| 64 | `NIGHT_64_THE_ARENA_AND_THE_PET_THAT_WAS_A_WALLET.md` | `XO/31.Nov/nov-24/2.night-64-the-arena-and-the-pet-that-was-a-wallet/NIGHT_64_THE_ARENA_AND_THE_PET_THAT_WAS_A_WALLET.md` |
| 67 | `NIGHT_67_THE_CITY_THAT_GREW_A_PLANET.md` | `XO/32.Dec/dec-14/37.night-67-the-city-that-grew-a-planet/NIGHT_67_THE_CITY_THAT_GREW_A_PLANET.md` |
| 67 | `NIGHT_67_THE_CITY_THAT_GREW_A_PLANET.txt` | `XO/32.Dec/dec-14/37.night-67-the-city-that-grew-a-planet/NIGHT_67_THE_CITY_THAT_GREW_A_PLANET.txt` |
| 75 | `NIGHT_75_THE_SKY_THAT_WOULD_NOT_DRAW_AND_THE_FILM_THAT_MADE_ITSELF.txt` | `HQ-IQ-BOOK/16.game/` (copy; the book index still points at the original, both stay; note there are TWO different night 75 scripts) |

Each name existed in exactly ONE content version across the 939 NIGHT-named files found on this machine (staging copies, old backups, worktrees), so no draft had to be chosen.

## Numbers NOT found on this machine (search elsewhere)

- **57, 58** and **77 to 81**: no file under any spelling, on any local branch, or in the XO, staging, backup or Piecemark folders. The owner says the newest night is 81, so 77 to 81 exist on another machine or checkout. If you find them, copy them here and add a row above.
- The folder has **NIGHT 82** (written 2026-12-21, the field station: worm, brain, anatomy, free 3D models, weather data, free-worker scorecard, scrum map). Its mp3 is in XO `32.Dec/dec-20/8.NIGHT_82_...mp3`.

## Not scripts (left alone)

- `night68_facts.txt`, `night68_commits.txt`, `night68.task.txt` (working notes for night 68, found outside the house; not copied).

## How to add the next one

Number = the newest + 1 (after checking this note, not only this folder). Header lines as in NIGHT 76 / 82 (Title, Characters, Voices, Topic, Labels RAN / READ / OPEN / ASSUMED, Format), then `**SPEAKER:** text`, one paragraph per turn. Render: `python3 convert_night_to_audio_remote.py start|status|fetch <file>` (Kokoro on debil), copy the mp3 to XO, never commit it.
