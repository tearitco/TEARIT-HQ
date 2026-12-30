#!/bin/sh
# build_dsr_manager.sh - build DSR's own real manager, same -o +x/<name>.+x
# pattern every other real manager in this house uses.
set -e
cd "$(dirname "$0")"
mkdir -p +x
CC=${CC:-gcc}
CFLAGS="-std=c11 -Wall -O2 -D_POSIX_C_SOURCE=199309L"
echo "-- dsr_manager.c -> +x/dsr_manager.+x"
$CC $CFLAGS -o +x/dsr_manager.+x dsr_manager.c
echo "OK +x/dsr_manager.+x"
$CC $CFLAGS -o +x/dsr_op.+x dsr_op.c
echo "OK +x/dsr_op.+x"
$CC $CFLAGS -o +x/dsr_sweep_op.+x dsr_sweep_op.c
echo "OK +x/dsr_sweep_op.+x"
$CC -std=c11 -Wall -O2 -D_POSIX_C_SOURCE=200809L -o +x/dsr_click_op.+x dsr_click_op.c
echo "OK +x/dsr_click_op.+x"
# robot players (2026-12-29): test tool, not needed to play
$CC -std=gnu11 -O2 -o +x/dsr_player_op.+x dsr_player_op.c -lm
echo "OK +x/dsr_player_op.+x"
