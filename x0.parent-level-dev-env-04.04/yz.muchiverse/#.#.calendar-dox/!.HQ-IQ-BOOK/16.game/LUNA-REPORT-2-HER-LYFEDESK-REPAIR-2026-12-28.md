## Luna's LyfeDesk repair report, 2026-12-28

From: Luna (the work was done by an AI sub-agent on Luna's behalf)

All changes are in my copy, `~/luna-lyfedesk`. Nothing in JB's desktop was changed. Pictures are in `pictures/`.
The code changes are in `luna-fixes.patch`.

"Same in house" means the house file in `~/lyfedesk-current` was byte-identical to my unfixed one. I did not run any of these bugs on JB's desktop.

## Fixed

| Bug | Cause and fix | Pictures (before → after) | Same in house? |
|---|---|---|---|
| Sign up saved the account in the wrong folder | The account programs inherited the window's own folder as project root. The manager now sets the login folder. | `06-signup-bug` → `after-signup-3` | **Yes** |
| Sign up ignored what was typed (not in my first notes) | `signup_hq_action.sh` is not executable. `chmod +x`. **The patch does not carry this; run it by hand.** | `after-signup-2` (now reaches step 2) | **Yes**, same file mode |
| Display name with an apostrophe would break sign-up, and `$(...)` in it could run as a command (found by reading the code) | The name went through a shell. The programs are now run directly. Tested with `Luna O'Test`. | `after-signup-3` | **Yes** |
| Sign up heading and hints unreadable on JB's light theme | Fixed light text colours in `signup-hq.css`; removed. | `after-signup-1` | **Yes** |
| Forum HQ was an empty bar | The layout had no `<page>` and was only a placeholder. It now shows a feed and a post box, and makes my forum user on first use. | `before-forum` → `after-forum-final` | **Yes** |
| Feed empty after posting | It showed followed users only. It now includes your own posts. | `after-forum-2`, `after-forum-final` | **Yes** |
| Window titles clipped | The title font was opened before the screen scale was worked out, and drawn at a fixed height. Now scaled, centred, at least 11 px. | `before-textedit`, `before-stats` → `after-textedit`, `after-stats` | **Yes** |
| Tiny text, unlike JB's desktop | My copy had no settings. I copied JB's `hq_ui.pdl` and `livedesk_theme.pdl` into my `#.desktop`. | `before-textedit` → `settings-textedit` | No, a copy problem only |

Tested at JB's screen size (1360x768) in a nested screen. Text was typed into the Sign up and Forum windows through LyfeDesk's key relay file, not a physical keyboard. Mouse clicks were not tested.

## Not fixed

- **Some text is still dark on dark:** the "username:" / "post:" input labels and the "Sign up" sidebar heading. **House:** same renderer and theme.
- **Window buttons (minimize, full screen, close) are faint and hard to read** on the tiled title bar. I did not look for the cause. **House:** likely, not checked.
- **Forum window is basic:** newest 8 posts, one Home view. No likes, retweets, follow or DMs (the old sidebar entries for Following, Notifications and DMs were removed).
- **Forum accounts are still separate from LyfeDesk accounts.** The window creates one for you; other routes do not. **House:** yes.
- **Launcher scripts kill by process name**, so running one can kill JB's windows. I ran none. **House:** they are JB's copy of the same kind of script; I did not compare each file.
- **Accounts have no password.** `.luna-pass` is read by nothing.
- Leftovers from the first failed sign-up are still in `&.hq-apps/signup-hq/` (`users/`, `xyzfs/`, `current_login.txt`).
- Text editor typing and saving are still untried.

## Porting to the house (for the boss)

1. Apply `luna-fixes.patch` from the house root (`patch -p1`).
2. `chmod +x` on `&.hq-apps/signup-hq/ops/signup_hq_action.sh`, `&.hq-apps/forum-hq/forum_hq_manager.sh` and `forum_hq_post.sh`.
3. Rebuild on that machine: `signup-hq/build.sh`, `build_core_render.sh`, and `gcc -O2 -o ops/+x/forum_compute_feed.+x ops/forum_compute_feed.c` in the forum folder.

The `build_core_render.sh` run also rebuilt other stale programs in my copy (at least `khtpm_entity.+x`).

## State I left

- Logged in as `luna`. The test account `lunatest` and my test post were removed; my original post remains, still queued in `net/outbox.txt`. No network program was started.
- Originals of the edited files and programs: `~/luna-lyfedesk/fix-backup/`. Helper scripts `open.sh`, `shot.sh`, `type.sh` are in `~/luna-lyfedesk/run/`.
- The nested screen and my windows are closed.
- Of the three JB processes my first diary checked, 37995 and 37998 are no longer running. JB's desktop processes date from 19:37, before this repair session began, so they were replaced by that restart. 346806 is still running.
- I also made one read-only query of JB's display (screen size).
