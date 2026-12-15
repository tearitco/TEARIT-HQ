# Chimochio board: where it is, where its RPG Maker art lives, and why opencode on debil saw generic tiles (2026-12-15)

## The board
- **Chimochio = the classic 4x4 / 4-player board, `map071` (42x52 tiles)** of the owner's RPG Maker MV project "The Sword of the Spirit" (TSOTS). Source doc: `22.lore-ip/TSOTS-GAME-FAMILY-AND-LEVEL-MAP-2026-11-05.md` (row "classic board / chimochio 4x4"), also `16.game/TSOTS-SECRETS-VISION-SUMMARY-2026-11-05.md`.
- **On disk:** `44.xyz.01.00/@.apps/piececraft-hq/pieces/system/maps/tsots/map071/` : `map.painted.png` (1008x1248, the painted board picture, 698 KB), `cells.png` / `cells.rgba` / `cells.txt` (tile cells), `map.txt`, `layers.txt`, `events.txt`, `extrusion.pdl` (3D), `parallax.*` (sunset sky), `assets.pdl` (pointer rows). The other 97 imported maps are siblings (`map001` ...), data in `tsots/db/` (actors, enemies, items, skills as RPG Maker JSON converted to txt).
- **As an editor book (NEW today):** `44.xyz.01.00/@.apps/3_chimochio/` = one page `map071`, copied from the above (14 MB), `edit_open.sh <house> 3_chimochio map071` answers `pages=1`. In the editor: book cell -> `3_chimochio`. Not yet seen on screen by me.

## Where the RPG Maker art (tiles + sprites) lives: OUTSIDE the house folder
`#.NNEST_ASSETS/` at the REPO ROOT (`/home/no/Desktop/github/work/NNEST-12.00/#.NNEST_ASSETS`, 562 MB, 18,698 tracked files). Used by the board: `rmmv-www-img/` (RPG Maker tilesets and character sprites, 59 MB; never write into it), `tsots-parallax/` (28 MB, 92 pointer rows), `tsots-characters/` (7 MB). Other folders there: cdda/df/doom/mineclonia tilesets, rta-* city maps, terumon, tearit-co, video.
The maps do not carry the art; `assets.pdl` rows point at it (decision D202, reader `&.widgits/_shared-lib/asset_ptr.c`): `ASSET | <file here> | <path relative to the REPO ROOT>`, and the repo root is "the nearest ancestor folder that contains `#.NNEST_ASSETS`". Targets are written with the full path `x0.parent-level-dev-env-04.04/yz.muchiverse/44.xyz.01.00/...`.

## Why opencode on debil showed only generic tiles (root cause, 2026-12-15)
The debil mirror (`~/house-mirror`) was made from the HOUSE folder only. `#.NNEST_ASSETS` lives one level above it, so debil had none of the art, and the target path `x0.../44.xyz.01.00/...` did not exist there either: the pointers resolved to nothing and the renderer fell back to generic tiles. opencode was not at fault ("clueless" = it could not see the files).
**Fixed 2026-12-15 on debil:** copied `#.NNEST_ASSETS/{tsots-parallax,rmmv-www-img,tsots-characters}` (94 MB) to `~/house-mirror/#.NNEST_ASSETS`, and made the path `~/house-mirror/x0.parent-level-dev-env-04.04/yz.muchiverse/44.xyz.01.00` point at `~/house-mirror/44.xyz.01.00` (a scratch-only link on debil, never in the repo). Checked: `Sunset.png` and `map071/map.painted.png` resolve there. NOT checked: a render on debil.
If a render on debil still shows generic tiles, check in this order: (1) `ls ~/house-mirror/#.NNEST_ASSETS` ; (2) the link above; (3) that the program was started from `~/house-mirror`; (4) other asset folders referenced by `assets.pdl` rows (`grep -rh '^ASSET' --include=assets.pdl .`): copy only what is named.

## What was true in 2D and 3D before (and what to verify)
2D = tile view (`cells.*` + painted `map.png`); 3D = `extrusion.pdl` extruded cells in the pchq board engine (camera keys Y U I O P; skill `pchq-3d-board-driving`). Single/multi-player of this board is NOT proven (games method job, `16.game/GAMES-PLAYABLE-PRESENTABLE-METHOD-DRAFT-JUDGED-NOT-READ-2026-12-15.md`). For any new level never write into `rmmv-www-img`; test overlays in a scratch house.

## First jobs for a worker (judge each, show failing first)
1. Open `3_chimochio` map071 in a scratch editor on debil and take a photograph; open the PNG: real tiles or generic? 2. Write the 4 seat spawn cells from `map.txt` (hand values) and a case that reads them. 3. Single-player move of one piece on the board with a ledger row; then two seats on two machines (same method as DOOM4 N1).
