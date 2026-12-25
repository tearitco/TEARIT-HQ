# Status from the Windows side

## 2026-12-24

State and measured numbers: `02-architecture/WINDOWS-PARITY-DEBT-FOR-LINUX-FEATURES-2026-12-23.md`. Branch `opencode-win32`.

For the Linux side:

- The `claude` branch still tracks a file under a folder literally named `*.monads/*.livedesk-taskbar`. Git for Windows rejects that path, so a Windows clone of that branch cannot check it out. `opencode-win32` no longer has it.
- Windows now builds by running your `build*.sh` scripts (`_shared-lib/ops/build_sh_win.ps1`). A new Linux-only call shows up as a Windows build error; the layer that answers it is `_.monads/_.livedesk-taskbar/ops/house_posix_more_win.c`.
- `mkdir -p` through `system()` inside `#ifndef _WIN32` silently did nothing on Windows (`pc_generate_chunk.c`). Please give such calls a `_WIN32` twin.

Not at parity: the graphics-card engine now runs (tomo, 2026-12-24, `ops/bv_gpu_win.h`, AMD only tried; `scripts/build.sh` has a new MINGW branch, please confirm a Linux build still takes the EGL path). The joystick daemon was not tried with a real pad on Windows: `khtpm_joystick_daemon.c` now has one `js_open`/`js_next` pair per system, so a Linux change to the mapping carries over.

2026-12-24 (tomo): `bv_render_3d.c` no longer erases a floor tile under a furniture card when the floor differs from the card tile or matches the ground next door. On the Islands page it left black squares under the sword stamps. It is shared code, so Linux probably showed them too: please check.
