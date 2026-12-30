---
name: file-cat
description: Use when you report a file to JB, change Lloyd the cat, or he asks where a file is. Every reported file gets its full path; a click on Lloyd opens its folder.
---
# Files JB can reach (JB 2026-12-29: "i use these files for external content")
- **Say where it is.** Every file you report to JB (Boss, cat, any lead) comes with its path, `~/...`, in the message he reads.
- **Lloyd** = `~/.local/share/house-listener/cat.sh`. He watches mp4, pdf, pptx, md and html (md and html since 2026-12-30). He names the path when a file is new, brought or listed, and writes the last one to `cat-last.txt` beside it.
- **Click Lloyd** on the org chart: `of_cat_open` (`&.widgits/listener/ops/office_calendar.c`) runs `nautilus --select <that file>`; no file yet opens `~/Desktop/p`.
- **Test:** write `x y w h` to `&.hq-apps/voice-light/state/pieces/display/canvas_click.txt` (the input relay's MOUSE_EVENT does not reach the picture), then ask `org.freedesktop.FileManager1 OpenWindowsWithLocations` over gdbus (Wayland: xwininfo cannot see it).

## Deliver the file, with its full path (JB 2026-12-30)
Any time you report something you made: put the FILE where JB can open it (`~/Documents/temp/`, never only `/tmp` or a helper folder) and write its **full path** (`/home/no/Documents/temp/...`). A report about a file is not the file.

## A spoken line about a file is clickable (JB 2026-12-30)
Always add `--file /full/path` to `voice_say` when the line is about a file: the path shows in the chat row (click opens its folder) and is not spoken.
