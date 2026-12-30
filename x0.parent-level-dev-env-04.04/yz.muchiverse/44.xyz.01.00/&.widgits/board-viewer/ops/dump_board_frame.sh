#!/bin/sh
# House apostrophe dump for a pc-hq board (key 39). It used to be 'p'.
# When the focused project belongs to an editor host, the visible UI is owned
# by that host's khtpm renderer rather than the board-viewer session. Capture
# the registered host window first so the PNG includes the toolbar, pinned
# pets/chat bars, and footer. Older standalone boards fall back to their
# session frame below.
# Output: /tmp/entity-menu-frame.png and /tmp/entity-menu-frame.png.receipt.txt
ROOT="${1:-}"
[ -n "$ROOT" ] && [ -d "$ROOT" ] || { echo "dump_board_frame: need the board project root" >&2; exit 1; }

# Owner 2026-12-28: "does pressing ' dump a png of the screen to my p desktop folder yet". After every successful dump keep a TIMESTAMPED copy in ~/Desktop/p (only dumps go there, JB 2026-12-30; override: BOARD_DUMP_DIR). The folder is the owner's: it is used only when it already exists, never created here. /tmp/entity-menu-frame.png stays the latest-dump path other tools read.
keep_copy() {
    D="${BOARD_DUMP_DIR:-$HOME/Desktop/p}"
    [ -d "$D" ] && [ -f /tmp/entity-menu-frame.png ] || return 0
    [ -n "$(find "$D" -maxdepth 1 -name 'board-*.png' -mmin -0.025 2>/dev/null | head -n 1)" ] && return 0   # the renderer already kept this same press (khtpm_core_render.c dump_keep_copy): ONE file per press
    cp /tmp/entity-menu-frame.png "$D/board-$(date +%Y%m%d-%H%M%S).png" 2>/dev/null && echo "kept: $D/board-$(date +%Y%m%d-%H%M%S).png" >> /tmp/entity-menu-frame.log
    return 0
}

HOST=""
[ -f "$ROOT/pieces/system/real_project_root.txt" ] && HOST="$(head -n1 "$ROOT/pieces/system/real_project_root.txt" 2>/dev/null)"
case "$HOST" in
    */@.apps/*/*)
        APP_DIR="${HOST%/*}"
        HOUSE="${APP_DIR%/@.apps/*}"
        APP_NAME="${APP_DIR##*/}"
        DUMP="$HOUSE/&.widgits/_shared-lib/ops/+x/dump_frame_png_op.+x"
        if [ -x "$DUMP" ]; then
            for REG in "$HOUSE"/#.desktop/livedesk_hq_windows_*.txt; do
                [ -f "$REG" ] || continue
                ROW="$(head -n1 "$REG" 2>/dev/null)"
                case "$ROW" in
                    *"title=$APP_NAME board"*)
                        case "$ROW" in *'|minimized=0|'*)
                            WIN="${ROW#win=}"
                            WIN="${WIN%%|*}"
                            if [ -n "$WIN" ] && DISPLAY="${DISPLAY:-:0}" "$DUMP" "$WIN" /tmp/entity-menu-frame.png >/tmp/entity-menu-frame.log 2>&1; then
                                printf 'ok=1 png=/tmp/entity-menu-frame.png source=editor-window win=%s host=%s\n' "$WIN" "$HOST" > /tmp/entity-menu-frame.png.receipt.txt
                                keep_copy; exit 0
                            fi
                            ;;
                        esac
                        ;;
                esac
            done
        fi
        ;;
esac

# No real_project_root.txt: still take a visible "* board" window whose title
# names a directory in this project (rpg-edit-hq board for rpg-edit-hq-pchq).
if [ -z "${HOUSE:-}" ]; then
    case "$ROOT" in
        */@.apps/*) HOUSE="${ROOT%%/@.apps/*}" ;;
    esac
fi
DUMP="${DUMP:-$HOUSE/&.widgits/_shared-lib/ops/+x/dump_frame_png_op.+x}"
if [ -n "${HOUSE:-}" ] && [ -x "$DUMP" ]; then
    for REG in "$HOUSE"/#.desktop/livedesk_hq_windows_*.txt; do
        [ -f "$REG" ] || continue
        ROW="$(head -n1 "$REG" 2>/dev/null)"
        case "$ROW" in *'|minimized=0|'*) ;; *) continue ;; esac
        case "$ROW" in *'title='*' board'*) ;; *) continue ;; esac
        TITLE="${ROW#*title=}"
        TITLE="${TITLE%%|*}"
        NAME="${TITLE% board}"
        case "$ROOT" in *"$NAME"*) ;; *) continue ;; esac
        WIN="${ROW#win=}"
        WIN="${WIN%%|*}"
        if [ -n "$WIN" ] && DISPLAY="${DISPLAY:-:0}" "$DUMP" "$WIN" /tmp/entity-menu-frame.png >/tmp/entity-menu-frame.log 2>&1; then
            printf 'ok=1 png=/tmp/entity-menu-frame.png source=board-window win=%s title=%s\n' "$WIN" "$TITLE" > /tmp/entity-menu-frame.png.receipt.txt
            keep_copy; exit 0
        fi
    done
fi

RAW="$ROOT/pieces/display/rgb_frame_2d.raw"
REC="$ROOT/pieces/display/rgb_frame_2d.receipt.txt"
SRC=rgb_frame_2d.raw
if [ ! -f "$RAW" ] || [ ! -f "$REC" ]; then
    RAW="$ROOT/pieces/display/rgb_frame.raw"
    REC="$ROOT/pieces/display/rgb_frame.receipt.txt"
    SRC=rgb_frame.raw
fi
[ -f "$RAW" ] && [ -f "$REC" ] || { echo "dump_board_frame: no 2d frame under $ROOT" >&2; exit 1; }
python3 - "$RAW" "$REC" "$SRC" <<'PY'
import pathlib, struct, sys, time, zlib
raw, rec, src = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]), sys.argv[3]
w = h = 0
for line in rec.read_text().splitlines():
    if line.startswith("frame_w="): w = int(line.split("=", 1)[1])
    if line.startswith("frame_h="): h = int(line.split("=", 1)[1])
data = raw.read_bytes()
if w < 1 or h < 1 or len(data) < w * h * 4:
    sys.exit("dump_board_frame: bad frame size")
def chunk(tag, payload):
    return struct.pack(">I", len(payload)) + tag + payload + struct.pack(">I", zlib.crc32(tag + payload) & 0xFFFFFFFF)
rows = b"".join(b"\x00" + data[y*w*4:(y+1)*w*4] for y in range(h))
png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b"")
out = pathlib.Path("/tmp/entity-menu-frame.png")
out.write_bytes(png)
pathlib.Path("/tmp/entity-menu-frame.png.receipt.txt").write_text(
    "ok=1 png=/tmp/entity-menu-frame.png w=%d h=%d t=%d source=%s\n" % (w, h, int(time.time()), src))
print("ok /tmp/entity-menu-frame.png %dx%d" % (w, h))
PY
keep_copy
