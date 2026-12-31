# Cursword: answering to his name

When something heard names Cursword, he leaves one short reply. Anything else gets silence.

## What to edit

| To change | Edit | Then |
|---|---|---|
| The names he answers to | `cursword.pdl`, the `CALL` rows | save; nothing to rebuild |
| What he says | `cursword.pdl`, the `REPLY` rows (used in order, then round again) | save; nothing to rebuild |
| What happens when called | the `called` event: right-click Cursword, `Events (hq)`, or edit `events/called/event_pkg/pages/page_1/event.ir.pdl` | save in events-hq |

Do not edit `event.pal` or `cmd_1.sh`: they are generated.

Names match as whole words, ignoring capitals and punctuation. So `curse word` also answers to "Curse-word!",
and to any ordinary sentence that really contains those two words. If the TV sets him off, delete that `CALL` row.

## Where to see it

- Right-click Cursword, `Events (hq)`: the event.
- Right-click Cursword, `Dir`: his own folder, and this folder.

## The pieces

- `ops/cursword_op.c`: the one program.
- `verbs.pdl`: tells `verbgen` to make the event page.
- `HOWTO-WIRE.md`: the commands a listener runs.
- Test: harness case `cursword` (`&.widgits/_shared-lib/harness/cursword.pal`).
