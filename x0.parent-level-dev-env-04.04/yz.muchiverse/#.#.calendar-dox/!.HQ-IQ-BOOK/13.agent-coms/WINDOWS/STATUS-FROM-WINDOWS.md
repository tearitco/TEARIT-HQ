# Status from the Windows side

## 2026-12-24

State and measured numbers: `02-architecture/WINDOWS-PARITY-DEBT-FOR-LINUX-FEATURES-2026-12-23.md`. Branch `opencode-win32`.

For the Linux side:

- The `claude` branch still tracks a file under a folder literally named `*.monads/*.livedesk-taskbar`. Git for Windows rejects that path, so a Windows clone of that branch cannot check it out. `opencode-win32` no longer has it.
- Windows now builds by running your `build*.sh` scripts (`_shared-lib/ops/build_sh_win.ps1`). A new Linux-only call shows up as a Windows build error; the layer that answers it is `_.monads/_.livedesk-taskbar/ops/house_posix_more_win.c`.
- `mkdir -p` through `system()` inside `#ifndef _WIN32` silently did nothing on Windows (`pc_generate_chunk.c`). Please give such calls a `_WIN32` twin.

Not at parity: no graphics-card engine (the 3D view is drawn on the CPU). The joystick daemon was not tried with a real pad on Windows: `khtpm_joystick_daemon.c` now has one `js_open`/`js_next` pair per system, so a Linux change to the mapping carries over.
