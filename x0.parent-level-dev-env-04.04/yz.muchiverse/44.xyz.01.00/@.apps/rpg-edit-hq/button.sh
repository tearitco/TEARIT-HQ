#!/bin/bash
# button.sh - 12.toys row "rpg-edit-hq" (the floating-island edit board on the shared pets-like core). Own board, map book rpg-edit-hq / page start.
# Does not open the piececraft-hq board. Usage: sh button.sh run
[ "${1:-run}" = run ] || exit 0
HOUSE_ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
ADMIT="$HOUSE_ROOT/&.widgits/_shared-lib/ops/+x/cpu_admit_op.+x"   # 2026-12-24 (owner): no NEW window while the machine is busy, for agent and human; CPU_ADMIT_OVERRIDE="<reason>" only for testing limits
if [ -x "$ADMIT" ] && ! MSG=$("$ADMIT" "$HOUSE_ROOT" check rpg-edit-hq-button); then echo "rpg-edit-hq NOT launched: $MSG (override only for testing limits: CPU_ADMIT_OVERRIDE=<reason>)" | tee /tmp/rpg-edit-hq.log; exit 75; fi
HERE="$(cd "$(dirname "$0")" && pwd)"
setsid nohup sh "$HERE/board/open_board.sh" >/tmp/rpg-edit-hq.log 2>&1 < /dev/null &
disown 2>/dev/null || true
echo "rpg-edit-hq launching"
