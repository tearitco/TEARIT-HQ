#!/bin/sh
cd "$(dirname "$0")/../../.." || exit 1
ENT="${MUCHI_TARGET_ENT:-$PWD}"
D="$ENT"
while [ "$D" != "/" ] && [ ! -d "$D/xyzfs" ]; do D="$(dirname "$D")"; done
exec "$D/&.widgits/events-hq/ops/+x/mr_show_text.+x" "$ENT" 'Cause -3 loyalty to any peice in 3 block vicinity. Must be cleaned by "robot" or "clean" skill. If peiece loyalty reaches 3 or below there is a 50% chance diplomat can convert peice.'
