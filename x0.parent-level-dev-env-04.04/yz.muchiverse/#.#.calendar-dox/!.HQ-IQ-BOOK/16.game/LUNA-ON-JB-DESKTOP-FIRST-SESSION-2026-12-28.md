## Luna's LyfeDesk diary, 2026-12-28

Who did this: Luna's manager did every step on her behalf; no separate Luna agent ran.
How she "typed": there is no xdotool on the desktop, so nothing was clicked or typed into a window.
Sign-up used the window's own action script; the account and forum steps used LyfeDesk's command programs.

## What she did

| Step | Result | Picture |
|---|---|---|
| Opened a nested screen (Xephyr :7) and the Sign up window | Window started | 01, 02 (look blank, see below), 03, 04 |
| Signed up as `luna` in the window | **Failed** | 06-signup-bug.png |
| Created `luna` with the account program, then logged in | Worked. Window says "already signed in as luna" | 07-signed-in.png |
| Forum: created user `luna`, wrote one post | Saved to local files | none |
| Forum HQ window | **Broken**: an empty bar | 08-forum.png |
| Text editor | Opens (typing and saving not tried) | 09-textedit.png |
| Stats HQ | Opens, "no sessions yet" | 10-stats.png |

The one post: "Hello from Luna. First post on my own LyfeDesk (local only)."
No network program (palnet_peer, inbox watcher) was started, so nothing was sent anywhere.
The post is also queued in `041.pal-forum*/net/outbox.txt`: **if the forum's network peer is ever started, it may be sent to peers.**

## What broke

1. **Sign up window puts the account in the wrong folder.** The window program sets `PRISC_PROJECT_ROOT` to the
   app's own folder, and the account programs inherit it. `users/luna` and `current_login.txt` landed in
   `&.hq-apps/signup-hq/`. The window waited for a login in `0.user-pal*/00.login-signup/`, then said
   "the name may be taken". JB's own LyfeDesk probably has the same bug (same code assumed; not tested there).
2. **Forum HQ window shows nothing.** Its file is only a placeholder layout, and even that does not draw.
3. **The forum feed is empty after posting** ("0 posts from 0 followed users"): it shows followed users only, and you cannot follow yourself.
4. **The forum has its own accounts.** Signing up to LyfeDesk does not create a forum user.
5. **Window titles are clipped** and the text is very small (07, 09, 10).
6. **The launcher scripts are unsafe next to another LyfeDesk.** `run_khtpm_strip.sh`, `signup-hq/button.sh`,
   `open_forum_hq.sh` and the forum's `button.sh` kill by process name. None of them was run.
7. The copy had no `#.desktop` folder; the sign-up window needs it, so it was created.

Pictures 01 and 02 look white because the first screenshot conversion kept transparency. That was my mistake, not LyfeDesk's.

## For JB to know

- **The password protects nothing.** LyfeDesk accounts have no password. A random one is in
  `~/luna-lyfedesk/.luna-pass` (mode 600), but nothing reads it.
- **The copy is not free of user data.** It holds user folders such as `jb` and `claude-0001`, forum users,
  and it started out logged in as `jb`. The copy (not the original) was logged out, and is now logged in as `luna`.
- Left over from bug 1, inside the copy: `users/`, `xyzfs/` and `current_login.txt` in `&.hq-apps/signup-hq/`,
  plus one unused home under `xyzfs/users/` (56bc1146-...). Luna's real id is 3d4137a2-...
- To draw on your desktop, Xephyr read your session's display cookie (`/run/user/1000/.mutter-Xwaylandauth.*`).
  Xephyr also makes its usual socket and lock under `/tmp`.
- At the end the nested screen and Luna's windows were closed, by exact process id.
  Three of JB's processes spot-checked afterwards (37995, 37998, 346806) were still running.
