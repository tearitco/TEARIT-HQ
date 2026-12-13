# pack_op: ship any part of the house as a verified ZIP (2026-12-13)
Owner (2026-12-13): "a playable copy of rmmc only as a shipped zip in dec-13 ... make it reusable, we will be doing this a lot as a studio, make it ez, document it." Labels: BUILT = ran today; NOT = not done.

## 1. The three commands (BUILT, ran on rmmc: 6571 files, 45 MB, 22 s)
```
OP=&.widgits/_shared-lib/ops/+x/pack_op.+x          # source ops/pack_op.c; build line in its header
$OP <recipe.pdl> plan   <house>                      # what would ship (changes nothing)
$OP <recipe.pdl> build  <house> <out.zip>            # stage, README + MANIFEST, zip, <out.zip>.sha256
$OP verify <out.zip>                                 # unzip to a temp dir, check every sha256 and size
```
Heavy step: run `build` as `cpu_gate <house> run pack --wait 580 -- nice $OP ...` (it forks a `sha256sum` per file: 6571 files took 22 s and 13 s of system time).
## 2. A recipe is data (same dialect as `instance_op` recipes)
`PACK | name | version`, `INCLUDE | path in the house` (no leading `/`, no `..`), `EXCLUDE | tar pattern`, `README | one line`, `RUN | how to start`. The rmmc one is `@.apps/rmmc/pack.rmmc.pdl` (editor + rmmc book + board engine + shared lib; NO LyfeDesk desktop bar; chats and test rows excluded). To ship another app: copy that file, change the INCLUDE rows, run `plan`, then `build`.
## 3. Safety (in code, not data)
Always excluded: `xyzfs/users`, `.git`, `node_modules`, `.NNEST_ASSETS`, `results`, `entity_menu_history`, `human_input`, `*.7z`. An out.zip inside the house is refused (exit 2); an unsafe INCLUDE is refused (exit 2); every path given to a shell is single-quoted and a path with a quote is refused. Exit: 0 ok, 1 verify mismatch, 2 usage or unsafe recipe, 3 stage or zip failed.
## 4. Evidence
- Built: `XO/32.Dec/dec-13/1.rmmc-playable-2026-12-13.zip`, sha256 cbad825e17c9f38c322d08cc4af5a16522f80da35c6c50577efdb5a799957065. `verify` printed `VERIFIED files=6571`.
- Negative control by hand: one byte appended to one file of an unzipped copy, re-zipped: `verify` printed `MISMATCH @.apps/rpg-edit-hq/ops/pet_net_say.c`, exit 1.
- Harness case `pack_op` (scratch house, `cases/pack_op.pdl`): build, verify, the exclude pattern, `xyzfs/users` and `.git` never ship, `..` / absolute / out-inside-house refused.
- Privacy grep of the zip: no `xyzfs`, no `.git/`, no chat files; the only "wallet" and "hai_chat" names are harness code and fixtures.
## 5. NOT done / limits
- A fresh machine was NOT tried: unzipping elsewhere and launching needs the compiled binaries for that CPU (the zip carries this machine's binaries) and the launch recipe in `@.apps/rmmc/instance.rmmc.pdl`; the README says so. The zip carries the 2026-12-13 known-good ledger (a playable state, no private chat).
- The pack includes all of `@.apps/rpg-edit-hq` (62 MB) because the editor is the player; trimming it is a recipe edit.
- `pack_op.c` was DRAFTED by the free worker `opencode/hy4-flash-free` (first call returned nothing; the second, with `--dir`, wrote 146 lines that compiled with `-Wall -Wextra -Werror` at once). I read every line and changed none; the house recipe, the privacy excludes and all tests are mine.
