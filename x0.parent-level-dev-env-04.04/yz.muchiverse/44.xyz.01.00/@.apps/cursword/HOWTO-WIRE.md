# How a listener calls Cursword

Commands for Linux. `<house>` is the folder that holds `@.apps` and `xyzfs`. The listener itself is not part of this.

## Once: build the program

    cd <house>
    mkdir -p @.apps/cursword/ops/+x
    gcc -std=gnu11 -O2 -o @.apps/cursword/ops/+x/cursword_op.+x @.apps/cursword/ops/cursword_op.c

## Each time something is heard

    cd <house>
    D="${AVANTASY_DATA:-$HOME/.local/share/house-listener}"
    mkdir -p "$D/cursword"
    printf '%s' "$HEARD" > "$D/cursword/heard"
    sh '&.widgits/events-hq/ops/play_event.sh' "$PWD/@.apps/cursword/events/called" "$PWD" ui >/dev/null
    if [ -f "$D/cursword/say" ]; then cat "$D/cursword/say"; fi      # the reply; speak this

- `$HEARD` is the text heard. Keep it in a variable and write it with `printf '%s'`. Never paste it into the command itself.
- No `say` file means he was not called. An old reply is removed at the start of every run.
- `heard` is removed once read. Only calls are logged, in `$D/cursword/ledger.txt`, without the heard text.
- Run one call at a time: two at once share the same `heard` and `say` files.
- `play_event.sh` also writes its own log, `@.apps/cursword/events/called/master_ledger.txt`.

## A Cursword that already exists on the desk

The menu change in this patch is in the two tracked copies of Cursword (`_.monads/_.cursword` and `xyzfs/_seed`).
A Cursword already living in a user folder keeps its old menu. To update it, the owner edits that Cursword's
`meta.pdl` (and `menu.chtpm`): copy the `Dir` and `Events (hq)` rows from
`xyzfs/_seed/livedesk/pals/cursword/`.
