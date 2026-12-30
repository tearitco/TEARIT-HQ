---
name: org-chart-office-look
description: Use BEFORE changing the look of the ORG chart in hai-voice (windows, sky, night city, pets on the floor, desks, sprites, right-click menu). JB's approved look and the rules he gave, so it is not broken or re-asked.
---
# The ORG chart's office, as JB approved it (2026-12-29)
Data: `@.apps/org-chart/office_bg.pdl` (sky, ships, skyline, pets), `org.pdl` (desk styles). Code: `&.widgits/listener/ops/office*.c`.
- **The night sky is the look he loves** ("beautiful i love that night sky"): `SKY | 19:30 | night | sky_night | 56668c | ffd070 | 8` ships, `DRIFT | 20`, the four extra SHIP rows and three extra CITY rows, held by `AT | 20:00` (this machine's clock said afternoon while it was his night). Delete the AT row only if he asks to follow the clock.
- **The window wall is never dropped** to make room: the pets' row gives up space first, then the desks shrink (`office.c`).
- **The whole org stays on screen.**
- **The cat and the dog sit still, side by side, never overlapping** (`ROAM | 0 | 0`). He tired of them wandering over each other.
- **Right click = the in-window menu** (skill `khtpm-house-standards`), with the sprite and Dir.
- His own sprite art (`STYLE ... @name`) lives in the listener data folder's `sprites/`, never in the repo.
**Proof for any change here:** a photo of the hai-voice window you opened and looked at, and the `org_chart` case.
