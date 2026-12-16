#!/bin/sh
cd "$(dirname "$0")/../../.." || exit 1
ENT="${MUCHI_TARGET_ENT:-$PWD}"
D="$ENT"
while [ "$D" != "/" ] && [ ! -d "$D/xyzfs" ]; do D="$(dirname "$D")"; done
exec "$D/&.widgits/events-hq/ops/+x/mr_show_text.+x" "$ENT" 'that reminds me of the time, in the has nebule me and my family went on a picnic adventure 2 the borg system , which reminds me , an interesting fact 10 thousand years ago, the borg system , which was'
