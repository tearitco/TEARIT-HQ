# video-player-hq

The house player for watching a short video, with sound (rebuilt 2026-12-29).

    sh open_video_player_hq.sh <video file>      # opens paused at the start

Press the big **PLAY** button or **Space**. **RESTART**, **back 5s**, **ahead 5s**; click the bar to jump; drag the window corner to resize. A file can also be dropped on the window. The Toys menu opens it empty.

## How it works
- `ops/video_player_manager.c` runs ffmpeg to decode frames at **exactly the size of the picture box** (the renderer writes it to `canvas_view.txt`), so nothing is stretched. Frames go to `/dev/shm`, two files swapped in place, filled with `splice`.
- Sound: a child process feeds ffmpeg's PCM to PulseAudio itself and reports how much has been **heard**; the picture follows that clock. A file with no sound track says so in the window.
- Pause stops the sound child and leaves the decoder blocked on its pipe; the manager sleeps in `poll()` with no timeout.
- Renderer support (generic): `<window space_action="...">`, a `<bar>` on a flat canvas page, and window class `video-canvas` (a new frame repaints only the picture box; frames are picked up at up to about 30 a second).
- Commands (`ops/video_player_op.c` <package_dir> VERB): add|open <path>, play, pause, toggle, restart, back, fwd, seek <0..1>, clear.
- Build needs `libpulse-dev` and ffmpeg. Linux only (inotify, /dev/shm).
- Harness: `&.widgits/_shared-lib/harness/video_player.pal`. Probe: `video_player_manager --probe <file>`.

## Removed on 2026-12-29 (in git history if wanted back)
The queue list with next/prev, the scene thumbnails and the file-check side panel.

## Two rules learned in the old player, still in force
A manager that owns a child writing to a pipe closes its read end before waiting for the child. Measure the real delivery rate, not the elapsed clock.
