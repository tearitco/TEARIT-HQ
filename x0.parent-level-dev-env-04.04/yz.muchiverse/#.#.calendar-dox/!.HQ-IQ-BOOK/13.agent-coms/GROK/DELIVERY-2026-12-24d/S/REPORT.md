# S. CPU leak sweep

Read-only. Nothing was killed. `cpu_lint` baseline was not edited. One sample, 2026-12-24 about 03:50 local.

## RAN (this machine, one look)

`/proc/loadavg`: `1.46 3.00 2.33`. The 5-minute load is higher than the instant load, so a spike already cooled. `Tctl` was 72750 (72.8 C) on hwmon2. I did not watch it for a minute.

| pid | elapsed | %CPU | what |
|---|---|---|---|
| 1658344 | 7 min | 6.1 | `khtpm_core_render` on `rpg-edit-hq/instances/1798112585-1657985`. Pid 1657985 is not in `/proc`. |
| 1658711 | 7 min | 4.9 | `bv_render_3d.+x --daemon`. cwd is session `1798112586-1658293`, and that directory's proc 1658293 is alive. Not an orphan at this sample. |
| 1173381 | 2 h 40 m | 1.4 | co-lab renderer |
| 8687 | 9 h | 0.7 | taskbar strip renderer |
| 8771 | 9 h | 0.6 | `cpu_guard` |

Claude's two deleted-session engines were already gone at this sample. I did not see them.

## READ (wake-ups computed from the sleep constant, not measured)

Ranked by computed wakes times "this is a loop", from the files the search actually returned. A `usleep` inside a bounded retry is not the same as a frame loop. I marked which is which only where I read the line.

| file:line | pattern | wakes/s (READ, 1000 ms / sleep) | fix |
|---|---|---|---|
| `^.hai-horn/system/renderer.c:225` and the same `usleep(2000)` in `01.muchi-pals`, `101.ledger-player-npc-simple+3`, `101.mutaclsym` renderers | 2 ms sleep in the render file | 500 | only if that old app is running; I did not see those processes. Leave them until one is live. |
| `khtpm_entity.c:4261` and `:4269`, `:5442`, `:6744`, `:6774` | `usleep(5000)` | 200 | read each call. Several neighbours are capped (`20ms * 50`). Do not blanket-slow a 1-second wait. |
| `khtpm_core_render.c:15039` | `usleep(5000)` after `XSync` | 200 | READ the caller before changing it. The frame loop at 4185 is 30 ms (33/s) on purpose (comment 2026-09-13). |
| `khtpm_render_ascii.c:88` | `usleep(16667)` | 60 | frame cap. Not a leak by itself. |
| `launch_hq_info_window.sh:66` (piececraft and copied session trees) | `tail -f` | blocking, not a spin | not `tail -s 0`. Leave it. |

`read -t` on `/dev/zero` and `tail -s 0` did not match in `*.sh`, `*.c`, `*.pal` this search.

## Not checked

Every `usleep` under 200 ms (the search stopped at 40 hits, mostly old app copies and the taskbar). `popen`/`system` per tick. Shell loops over pixels. Pal `while` with no sleep. Whether pid 1658344's window is really gone, beyond "pid 1657985 is dead". A second sample. debil.

## Guard draft

`orphan-engine.diff` in this folder. Not applied. It exits a `bv_render_3d --daemon` when its cwd session directory is gone, or when the window pid in the session name is dead. The live engine above would stay, because 1658293 is alive.
