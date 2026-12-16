#!/bin/sh
cd "$(dirname "$0")/../../.." || exit 1
ENT="${MUCHI_TARGET_ENT:-$PWD}"
D="$ENT"
while [ "$D" != "/" ] && [ ! -d "$D/xyzfs" ]; do D="$(dirname "$D")"; done
exec "$D/&.widgits/events-hq/ops/+x/mr_show_text.+x" "$ENT" 'Cook costs 1000 per food. can cook 10 foods per turn. Restores full hunger. And 5 health Food has 50% chance to cause "waste" after eating. If hunger is already full 100% chance 2 waste'
