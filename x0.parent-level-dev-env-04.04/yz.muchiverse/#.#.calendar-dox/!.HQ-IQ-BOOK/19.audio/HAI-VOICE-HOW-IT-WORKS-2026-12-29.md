# hai-voice: how the house voice works (2026-12-29)

Open it from the `hai` menu, row `hai-voice` (`voice_ear.+x open`). The window is resizable and shows who is talking, the org chart and the chat.

## Who answers, by name
Listeners are small shell loops kept outside the repo in `~/.local/share/house-listener/`; each sleeps until `heard.txt` grows (`file_wait_op`) and answers only to its own names.

| Say | Answers | Voice (`speakers.pdl`) | What they do |
|---|---|---|---|
| Luna | Luna, head of AI | luna | reports on their team; talks AI |
| Zurg | Zurg | zurg | their work and hai |
| Selah | Selah | selah | the Windows team |
| Rahweh / Maxine | the playtesters | rahweh / maxine (British child voices) | answer from their own playtest notes |
| Lucky / duckling | chief of staff and apprentice | lucky / duckling | who is idle and why, scoldings and replies; only what reports show |
| Lloyd (also heard as loy, woo) or cat | Lloyd the file cat | duckling voice | reads the top three videos; "Lloyd, find <words>" copies a file to `~/Desktop/p/cat-brought`; meows at a new one. No AI model |
| (nothing) | the Boss | opus | JB types; the Boss answers by voice |

## Rules
- Speech the microphone hears is never approval for deleting, publishing, spending or new permissions: those are typed.
- `speak_off` in the data folder is the owner's; agents never remove it.
- Voices are made on the Mac (`house-tts-mac`), never a heavy job on the laptop. A long answer is split into at most 4 pieces; `ledger.txt` rows show `failed N`.
- Keep answers short. Chat rows keep up to 1100 characters.

## Adding a new name
1. A voice: `KMAP` and `FX` rows in `@.apps/pet-trainer/voices.pdl`, a `SPEAKER` row in `&.widgits/listener/speakers.pdl`; copy `voices.pdl` to the Mac and restart its server.
2. A listener: copy `kids.sh` or `cat.sh`; use a lock, `file_wait_op`, and match only its own names.
3. Add its names to the other listeners' ignore list (`luna.sh`), so two do not answer at once.

## Known limits
- The listener scripts and the worker scripts live outside the repo, so a fresh clone does not get them.
- Names are matched in machine transcription; a television can set one off.
- The Windows and jb machines have no voice window of their own.

## Related
`24.org-chart-chat/` (roles, skills, devil badge, gifts and bonds, playtest team), `19.audio/VOICE-ORCHESTRATION-BOSS-AND-WORKERS-LEARNINGS-2026-12-28.md`.

## Playtester fixing rights (JB, 2026-12-29)
Chimochio back-end: both playtesters may fix on their own. Front-end: Maxine may fix her own without approval. The Boss reviews every patch. Other front-end complaints wait.
