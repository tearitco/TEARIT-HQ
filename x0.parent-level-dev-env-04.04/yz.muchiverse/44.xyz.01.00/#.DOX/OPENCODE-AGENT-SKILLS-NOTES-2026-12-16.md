# Opencode Agent Skills / Handoff Notes (2026-12-16)

Purpose: practical notes for less-skilled agents working on `opencode` in TEARIT-HQ.
This is a working note, not lore. Verify against code before trusting any claim.

## Where to work
- Repo: `/home/debil/Desktop/github/TEARIT-HQ` (branch `opencode`).
- House root for apps/ops: `x0.parent-level-dev-env-04.04/yz.muchiverse/44.xyz.01.00/`.
- Read `AGENTS.md` first. Read the HQ-IQ-BOOK route table for your task.
- Never touch `xyzfs/users/` (private). Never print secrets.

## Commit/push discipline
- Commit only files you changed: `git add <path>` per file, never `git add -A`.
- Use explicit pathspec commit: `git commit -m "..." -- <paths>`.
- Push only when the owner says push: `git push origin opencode`.
- Runtime/state files under `#.desktop/` and built binaries are usually noise; do not sweep them in.

## Chimochio (SECRETS) quick map
- App: `@.apps/chimochio/` (ops, rules.pdl, modes.pdl, personalities.pdl, data/, tests/).
- Shared parsing helpers (no .h): `@.apps/chimochio/ops/chim_common.c` is text-included by ops that opt in.
- Cross-process sharing is a shared op (separate .+x), not duplicated logic.
- Build an op: `gcc -std=gnu11 -Wall -Wextra -O2 -o @.apps/chimochio/ops/+x/<name>.+x @.apps/chimochio/ops/<name>.c [-lm]`.
  Ops needing `-lm`: `chim_xp_op`, `chim_stats_op`, `chim_attention_op`, `chim_ai3_op`, `chim_ladder_op` (llround/pow).
- Real match proof ledger: `/tmp/opencode/fullmatch/ledger.pdl` (if present).

## Board/viewer driving (real)
- Engine arrows are relay codes 1000 left / 1001 right / 1002 up / 1003 down, then 126 (nudge) to `<session>/pieces/apps/player_app/interact_relay.txt`.
- Possess/select: `bv_keys.+x <session> '\n'`. Verify `possessed_id` in xelector state; HUD can lie.
- Screenshots: `&.widgits/_shared-lib/ops/+x/dump_frame_png_op.+x <winid> <out.png>`.
- Per-session board-viewer uid scoping is fixed (see HOUSE_CODE_PITFALLS 2026-12-16). Do not re-fix.

## Sound
- This machine has no `paplay`; use ffmpeg pulse output (`-f pulse default`). Shared core has fallback.

## Opening boards/windows
- CDDA toy window: `sh @.apps/cdda-hq/button.sh run` (house root resolved by script).
- Civ pchq board: `PCHQ_PKG=$PWD/@.apps/civ-snes/civ-snes-pchq sh @.apps/piececraft-hq/open_pchq_board.sh $PWD`
- Dwarf fortress (standalone): `cd 201.dwarf-fortress && sh button.sh compile && nice -n 10 ./dwarf_fortress`.
- Keep the existing soulpen/rpg-edit board open unless owner asks to relaunch.

## Free worker / swarm rule
- Bounded, checkable drafts only. Scratch copies only. Never live repo/private data.
- Judge with a script and read every line before install. "Verified" is not evidence.
- Report percent/status; do not run workers in a loop.

## Lore location (moved in-house 2026-12-16)
- `x0.parent-level-dev-env-04.04/yz.muchiverse/#.#.calendar-dox/!.HQ-IQ-BOOK/22.lore-ip/Soul-Pen-Franchise/`
- Public wiki placeholder: https://tearitco.github.io/tearit-web/wiki/ (Creative Commons notice; lore not published yet).
