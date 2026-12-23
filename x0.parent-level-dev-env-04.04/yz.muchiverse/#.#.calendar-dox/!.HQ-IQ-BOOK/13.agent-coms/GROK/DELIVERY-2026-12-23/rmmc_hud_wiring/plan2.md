# Per-window rmmc HUD (READ 2026-12-23, not applied)

The earlier plan pointed `PCHQ_PKG` at `--editor-pkg`. That flag is `{editor}/rpg-edit-hq-pchq` (`game.pdl` line 6), the shared package. `hud_op page` would then write that package's `pieces/display/hud_lines.txt`. This note replaces that path. No live file was edited.

## 1. The driver's own instance

READ. `world_01/state.txt` does carry `map_id`. One live file, `rpg-edit-hq/instances/1797879497-3724908/pieces/world_01/state.txt` line 11, is `map_id=rmmc` and line 12 is `desk_id=rmmc-0000`. A count of `instances/*/pieces/world_01/state.txt` this session: 70 files have a `map_id` line, 1 of them is `rmmc`. The page extrusion rows also say `META | map_id | rmmc` (`rmmc-pchq/.../rmmc-0001/extrusion.pdl` line 3 and the same row on the other rmmc desks).

Doom finds windows by scanning, because `hud_feed` (`doom_event.sh` lines 150-153) is not given a window. It keeps a directory only when `map_id=doom`. Copying that scan for rmmc would select every window whose map is `rmmc`, then write THIS driver's ledger into all of them.

The rmmc driver already has one window. Usage line 317: argv 2 is the relay, and `game.pdl` line 6 sets it to `{editor}/state/interact_relay.txt`. When that path contains `/instances/`, the instance directory is the parent of `state/`. That is the same directory Doom passes as `PCHQ_PKG` (the `instances/<id>/` folder, not the pchq package). A relay that is not under `instances/` is the shared editor. Skip the window files in that case.

The engine reads `<game_root>/pieces/display/hud_lines.txt` (`bv_render_3d.c` lines 2824-2829). An empty file draws nothing. Lines are drawn only while something is possessed.

## 2. Shape, as diff text, not applied

One shared projection, then one `hud_op page` per this window. `rmmc_stats_op` is the only writer of the numbers. `page` is what copies them into this instance.

```
/* call from chrome_feed's survival branch, and from the else, once per feed rebuild (line 406). */
static void hud_window(const char *house, const char *relay, int survival_on, const char *vox, const char *data, const char *led, const char *actor) {
    const char *mark = relay ? strstr(relay, "/instances/") : NULL;
    const char *st = mark ? strstr(mark, "/state/interact_relay.txt") : NULL;
    if (!mark || !st) return;
    char inst[700]; size_t n = (size_t)(st - relay); if (n >= sizeof inst) return; memcpy(inst, relay, n); inst[n] = 0;
    char op[700], ign[8];
    if (survival_on) {
        char stats[700]; snprintf(stats, sizeof stats, "%s/@.apps/rmmc/play/hud_stats.txt", house);
        snprintf(op, sizeof op, "%s/@.apps/rmmc/ops/+x/rmmc_stats_op.+x", house);
        char *sa[] = { op, (char *)vox, (char *)data, (char *)led, (char *)actor, stats, NULL };
        if (run_out(sa, ign, sizeof ign) != 0) return;
        snprintf(op, sizeof op, "%s/&.widgits/_shared-lib/ops/+x/hud_op.+x", house);
        setenv("PCHQ_PKG", inst, 1);
        char *pg[] = { op, "page", (char *)house, "rmmc", "x", NULL };
        run_out(pg, ign, sizeof ign);
        unsetenv("PCHQ_PKG");
    } else {
        char lp[800], tmp[820]; snprintf(lp, sizeof lp, "%s/pieces/display/hud_lines.txt", inst); snprintf(tmp, sizeof tmp, "%s.empty", lp);
        FILE *f = fopen(tmp, "w"); if (f) { fclose(f); rename(tmp, lp); }
    }
}
```

`hud.pdl` stays the draft already in this folder: `SOURCE | @.apps/rmmc/play/hud_stats.txt`, max hp 20, max hunger 40. `page` reads that one file and writes `<instance>/pieces/display/hud_lines.txt` and `<instance>/board/state/hud_ui.txt`, because the instance path contains `/instances/` (`hud_op.c` lines 241-246, READ).

## 3. Survival off

Do not write `hp=20` and `hunger=40`. Those are the full meters, and `page` would draw full hearts and full food while survival is off.

Write a zero-byte `<instance>/pieces/display/hud_lines.txt` by an empty temp file and `rename`. `bv_render_3d.c` line 2826 says an empty file draws nothing. Leave `play/hud_stats.txt` as it was, so the next survival-on rebuild is the only thing that changes the numbers. Do not call `page` on the off path. `unsetenv` matters: a stuck `PCHQ_PKG` would send a later child at the shared package.

## 4. Two rmmc windows

Each driver follows its own relay, so each calls `page` with its own instance. The lines files do not collide.

The stats file does. Both drivers write `@.apps/rmmc/play/hud_stats.txt`, then call `page`. If driver B writes the file after driver A wrote it and before driver A's `page` reads it, window A shows B's actor. The `--lock` each driver holds is its own lock file (`game.pdl` line 6), so it does not cover the other driver. This session found one `map_id=rmmc` window, so the race has no second writer today. It appears as soon as a second rmmc window is open. A per-window stats file would remove it, and `hud_op page` cannot use one, because `SOURCE` is a single row in the book `hud.pdl`.
