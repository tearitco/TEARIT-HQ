#!/bin/sh
cd "$(dirname "$0")/../../.." || exit 1
ENT="${MUCHI_TARGET_ENT:-$PWD}"
D="$ENT"
while [ "$D" != "/" ] && [ ! -d "$D/xyzfs" ]; do D="$(dirname "$D")"; done
exec "$D/&.widgits/events-hq/ops/+x/mr_show_text.+x" "$ENT" 'flip 4 coins    if 1 heads do no damage. if 2 head do 1 damage 3 heads 2 damage 4 heads 3 damage.  always does 1 extra damage to clone/clown.'
