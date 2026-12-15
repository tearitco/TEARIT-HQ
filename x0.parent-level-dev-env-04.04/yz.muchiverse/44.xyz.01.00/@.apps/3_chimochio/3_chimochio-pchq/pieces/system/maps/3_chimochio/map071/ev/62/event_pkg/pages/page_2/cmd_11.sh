#!/bin/sh
cd "$(dirname "$0")/../../.." || exit 1
ENT="${MUCHI_TARGET_ENT:-$PWD}"
D="$ENT"
while [ "$D" != "/" ] && [ ! -d "$D/xyzfs" ]; do D="$(dirname "$D")"; done
exec "$D/&.widgits/events-hq/ops/+x/mr_show_text.+x" "$ENT" 'Cooks 5 foods. Food goes bad after 3 days Restores full hunger. And 5 health Food has 50% chance to cause "waste" after eating. If hunger is already full 100% chance 2 waste'
