# How a listener calls Cursword

Linux. `<house>` is the folder that holds `@.apps` and `xyzfs`. The listener itself is not part of this.

## Once: build

    cd <house>
    mkdir -p @.apps/cursword/ops/+x '&.widgits/listener/ops/+x'
    gcc -std=gnu11 -O2 -o @.apps/cursword/ops/+x/cursword_op.+x @.apps/cursword/ops/cursword_op.c -lm
    gcc -std=gnu11 -O2 -o '&.widgits/listener/ops/+x/voice_say.+x' '&.widgits/listener/ops/voice_say.c'
    gcc -std=c11 -O2 -w -o '&.widgits/events-hq/ops/+x/khtpm_events_hq_manager.+x' '&.widgits/events-hq/ops/khtpm_events_hq_manager.c'

The third line matters: an older events editor shows these rows garbled. Close any open events editor first.

For the `hai` brain, once, in the hai folder (the `HAI_HOME` row of `&.hq-apps/hai-cli/hai_home.pdl`,
else `~/.local/share/harnecient-hai`):

    gcc -std=gnu11 -O2 -Iops -o ops/hai_chat ops/hai_chat.c ops/hai_chat_core.c

The `haiku` brain needs `claude` signed in, at `~/.local/bin/claude` or `/usr/local/bin/claude`
(or set `CURSWORD_CLAUDE` to it).

## Each time something is heard

    cd <house>
    D="${AVANTASY_DATA:-$HOME/.local/share/house-listener}"
    C="$PWD/@.apps/cursword/ops/+x/cursword_op.+x"
    mkdir -p "$D/cursword"
    printf '%s' "$HEARD" > "$D/cursword/heard"
    if "$C" hear >/dev/null && [ -f "$D/cursword/say" ]; then
        '&.widgits/listener/ops/+x/voice_say.+x' --voice cursword < "$D/cursword/say" >/dev/null
        "$C" spoken >/dev/null
        rm -f "$D/cursword/say"
    fi

- `$HEARD` is the text heard. Keep it in a variable and write it with `printf '%s'`. Never paste it into a command.
- No `say` file means silence. Exit 3 means he was busy and the sentence was dropped.
- `spoken` tells him the reply has been played. Without it he stays deaf for 20 seconds.
- A model reply can take a few seconds (haiku about 3 s here), at most the `LIMIT` row.

## Typed

    "$C" use haiku        # or hai, events; prints what he would say
    "$C" which
    "$C" state
    "$C" table

## A Cursword that already exists on the desk

His menu rows did not change in this round.

## Every line, for learning

Call the block above for **every** chat line, not only ones that name him: `hear` hands the line to the `heard` page first (also when he is busy, then exits 3), and only then decides whether to answer.
