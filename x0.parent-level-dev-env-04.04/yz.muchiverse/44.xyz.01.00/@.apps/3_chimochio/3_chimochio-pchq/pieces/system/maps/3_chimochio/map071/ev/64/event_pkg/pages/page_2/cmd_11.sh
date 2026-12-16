#!/bin/sh
cd "$(dirname "$0")/../../.." || exit 1
ENT="${MUCHI_TARGET_ENT:-$PWD}"
D="$ENT"
while [ "$D" != "/" ] && [ ! -d "$D/xyzfs" ]; do D="$(dirname "$D")"; done
exec "$D/&.widgits/events-hq/ops/+x/mr_show_text.+x" "$ENT" 'Pray with opponent -2 loyalty to enemy (or) IF behind white restore 1 loyalt to all (or) Restore 1 loyalty to 4 squares. (or) Gives 3 soul if adjacent to King.'
