# Wiring rmmc_stats_op into the driver (READ 2026-12-23, not applied)

No live file was edited. Nothing was RAN. Line numbers are `rmmc_driver.c` as read this session.

## 1. Where an action finishes, and where the bar title is computed

The verb returns at line 403. That line sets `last_key`, `idle_pending`, and calls `sync_view`. It does not compute hunger.

The feed is not rebuilt on every poll. Line 406 opens it only when `last_feed == 0`, or at least 300 ms have passed, and a key, a dirty pick, a ledger change, or 30 s has arrived. Line 413 then sleeps `poll_ms` or `idle_poll_ms`.

Line 407 calls `chrome_feed`. Inside it, lines 288-291 are the bar title:

- line 288 runs `vox_op survival`
- line 289, only when the text contains `survival=on`, runs `vox_op hunger` and parses `hunger=%d max=%d` and ` hp=%d of %d`
- line 290 writes `Hunger n/max  HP n/max` into `meter`
- line 291 appends that meter to `gmbar_title`

That is the place to refresh the flat file: inside the `survival=on` branch, and only because line 406 already decided a rebuild is due. A call on line 403 would also run for keys that do not change the ledger, and it would miss the 30 s idle rebuild.

## 2. How the driver knows the window

`game.pdl` line 6 starts the driver with `--editor-pkg {editor}/rpg-edit-hq-pchq`. `main` stores that in `pkg` (line 321). A harness run can omit it. `pkg` is null then.

Doom does not pass that flag into the HUD. `doom_event.sh` `hud_feed` (lines 146-154) sets `PCHQ_PKG` to each instance directory whose `world_01/state.txt` says `map_id=doom`, then runs `hud_op page`. `hud_op.c` `page` (lines 217-248) reads `PCHQ_PKG` and writes:

- `<pkg>/pieces/display/hud_lines.txt` (the engine draws this only while something is possessed)
- if the path contains `/instances/`, `<pkg>/board/state/hud_ui.txt`, otherwise the parent directory's `board/state/hud_ui.txt`

`rmmc_stats_op` writes the flat `hp=` / `hunger=` file. It does not write those two window files. `hud_op page` does, after the flat file exists at the `SOURCE` path.

`chrome_feed` does not see `pkg` or the house. The two statics below are set on line 407 next to `g_vop = vop`, which is one extra line outside the ten.

```
@@ rmmc_driver.c chrome_feed, the survival=on branch (line 289)
         if (strstr(sv2, "survival=on")) { char *ha[] = { (char *)g_vop, (char *)"hunger", (char *)g_data, (char *)g_led, (char *)actor, NULL }; run_out(ha, hu, sizeof hu); int hg = 0, hm = 0, hp = -1, hpm = 0; sscanf(hu, "hunger=%d max=%d", &hg, &hm); char *q = strstr(hu, " hp="); if (q) sscanf(q, " hp=%d of %d", &hp, &hpm);
             if (hp >= 0) snprintf(meter, sizeof meter, "  |  Hunger %d/%d  HP %d/%d", hg, hm, hp, hpm); else snprintf(meter, sizeof meter, "  |  Hunger %d/%d", hg, hm);
+            if (hp >= 0 && g_house[0] && g_pkg && g_pkg[0]) {
+                char op[600], st[600], ign[8];
+                snprintf(op, sizeof op, "%s/@.apps/rmmc/ops/+x/rmmc_stats_op.+x", g_house);
+                snprintf(st, sizeof st, "%s/@.apps/rmmc/play/hud_stats.txt", g_house);
+                char *sa[] = { op, (char *)g_vop, (char *)g_data, (char *)g_led, (char *)actor, st, NULL };
+                run_out(sa, ign, sizeof ign);
+                snprintf(op, sizeof op, "%s/&.widgits/_shared-lib/ops/+x/hud_op.+x", g_house);
+                setenv("PCHQ_PKG", g_pkg, 1);
+                char *pg[] = { op, "page", (char *)g_house, "rmmc", "x", NULL };
+                run_out(pg, ign, sizeof ign);
+            }
         }
```

