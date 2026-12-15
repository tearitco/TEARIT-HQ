#!/bin/sh
cd "$(dirname "$0")/../../.." || exit 1
ENT="${MUCHI_TARGET_ENT:-$PWD}"
D="$ENT"
while [ "$D" != "/" ] && [ ! -d "$D/xyzfs" ]; do D="$(dirname "$D")"; done
exec "$D/&.widgits/events-hq/ops/+x/mr_show_text.+x" "$ENT" 'cost 6 souls. Any peice adjacent to nihilator illusion. is paralyzed with fear and cannot move or use and skills.5 square range cast and effect. must be open space. Ends when no longer adjacent to nihilator'
