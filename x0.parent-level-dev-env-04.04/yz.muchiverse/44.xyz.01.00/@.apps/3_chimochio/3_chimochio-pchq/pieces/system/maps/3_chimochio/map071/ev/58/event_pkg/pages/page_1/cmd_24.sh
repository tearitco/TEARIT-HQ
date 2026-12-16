#!/bin/sh
cd "$(dirname "$0")/../../.." || exit 1
ENT="${MUCHI_TARGET_ENT:-$PWD}"
D="$ENT"
while [ "$D" != "/" ] && [ ! -d "$D/xyzfs" ]; do D="$(dirname "$D")"; done
exec "$D/&.widgits/events-hq/ops/+x/mr_show_text.+x" "$ENT" 'Soul -blast does 2 damage from 10 spaces costs 1 soul Fire- 3 damage from 5 spaces costs 2 soul Spirit blast- 5 damage 2 spaces 3 soul  Nothing blast does 10 damage from 3 spaces. Must charge.'
