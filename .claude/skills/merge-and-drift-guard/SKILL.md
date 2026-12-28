---
name: merge-and-drift-guard
description: Use AFTER any merge that touches C or shell code, BEFORE renaming a program other files look for, and whenever the owner says "it used to work, when did it break, who touched it". The wire_lint op (connections that must exist, functions a merge dropped), how to find the breaking commit in this repo without blaming the wrong one, and the traps from the always-on-top regression (2026-12-28).
---
# Merge and drift guard (every fact RAN 2026-12-28)
Paths are from the house `44.xyz.01.00/`. Example behind all of it: the always-on-top switch. A rename broke it, an op fixed it the same day, and four days later merge `fb99e7b3e` kept the other side's older file. No conflict marker sat on the lost call. It stayed broken for three months because a desktop restart hid it.

## 1. After every merge
`&.widgits/_shared-lib/ops/+x/wire_lint.+x merge <repo> <merge commit>` (about 10 s): `LOST <function>` and `GONE file` lines for what one parent had and the result lacks. Read each: a wanted deletion is fine, anything else is a lost fix. Then run `wire_lint check <house> &.widgits/_shared-lib/wires.pdl` and the harness case of each feature you touched. It sees functions and files, not a changed line inside a function: that is what the wires are for.

## 2. Wires, not hashes
`wires.pdl` row: `WIRE | id | file | must or never | exact text | why`. Add one when a feature hangs on a single call or name in another file, above all after repairing it. A hash fails on every normal edit, so people learn to ignore it. `build_core_render.sh` checks the list at each build and warns; case `wire_lint`.

## 3. Renaming a program
Search every place that finds processes by name (`pgrep`, `strstr(cmdline`, `/proc/*/comm`) in `.c` AND `.sh`, including quit, restart and emergency scripts. `khtpm_entity` replaced `khtpm_core_render` for entities on 2026-09-20; the switch, the quit script and `EMERGENCY_CLOSE.sh` all kept looking for the old name.

## 4. "When did it break?" in this repo
- Bisect on `git rev-list --first-parent`, not on dates: parallel branches interleave and the answer flips.
- Compare the SAME path: a demo copy (`network-browser-demo`) and, for a while, a `*.monads` twin hold files of the same name. I blamed the wrong merge until I listed them with `git ls-tree -r -z`.
- Every agent commits as `tearitco`: name the commit and the branch, never a person.

## 5. Settings read only at start
An entity reads `livedesk_override_redirect.pdl` when it starts. Any switch over such a setting must restart its readers, and cursword is skipped by the normal loops, so check it by name.

## 6. Known lost in fb99e7b3e, not restored
- Right-click through the relay (`dd66a934a`, `kh_ctx_hit`): agents cannot open right-click menus in HQ windows; a real mouse can.
- Robot events running on the entity that carries them in its Inventory (`cb048b18a`, `kh_inventory_host_dir`).
Read those commits before rebuilding: later code may cover part of it.

## 7. Who else is here? (2026-12-28)
After a crash two sessions can both be continued from one conversation (`claude -c` twice) and edit the same files. Before building or committing: `git status` on the folder, `git log -3`, and look for a second `claude` process. If a file changed that you did not change, leave it to the other session and say so.
