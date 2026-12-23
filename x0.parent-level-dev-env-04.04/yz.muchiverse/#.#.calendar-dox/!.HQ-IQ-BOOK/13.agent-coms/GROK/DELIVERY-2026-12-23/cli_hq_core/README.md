# cli-hq layers A and B (draft 2026-12-23)

Not installed. Scratch binaries were `/tmp/cli-hq-draft/pty_op` and `vt_dump`, built with `cpu_gate`. No live file and no window.

The session reset once while the first `pty_op` still closed the pty on stdin EOF. That line is fixed: stdin EOF only stops copying keys. The child keeps the pty until it exits.

## What was RAN

- Both sources compiled with `-Wall -Wextra -Werror`.
- `pty_op run 20 5 -- stty size` printed `5 20`.
- `pty_op` with no args exited 2. `pty_op resize 80 24` with a pipe on stdout exited 3 (the ioctl needs the slave).
- `ls --color=always` on a directory with `a.txt`, `b.txt`, and `sub`: 35 bytes. The dump shows `sub` as fg 4 attr 1 (blue, bold). Checked on screen.
- `bash --noprofile --norc -i` given `exit`. The grid shows `bash-5.1$ exit`. The prompt bytes include bracketed-paste `?2004`, which is not applied. Checked on screen.
- `less -R` of two lines, then `q`. The final grid is the typed `q` on the primary screen. less used the alternate screen and then left it (`?1049`). Checked on screen.
- `script -q -c 'vi ...'` wrote `hi` and quit. `vim` is not installed. `/usr/bin/vi` is. The typescript is 456 bytes and contains the alternate-screen enter and leave. The final grid is the script trailer (`Script done`), because vi restored the primary screen. Checked on screen.
- Flipping the first byte of `ls.bytes` to 0 changed the dump (`cmp` exit 1). The harness negative row expects the `U+61` cell to be gone.

The pal harness file was not executed by the harness. The same commands were run by hand.

## Unsupported sequences (consumed, not applied)

- OSC titles (`ESC ]`).
- Bracketed paste `?2004`, cursor keys `?1`, keypad `=`.
- Window ops ending in `t` (`22;0;0t` and the vi size reports).
- Cursor visibility `?25`, `?12`.
- SGR 22, 24, 27, 39, 49 are applied even though they were not on the asked list. 38;2 and 48;5 are implemented and were not in these four recordings.
- No mouse, no charset switching, no double-width, no wrap flag beyond the column edge.

`st.c` and libvterm were not copied.
