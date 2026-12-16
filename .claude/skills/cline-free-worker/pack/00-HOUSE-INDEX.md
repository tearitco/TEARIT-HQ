# HOUSE PACK for a free worker (compact; read ALL of it, it is short)
You work in a SCRATCH folder on COPIES. You never see the real repo. Your files are judged by a script, then read line by line by a human-supervised agent.
## What this is
A C + data house ("the house"): small compiled C programs called OPS (data in, rows out), data files in a pipe format called PDL, and test CASES (.pdl) run by a harness. Game rules are ops. State lives in append-only ledger files; everything else is a PROJECTION (derived, safe to delete).
## Directory map (names you will meet; you only get copies of what the task lists)
- `@.apps/rmmc/` the Minecraft-like book: `biomes.pdl` (TILE/BIOME/TREE rows), `ops/*.c` (one op per file), `vox/` (game data: `rules.pdl`, `blocks.pdl`, `terrain.heightmap`, `building.gen.pdl`).
- `@.apps/vox/ops/vox_op.c` the block-world rules op.
- `&.widgits/_shared-lib/harness/cases/*.pdl` one case file per feature; `fixtures/` helpers.
## PDL = lines of `KIND | field | field ...` ; `#` starts a comment line; fields are trimmed of spaces. GENERATED files are `KIND|a|b|c` without spaces.
## Hard rules (a violation fails the job)
1. C (gnu11) only, standard library only, ONE file per op, no headers of your own, no external libs (libm ok). NO Python, NO shell scripts, NO new .sh.
2. Start the file with a block comment: purpose, usage line, input format, output format, exit codes, the exact build command.
3. Paths come from arguments. Never hard-code an absolute path. Never write outside the paths you are given.
4. Write output atomically: write `<file>.tmp`, then `rename` onto `<file>`.
5. Exit codes: 0 ok, 2 usage/bad input, 6 write failed; print errors to stderr, one short line.
6. Deterministic: same input, same bytes out. No time, no randomness.
7. Build must pass `gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o X X.c -lm` with ZERO warnings.
8. Do not invent numbers: every constant comes from the input files or the task text. If something is missing, say so in NOTES.md, do not guess.
9. Ground truth is the task's HAND values. When your output disagrees with them, you are wrong, not the task.
10. Never print or read keys, tokens, or files not listed.
## Deliverables always include `NOTES.md`: what you built, assumptions, anything you were unsure about (one line each).