`g_house` and `g_pkg` are `static const char *`, assigned at line 407. Not applied.

The first exec is `rmmc_stats_op` once, and only in this branch. The second exec is `hud_op page`, which is what copies the flat file into this window's `hud_lines.txt`. Skipping it leaves the flat file unread by the engine.

## 3. Draft hud.pdl

Not installed. Path would be `@.apps/rmmc/hud.pdl`.

```
# STAT | id | kind | key | max | per | full | half | empty | label | placement | show
STAT | health | number | hp     | 20 | - | - | - | - | HP   | above_hotbar | always
STAT | hunger | number | hunger | 40 | - | - | - | - | FOOD | above_hotbar | always
SOURCE | @.apps/rmmc/play/hud_stats.txt
```

Max 20 and 40 are `survival_hp_max` and `hunger_max` in `rmmc/vox/rules.pdl` lines 228 and 37 (READ). The flat file is the projection `rmmc_stats_op` writes. Until the first survival-on rebuild, that file is absent and `hud_op page` exits 3 (header line 216, READ).

## 4. Risks

- CPU. READ: line 289 already forks `vox_op hunger` on every rebuild. `rmmc_stats_op` forks it again and folds the whole ledger. That is one extra process per rebuild, not per `poll_ms` tick, because line 406 gates the rebuild. Replacing line 289's hunger exec with the stats file (read `hp=` back from the file just written) would keep a single fold. The patch above does not do that, so the loop pays twice while survival is on.
- A window with no `--editor-pkg`. READ: `pkg` stays null (line 321). The patch skips both execs. The bar title at line 290 still updates. `hud_lines.txt` does not.
- Two rmmc windows. The `SOURCE` path is one file. Each driver writes it, then calls `page` for its own `PCHQ_PKG`. The window that ran last has matching lines. The other window keeps its previous `hud_lines.txt` until its driver rebuilds. Two drivers writing `hud_stats.txt` at the same time can mix a temp rename. Doom has the same single-SOURCE shape (`doom/hud.pdl` lines 21-22, READ) because there is one marine file.
- Survival turned off. The branch does not run, so `hud_stats.txt` and `hud_lines.txt` keep the last on values. The bar title drops the meter (line 290). The hearts would stay. A follow-up would delete or rewrite the lines when survival is off. Not in this patch.
- `play/` must exist. `rmmc_stats_op` does not mkdir. A missing directory is exit 3 from the write (READ of the draft op, `write_atomic`).
- `setenv(PCHQ_PKG)` sticks for the rest of the process. A later child inherits it. Doom sets it only for the one `page` call in a shell, so it does not stick (READ `hud_feed`).

## 5. claude review 2026-12-23: DO NOT APPLY the patch as written
The patch passes `g_pkg` (= `--editor-pkg {editor}/rpg-edit-hq-pchq`, game.pdl line 6) as `PCHQ_PKG`. That folder is the SHARED editor package, not a window's `@.apps/rpg-edit-hq/instances/<id>`. `hud_op page` for a path without `/instances/` writes the PARENT's `board/state/hud_ui.txt`, which every editor window reads: rmmc's inventory would show on all windows, the very leak fixed today (D275 addendum 5). Needed first: how the rmmc driver (or a hook) learns its OWN window instance (Doom finds it by scanning `instances/*/pieces/world_01/state.txt` for `map_id=`; rmmc needs the same match on its map id, or the page-change hook path, which already runs per window with the right PCHQ_PKG and needs no driver change at all: only the flat file must be refreshed). Cheapest correct shape: the driver (survival=on branch) writes only `play/hud_stats.txt` via rmmc_stats_op, and the editor page hook runs `hud_op page` per window. Also open: stale lines when survival turns off (Grok risk 4). Nothing applied.
