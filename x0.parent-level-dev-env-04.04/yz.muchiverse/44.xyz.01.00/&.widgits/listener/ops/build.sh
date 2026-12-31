#!/bin/bash
# build.sh - listener ops (pure C). Output: ops/+x/
set -u
SDIR="$(cd "$(dirname "$0")" && pwd)"; mkdir -p "$SDIR/+x"; CC=${CC:-gcc}
for op in vad wer; do $CC -std=gnu11 -Wall -Wno-unused-function -Wno-misleading-indentation -O2 -o "$SDIR/+x/$op.+x" "$SDIR/$op.c" -lm && echo "OK $op" || exit 1; done
for op in voice_set hear listen_capture voice_to_term voice_talk voice_ear; do [ -f "$SDIR/$op.c" ] && { $CC -std=gnu11 -Wall -Wno-unused-function -Wno-misleading-indentation -Wno-format-truncation -O2 -o "$SDIR/+x/$op.+x" "$SDIR/$op.c" -lm $([ $op = voice_ear ] && pkg-config --cflags --libs freetype2) && echo "OK $op" || exit 1; }; done
for op in oz_op oz_code_op; do $CC -std=gnu11 -Wall -Wextra -Wno-format-truncation -Wno-misleading-indentation -O2 -o "$SDIR/+x/$op.+x" "$SDIR/$op.c" -lm && echo "OK $op" || exit 1; done
exit 0
