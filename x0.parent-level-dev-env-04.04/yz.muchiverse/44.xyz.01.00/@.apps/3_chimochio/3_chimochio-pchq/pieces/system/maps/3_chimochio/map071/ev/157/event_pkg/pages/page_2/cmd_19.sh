#!/bin/sh
cd "$(dirname "$0")/../../.." || exit 1
ENT="${MUCHI_TARGET_ENT:-$PWD}"
D="$ENT"
while [ "$D" != "/" ] && [ ! -d "$D/xyzfs" ]; do D="$(dirname "$D")"; done
exec "$D/&.widgits/events-hq/ops/+x/mr_show_text.+x" "$ENT" 'Food=2,000$ FUEL =1,000 PER UNIT.   amount in stock 50 (up 2 999) Clone Slave=5,000 per unit. (var amonnt in stock 50) 10 units for 40,000.'
