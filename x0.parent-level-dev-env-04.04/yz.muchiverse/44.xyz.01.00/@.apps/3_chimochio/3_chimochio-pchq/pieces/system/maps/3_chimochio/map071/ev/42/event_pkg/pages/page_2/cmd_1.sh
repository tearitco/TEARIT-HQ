#!/bin/sh
cd "$(dirname "$0")/../../.." || exit 1
ENT="${MUCHI_TARGET_ENT:-$PWD}"
D="$ENT"
while [ "$D" != "/" ] && [ ! -d "$D/xyzfs" ]; do D="$(dirname "$D")"; done
exec "$D/&.widgits/events-hq/ops/+x/mr_show_text.+x" "$ENT" 'Sinder In love with the queen.some Believe he is the rightful clown king.(clowns have no king believe anarchy only problem lol Lucky vowed to help oneday free his people. They are reluctant allies.'
