/* bv_menu_input - board-viewer's own input dispatcher.
 *
 * REWRITE 2026-08-02 (see &.widgits/interact-fix-widget.txt for the
 * full investigation): the P6 pass above was WRONG about how
 * mutaclysm's real xlector-entry mechanism works. It is NOT a plain
 * numbered METHOD row dispatched by this op - "INTERACT" is a
 * RESERVED command string chtpm_parser_pal.c itself special-cases
 * (confirmed via direct code read: onClick="INTERACT" on a real,
 * hand-written <button> element, exactly like mutaclysm's own
 * game.chtpm:7 "Control Hero" button - now mirrored in board_viewer.
 * chtpm). The engine ITSELF owns the entire mode lifecycle: setting
 * active_index on click, remapping+relaying raw arrow keys (1000-1003)
 * into interact_relay.txt ONLY while that element is engaged, handling
 * ESC-exit before any project op ever runs, and swapping the [>]/[^]
 * focus glyph - none of that is this op's job anymore, and a plain
 * piece.pdl METHOD row can NEVER trigger it (${piece_methods} rows
 * always become onClick="KEY:N", never the literal reserved string).
 *
 * Consequence: this op no longer needs (or has) any nav_mode flag,
 * gating, or ESC handling of its own. It is only ever invoked with an
 * arrow-key code (1000-1003) while genuinely inside real INTERACT mode
 * (the engine guarantees that), so arrow handling here is
 * unconditional - the gate already happened upstream.
 *
 * ADDED 2026-08-03, direct user correction ("controls like [hero
 * actions] shouldn't be available till interact mode is activated in
 * gl map view like civ etc"): any key that reaches this op AT ALL is
 * already, by construction (per this file's own header above),
 * genuinely inside real INTERACT/nav mode - render_mode==1 is also
 * checked explicitly below before this new dispatch, so it can never
 * fire from the flat 2D pre-nav-mode state either. Any key not
 * consumed by camera controls above now falls through to a real
 * widget->host verb send: looks up the FOCUSED host's own real
 * pieces/system/keybinds.txt (same file @.apps/piececraft-xyz/ops/
 * pc_menu_input.c's own header comment describes - this is the
 * board-viewer-side half of that mechanism) for this keycode, and if
 * found, appends the resolved ACTION NAME to that host's own real
 * inbox (declared via its own pieces/system/board_widget_bridge.txt,
 * same bridge/inbox mechanism civ-txt/tactics-txt already use for
 * OPEN_BOARD_WIDGET reuse). civ-txt/tactics-txt don't ship a
 * keybinds.txt, so this is a real no-op for them - only a host that
 * publishes one (piececraft-xyz) ever gets anything sent.
 *
 * Self-contained, no shared headers.
 * Usage: bv_menu_input.+x <keycode> */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <ctype.h>
#include <unistd.h>
#include <dirent.h>
#include "bv_move_range.c"   /* shared Move range finder file helpers */
#include "../../_shared-lib/pchq_book_path.c"   /* bp_dir(): where a book lives, no symlinks (owner 2026-11-18); LOC_UNUSED comes from bv_move_range.c -> khtpm_locations.c */
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#define PITCH_MIN (-80)   /* the camera pitch keys stay in this band: looking down, never under the floor or at the sky */
#define PITCH_MAX (-25)

#define MAX_LINE 512
#define MAX_PATH 4096
#define PATH_BUF (MAX_PATH + 256)
#define MAX_BOARD_DIM 256   /* match bv_render_3d.c. The cursor has to reach a Doom page up to ~216 cells. */

#define ARROW_LEFT  1000
#define ARROW_RIGHT 1001
#define ARROW_UP    1002
#define ARROW_DOWN  1003

/* Camera key scheme, direct port of mutaclysm's real ops/camera_control.c
 * (full citation + per-mode table in &.widgits/5-pov-widgit.md §2e) -
 * plain ASCII letter keys pass through inject_raw_key() unchanged
 * (only arrows/joystick get remapped), so these arrive here as their
 * own literal ASCII codes, same as any other raw key. */
#define YAW_STEP   10
#define PITCH_STEP 10
#define PAN_STEP   1

static char project_root[MAX_PATH] = ".";

static void resolve_root(void) {
    const char *env = getenv("PRISC_PROJECT_ROOT");
    if (env && env[0]) snprintf(project_root, sizeof(project_root), "%s", env);
}

static void read_kv_str(const char *path, const char *key, char *out, size_t out_sz) {
    out[0] = '\0';
    FILE *f = fopen(path, "r");
    if (!f) return;
    char l[MAX_LINE];
    size_t key_len = strlen(key);
    while (fgets(l, sizeof(l), f)) {
        if (strncmp(l, key, key_len) == 0 && l[key_len] == '=') {
            char *v = l + key_len + 1;
            v[strcspn(v, "\r\n")] = '\0';
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-truncation"
            snprintf(out, out_sz, "%s", v);
#pragma GCC diagnostic pop
        }
    }
    fclose(f);
}

static int read_kv_int(const char *path, const char *key, int def) {
    char buf[64];
    read_kv_str(path, key, buf, sizeof(buf));
    return buf[0] ? atoi(buf) : def;
}

/* --- unified keybinds.pdl (2026-09-09, direct instruction: "all of
 * these keys should be set by pdl, not hardcoded ... unify into one
 * keybind file"). House `.pdl` line shape, `|`-separated:
 *   KEY  | <name>    | <ascii keycode>   camera / POV / menu bindings
 *   VERB | <keycode> | <ACTION>          key -> host inbox verb
 *   AXIS | <name>    | <-1|1>            arrow on-screen direction
 * Read from <focused_host>/pieces/system/keybinds.pdl. Fallback chain
 * everywhere: keybinds.pdl -> arrow_config.txt / keybinds.txt -> the
 * hardcoded char default, so a host that ships neither is unchanged. */
static void pdl_field(const char *line, int idx, char *out, size_t outsz) {
    out[0] = '\0';
    const char *p = line; int f = 0;
    while (f < idx) { const char *bar = strchr(p, '|'); if (!bar) return; p = bar + 1; f++; }
    const char *end = strchr(p, '|'); size_t n = end ? (size_t)(end - p) : strlen(p);
    while (n && (*p == ' ' || *p == '\t')) { p++; n--; }
    while (n && (p[n-1] == ' ' || p[n-1] == '\t' || p[n-1] == '\r' || p[n-1] == '\n')) n--;
    if (n >= outsz) n = outsz - 1;
    memcpy(out, p, n); out[n] = '\0';
}
/* KEY / AXIS lookup by name -> int (returns def if absent). */
static int pdl_bind_int(const char *pdl_path, const char *tag, const char *name, int def) {
    FILE *f = fopen(pdl_path, "r");
    if (!f) return def;
    char l[MAX_LINE], t[16], k[64], v[64]; int r = def;
    while (fgets(l, sizeof(l), f)) {
        if (l[0] == '#') continue;
        pdl_field(l, 0, t, sizeof(t));
        if (strcmp(t, tag) != 0) continue;
        pdl_field(l, 1, k, sizeof(k));
        if (strcmp(k, name) != 0) continue;
        pdl_field(l, 2, v, sizeof(v));
        if (v[0]) r = atoi(v);
        break;
    }
    fclose(f);
    return r;
}
/* VERB lookup by keycode -> ACTION name (out[0]='\0' if none). */
static void pdl_verb_lookup(const char *pdl_path, int keycode, char *out, size_t outsz) {
    out[0] = '\0';
    FILE *f = fopen(pdl_path, "r");
    if (!f) return;
    char l[MAX_LINE], t[16], k[64];
    while (fgets(l, sizeof(l), f)) {
        if (l[0] == '#') continue;
        pdl_field(l, 0, t, sizeof(t));
        if (strcmp(t, "VERB") != 0) continue;
        pdl_field(l, 1, k, sizeof(k));
        if (atoi(k) != keycode) continue;
        pdl_field(l, 2, out, outsz);
        { char *hash = strchr(out, '#'); if (hash) { *hash = '\0'; size_t hn = strlen(out); while (hn && (out[hn-1] == ' ' || out[hn-1] == '\t')) out[--hn] = '\0'; } }   /* 2026-12-23: a trailing # comment on a VERB row is NOT part of the action: pc_menu_input drops a verb with any character but letters, spaces and colons, so j (aim on), k (aim off) and Enter (use) were silently dead in a live window */
        break;
    }
    fclose(f);
}
/* 2026-12-23 (owner: "b fire, Enter use"; found by a real-key test with the real editor table: Enter did NOTHING for the possessed marine): the possess-commit block below took Enter before the verb lookup, and with a rig: token already possessed it only returned. When the possessed token is a rig: and the key's FIRST VERB row is a DOOM_HANGAR verb (VERB | 13 | DOOM_HANGAR:use), Enter is the game's verb: the block steps aside and the verb dispatch at the end of this file forwards it. Nothing else changes (no rig held = Enter still possesses). */
static int key_is_game_verb_for_rig(const char *froot, const char *pdl_path, int keycode) {
    char xs[PATH_BUF], pid_[64] = "", act[64] = "";
    if (!froot[0] || !pdl_path[0]) return 0;
    snprintf(xs, sizeof xs, "%s/pieces/xelector_01/state.txt", froot);
    read_kv_str(xs, "possessed_id", pid_, sizeof pid_);
    if (strncmp(pid_, "rig:", 4) != 0) return 0;
    pdl_verb_lookup(pdl_path, keycode, act, sizeof act);
    return !strncmp(act, "DOOM_HANGAR:", 12);
}
/* HOSTKEY | <name> | <keycode>: keys a host's own daemon wants (owner 2026-10-25: a real "m" never reached rpg-space - the session relay is drained by the engine and only the xelector offset
 * reaches the skin). 1 when the code is listed. */
static int pdl_hostkey(const char *pdl_path, int keycode) {
    FILE *f = fopen(pdl_path, "r");
    if (!f) return 0;
    char l[MAX_LINE], t[16], k[64]; int hit = 0;
    while (!hit && fgets(l, sizeof(l), f)) {
        if (l[0] == '#') continue;
        pdl_field(l, 0, t, sizeof(t));
        if (strcmp(t, "HOSTKEY") != 0) continue;
        pdl_field(l, 2, k, sizeof(k));
        if (atoi(k) == keycode) hit = 1;
    }
    fclose(f);
    return hit;
}
/* GAMEKEY | <name> | <keycode>: keys a host's GAME wants while a game-driven possession is held (Teario option C, owner 2026-11-22, "go on option C"; the R14 fix). Same row shape as HOSTKEY; the difference is the gate, see handle_one_key. 1 when the code is listed. */
static int pdl_gamekey(const char *pdl_path, int keycode) {
    FILE *f = fopen(pdl_path, "r");
    if (!f) return 0;
    char l[MAX_LINE], t[16], k[64]; int hit = 0;
    while (!hit && fgets(l, sizeof(l), f)) {
        if (l[0] == '#') continue;
        pdl_field(l, 0, t, sizeof(t));
        if (strcmp(t, "GAMEKEY") != 0) continue;
        pdl_field(l, 2, k, sizeof(k));
        if (atoi(k) == keycode) hit = 1;
    }
    fclose(f);
    return hit;
}
#include "bv_piece_flag.h"      /* piece_pdl_flag: shared with bv_render_3d.c (the minimap click uses the same de_possessible lock) */
/* Is there an engine PIECE called entity_id? A possessed_id with no pieces/<id>/state.txt names something the DAEMON drives (a pet or Harold: game state, not a piece; DECISION D1, 02-architecture/DESIGN-CHOICE-TEST-AND-DECISION-LOG.md): the engine holds that possession but moves nothing and never reads a position it does not have. */
static int piece_exists(const char *host_root, const char *entity_id) {
    char p[PATH_BUF]; snprintf(p, sizeof(p), "%s/pieces/%s/state.txt", host_root, entity_id); return access(p, F_OK) == 0;
}
/* The entity standing on cell (x,y): any pieces/<id>/state.txt with entity_type and that pos_x/pos_y (owner 2026-11-05: ALL possession is controlling, there is no special hero; before this Enter could only possess hero_01). hero_01 is tried first so a cell shared with it behaves as before; the xelector and the world piece are never targets. Returns 1 and fills out. */
static int desk_tokens(const char *root, char names[][48], int *tx, int *ty, int max);
static int entity_at_cell(const char *root, int x, int y, char *out, size_t osz) {
    /* 2026-12-01: a rig: token (Asa, Ava) on the cell wins over an engine piece (the voxel hero_01), so Enter possesses the rig and no state file is hand-moved */
    { char rn[16][48]; int rx[16], ry[16]; int nr = desk_tokens(root, rn, rx, ry, 16); for (int i = 0; i < nr; i++) if (rx[i] == x && ry[i] == y) { snprintf(out, osz, "%s", rn[i]); return 1; } }
    char dir[PATH_BUF]; snprintf(dir, sizeof(dir), "%s/pieces", root);
    const char *first = "hero_01"; char best[64] = "";
    for (int pass = 0; pass < 2 && !best[0]; pass++) {
        DIR *d = pass ? opendir(dir) : NULL; struct dirent *de;
        for (int i = 0; ; i++) {
            const char *id;
            if (pass == 0) { if (i) break; id = first; } else { if (!d || !(de = readdir(d))) break; id = de->d_name; }
#ifdef BV_MENU_HERO_ONLY
            if (strcmp(id, "hero_01") != 0) continue;      /* negative fixture for the harness (pieces_2d_parity): the old hero-only behaviour */
#endif
            if (id[0] == '.' || !strncmp(id, "xelector", 8) || !strncmp(id, "world_", 6) || strlen(id) >= sizeof(best)) continue;
            char sp[PATH_BUF], et[32] = ""; snprintf(sp, sizeof(sp), "%s/%s/state.txt", dir, id);
            read_kv_str(sp, "entity_type", et, sizeof(et));
            if (!et[0] || !strcmp(et, "xelector") || !strcmp(et, "world")) continue;
            if (read_kv_int(sp, "pos_x", -99999) == x && read_kv_int(sp, "pos_y", -99999) == y) { snprintf(best, sizeof(best), "%s", id); break; }
        }
        if (d) closedir(d);
    }
    if (!best[0]) return 0; snprintf(out, osz, "%s", best); return 1;
}

/* Forward declaration - has_z_manifest() is defined further down this
 * same file, needed here by default_render_mode() below. */
static int has_z_manifest(const char *root, char *z_base_out, size_t z_base_sz, int *z_count_out);

/* Same real fix as bv_render_3d.c's own default_current_z() (2026-08-04,
 * direct user report about the camera starting underground) - kept as
 * a real, separate copy per this house's own no-shared-headers
 * convention, not a cross-file include. */
static int default_current_z(const char *root) {
    if (!root || !root[0]) return 0;
    char hero_state_path[PATH_BUF];
    snprintf(hero_state_path, sizeof(hero_state_path), "%s/pieces/hero_01/state.txt", root);
    int hero_pos_z = read_kv_int(hero_state_path, "pos_z", 0);
    if (!hero_pos_z) return 0;
    /* REAL FOLLOW-UP FIX 2026-08-04, direct user report ("broke the map
     * renders for 2d and 3d - blank/no emoji"): hero pos_z is the AIR
     * tile the hero stands IN (pc_generate_chunk.c's own real spawn
     * comment: "stands ON it, one level higher"), not the ground - a
     * fresh 2D session defaulting straight onto that tile shows a real,
     * correctly-rendered, entirely EMPTY Z-slice (every glyph really is
     * air there), which reads exactly like a broken/blank view even
     * though nothing crashed. Real fix: default one level BELOW the
     * hero, onto the real ground surface itself. */
    return hero_pos_z - 1;
}

/* Same real project-conditional default as bv_compose_frame.c's own
 * default_render_mode logic (2026-08-04, direct instruction "always
 * start in 3d mode") - a host with real Z-layer data defaults straight
 * into 3D, a 2D-only host (civ-txt/tactics-txt) is unaffected. Needs
 * its own has_z_manifest() check (already defined above in this same
 * file, real per-file duplicate per this house's own convention).
 * 2026-08-07, direct instruction ("start in 3d 3rd person as a
 * default, read from a config file so it's flexible"): the host's own
 * pieces/system/arrow_config.txt can now override both defaults.
 * default_render_mode=<0|1> overrides the render_mode default (missing
 * or invalid key falls back to the real has_z_manifest() conditional
 * below, so 2D-only hosts like civ-txt/tactics-txt stay 2D unless they
 * explicitly opt in). default_camera_mode=<1-4> overrides the
 * camera_mode default (missing/invalid = 2, third-person - the real
 * "start in 3d 3rd person" directive default, NOT the old bird's-eye 4). */
static int default_render_mode(const char *root) {
    if (!root || !root[0]) return 0;
    char cfg[PATH_BUF];
    snprintf(cfg, sizeof(cfg), "%s/pieces/system/arrow_config.txt", root);
    int cfg_default = read_kv_int(cfg, "default_render_mode", -1);
    if (cfg_default == 0 || cfg_default == 1) return cfg_default;
    char z_base[PATH_BUF]; int z_count = 0;
    return has_z_manifest(root, z_base, sizeof(z_base), &z_count) ? 1 : 0;
}

static void cam3_follow(const char *state_path, int old_sx, int old_sy, int sx, int sy);      /* defined below, used by the arrow handler */
static int default_camera_mode(const char *root) {
    if (!root || !root[0]) return 2;
    char cfg[PATH_BUF];
    snprintf(cfg, sizeof(cfg), "%s/pieces/system/arrow_config.txt", root);
    int cfg_default = read_kv_int(cfg, "default_camera_mode", 2);
    if (cfg_default >= 1 && cfg_default <= 4) return cfg_default;
    return 2;
}

/* default_yaw=<0..359> in the host's pieces/system/arrow_config.txt (owner 2026-11-19, Teario: "player should be facing goal"): the yaw a first / third person camera (modes 1 and 2) starts and resets to. Missing, invalid or a host without the key = 180, exactly the old behaviour, so no other board changes. A side-on level that runs along x faces its goal at 90. Modes 3 and 4 (top-down) keep 180 on purpose. */
static int default_yaw(const char *root) {
    if (!root || !root[0]) return 180;
    char cfg[PATH_BUF];
    snprintf(cfg, sizeof(cfg), "%s/pieces/system/arrow_config.txt", root);
    int y = read_kv_int(cfg, "default_yaw", 180);
    return (y >= 0 && y <= 359) ? y : 180;
}

/* EYE | <level> in the shown page's camera.pdl (owner 2026-12-22: the first view must stand ON the board, never under it or in the air): the cam_z_level a first / third person camera starts and resets to for THIS page.
 * Doom's floor is at z 16, so level 0 put the eye under the floor (underside of the slab, void below) and level 3 stands on it. Looked up from the page the window shows (world_01 map_id + desk_id), in the book's own folder
 * <house>/@.apps/<map>/<map>-pchq/pieces/system/maps/<map>/<desk>/camera.pdl, then in this window's own maps folder. No row, no page or no file = 0, exactly the old behaviour for every other book. */
static int default_eye_level(const char *root) {
    if (!root || !root[0]) return 0;
    char wst[PATH_BUF], map[64] = "", desk[96] = "", paths[2][PATH_BUF];
    snprintf(wst, sizeof(wst), "%s/pieces/world_01/state.txt", root);
    read_kv_str(wst, "map_id", map, sizeof(map));
    read_kv_str(wst, "desk_id", desk, sizeof(desk));
    if (!map[0] || !desk[0] || strchr(map, '/') || strchr(desk, '/') || strstr(map, "..") || strstr(desk, "..")) return 0;
    const char *at = strstr(root, "/@.apps/");
    paths[0][0] = 0;
    if (at) snprintf(paths[0], sizeof(paths[0]), "%.*s/@.apps/%s/%s-pchq/pieces/system/maps/%s/%s/camera.pdl", (int)(at - root), root, map, map, map, desk);
    snprintf(paths[1], sizeof(paths[1]), "%s/pieces/system/maps/%s/%s/camera.pdl", root, map, desk);
    for (int i = 0; i < 2; i++) {
        if (!paths[i][0]) continue;
        FILE *f = fopen(paths[i], "r");
        if (!f) continue;
        char l[256];
        int lvl = 0, found = 0;
        while (fgets(l, sizeof l, f)) {
            if (strncmp(l, "EYE", 3) != 0) continue;
            char *b = strchr(l, '|');
            if (b) { lvl = atoi(b + 1); found = 1; break; }
        }
        fclose(f);
        if (found) return (lvl >= -60 && lvl <= 60) ? lvl : 0;
    }
    return 0;
}
/* LOOK ORBIT FROM THE PAGE (2026-12-24, owner: "arrows move; q e w a s d r t look, like every console FPS"): `TP | look_orbit | 1` in the shown page's camera.pdl turns w a s d into the look stick (see the LOOK AROUND block). It used to reach the engine ONLY through the window's arrow_config.txt, written by the page_camera_hook_op page hook; in a fresh window that file did not carry it (measured: a/d panned the eye off the body), so the page file is read here directly, like EYE. 0 = off, every other page unchanged. */
static int page_look_orbit(const char *root) {
    if (!root || !root[0]) return 0;
    char wst[PATH_BUF], map[64] = "", desk[96] = "", p[PATH_BUF];
    snprintf(wst, sizeof(wst), "%s/pieces/world_01/state.txt", root);
    read_kv_str(wst, "map_id", map, sizeof(map)); read_kv_str(wst, "desk_id", desk, sizeof(desk));
    if (!map[0] || !desk[0] || strchr(map, '/') || strchr(desk, '/') || strstr(map, "..") || strstr(desk, "..")) return 0;
    const char *at = strstr(root, "/@.apps/"); if (!at) return 0;
    snprintf(p, sizeof(p), "%.*s/@.apps/%s/%s-pchq/pieces/system/maps/%s/%s/camera.pdl", (int)(at - root), root, map, map, map, desk);
    FILE *f = fopen(p, "r"); if (!f) return 0;
    char l[256]; int on = 0;
    while (fgets(l, sizeof l, f)) { char k[48] = "", v[16] = ""; if (strncmp(l, "TP", 2) == 0 && sscanf(l, "TP | %47[^ \t|] | %15[^ \t\r\n|]", k, v) == 2 && !strcmp(k, "look_orbit")) on = atoi(v) == 1; }
    fclose(f); return on;
}

static void write_kv(const char *path, const char *key, const char *value) {
    FILE *f = fopen(path, "r");
    char lines[64][MAX_LINE];
    int nlines = 0;
    if (f) {
        while (nlines < 64 && fgets(lines[nlines], MAX_LINE, f)) nlines++;
        fclose(f);
    }
    size_t key_len = strlen(key);
    f = fopen(path, "w");
    if (!f) return;
    int found = 0;
    for (int i = 0; i < nlines; i++) {
        if (strncmp(lines[i], key, key_len) == 0 && lines[i][key_len] == '=') {
            fprintf(f, "%s=%s\n", key, value);
            found = 1;
        } else {
            fputs(lines[i], f);
        }
    }
    if (!found) fprintf(f, "%s=%s\n", key, value);
    fclose(f);
}

static void write_kv_int(const char *path, const char *key, int value) {
    char buf[32];
    snprintf(buf, sizeof(buf), "%d", value);
    write_kv(path, key, buf);
}

/* A GAME-DRIVEN token on the shown page (2026-11-22, Teario P2; D97): a row of the page's events.txt ("x y r g b <name> ..."), drawn by a game's driver and not an engine piece (People1 in Teario). Enter
 * on its cell possesses it: possessed_id names the token, and the GAMEKEY rows then forward the arrows to the game. A "!"-prefixed name is a prop (the goal), never possessable. Not the ledger: the
 * game decides whether it reads the keys (game_core applies them only to a human seat of a realtime platform game). Built with -DBV_NO_DESKPOSSESS the old behaviour (hero only) is kept for the harness. */
static int desk_token_at(const char *root, int x, int y, char *out, size_t osz) {
#ifdef BV_NO_DESKPOSSESS
    (void)root; (void)x; (void)y; (void)out; (void)osz; return 0;
#else
    char wst[PATH_BUF], desk[64] = "", map_id[64] = "", ep[PATH_BUF], ln[160];
    snprintf(wst, sizeof(wst), "%s/pieces/world_01/state.txt", root);
    read_kv_str(wst, "desk_id", desk, sizeof(desk)); read_kv_str(wst, "map_id", map_id, sizeof(map_id));
    if (!desk[0] || !map_id[0] || strchr(desk, '/') || strchr(map_id, '/')) return 0;
    snprintf(ep, sizeof(ep), "%s/%s/events.txt", bp_dir(root, map_id), desk);
    FILE *f = fopen(ep, "r"); if (!f) return 0;
    int found = 0;
    while (!found && fgets(ln, sizeof(ln), f)) {
        int ex, ey, r, g, b; char nm[48];
        if (sscanf(ln, "%d %d %d %d %d %47s", &ex, &ey, &r, &g, &b, nm) == 6 && ex == x && ey == y && nm[0] != '!' && strlen(nm) < osz) { snprintf(out, osz, "%s", nm); found = 1; }
    }
    fclose(f); return found;
#endif
}

static void bump_screen_changed(const char *root);      /* defined further down */
/* The game-driven tokens of the shown page (2026-11-26): the rig: rows of its events.txt, in file order (Asa, then Ava...). Returns how many were read (<= max). */
static int desk_tokens(const char *root, char names[][48], int *tx, int *ty, int max) {
#ifdef BV_NO_DESKPOSSESS
    (void)root; (void)names; (void)tx; (void)ty; (void)max; return 0;
#else
    char wst[PATH_BUF], desk[64] = "", map_id[64] = "", ep[PATH_BUF], ln[160]; int n = 0;
    snprintf(wst, sizeof(wst), "%s/pieces/world_01/state.txt", root);
    read_kv_str(wst, "desk_id", desk, sizeof(desk)); read_kv_str(wst, "map_id", map_id, sizeof(map_id));
    if (!desk[0] || !map_id[0] || strchr(desk, '/') || strchr(map_id, '/')) return 0;
    snprintf(ep, sizeof(ep), "%s/%s/events.txt", bp_dir(root, map_id), desk);
    FILE *f = fopen(ep, "r"); if (!f) return 0;
    while (n < max && fgets(ln, sizeof(ln), f)) {
        int ex, ey, r, g, b; char nm[48];
        if (sscanf(ln, "%d %d %d %d %d %47s", &ex, &ey, &r, &g, &b, nm) == 6 && !strncmp(nm, "rig:", 4)) { snprintf(names[n], 48, "%s", nm); tx[n] = ex; ty[n] = ey; n++; }
    }
    fclose(f); return n;
#endif
}
/* 2026-12-23 (owner: the huum clone of the Doom controls): a book plays the Doom hangar rules (arrows walk, the DOOM_HANGAR verbs are forwarded to the host) when it IS doom, or when its game.pdl says `GAME | rules | doom`. DATA, not a name list: no engine edit for the next clone. A folder name only. */
static int book_plays_doom(const char *root, const char *mid) {
    if (!mid || !mid[0]) return 0;
    if (!strcmp(mid, "doom")) return 1;
    if (strchr(mid, '/') || strstr(mid, "..") || !root) return 0;
    const char *at = strstr(root, "/@.apps/"); if (!at) return 0;
    char p[PATH_BUF]; snprintf(p, sizeof p, "%.*s/@.apps/%s/%s-pchq/pieces/system/maps/%s/game.pdl", (int)(at - root), root, mid, mid, mid);
    FILE *f = fopen(p, "r"); if (!f) return 0;
    char ln[256]; int ok = 0;
    while (!ok && fgets(ln, sizeof ln, f)) { char k[64], v[64]; if (sscanf(ln, " GAME | %63s | %63s", k, v) == 2 && !strcmp(k, "rules") && !strcmp(v, "doom")) ok = 1; }
    fclose(f); return ok;
}
/* Possess the next (dir 1) or previous (dir -1) token after the current one (or after last_possessed_id, or from the start): possessed_id and last_possessed_id name it, the cursor goes to its cell. Returns 1 when one was taken. */
static int possess_cycle(const char *root, const char *xs, const char *state_path, const char *project_root, int dir) {
    char names[16][48]; int tx[16], ty[16]; int nt = desk_tokens(root, names, tx, ty, 16); if (nt <= 0) return 0;
    char cur[64] = "", last[64] = ""; read_kv_str(xs, "possessed_id", cur, sizeof(cur)); read_kv_str(xs, "last_possessed_id", last, sizeof(last));
    int idx = -1; for (int i = 0; i < nt; i++) if (!strcmp(cur, names[i])) idx = i; if (idx < 0) for (int i = 0; i < nt; i++) if (!strcmp(last, names[i])) idx = i;
    int to = idx < 0 ? (dir > 0 ? 0 : nt - 1) : ((idx + dir + nt) % nt);
    write_kv(xs, "possessed_id", names[to]); write_kv(xs, "last_possessed_id", names[to]);
    write_kv_int(xs, "pos_x", tx[to]); write_kv_int(xs, "pos_y", ty[to]);
    write_kv_int(state_path, "selector_x", tx[to]); write_kv_int(state_path, "selector_y", ty[to]);
    bump_screen_changed(project_root); return 1;
}

static int clamp_int(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

/* The last usable cursor cell of the shown page: MAX_BOARD_DIM - 1 on the letter grid, or the real size of a painted page from its cells.txt header (centroid live is 504 x 364; grok 2026-11-11 for the xelector
 * arrows, now shared with the older cursor path below so both stop at the page and a click on the corner map can leave the cursor anywhere on it). */
static void bv_page_lims(const char *root, int *lx, int *ly) {
    char wst[PATH_BUF], desk[64] = "", map_id[64] = "", cp[PATH_BUF];
    *lx = MAX_BOARD_DIM - 1; *ly = MAX_BOARD_DIM - 1;
    snprintf(wst, sizeof(wst), "%s/pieces/world_01/state.txt", root);
    read_kv_str(wst, "desk_id", desk, sizeof(desk));
    read_kv_str(wst, "map_id", map_id, sizeof(map_id));
    if (desk[0] && map_id[0] && !strchr(desk, '/') && !strchr(map_id, '/')) {
        snprintf(cp, sizeof(cp), "%s/%s/cells.txt", bp_dir(root, map_id), desk);
        FILE *cf = fopen(cp, "r");
        if (cf) {
            char ln[80]; int cw = 0, ch = 0;
            while (fgets(ln, sizeof(ln), cf)) {
                if (!strncmp(ln, "width=", 6)) cw = atoi(ln + 6);
                else if (!strncmp(ln, "height=", 7)) ch = atoi(ln + 7);
                else if (!strncmp(ln, "cells", 5)) break;
            }
            fclose(cf);
            if (cw > 0 && cw <= 8192) *lx = cw - 1;
            if (ch > 0 && ch <= 8192) *ly = ch - 1;
        }
    }
}

/* Optional multi-Z chunk support - same real convention bv_compose_
 * frame.c's own resolve_board_path() and bv_render_3d.c's own
 * resolve_board_path_3d() already use (see either file's own header
 * comment for the full writeup). REAL BUG, caught live 2026-08-03:
 * this file's own arrow-key/selector-movement handling below still
 * read the flat pieces/system/board.txt DIRECTLY to compute board_w/
 * board_h for clamping - a host publishing board_manifest.txt
 * (piececraft-xyz) has no such file anymore, so fopen() failed,
 * board_w/board_h stayed 0, and the whole "if (board_w > 0 && board_h
 * > 0)" block silently never ran - the selector (and by extension
 * anything anchored to it) never moved, with no error, no message,
 * just silently doing nothing. This is the THIRD file this same
 * missing-manifest-awareness bug has been found in - 2D compose, 3D
 * render, and now selector movement - board.txt itself is fully
 * retired for any host that publishes a manifest. */
static int has_z_manifest(const char *root, char *z_base_out, size_t z_base_sz, int *z_count_out) {
    char manifest_path[PATH_BUF];
    snprintf(manifest_path, sizeof(manifest_path), "%s/pieces/system/board_manifest.txt", root);
    z_base_out[0] = '\0';
    *z_count_out = 0;
    read_kv_str(manifest_path, "z_base", z_base_out, z_base_sz);
    *z_count_out = read_kv_int(manifest_path, "z_count", 0);
    return (z_base_out[0] && *z_count_out > 0);
}

static void resolve_board_path(const char *root, int current_z, char *out, size_t out_sz) {
    char z_base[PATH_BUF];
    int z_count = 0;
    if (has_z_manifest(root, z_base, sizeof(z_base), &z_count)) {
        int clamped_z = clamp_int(current_z, 0, z_count - 1);
        snprintf(out, out_sz, "%s/%s%d.txt", root, z_base, clamped_z);
    } else {
        snprintf(out, out_sz, "%s/pieces/system/board.txt", root);
    }
}

static void bump_screen_changed(const char *root) {
    char marker_path[PATH_BUF];
    snprintf(marker_path, sizeof(marker_path), "%s/pieces/display/bv_screen_changed.txt", root);
    FILE *mf = fopen(marker_path, "a");
    if (mf) { fputc('.', mf); fclose(mf); }
}

/* A step onto a cell runs the page that lives on the real project.
 * The board-viewer session has no tsots_touch_event.sh, so passing
 * that session made the step a no-op. The script lives with piececraft. */
static void touch_event_at(const char *focused_project_root, int x, int y) {
    char app[PATH_BUF], rr[PATH_BUF], house[PATH_BUF], touch[PATH_BUF * 3];
    snprintf(rr, sizeof(rr), "%s/pieces/system/real_project_root.txt", focused_project_root);
    app[0] = '\0';
    FILE *rf = fopen(rr, "r");
    if (rf) { if (fgets(app, sizeof(app), rf)) app[strcspn(app, "\r\n")] = '\0'; fclose(rf); }
    if (!app[0]) snprintf(app, sizeof(app), "%s", focused_project_root);
    snprintf(house, sizeof(house), "%s", app);
    for (;;) {
        char probe[PATH_BUF];
        snprintf(probe, sizeof(probe), "%s/xyzfs", house);
        if (access(probe, F_OK) == 0) break;
        char *sl = strrchr(house, '/');
        if (!sl || sl == house) break;
        *sl = '\0';
    }
    snprintf(touch, sizeof(touch),
        "sh '%s/@.apps/piececraft-hq/ops/tsots_touch_event.sh' '%s' %d %d >/dev/null 2>&1 &",
        house, app, x, y);
    system(touch);
}

/* send_action_to_host - real widget->host command delivery, factored
 * out 2026-08-03 (was inline, keybind-lookup-only, in the "real widget-
 * >host verb send" block below) so movement can reuse the exact same
 * real inbox-append mechanism (civ-vs-piece.md §6a/§6b, direct
 * instruction: "movement will end turn and so can button" - both need
 * to reach the SAME real dispatch path, not two different ones). Reads
 * the focused host's own board_widget_bridge.txt for its real inbox
 * path, appends the literal action string. A host with no bridge file
 * (civ-txt/tactics-txt, before their own Phase 2+ work) silently no-ops -
 * real, matches every other cross-project write in this file. */
static void send_action_to_host(const char *focused_project_root, const char *action) {
    char bridge_path[PATH_BUF];
    snprintf(bridge_path, sizeof(bridge_path), "%s/pieces/system/board_widget_bridge.txt", focused_project_root);
    char inbox_rel[PATH_BUF] = "";
    read_kv_str(bridge_path, "inbox_path", inbox_rel, sizeof(inbox_rel));
    if (!inbox_rel[0]) return;
    char inbox_full[PATH_BUF];
    snprintf(inbox_full, sizeof(inbox_full), "%s/%s", focused_project_root, inbox_rel);
    FILE *ibf = fopen(inbox_full, "a");
    if (ibf) { fprintf(ibf, "%s\n", action); fclose(ibf); }
}

/* P-6 (pchq-vs-tpmos.md): apply ONE key. Was the body of main(); split
 * out so bv_dispatch can pass a whole frame's worth of drained keys in
 * ONE process (bv_menu_input.+x <k1> <k2> ...) instead of fork+exec+wait
 * per key. Each key is applied in sequence exactly as before - state is
 * re-read/re-written per key, same as when this ran once per process. */
/* Move range finder keys (bv_move_range.c). Runs BEFORE the camera keys
 * so letters/digits type a cell ref instead of turning the camera, exactly
 * like the desk placer ("jump: c7_", Enter = jump, Enter again = place,
 * Esc = cancel). The ref parser and buffer rules are the SHARED
 * khtpm_grid_jump.c (same one csv-hq's <grid> and tp_arm_placer use).
 * Arrow keys are NOT handled here - they keep the turn-relative placer
 * movement further down. Returns 1 if the key was consumed. */
static int range_key(int key, const char *froot) {
    BvRange rng;
    if (!froot[0] || !bvr_load(froot, &rng)) return 0;
    char pp[PATH_BUF], jp[PATH_BUF], state_path_for_range[PATH_BUF];
    snprintf(state_path_for_range, sizeof(state_path_for_range), "%s/pieces/system/bv_state.txt", project_root);
    snprintf(pp, sizeof(pp), "%s/pieces/display/placer.txt", project_root);
    snprintf(jp, sizeof(jp), "%s/pieces/display/move_jump.txt", project_root);
    if (!read_kv_int(pp, "armed", 0)) bvr_arm_placer(pp, froot);

    char buf[GJ_BUF_CAP] = "";
    { FILE *f = fopen(jp, "r"); if (f) { if (fgets(buf, sizeof(buf), f)) buf[strcspn(buf, "\r\n")] = 0; fclose(f); } }
    #define SAVE_BUF() do { FILE *f_ = fopen(jp, "w"); if (f_) { fprintf(f_, "%s\n", buf); fclose(f_); } } while (0)

    if (key == 27) {                       /* Esc: cancel everything */
        bvr_close(froot);
        unlink(jp);
        write_kv_int(pp, "armed", 0);
        bump_screen_changed(project_root);
        return 1;
    }
    if (key == 13) {
        if (buf[0]) {                      /* Enter with a ref typed = jump */
            int r, c;
            if (gj_parse(buf, 0, 0, &r, &c)) { write_kv_int(pp, "x", c); write_kv_int(pp, "y", r); }
            buf[0] = '\0'; SAVE_BUF();
            bump_screen_changed(project_root);
            return 1;
        }
        /* Enter with nothing pending = place here. Shared bvr_confirm checks
         * the range AND the board edge, plans the animated path, closes. */
        {
            int bw = 0, bh = 0;
            char bpath[PATH_BUF];
            int cz = read_kv_int(state_path_for_range, "current_z", default_current_z(froot));
            resolve_board_path(froot, cz, bpath, sizeof(bpath));
            FILE *bf = fopen(bpath, "r");
            if (bf) {
                char bl[MAX_LINE];
                while (bh < MAX_BOARD_DIM && fgets(bl, sizeof(bl), bf)) {
                    bl[strcspn(bl, "\r\n")] = '\0';
                    int len = (int)strlen(bl);
                    if (len == 0) continue;
                    if (len > bw) bw = len;
                    bh++;
                }
                fclose(bf);
            }
            bvr_confirm(froot, project_root, bw, bh);
        }
        return 1;                          /* rejected (range/edge): stays open */
    }
    if ((key == 127 || key == 8) && buf[0]) {
        buf[strlen(buf) - 1] = '\0'; SAVE_BUF();
        bump_screen_changed(project_root);
        return 1;
    }
    /* z/x/c/v and w/a/s/d are movement, not a cell ref. Capturing them
     * (and then capturing z/x too, once the buffer held a letter) made
     * mode 0 arrows work and the map keys and the z keys do nothing. */
    {
        int move = (key == 'w' || key == 'a' || key == 's' || key == 'd' || key == 'W' || key == 'A' || key == 'S' || key == 'D'
                    || key == 'z' || key == 'x' || key == 'c' || key == 'v');
        int ref_started = buf[0] && strpbrk(buf, "0123456789");
        if (move && !ref_started) {
            if (buf[0]) { buf[0] = '\0'; SAVE_BUF(); }
            return 0;
        }
    }
    if (key > 0 && key < 128 && isalnum(key)) {
        if (gj_buf_append(buf, sizeof(buf), (char)key)) { SAVE_BUF(); bump_screen_changed(project_root); }
        return 1;
    }
    #undef SAVE_BUF
    return 0;
}

/* The '\' PICTURE STYLE key (KEY picture_style; owner 2026-12-30). It steps through the pictures a book has and always comes back:
 *   a plain book: the view -> the same view in emoji -> the view
 *   a book with a second picture (a painted scene, centroid's other atlas, gta-hq's two other skins): the view -> the other picture(s) -> the view in emoji -> the view
 * Emoji is its own flag (view_emoji), so switching it on and off never writes the camera, the render mode or the style. */
static int picture_alts(const char *froot) {
    char wp[PATH_BUF], mid[64] = "", vp[PATH_BUF], l[256];
    int alts = 0;
    if (strstr(froot, "/gta-hq/")) return 2;
    snprintf(wp, sizeof wp, "%s/pieces/world_01/state.txt", froot);
    read_kv_str(wp, "map_id", mid, sizeof mid);
    if (!mid[0]) return 0;
    if (!strcmp(mid, "centroid")) return 1;
    snprintf(vp, sizeof vp, "%s/view.pdl", bp_dir(froot, mid));
    FILE *f = fopen(vp, "r");
    while (f && fgets(l, sizeof l, f)) if (strstr(l, "scene_raw") && l[0] != '#') alts = 1;
    if (f) fclose(f);
    return alts;
}
/* one step to the book's OTHER picture: what '\' did before the emoji view */
static int picture_other(const char *state_path, const char *focused_project_root) {
        /* centroid: backslash swaps the desk atlas between the RPG Maker sheet (cells-rmmv.rgba) and the generated sheet (cells-gen.rgba). The camera is not written. Other books keep the handlers below. */
        {
            char wp[PATH_BUF], wb[2048] = "", mid[64] = "", did[64] = "";
            snprintf(wp, sizeof(wp), "%s/pieces/world_01/state.txt", focused_project_root);
            FILE *wf = fopen(wp, "r");
            if (wf) { size_t wn = fread(wb, 1, sizeof(wb) - 1, wf); wb[wn] = 0; fclose(wf); }
            for (char *l = strtok(wb, "\n"); l; l = strtok(NULL, "\n")) {
                if (!strncmp(l, "map_id=", 7)) snprintf(mid, sizeof(mid), "%s", l + 7);
                else if (!strncmp(l, "desk_id=", 8)) snprintf(did, sizeof(did), "%s", l + 8);
            }
            if (!strcmp(mid, "centroid") && did[0] && read_kv_int(state_path, "render_mode", default_render_mode(focused_project_root)) == 0) {
                /* '\' in 2D is the same switch the other books use: the RPG Maker tile picture, or the flat colour grid. The 3D atlas swap stays on this key while the view is 3D. */
                char cur[16] = ""; read_kv_str(state_path, "view_2d_style", cur, sizeof(cur));
                write_kv(state_path, "view_2d_style", strcmp(cur, "color") == 0 ? "tiles" : "color");
                bump_screen_changed(project_root);
                return 0;
            }
            if (!strcmp(mid, "centroid") && did[0]) {
                char dir[PATH_BUF], skinp[PATH_BUF], cur[16] = "rmmv", next[16], src[PATH_BUF], dst[PATH_BUF], mark[PATH_BUF];
                snprintf(dir, sizeof(dir), "%s/%s", bp_dir(focused_project_root, "centroid"), did);
                snprintf(skinp, sizeof(skinp), "%s/skin.txt", dir);
                FILE *sf = fopen(skinp, "r");
                if (sf) { if (!fgets(cur, sizeof cur, sf)) cur[0] = 0; fclose(sf); cur[strcspn(cur, "\r\n")] = 0; }
                snprintf(next, sizeof(next), "%s", strcmp(cur, "gen") == 0 ? "rmmv" : "gen");
                snprintf(src, sizeof(src), "%s/cells-%s.rgba", dir, next);
                snprintf(dst, sizeof(dst), "%s/cells.rgba", dir);
                if (strcmp(next, "gen") == 0 && access(src, R_OK) != 0) snprintf(next, sizeof(next), "rmmv");
                snprintf(src, sizeof(src), "%s/cells-%s.rgba", dir, next);
                FILE *in = fopen(src, "rb"); FILE *out = in ? fopen(dst, "wb") : NULL;
                if (in && out) { char buf[8192]; size_t n; while ((n = fread(buf, 1, sizeof buf, in)) > 0) fwrite(buf, 1, n, out); }
                if (in) fclose(in); if (out) fclose(out);
                snprintf(mark, sizeof(mark), "%s/cells.marker", dir);
                FILE *mf = fopen(mark, "ab"); if (mf) { fputc('x', mf); fclose(mf); }
                sf = fopen(skinp, "w"); if (sf) { fprintf(sf, "%s\n", next); fclose(sf); }
                bump_screen_changed(project_root);
                return 0;
            }
        }
        /* gta-hq: backslash cycles brixel -> rmmv -> cdda and stays on the painted scene. Other books keep the scene/tiles flip. The daemon reads "92" from its interact relay. */
        if (strstr(focused_project_root, "/gta-hq/")) {
            char relay[PATH_BUF];
            snprintf(relay, sizeof(relay), "%s/../state/interact_relay.txt", focused_project_root);
            FILE *rf = fopen(relay, "a");
            if (rf) { fputs("92\n", rf); fclose(rf); }
            write_kv_int(state_path, "render_mode", 0);
            write_kv(state_path, "view_2d_style", "scene");
            bump_screen_changed(project_root);
            return 0;
        }
        char cur[16] = "";
        read_kv_str(state_path, "view_2d_style", cur, sizeof(cur));
        if (!cur[0]) {          /* unset = the book's own default (maps/<map_id>/view.pdl "VIEW | default_style"; scene when the book names none and ships a scene), so the first press always goes to the OTHER style */
            snprintf(cur, sizeof(cur), "scene");
            char wp[PATH_BUF], wb[2048] = "", mid[64] = ""; snprintf(wp, sizeof(wp), "%s/pieces/world_01/state.txt", focused_project_root);
            FILE *wf = fopen(wp, "r"); if (wf) { size_t wn = fread(wb, 1, sizeof(wb) - 1, wf); wb[wn] = 0; fclose(wf); }
            for (char *l = strtok(wb, "\n"); l; l = strtok(NULL, "\n")) if (!strncmp(l, "map_id=", 7)) snprintf(mid, sizeof(mid), "%s", l + 7);
            if (mid[0]) {
                char vp[PATH_BUF]; snprintf(vp, sizeof(vp), "%s/view.pdl", bp_dir(focused_project_root, mid));
                FILE *vf = fopen(vp, "r"); char vl[256];
                while (vf && fgets(vl, sizeof(vl), vf)) { char *d = strstr(vl, "default_style"); if (!d || !strchr(vl, '|')) continue; d = strchr(d, '|'); if (!d) continue; d++; while (*d == ' ') d++; d[strcspn(d, " \r\n")] = 0; if (d[0]) snprintf(cur, sizeof(cur), "%s", d); }
                if (vf) fclose(vf);
            }
        }
        write_kv_int(state_path, "render_mode", 0);
        write_kv(state_path, "view_2d_style", strcmp(cur, "scene") == 0 ? "tiles" : "scene");
        bump_screen_changed(project_root);
        return 0;
}

static char g_dump_sh[PATH_BUF], g_rec_op[PATH_BUF];   /* g_rec_op: board_rec_op (F9 = start/stop a video recording, owner 2026-12-28) */

static int handle_one_key(int key) {
    char state_path[PATH_BUF];
    snprintf(state_path, sizeof(state_path), "%s/pieces/system/bv_state.txt", project_root);

    /* No nav_mode flag, no ESC handling, no digit dispatch here anymore
     * - all of that is now the engine's own job (chtpm_parser_pal.c's
     * real INTERACT machinery, triggered by the static <button onClick
     * ="INTERACT"> in board_viewer.chtpm). This op is only ever invoked
     * with an arrow-key code (1000-1003) while genuinely inside real
     * INTERACT mode - the engine guarantees that by construction (raw
     * keys are only relayed into interact_relay.txt while the INTERACT
     * element is the active one). See &.widgits/interact-fix-widget.txt. */
    char focused_project_root[PATH_BUF] = "";
    read_kv_str(state_path, "focused_project_root", focused_project_root, sizeof(focused_project_root));
    if (range_key(key, focused_project_root)) return 0;

    /* REAL FIX 2026-08-04, direct user request ("put them in config
     * file instead of hardcoding them to prevent this from happening")
     * - after several live rebuild-and-relaunch cycles arguing about
     * which literal sign is "right" (real evidence kept contradicting
     * itself, most likely due to this session's own repeated stale-
     * binary/relaunch confusion, see human-dev.md's own gotchas list),
     * the actual fix is to stop hardcoding a guess in C at all. The
     * FOCUSED HOST project now owns this mapping as real, editable
     * data (pieces/system/arrow_config.txt) - a host with none gets
     * the same real default this file always shipped with (LEFT=-1,
     * RIGHT=+1, UP=-1, DOWN=+1), so any host that never asks for this
     * (civ-txt/tactics-txt) is unaffected. A human can now fix a
     * flipped arrow by editing ONE text file and relaunching - no
     * rebuild, no C, no guessing which of us was holding the
     * coordinate system backwards this time. */
    int left_dx = -1, right_dx = 1, up_dy = -1, down_dy = 1;
    /* REAL, NEW 2026-08-04, direct instruction ("config file for all
     * the things the keys 'do'... allow custom keys in future") - same
     * real arrow_config.txt every other camera tunable already lives
     * in, extended with EVERY remaining hardcoded camera/movement key
     * literal in this file (0/9/8/z/x/1-4/f/q/e/r/t/wasd/c/v). Read
     * ONCE here (moved out of the arrow-only `if` block so it's usable
     * for the whole function), real int defaults matching this file's
     * own previous hardcoded chars exactly - a fresh install with no
     * customized keys behaves byte-identically to before this change.
     * piececraft-xyz's own real game-verb keys (JUMP/MINE/BUILD/END_
     * TURN/etc) were ALREADY this same real pattern via keybinds.txt -
     * this closes the same gap for board-viewer's own camera keys. */
    char arrow_cfg_path[PATH_BUF] = "";
    char kb_pdl_path[PATH_BUF] = "";
    int key_toggle_render_mode = 'p';   /* D152 (2026-11-27): the camera keys are Y U I O P, digits belong to the game; was '0' */
    int key_possess = '9';
    int key_possess_commit = 13;    /* Enter - possess entity under the xlector (muta parity) */
    int key_poss_next = 0, key_poss_prev = 0, key_release_alt = 0, poss_enter_any = 0;   /* 2026-11-26 optional rows, see the possess_cycle comment */
    int key_reset_xelector = '8';
    int key_z_down = 'z', key_z_up = 'x';
    int key_reset_view = 'f';
    int key_reset_view_alt = '5';   /* direct instruction 2026-09-09: "make 5 do same as f" */
    int key_yaw_left = 'q', key_yaw_right = 'e';
    int key_pitch_down = 'r', key_pitch_up = 't';
    int key_cam_snap = ';';      /* snap to the player view: north-facing, pitched down, centred on the anchor (owner 2026-10-25) */
    int key_pan_forward = 'w', key_pan_back = 's', key_pan_left = 'a', key_pan_right = 'd';
    int key_cam_down = 'c', key_cam_up = 'v';
    int key_pov_1 = 'y', key_pov_2 = 'u', key_pov_3 = 'i', key_pov_4 = 'o';   /* D152: were '1' to '4' */
    int key_pov_1_alt = 0, key_pov_2_alt = 0;   /* optional extra keys for first and third person (KEY rows pov_mode_1_alt, pov_mode_2_alt): a game that owns the digits as GAMEKEYs (the rmmc hotbar) still needs a camera key, and a GAMEKEY is taken before the POV handler */
    /* REAL, NEW 2026-09-15, direct live request ("we wanted to add a
     * 5th [camera mode] for 'side scroll' (mario) type mode... key
     * '5' is already bound to reset_view_alt/file_menu below - Tab
     * (raw code 9, kh_key_history_code()'s own real Tab->9 mapping)
     * is free in this file and free of khtpm's own generic dispatch
     * while Interact Mode is armed, per direct live decision "what
     * about tab?"). NOT a camera_mode like 1-4 - it's a real
     * render_mode value (2), same flat-render family as render_mode 0
     * (see bv_render_2d.c's own load_side_board() for why), so it's
     * dispatched in its own block below, not folded into the 1-4
     * ternary. */
    int key_pov_5 = 9;
    int key_pov_6 = '7';   /* maker_view: RPG Maker tile terrain (writes bv_state.txt maker_view=1; POV 1-4 write 0) */
    int key_cjk_view = '`';   /* 96 - 2D Chinese/ASCII view on and off */
    int key_picture_style = '\\';   /* 92 - the picture style: emoji on and off (KEY row picture_style); never 126 */
    int key_quad_view = 80;   /* 'P' (Shift+P) - toggles the 2x2 four-pane view: bv_state view_quad 1/0 (KEY row quad_view) */
    int key_file_menu = '5', key_desk_menu = '6';
    if (focused_project_root[0]) {
        snprintf(arrow_cfg_path, sizeof(arrow_cfg_path), "%s/pieces/system/arrow_config.txt", focused_project_root);
        left_dx = read_kv_int(arrow_cfg_path, "left_dx", left_dx);
        right_dx = read_kv_int(arrow_cfg_path, "right_dx", right_dx);
        up_dy = read_kv_int(arrow_cfg_path, "up_dy", up_dy);
        down_dy = read_kv_int(arrow_cfg_path, "down_dy", down_dy);
        key_toggle_render_mode = read_kv_int(arrow_cfg_path, "key_toggle_render_mode", key_toggle_render_mode);
        key_possess = read_kv_int(arrow_cfg_path, "key_possess", key_possess);
        key_reset_xelector = read_kv_int(arrow_cfg_path, "key_reset_xelector", key_reset_xelector);
        key_z_down = read_kv_int(arrow_cfg_path, "key_z_down", key_z_down);
        key_z_up = read_kv_int(arrow_cfg_path, "key_z_up", key_z_up);
        key_reset_view = read_kv_int(arrow_cfg_path, "key_reset_view", key_reset_view);
        key_yaw_left = read_kv_int(arrow_cfg_path, "key_yaw_left", key_yaw_left);
        key_yaw_right = read_kv_int(arrow_cfg_path, "key_yaw_right", key_yaw_right);
        key_pitch_down = read_kv_int(arrow_cfg_path, "key_pitch_down", key_pitch_down);
        key_pitch_up = read_kv_int(arrow_cfg_path, "key_pitch_up", key_pitch_up);
        key_pan_forward = read_kv_int(arrow_cfg_path, "key_pan_forward", key_pan_forward);
        key_pan_back = read_kv_int(arrow_cfg_path, "key_pan_back", key_pan_back);
        key_pan_left = read_kv_int(arrow_cfg_path, "key_pan_left", key_pan_left);
        key_pan_right = read_kv_int(arrow_cfg_path, "key_pan_right", key_pan_right);
        key_cam_down = read_kv_int(arrow_cfg_path, "key_cam_down", key_cam_down);
        key_cam_up = read_kv_int(arrow_cfg_path, "key_cam_up", key_cam_up);

        /* keybinds.pdl overrides arrow_config.txt if present (2026-09-09
         * unified keybind file). Every binding, camera + POV + menu +
         * possess-commit. */
        snprintf(kb_pdl_path, sizeof(kb_pdl_path), "%s/pieces/system/keybinds.pdl", focused_project_root);
        left_dx  = pdl_bind_int(kb_pdl_path, "AXIS", "left_dx",  left_dx);
        right_dx = pdl_bind_int(kb_pdl_path, "AXIS", "right_dx", right_dx);
        up_dy    = pdl_bind_int(kb_pdl_path, "AXIS", "up_dy",    up_dy);
        down_dy  = pdl_bind_int(kb_pdl_path, "AXIS", "down_dy",  down_dy);
        key_toggle_render_mode = pdl_bind_int(kb_pdl_path, "KEY", "render_mode_toggle", key_toggle_render_mode);
        key_quad_view = pdl_bind_int(kb_pdl_path, "KEY", "quad_view", key_quad_view);
        key_possess        = pdl_bind_int(kb_pdl_path, "KEY", "possess",         key_possess);
        key_possess_commit = pdl_bind_int(kb_pdl_path, "KEY", "possess_commit",  key_possess_commit);
        key_poss_next = pdl_bind_int(kb_pdl_path, "KEY", "possess_next", key_poss_next);          /* optional rows: absent = 0 = off, the old behaviour */
        key_poss_prev = pdl_bind_int(kb_pdl_path, "KEY", "possess_prev", key_poss_prev);
        key_release_alt = pdl_bind_int(kb_pdl_path, "KEY", "possess_release_alt", key_release_alt);
        poss_enter_any = pdl_bind_int(kb_pdl_path, "KEY", "possess_enter_anywhere", poss_enter_any);   /* 1: Enter with no entity under the cursor takes the next token */
        key_reset_xelector = pdl_bind_int(kb_pdl_path, "KEY", "reset_xelector",  key_reset_xelector);
        key_z_down = pdl_bind_int(kb_pdl_path, "KEY", "xelector_z_down", key_z_down);
        key_z_up   = pdl_bind_int(kb_pdl_path, "KEY", "xelector_z_up",   key_z_up);
        key_reset_view = pdl_bind_int(kb_pdl_path, "KEY", "reset_view", key_reset_view);
        key_reset_view_alt = pdl_bind_int(kb_pdl_path, "KEY", "reset_view_alt", key_reset_view_alt);
        key_yaw_left  = pdl_bind_int(kb_pdl_path, "KEY", "yaw_left",  key_yaw_left);
        key_yaw_right = pdl_bind_int(kb_pdl_path, "KEY", "yaw_right", key_yaw_right);
        key_pitch_down = pdl_bind_int(kb_pdl_path, "KEY", "pitch_down", key_pitch_down);
        key_pitch_up   = pdl_bind_int(kb_pdl_path, "KEY", "pitch_up",   key_pitch_up);
        key_cam_snap   = pdl_bind_int(kb_pdl_path, "KEY", "cam_snap",  key_cam_snap);
        key_pan_forward = pdl_bind_int(kb_pdl_path, "KEY", "pan_forward", key_pan_forward);
        key_pan_back    = pdl_bind_int(kb_pdl_path, "KEY", "pan_back",    key_pan_back);
        key_pan_left    = pdl_bind_int(kb_pdl_path, "KEY", "pan_left",    key_pan_left);
        key_pan_right   = pdl_bind_int(kb_pdl_path, "KEY", "pan_right",   key_pan_right);
        key_cam_down = pdl_bind_int(kb_pdl_path, "KEY", "cam_height_down", key_cam_down);
        key_cam_up   = pdl_bind_int(kb_pdl_path, "KEY", "cam_height_up",   key_cam_up);
        key_pov_1 = pdl_bind_int(kb_pdl_path, "KEY", "pov_mode_1", key_pov_1);
        key_pov_2 = pdl_bind_int(kb_pdl_path, "KEY", "pov_mode_2", key_pov_2);
        key_pov_1_alt = pdl_bind_int(kb_pdl_path, "KEY", "pov_mode_1_alt", 0);
        key_pov_2_alt = pdl_bind_int(kb_pdl_path, "KEY", "pov_mode_2_alt", 0);
        key_pov_3 = pdl_bind_int(kb_pdl_path, "KEY", "pov_mode_3", key_pov_3);
        key_pov_4 = pdl_bind_int(kb_pdl_path, "KEY", "pov_mode_4", key_pov_4);
        key_pov_5 = pdl_bind_int(kb_pdl_path, "KEY", "pov_mode_5", key_pov_5);
        key_pov_6 = pdl_bind_int(kb_pdl_path, "KEY", "pov_mode_6", key_pov_6);
        key_cjk_view = pdl_bind_int(kb_pdl_path, "KEY", "cjk_view", key_cjk_view);
        key_picture_style = pdl_bind_int(kb_pdl_path, "KEY", "picture_style", key_picture_style);
        key_file_menu = pdl_bind_int(kb_pdl_path, "KEY", "file_menu", key_file_menu);
        key_desk_menu = pdl_bind_int(kb_pdl_path, "KEY", "desk_menu", key_desk_menu);
    }
    /* HOSTKEY rows: hand the key to the host skin the way gta-hq's backslash does - "<code> <ms>" appended to <host>/../state/interact_relay.txt, which the skin daemon polls. */
    if (focused_project_root[0] && kb_pdl_path[0] && pdl_hostkey(kb_pdl_path, key)) {
        char relay[PATH_BUF]; snprintf(relay, sizeof(relay), "%s/../state/interact_relay.txt", focused_project_root);
        FILE *rf = fopen(relay, "a");
        if (rf) { struct timespec hts; clock_gettime(CLOCK_MONOTONIC, &hts); fprintf(rf, "%d %lld\n", key, (long long)hts.tv_sec * 1000 + hts.tv_nsec / 1000000); fclose(rf); }
        return 0;
    }
    /* CONTROLS HUD DEBUG (2026-12-24, owner: "hud debug should say last key + the action it is meant to trigger"): every key that REACHES this op is written to <session>/pieces/display/last_key.txt with a human label of what the key is meant to do; the engine HUD shows it as `key <name> (<code>) -> <action>`. A key that never appears there never reached the engine (a focused text field, window focus, In: off). The label is a classification of the bindings loaded above, not a measurement of the effect. */
    if (project_root[0] && key != 126) {   /* 126 is the redraw nudge a test driver sends after every key: not a player key, it must not overwrite the real one (found 2026-12-24 play session) */
        char lab[160] = "no binding", kn[24], lp[64] = "", lxp[PATH_BUF]; int camm = read_kv_int(state_path, "camera_mode", 2);
        snprintf(lxp, sizeof lxp, "%s/pieces/xelector_01/state.txt", focused_project_root); read_kv_str(lxp, "possessed_id", lp, sizeof lp);
        int possd = lp[0] && strcmp(lp, "none") != 0, orb = (read_kv_int(arrow_cfg_path, "look_orbit", 0) == 1 || page_look_orbit(focused_project_root)) && (camm == 1 || camm == 2) && possd;
        if (key >= ARROW_LEFT && key <= ARROW_DOWN) { static const char *an[4] = { "LEFT", "RIGHT", "UP", "DOWN" }; snprintf(kn, sizeof kn, "ARROW %s", an[key - ARROW_LEFT]); snprintf(lab, sizeof lab, possd ? "%s: walk %s (DOOM_HANGAR:move)" : "%s: move cursor", kn, key == ARROW_UP ? "forward" : key == ARROW_DOWN ? "back" : key == ARROW_LEFT ? "left (strafe)" : "right (strafe)"); }
        else {
            if (key == 13) snprintf(kn, sizeof kn, "ENTER"); else if (key == 27) snprintf(kn, sizeof kn, "ESC"); else if (key == 32) snprintf(kn, sizeof kn, "SPACE"); else if (key > 32 && key < 127) snprintf(kn, sizeof kn, "'%c'", (char)key); else if (key == 65477) snprintf(kn, sizeof kn, "F8"); else if (key == 65478) snprintf(kn, sizeof kn, "F9"); else snprintf(kn, sizeof kn, "code");
            if (key == key_yaw_left) snprintf(lab, sizeof lab, "turn the view left"); else if (key == key_yaw_right) snprintf(lab, sizeof lab, "turn the view right");
            else if (key == key_pitch_up) snprintf(lab, sizeof lab, "look up"); else if (key == key_pitch_down) snprintf(lab, sizeof lab, "look down");
            else if (key == key_pan_left) snprintf(lab, sizeof lab, orb ? "look left (turn the view)" : "pan the camera left"); else if (key == key_pan_right) snprintf(lab, sizeof lab, orb ? "look right (turn the view)" : "pan the camera right");
            else if (key == key_pan_forward) snprintf(lab, sizeof lab, orb ? "look up" : "pan the camera forward"); else if (key == key_pan_back) snprintf(lab, sizeof lab, orb ? "look down" : "pan the camera back");
            else if (key == key_pov_1) snprintf(lab, sizeof lab, "camera: first person"); else if (key == key_pov_2) snprintf(lab, sizeof lab, "camera: third person"); else if (key == key_pov_3) snprintf(lab, sizeof lab, "camera: free roam"); else if (key == key_pov_4) snprintf(lab, sizeof lab, "camera: bird's eye");
            else if (key == key_picture_style) snprintf(lab, sizeof lab, "picture style: emoji on and off"); else if (key == key_cjk_view) snprintf(lab, sizeof lab, "Chinese / ASCII view on and off");
            else if (key == 39 || key == 65477) snprintf(lab, sizeof lab, "save a PNG of the window (F8, or the apostrophe)"); else if (key == 65478) snprintf(lab, sizeof lab, "start or stop a video recording (F9, 30 s max)");
            else if (key == '[' || key == ']') snprintf(lab, sizeof lab, "possess the %s body", key == ']' ? "next" : "previous");
            else { char da[64] = ""; if (kb_pdl_path[0]) pdl_verb_lookup(kb_pdl_path, key, da, sizeof da); if (key == 126) snprintf(lab, sizeof lab, "redraw nudge (a test tool, not a player key)"); else if (da[0]) snprintf(lab, sizeof lab, "game verb %s", da); else if (key == 27) snprintf(lab, sizeof lab, "leave In: / back out one level"); }
        }
        char lkp[PATH_BUF]; snprintf(lkp, sizeof lkp, "%s/pieces/display/last_key.txt", project_root); FILE *lkf = NULL;
        { int lkc = read_kv_int(lkp, "count", 0) + 1; lkf = fopen(lkp, "w"); if (lkf) { struct timespec lts; clock_gettime(CLOCK_REALTIME, &lts); fprintf(lkf, "key=%d\nname=%s\naction=%s\nstamp=%lld\ncount=%d\n", key, kn, lab, (long long)lts.tv_sec, lkc); fclose(lkf); } }
    }
    /* GAMEKEY rows (option C): while the xelector holds a GAME-DRIVEN possession (possessed_id names something with no engine piece: the daemon's People1, D1), a listed key is the game's, not the cursor's: it goes to the same <host>/../state/interact_relay.txt that game_core tails ("<code> <ms>") and the cursor does not move. Hero possession, no possession and unlisted keys are unchanged. -DBV_NO_GAMEKEYS is the harness negative fixture (the old behaviour: the key is dropped on the floor of the cursor). */
#ifndef BV_NO_GAMEKEYS
    if (focused_project_root[0] && kb_pdl_path[0] && pdl_gamekey(kb_pdl_path, key)) {
        char xsp[PATH_BUF], pid_[64] = "";
        snprintf(xsp, sizeof(xsp), "%s/pieces/xelector_01/state.txt", focused_project_root);
        read_kv_str(xsp, "possessed_id", pid_, sizeof(pid_));
        if (pid_[0] && strcmp(pid_, "none") != 0 && !piece_exists(focused_project_root, pid_)) {
            /* Doom arrows are the walk (up/down forward/back, left/right strafe). They are listed as GAMEKEYs for the rmmc hotbar, which would swallow them here. */
            int doom_arrow = 0;
            {
                char wmap[PATH_BUF], mid[32] = "";
                snprintf(wmap, sizeof wmap, "%s/pieces/world_01/state.txt", focused_project_root);
                read_kv_str(wmap, "map_id", mid, sizeof mid);
                if (book_plays_doom(focused_project_root, mid)) {
                    /* 2026-12-22 (owner: Doom controls should match the planets in the editor window): the editor's table lists 98 mine, 107 panel, 110 machinenext and 32 jump as GAMEKEYs, so the Doom verbs on the same codes (move W, move S, fire, use) went to the relay that nothing reads and were dead there. In a doom book a key that has a DOOM_HANGAR: VERB row is Doom's, like the arrows. */
                    char dact[64] = "";
                    pdl_verb_lookup(kb_pdl_path, key, dact, sizeof(dact));
                    doom_arrow = (key >= ARROW_LEFT && key <= ARROW_DOWN) || !strncmp(dact, "DOOM_HANGAR:", 12);
                }
            }
            if (!doom_arrow) {
            char relay[PATH_BUF]; snprintf(relay, sizeof(relay), "%s/../state/interact_relay.txt", focused_project_root);
            FILE *rf = fopen(relay, "a");
            if (rf) { struct timespec gts; clock_gettime(CLOCK_MONOTONIC, &gts); fprintf(rf, "%d %lld\n", key, (long long)gts.tv_sec * 1000 + gts.tv_nsec / 1000000); fclose(rf); }
            return 0;
            }
        }
    }
#endif
    if (key_pov_1_alt > 0 && key == key_pov_1_alt) key = key_pov_1;   /* the alias keys act as 1 and 2 from here on (after the GAMEKEY check, so a possessed game still gets its own digits) */
    if (key_pov_2_alt > 0 && key == key_pov_2_alt) key = key_pov_2;
    if (key_release_alt > 0 && key == key_release_alt) {      /* RELEASE ONLY (owner 2026-11-26, found by recording: the toggle jumped back to the last token when the key was handled twice): when nothing is possessed the key does nothing */
        char xr[PATH_BUF], pr[64] = ""; snprintf(xr, sizeof(xr), "%s/pieces/xelector_01/state.txt", focused_project_root); read_kv_str(xr, "possessed_id", pr, sizeof(pr));
        if (!pr[0] || !strcmp(pr, "none")) return 0;
        key = key_possess;
    }   /* a second RELEASE key (KEY possess_release_alt): '9' is the hotbar slot 9 of a game that lists it as a GAMEKEY, so it never got here while that game's token was possessed */
    /* NEXT / PREVIOUS possessable token (KEY possess_next / possess_prev, owner 2026-11-26 "[ and ]"): cycles possessed_id through the shown page's rig: rows of events.txt and puts the cursor on the token's cell. Not the ledger. */
    if (focused_project_root[0] && ((key_poss_next > 0 && key == key_poss_next) || (key_poss_prev > 0 && key == key_poss_prev))) {
        char xs0[PATH_BUF]; snprintf(xs0, sizeof(xs0), "%s/pieces/xelector_01/state.txt", focused_project_root);
        possess_cycle(focused_project_root, xs0, state_path, project_root, key == key_poss_next ? 1 : -1);
        return 0;
    }
    int dx = 0, dy = 0;
    if (key == ARROW_LEFT) dx = left_dx;
    else if (key == ARROW_RIGHT) dx = right_dx;
    else if (key == ARROW_UP) dy = up_dy;
    else if (key == ARROW_DOWN) dy = down_dy;

    /* REAL FIX 2026-08-04, direct instruction ("1st/3rd person arrow
     * move direction not the same as mode 3&4 - make it move the
     * camera in the same direction as 3&4 by default"): arrow-driven
     * movement used to be pure grid-absolute in EVERY mode - correct
     * and consistent for 3/4 (fixed/detached viewing angle, "+x" always
     * projects the same way on screen), but modes 1/2 render from
     * INSIDE the world facing the current yaw, so the same raw grid
     * step can visually go left/right/forward/back depending which way
     * you're looking - a real, inherent first-person effect, not a
     * sign-flip bug. Real fix: rotate the raw (dx,dy) vector by
     * (yaw - 180) before applying it, ONLY for modes 1/2 - 180 is this
     * file's own real default yaw (5-pov-widgit.md §2e / the '1'/'2'
     * camera-mode-switch reset above), so at that default the rotation
     * is exactly zero and modes 1/2 match 3/4's own real grid-absolute
     * behavior identically, satisfying "move camera in same direction
     * as 3&4 by default" - as you turn (q/e), movement rotates WITH
     * your facing, true camera-relative controls, matching what a
     * first-person view actually needs. Snapped to the single nearest
     * cardinal grid step (not a fractional/diagonal move) so this stays
     * a real, one-tile-per-press step like every other mode. */
    if ((dx || dy) && focused_project_root[0]) {
        int cam_mode_for_move = read_kv_int(state_path, "camera_mode", default_camera_mode(focused_project_root));
        int rmode_for_move    = read_kv_int(state_path, "render_mode", 1);
        /* The camera-relative rotate + handedness flip below is for the
         * 3D first/third-person views (modes 1/2, render_mode==1 ONLY).
         * The 2D top-down tile grid (render_mode==0, PCHQ-2D-TILE-VIEW)
         * has NO camera handedness - "left" is just -x - so skip it
         * there or the arrows come out mirrored (direct report
         * 2026-09-09). REAL FIX 2026-09-15, direct live report ("move
         * left and right seem to be backwards" in the new side-scroll
         * view): render_mode==2 (side-scroll, also flat/2D - see
         * bv_render_2d.c's own load_side_board()) is NOT render_mode==0
         * but IS just as camera-handedness-free - the old `!= 0` guard
         * let it fall through into this 3D-only block whenever
         * camera_mode happened to be 1/2 (the real, live default per
         * arrow_config.txt's own default_camera_mode=2, persisting
         * across the Tab switch into side view) - confirmed live: a
         * direct ARROW_RIGHT test decreased selector_x instead of
         * increasing it, exactly this bug. Tightened to `== 1` - this
         * block is now provably 3D-mode-only, not merely
         * "not-the-one-other-mode-anyone-thought-of-at-the-time". */
        if (rmode_for_move == 1 && (cam_mode_for_move == 1 || cam_mode_for_move == 2)) {
            int cam_yaw_for_move = read_kv_int(state_path, "cam_yaw", 180);
            /* NEGATED 2026-08-04, direct user correction ("right and
             * left in 1/2 are still flipped... just swap them wherever
             * that is") - real turn direction was rotating movement
             * the opposite way from the camera's own actual facing. */
            double theta = -(double)(cam_yaw_for_move - 180) * M_PI / 180.0;
            double rdx = dx * cos(theta) - dy * sin(theta);
            double rdy = dx * sin(theta) + dy * cos(theta);
            if (fabs(rdx) >= fabs(rdy)) { dx = (rdx > 0) ? 1 : (rdx < 0 ? -1 : 0); dy = 0; }
            else { dy = (rdy > 0) ? 1 : (rdy < 0 ? -1 : 0); dx = 0; }

            /* REAL FIX 2026-08-04, direct user report ("left arrow is
             * strafing right and right arrow is strafing left in 1/2
             * modes"): build_camera()'s own real right-vector (right =
             * cross(world_up, forward)) works out to (-1,0,0) at the
             * default yaw=180 - the camera's own actual rightward
             * direction points toward DECREASING world x, opposite of
             * raw dx=+1. This is a coordinate-handedness property of
             * modes 1/2 specifically (they render from INSIDE the
             * world using that right vector; modes 3/4 never use it at
             * all), independent of the turn-relative rotation just
             * above - negating dx here corrects the baseline and still
             * composes correctly as you turn (negating a rotated
             * vector = rotating the negated vector).
             * REVERTED 2026-10-04: the negation made intuitive control
             * impossible - human expectation is that pressing left-arrow
             * moves the view left. Re-enabled correct baseline behavior. */
            /* dx = -dx;  REVERTED - see note above */
        }
    }

    /* Doom (2026-12-02): arrows walk the player, they do not pan the camera.
     * Up/down are forward/back and left/right are strafe, in the facing the
     * block above already snapped to one grid step. +x is east, +y is south. */
    if ((dx || dy) && focused_project_root[0]) {
        char wmap[PATH_BUF], mid[32] = "";
        snprintf(wmap, sizeof wmap, "%s/pieces/world_01/state.txt", focused_project_root);
        read_kv_str(wmap, "map_id", mid, sizeof mid);
        if (book_plays_doom(focused_project_root, mid)) {
            /* Look cardinal from the same forward as build_camera (do not change that function):
             * sin(yaw) is east, cos(yaw) is south. Up walks that cardinal. Down walks the opposite.
             * Right walks the camera's right, which is (south, -east). The body keeps the look
             * cardinal, so a strafe or a step back does not turn it. */
            int yaw = read_kv_int(state_path, "cam_yaw", 180);
            double rad = yaw * M_PI / 180.0;
            double east = sin(rad), south = cos(rad);
            int look = (fabs(east) >= fabs(south)) ? (east >= 0 ? 1 : 3) : (south >= 0 ? 2 : 0);
            int step = look;
            static const char *NESW = "NESW";
            if (key == ARROW_DOWN) step = (look + 2) & 3;
            else if (key == ARROW_RIGHT) step = (look + 1) & 3;   /* 2026-12-23: Right is the player's right-hand side (look north = east). Grok's 2026-12-02 version had Right and Left swapped (look + 3 / + 1), the opposite of rmmc and of every map with north up */
            else if (key == ARROW_LEFT) step = (look + 3) & 3;
            char act[40];
            snprintf(act, sizeof act, "DOOM_HANGAR:move:%c:%c", NESW[step], NESW[look]);
            send_action_to_host(focused_project_root, act);
            return 0;
        }
    }

    /* Placer: while armed, the same arrows and z/x keys move the green
     * selector instead of the entity. Escape puts the keys back.
     * Re-applied 2026-10-04 on top of Claude a318bf17c (camera-control
     * revert, "supreme") - additive only; placer routing coexists with
     * the reverted camera defaults. */
    {
        char pp[PATH_BUF];
        snprintf(pp, sizeof(pp), "%s/pieces/display/placer.txt", project_root);
        int armed = read_kv_int(pp, "armed", 0);
        char bmp[PATH_BUF];                 /* brush mode (rpg-edit-hq palettes bar, 2026-11-03): pieces/display/brush_mode.txt present = the armed placer places a brush */
        snprintf(bmp, sizeof(bmp), "%s/pieces/display/brush_mode.txt", project_root);
        if (key == 27 && armed) {
            write_kv_int(pp, "armed", 0);
            unlink(bmp);                    /* Esc leaves brush mode too */
            { char pam[PATH_BUF]; snprintf(pam, sizeof(pam), "%s/pieces/display/place_armed.txt", project_root); unlink(pam); }      /* and place mode (a picked stamp), so clicks look around again */
            bump_screen_changed(project_root);
            return 0;
        }
        if (key == 13 && armed && access(bmp, F_OK) == 0) {      /* Enter = place the brush here: one request row (x y z) in an append-only ledger the editor daemon consumes; the placer stays armed */
            char rq[PATH_BUF]; snprintf(rq, sizeof(rq), "%s/pieces/display/place_requests.txt", project_root);
            FILE *rf = fopen(rq, "a");
            if (rf) { fprintf(rf, "%d %d %d\n", read_kv_int(pp, "x", 0), read_kv_int(pp, "y", 0), read_kv_int(pp, "z", 0)); fclose(rf); }
            bump_screen_changed(project_root);
            return 0;
        }
        if (armed && (dx || dy || key == 'z' || key == 'x')) {
            int sx = read_kv_int(pp, "x", 0);
            int sy = read_kv_int(pp, "y", 0);
            int sz = read_kv_int(pp, "z", 0);
            sx += dx; sy += dy;
            if (key == 'x') sz++;
            if (key == 'z') sz--;
            if (sx < 0) sx = 0;
            if (sy < 0) sy = 0;
            if (sz < 0) sz = 0;
            write_kv_int(pp, "x", sx);
            write_kv_int(pp, "y", sy);
            write_kv_int(pp, "z", sz);
            write_kv_int(pp, "armed", 1);
            bump_screen_changed(project_root);
            return 0;
        }
    }

    if ((dx || dy) && focused_project_root[0]) {
        int current_z = read_kv_int(state_path, "current_z", default_current_z(focused_project_root));
        char board_path[PATH_BUF];
        resolve_board_path(focused_project_root, current_z, board_path, sizeof(board_path));
        FILE *bf = fopen(board_path, "r");
        int board_w = 0, board_h = 0;
        if (bf) {
            char boardline[MAX_LINE];
            while (board_h < MAX_BOARD_DIM && fgets(boardline, sizeof(boardline), bf)) {
                boardline[strcspn(boardline, "\r\n")] = '\0';
                int len = (int)strlen(boardline);
                if (len == 0) continue;
                if (len > board_w) board_w = len;
                board_h++;
            }
            fclose(bf);
        }

        if (board_w > 0 && board_h > 0) {
            int selector_x = read_kv_int(state_path, "selector_x", board_w / 2);
            int selector_y = read_kv_int(state_path, "selector_y", board_h / 2);
            /* Owner 2026-10-05: the xelector stopped at the board file's own size (one 16x16 chunk, so it
             * could not go below row 15 or past column 15, while the page's entities sit at x up to 23).
             * It is a free cursor: the limit is the world limit (MAX_BOARD_DIM), not one chunk. */
            int lim_w = board_w > MAX_BOARD_DIM ? board_w : MAX_BOARD_DIM;
            int lim_h = board_h > MAX_BOARD_DIM ? board_h : MAX_BOARD_DIM;
            { int plx, ply; bv_page_lims(focused_project_root, &plx, &ply); if (plx + 1 > lim_w) lim_w = plx + 1; if (ply + 1 > lim_h) lim_h = ply + 1; }
            int old_sel_x = selector_x, old_sel_y = selector_y;
            selector_x = clamp_int(selector_x + dx, 0, lim_w - 1);
            selector_y = clamp_int(selector_y + dy, 0, lim_h - 1);
            write_kv_int(state_path, "selector_x", selector_x);
            write_kv_int(state_path, "selector_y", selector_y);
            if (read_kv_int(state_path, "render_mode", 1) == 1 && read_kv_int(state_path, "camera_mode", default_camera_mode(focused_project_root)) == 3) cam3_follow(state_path, old_sel_x, old_sel_y, selector_x, selector_y);      /* the 3D free camera keeps its own base */

            /* REAL FIX 2026-08-03, direct user correction ("arrow key
             * is moving the camera, not xelector like it should and
             * does in civ/mutaclysm"): arrows used to ONLY update this
             * file's own local selector_x/y (a board-viewer-only
             * display/camera-anchor value) - since camera_mode 1/2's
             * own anchor is derived FROM selector_x/y, moving it moves
             * the camera, but the REAL xelector entity (pieces/
             * xelector_01/state.txt, civ-vs-piece.md §6a/§6b) never
             * actually moved. Same real cross-project-file-write
             * pattern z/x already uses: write the FOCUSED host's own
             * real xelector_01/state.txt pos_x/pos_y directly,
             * selector_x/y stays as the local mirror the camera/2D-
             * highlight code already reads. A host with no xelector_01
             * piece (civ-txt, tactics-txt) silently no-ops this
             * specific write (fopen fails, write_kv returns) but still
             * updates the local selector, so this is harmless there
             * too. The xelector ITSELF always moves freely (a cursor
             * has no gravity/collision, per direct instruction "even
             * into the sky or underground") - possession only gates
             * whether that movement ALSO drags the hero along and
             * costs a real tick, see below. */
            char xelector_state_path[PATH_BUF];
            snprintf(xelector_state_path, sizeof(xelector_state_path), "%s/pieces/xelector_01/state.txt", focused_project_root);
            write_kv_int(xelector_state_path, "pos_x", selector_x);
            write_kv_int(xelector_state_path, "pos_y", selector_y);
            /* Play mode steps onto a map event here. The script no-ops
             * when play is off, so edit movement stays a cursor move. */
            touch_event_at(focused_project_root, selector_x, selector_y);

            /* REAL FIX 2026-08-03, direct instruction ("the tick should
             * only happen when xelector moves 'hero-avatar'" - real
             * possession gating, civ-vs-piece.md §6a/§6b + this
             * session's own '9' toggle above). Free-roam xelector
             * movement (possessed_id != hero_01) is a real, deliberate
             * no-cost camera pan - the hero never moves, no tick is
             * spent, matching a spectator/editor cursor's own real
             * precedent (mutaclysm's own xlector costs nothing to move
             * when not possessing). Only while ACTIVELY possessing
             * hero_01 does xelector movement also drag the hero along
             * (mirrored position write) AND notify the host for a real
             * tick (send_action_to_host(), same real inbox this file's
             * own keybind dispatch below uses - pc_menu_input.c's own
             * MOVE handler advances the real world tick). */
            char possessed_id[64] = "";
            read_kv_str(xelector_state_path, "possessed_id", possessed_id, sizeof(possessed_id));
            if (strcmp(possessed_id, "hero_01") == 0) {
                char hero_state_path[PATH_BUF];
                snprintf(hero_state_path, sizeof(hero_state_path), "%s/pieces/hero_01/state.txt", focused_project_root);
                write_kv_int(hero_state_path, "pos_x", selector_x);
                write_kv_int(hero_state_path, "pos_y", selector_y);
                send_action_to_host(focused_project_root, "MOVE");
            }
        }

        /* REAL FIX 2026-08-04, direct user report ("the pov for 1 and 2
         * camera doesn't move when arrow key is pressed"): this whole
         * block never called bump_screen_changed() - camera_mode 1/2's
         * own eye position is derived DIRECTLY from selector_x/y
         * (build_camera(), bv_render_3d.c), so arrow movement WAS
         * really updating the real state that determines the view, but
         * the 3D pass only ever re-renders when this marker file gets
         * bumped (the entire real reason it exists - gating an
         * expensive re-raymarch behind an actual change) - without it,
         * the already-correct new camera position just never got
         * drawn. Real fix: bump here too, same as every other real
         * state-mutating branch in this file already does. */
        bump_screen_changed(project_root);
    }

    /* Camera controls (5-pov-widgit.md §2e/§2f) - direct port of
     * mutaclysm's real ops/camera_control.c dispatch. Real render_mode/
     * camera_mode toggle is wired here; the actual 3D raymarch pass
     * '0' reveals is separate, later work (§2f, extrusion) - state
     * persists correctly regardless of whether the 3D pass exists yet,
     * so this is independently testable via bv_state.txt/receipts
     * before any 3D pixels are drawn. */
    /* Shift+P (KEY row quad_view): the 2x2 four-pane view. A pure view
     * flag in bv_state.txt (view_quad 1/0), read by the renderers on the
     * next frame; it changes no game state and works in every render_mode. */
    if (key == key_quad_view) {
        int view_quad = read_kv_int(state_path, "view_quad", 0);
        write_kv_int(state_path, "view_quad", !view_quad);
        bump_screen_changed(project_root);
        return 0;
    }

    if (key == key_toggle_render_mode) {
        int render_mode = read_kv_int(state_path, "render_mode", default_render_mode(focused_project_root));
        write_kv_int(state_path, "render_mode", !render_mode);
        /* '0' is the 2D *tile grid* <-> 3D toggle; entering 2D always
         * lands on tiles, never the Chinese/ascii view (that's '`').
         * Without this, once '`' has set view_2d_style=ascii it stays
         * ascii on every later '0' -> 2D. */
        if (render_mode) write_kv(state_path, "view_2d_style", "tiles");      /* '0' into 2D is the RPG Maker tile picture, not ascii and not the book's scene */
        bump_screen_changed(project_root);
        return 0;
    }

    /* '+' / '=' (43 / 61) and '-' (45) - zoom of the 2D tile view, every board (owner 2026-10-22: "2d default is fit map to screen", "+- for zoom"). view_2d_zoom -1 = fit the whole scene (page + entity pieces), 0 = fit the whole page
     * (the renderer's default), 1..5 = 125, 150, 200, 300, 400 percent of that. Only while the view is 2D (render_mode 0); in 3D the keys fall through. */
    /* 2D camera (owner 2026-10-27: "arrows move the xelector, not the camera ... it should pan"): the 2D renderer keeps its own camera in pieces/display/view_2d_cam.txt (x= y= vw= vh=, in cells). The arrows move only the xelector;
     * the camera keys w/a/s/d (the configured pan keys, and Shift+W/A/S/D = 87 65 83 68) move the camera one cell and NEVER the xelector, ';' (59) deletes the file = the default view again. Only while the view is 2D (render_mode 0). The renderer clamps the camera to the whole scene (page + pieces + xelector). */
    if ((key == 87 || key == 65 || key == 83 || key == 68 || key == 59 || key == key_pan_forward || key == key_pan_left || key == key_pan_back || key == key_pan_right) && read_kv_int(state_path, "render_mode", default_render_mode(focused_project_root)) == 0) {
        char cp[PATH_BUF]; snprintf(cp, sizeof(cp), "%s/pieces/display/view_2d_cam.txt", project_root);
        if (key == 59) { if (unlink(cp) == 0) bump_screen_changed(project_root); }
        else {
            FILE *cf = fopen(cp, "r"); float cx = 0, cy = 0, vw = 0, vh = 0; int got = 0, csx = 0, csy = 0;
            if (cf) { char l[96]; while (fgets(l, sizeof l, cf)) { if (!strncmp(l, "x=", 2)) { cx = (float)atof(l + 2); got |= 1; } else if (!strncmp(l, "y=", 2)) { cy = (float)atof(l + 2); got |= 2; } else if (!strncmp(l, "vw=", 3)) { vw = (float)atof(l + 3); got |= 4; } else if (!strncmp(l, "vh=", 3)) { vh = (float)atof(l + 3); got |= 8; } else if (!strncmp(l, "sx=", 3)) { csx = atoi(l + 3); got |= 16; } else if (!strncmp(l, "sy=", 3)) { csy = atoi(l + 3); got |= 32; } } fclose(cf); }
            if (got == 63) {      /* the renderer writes the file on its first frame; before that there is no camera to move */
                if (key == 87 || key == key_pan_forward) cy -= 1; else if (key == 83 || key == key_pan_back) cy += 1; else if (key == 65 || key == key_pan_left) cx -= 1; else cx += 1;
                char out[200]; int n = snprintf(out, sizeof out, "x=%.3f\ny=%.3f\nvw=%.3f\nvh=%.3f\nsx=%d\nsy=%d\n", cx, cy, vw, vh, csx, csy); FILE *wf = fopen(cp, "w"); if (wf) { fwrite(out, 1, (size_t)n, wf); fclose(wf); }
                bump_screen_changed(project_root); }
            return 0; }
    }
    if ((key == 43 || key == 61 || key == 45) && read_kv_int(state_path, "render_mode", default_render_mode(focused_project_root)) == 0) {
        char zs[16] = ""; read_kv_str(state_path, "view_2d_zoom", zs, sizeof(zs));
        int z = atoi(zs) + (key == 45 ? -1 : 1); if (z < -1) z = -1; if (z > 5) z = 5;      /* -1 = the whole scene (the page and every entity piece), 0 = fit the page (the 2D renderer reads it) */
        write_kv_int(state_path, "view_2d_zoom", z);
        bump_screen_changed(project_root);
        return 0;
    }
    if ((key == 43 || key == 61 || key == 45) && read_kv_int(state_path, "render_mode", default_render_mode(focused_project_root)) != 0) {      /* S2 (2026-12-21, roadmap 5u): the 3D ZOOM keys. + or = halves, - doubles the eye height ABOVE THE GROUND (cam_eye_floor, default 25.5 = the Moon top measured 2026-12-21: eye 25.47 is inside the ball, 25.52 on the surface, scene coordinates); the first press starts the exact eye (cam_eye_x/y/z, see bv_render_3d.c) over the free camera base. Limit 0.0005 .. 400 above the floor. The 2D map keeps its own + and - above. */
        char b[48] = ""; double fl = 25.5, ex = -1e30, ey = -1e30, ez = -1e30; char o[48];
        read_kv_str(state_path, "cam_eye_floor", b, sizeof b); if (b[0]) fl = atof(b);
        read_kv_str(state_path, "cam_eye_x", b, sizeof b); if (b[0]) ex = atof(b);
        read_kv_str(state_path, "cam_eye_y", b, sizeof b); if (b[0]) ey = atof(b);
        read_kv_str(state_path, "cam_eye_z", b, sizeof b); if (b[0]) ez = atof(b);
        if (ex < -1e29 || ey < -1e29 || ez < -1e29) { ex = read_kv_int(state_path, "cam_base_x", 0) + 0.5 + read_kv_int(state_path, "cam_pan_x", 0); ez = read_kv_int(state_path, "cam_base_z", 0) + 0.5 + read_kv_int(state_path, "cam_pan_z", 0); ey = fl + 2.0; }
        { double h = ey - fl; h = (key == 45) ? h * 2.0 : h * 0.5; if (h < 0.0005) h = 0.0005; if (h > 400.0) h = 400.0; ey = fl + h; }
        snprintf(o, sizeof o, "%.9g", ex); write_kv(state_path, "cam_eye_x", o); snprintf(o, sizeof o, "%.9g", ey); write_kv(state_path, "cam_eye_y", o); snprintf(o, sizeof o, "%.9g", ez); write_kv(state_path, "cam_eye_z", o);
        bump_screen_changed(project_root);
        return 0;
    }

    if (key == key_picture_style) {
        int emo = read_kv_int(state_path, "view_emoji", 0);
        if (emo) { write_kv_int(state_path, "view_emoji", 0); bump_screen_changed(project_root); return 0; }
        int rm = read_kv_int(state_path, "render_mode", default_render_mode(focused_project_root));
        char sty[16] = "", was[16] = "";
        read_kv_str(state_path, "view_2d_style", sty, sizeof sty);
        read_kv_str(state_path, "alt_now_style", was, sizeof was);
        int alts = picture_alts(focused_project_root), stop = read_kv_int(state_path, "alt_stop", 0);
        if (stop > 0 && (rm != read_kv_int(state_path, "alt_now_mode", -1) || strcmp(sty, was))) stop = 0;   /* the view was changed by another key since: start the round from here */
        if (stop == 0) { write_kv_int(state_path, "alt_back_mode", rm); write_kv(state_path, "alt_back_style", sty); }
        if (stop < alts) {
            picture_other(state_path, focused_project_root);
            sty[0] = 0;
            read_kv_str(state_path, "view_2d_style", sty, sizeof sty);
            write_kv_int(state_path, "alt_now_mode", read_kv_int(state_path, "render_mode", rm)); write_kv(state_path, "alt_now_style", sty);
            write_kv_int(state_path, "alt_stop", stop + 1);
            return 0;
        }
        if (stop > 0) {   /* one more step of the other-picture key brings the book's own picture back, then the view from before */
            char back[16] = "";
            picture_other(state_path, focused_project_root);
            read_kv_str(state_path, "alt_back_style", back, sizeof back);
            write_kv_int(state_path, "render_mode", read_kv_int(state_path, "alt_back_mode", rm));
            write_kv(state_path, "view_2d_style", back);
            write_kv_int(state_path, "alt_stop", 0);
        }
        write_kv_int(state_path, "view_emoji", 1);
        bump_screen_changed(project_root);
        return 0;
    }


    /* ''' (39, apostrophe) - house PNG dump. 2026-12-01: moved off 'p', which is the 2D/3D toggle since D152 (both ran on one press).
     * Same path as khtpm dump_frame_png(): /tmp/entity-menu-frame.png. The board has no X window id of its
     * own, so the bytes are the 2D frame it just painted. */
    if ((key == 39 || key == 65477) && g_dump_sh[0]) {   /* F8 (X keysym 0xFFC5 = 65477, forwarded raw by the renderer) is the same dump as the apostrophe (owner 2026-12-28) */
        char cmd[PATH_BUF * 2];
        snprintf(cmd, sizeof(cmd), "sh '%s' '%s' >/tmp/entity-menu-frame.log 2>&1", g_dump_sh, project_root);
        if (system(cmd)) {}
        return 0;
    }

    /* F9 (65478) - start or stop a VIDEO recording of the editor window (board_rec_op, owner 2026-12-28: "if held can it dump mp4? ... F8? F9?"). A toggle, not a hold: the board only receives key PRESSES, a hold cannot be seen. Run in the background (&) so the key handler is not held for the stop's second; the 30 s cap is enforced by ffmpeg itself. */
    if (key == 65478 && g_rec_op[0]) {
        char cmd[PATH_BUF * 2];
        snprintf(cmd, sizeof(cmd), "'%s' toggle '%s' >/tmp/board-rec-op.log 2>&1 &", g_rec_op, project_root);
        if (system(cmd)) {}
        return 0;
    }

    /* '`' (backtick, 96) - the Chinese / ASCII view ON and OFF (owner 2026-12-30: it was a one-way jump). On: 2D, view_2d_style=ascii, from any mode. Off: exactly the view from before (mode, style, emoji). */
    if (key == key_cjk_view) {
        int rm = read_kv_int(state_path, "render_mode", default_render_mode(focused_project_root));
        char sty[16] = "";
        read_kv_str(state_path, "view_2d_style", sty, sizeof sty);
        if (rm == 0 && !strcmp(sty, "ascii") && !read_kv_int(state_path, "view_emoji", 0)) {
            int brm = read_kv_int(state_path, "cjk_back_mode", -1);
            char back[16] = "";
            read_kv_str(state_path, "cjk_back_style", back, sizeof back);
            write_kv_int(state_path, "render_mode", brm < 0 ? 0 : brm);
            write_kv(state_path, "view_2d_style", brm < 0 ? "tiles" : back);
            write_kv_int(state_path, "view_emoji", read_kv_int(state_path, "cjk_back_emoji", 0));
            write_kv_int(state_path, "cjk_back_mode", -1);
        } else {
            write_kv_int(state_path, "cjk_back_mode", rm);
            write_kv(state_path, "cjk_back_style", sty);
            write_kv_int(state_path, "cjk_back_emoji", read_kv_int(state_path, "view_emoji", 0));
            write_kv_int(state_path, "view_emoji", 0);
            write_kv_int(state_path, "render_mode", 0);
            write_kv(state_path, "view_2d_style", "ascii");
        }
        bump_screen_changed(project_root);
        return 0;
    }

    /* '9' - REAL POSSESSION TOGGLE, added 2026-08-03, real precedent
     * checked directly (mutaclysm's own dox/ctrl-legend.md: "9 |
     * choice.c | Release possession / reverse-jump"). Real precedent is
     * MORE specific than a plain toggle - mutaclysm enters possession
     * via "panel commit" (walk the xlector onto a possessable piece,
     * confirm), and 9 only ever RELEASES it. piececraft-xyz has exactly
     * ONE possessable target right now (hero_01, no scanning/panel
     * system built) - direct instruction confirmed a real, deliberate
     * simplification of that precedent is fine here: 9 toggles both
     * ways given there's no ambiguity about WHICH entity to possess.
     * Entering possession jumps the xelector to the hero's own real
     * current position (matching precedent's own "reverse-jump" naming
     * - the release direction jumps back; entering jumps TO the
     * target, the natural inverse). A host with no xelector_01/hero_01
     * pieces (civ-txt/tactics-txt) silently no-ops (fopen fails,
     * write_kv/read_kv_str return gracefully). */
    /* ── possession, full mutaclysm parity (ops/choice.c) ──────────────
     * - Enter (key_possess_commit): possess the entity the xlector is
     *   standing on, if that entity's piece.pdl `possessable` is set
     *   (default 1). v1: hero_01 is the one possessable target.
     * - '9' (key_possess): RELEASE only (never possess). Blocked if the
     *   possessed entity's piece.pdl `de_possessible` is "true". On
     *   release: record last_possessed_id, step the xlector out onto
     *   the entity's current cell, clear possessed_id.
     * - '9' while NOT possessing but last_possessed_id is set: reverse-
     *   jump - snap to that entity and re-possess it. */
    if (focused_project_root[0] && (key == key_possess_commit || key == key_possess) && !(key == key_possess_commit && key_is_game_verb_for_rig(focused_project_root, kb_pdl_path, key))) {
        char xs[PATH_BUF], hs[PATH_BUF];
        snprintf(xs, sizeof(xs), "%s/pieces/xelector_01/state.txt", focused_project_root);
        snprintf(hs, sizeof(hs), "%s/pieces/hero_01/state.txt", focused_project_root);
        char possessed_id[64] = "", last_possessed_id[64] = "";
        read_kv_str(xs, "possessed_id", possessed_id, sizeof(possessed_id));
        read_kv_str(xs, "last_possessed_id", last_possessed_id, sizeof(last_possessed_id));
        int possessing = (possessed_id[0] && strcmp(possessed_id, "none") != 0);

        int hx = read_kv_int(hs, "pos_x", 0);
        int hy = read_kv_int(hs, "pos_y", 0);
        int hz = read_kv_int(hs, "pos_z", 0);
        int xx = read_kv_int(xs, "pos_x", read_kv_int(state_path, "selector_x", 0));
        int xy = read_kv_int(xs, "pos_y", read_kv_int(state_path, "selector_y", 0));

        if (key == key_possess_commit) {
            /* Enter = possess entity under the xlector. */
            char tid[64] = "";
            if (!possessing && entity_at_cell(focused_project_root, xx, xy, tid, sizeof(tid)) &&
                piece_pdl_flag(focused_project_root, tid, "possessable", 1)) {
                char ts[PATH_BUF]; snprintf(ts, sizeof(ts), "%s/pieces/%s/state.txt", focused_project_root, tid);
                int tx = read_kv_int(ts, "pos_x", xx), ty = read_kv_int(ts, "pos_y", xy), tz = read_kv_int(ts, "pos_z", hz);
                write_kv(xs, "possessed_id", tid);
                write_kv(xs, "last_possessed_id", tid);
                write_kv_int(state_path, "selector_x", tx);
                write_kv_int(state_path, "selector_y", ty);
                write_kv_int(state_path, "current_z", tz);
                bump_screen_changed(project_root);
            } else if (!possessing && desk_token_at(focused_project_root, xx, xy, tid, sizeof(tid))) {
                /* a game-driven token (no engine piece): the cursor stays on its cell, possessed_id names it */
                write_kv(xs, "possessed_id", tid);
                write_kv(xs, "last_possessed_id", tid);
                bump_screen_changed(project_root);
            } else if (poss_enter_any && strncmp(possessed_id, "rig:", 4) != 0) {      /* nothing under the cursor and no game token held (nothing possessed, or only an engine piece): take the next token */
                possess_cycle(focused_project_root, xs, state_path, project_root, 1);      /* Enter with nothing under the cursor: the next token (KEY possess_enter_anywhere) */
            }
            return 0;
        }
        /* key_possess ('9') */
        if (possessing) {
            if (piece_pdl_flag(focused_project_root, possessed_id, "de_possessible", 0)) {
                /* locked in - no-op (muta: "You cannot release this entity.") */
                return 0;
            }
            write_kv(xs, "last_possessed_id", possessed_id);
            write_kv(xs, "possessed_id", "none");
            {   /* step out onto the POSSESSED entity's own cell (was the hero's cell: wrong once any entity can be possessed) */
                char ps[PATH_BUF]; snprintf(ps, sizeof(ps), "%s/pieces/%s/state.txt", focused_project_root, possessed_id);
                if (piece_exists(focused_project_root, possessed_id)) { hx = read_kv_int(ps, "pos_x", hx); hy = read_kv_int(ps, "pos_y", hy); hz = read_kv_int(ps, "pos_z", hz); }
                else { hx = xx; hy = xy; hz = read_kv_int(xs, "pos_z", hz); }      /* externally driven (a pet / Harold): the xelector stays where it is */
            }
            /* step the xlector out onto the entity's own current cell */
            write_kv_int(xs, "pos_x", hx);
            write_kv_int(xs, "pos_y", hy);
            write_kv_int(xs, "pos_z", hz);
            write_kv_int(state_path, "selector_x", hx);
            write_kv_int(state_path, "selector_y", hy);
            write_kv_int(state_path, "current_z", hz);
            bump_screen_changed(project_root);
        } else if (last_possessed_id[0] && strcmp(last_possessed_id, "none") != 0 &&
                   piece_exists(focused_project_root, last_possessed_id) && piece_pdl_flag(focused_project_root, last_possessed_id, "possessable", 1)) {
            /* reverse-jump: snap to last entity and re-possess */
            char le[PATH_BUF];
            snprintf(le, sizeof(le), "%s/pieces/%s/state.txt", focused_project_root, last_possessed_id);
            int lx = read_kv_int(le, "pos_x", hx);
            int ly = read_kv_int(le, "pos_y", hy);
            int lz = read_kv_int(le, "pos_z", hz);
            write_kv(xs, "possessed_id", last_possessed_id);
            write_kv_int(xs, "pos_x", lx);
            write_kv_int(xs, "pos_y", ly);
            write_kv_int(xs, "pos_z", lz);
            write_kv_int(state_path, "selector_x", lx);
            write_kv_int(state_path, "selector_y", ly);
            write_kv_int(state_path, "current_z", lz);
            bump_screen_changed(project_root);
        } else if (!strncmp(last_possessed_id, "rig:", 4)) {
            /* reverse-jump to the last GAME TOKEN (owner 2026-11-26: the hero placeholder is gone, the job it did stays): snap back to the character controlled last and take it again */
            char tn[16][48]; int tx[16], ty[16]; int nt = desk_tokens(focused_project_root, tn, tx, ty, 16);
            for (int i = 0; i < nt; i++) if (!strcmp(last_possessed_id, tn[i])) {
                write_kv(xs, "possessed_id", tn[i]); write_kv_int(xs, "pos_x", tx[i]); write_kv_int(xs, "pos_y", ty[i]);
                write_kv_int(state_path, "selector_x", tx[i]); write_kv_int(state_path, "selector_y", ty[i]); bump_screen_changed(project_root); break; }
        }
        return 0;
    }

    /* '8' - REAL "reset xelector to a viewable position" key, direct
     * instruction 2026-08-04 ("use '8' key to reset xelector to the
     * 'viewable' position" - same session as the "cam always reset
     * showing underground" report). Real, simple definition of
     * "viewable": wherever the hero actually is right now (the same
     * real position '9's own possess-jump already uses above) - jumps
     * the xelector there UNCONDITIONALLY, regardless of current
     * possession state (unlike '9', which only jumps as a side effect
     * of possessing), and syncs board-viewer's own local mirror +
     * camera height the same real way '9's possess branch does, so a
     * lost/stray xelector (or a camera stuck looking at empty sky/
     * underground) always has one guaranteed way back to something
     * real on screen. */
    if (key == key_reset_xelector && focused_project_root[0]) {
        char xelector_state_path[PATH_BUF];
        snprintf(xelector_state_path, sizeof(xelector_state_path), "%s/pieces/xelector_01/state.txt", focused_project_root);
        char hero_state_path[PATH_BUF];
        snprintf(hero_state_path, sizeof(hero_state_path), "%s/pieces/hero_01/state.txt", focused_project_root);
        int hx = read_kv_int(hero_state_path, "pos_x", 0);
        int hy = read_kv_int(hero_state_path, "pos_y", 0);
        int hz = read_kv_int(hero_state_path, "pos_z", 0);
        if (!piece_exists(focused_project_root, "hero_01")) {
            /* A board WITHOUT the hero placeholder (owner 2026-11-26: the hero was a vestige; what it solved is kept): "viewable" is the page's own character. The one possessed now, else the first rig: row of the page.
             * No token either: the xelector stays where it is (never the height 0 a missing hero file would read as). */
            char tn[16][48]; int tx[16], ty[16]; int nt = desk_tokens(focused_project_root, tn, tx, ty, 16); char cur_[64] = ""; read_kv_str(xelector_state_path, "possessed_id", cur_, sizeof(cur_));
            int pick = -1; for (int i = 0; i < nt; i++) if (!strcmp(cur_, tn[i])) pick = i; if (pick < 0 && nt > 0) pick = 0;
            hz = read_kv_int(xelector_state_path, "pos_z", 0); hx = read_kv_int(xelector_state_path, "pos_x", 0); hy = read_kv_int(xelector_state_path, "pos_y", 0);
            if (pick >= 0) { hx = tx[pick]; hy = ty[pick]; }
        }
        write_kv_int(xelector_state_path, "pos_x", hx);
        write_kv_int(xelector_state_path, "pos_y", hy);
        write_kv_int(xelector_state_path, "pos_z", hz);
        write_kv_int(state_path, "selector_x", hx);
        write_kv_int(state_path, "selector_y", hy);
        write_kv_int(state_path, "current_z", hz);
        int camera_mode = read_kv_int(state_path, "camera_mode", default_camera_mode(focused_project_root));
        if (camera_mode == 3) write_kv_int(state_path, "cam_pan_y", hz);
        if (camera_mode == 1 || camera_mode == 2) { write_kv_int(state_path, "cam_pan_x", 0); write_kv_int(state_path, "cam_pan_z", 0); }   /* the follow camera = cursor + pan offset: "viewable" means no leftover offset (owner 2026-11-26: 8 did nothing with cam_pan_x=107) */
        bump_screen_changed(project_root);
        return 0;
    }

    /* z/x - REAL XELECTOR Z MOVEMENT, corrected 2026-08-03 (civ-vs-
     * piece.md §6a/§6b - direct user correction: the first pass here
     * only ever changed board-viewer's own LOCAL display toggle
     * (bv_state.txt's own current_z), never any real entity position -
     * "why doesn't the xelector move" was the right question, the
     * xelector didn't exist as its own real piece yet). Real precedent:
     * mutaclysm's own dox/ctrl-legend.md ("z = Hero Z level -1", "x =
     * Hero Z level +1") and fuzz-op's own real pieces/xlector/state.txt
     * fixture (a genuinely SEPARATE piece with its own real pos_x/y/z,
     * not fields on the possessed entity's own state). This handler now
     * writes the FOCUSED host's own real pieces/xelector_01/state.txt
     * pos_z directly - free movement, "even into the sky or
     * underground" per direct instruction, unconstrained by any entity
     * rule (gravity/collision only ever apply to whatever the xelector
     * currently POSSESSES, a later Phase 2+ mechanic - possessed_id
     * exists as a real field now, nothing enforces it yet) - clamped
     * only to the manifest's own real z_count range (the build-height
     * limit, not a gameplay constraint). board-viewer's own current_z
     * is then set to MIRROR that same value, so the displayed slice
     * always follows the xelector's own real position, never drifts
     * from it. ONE DELIBERATE DIVERGENCE from mutaclysm's own
     * precedent, flagged directly: mutaclysm gates z/x to "3D only
     * (render_mode=1)" - this project's own 3D per-Z voxel rendering
     * doesn't exist yet, so gating identically would make this whole
     * feature untestable today - kept working in 2D for now, a real,
     * testable, documented divergence. A host with no xelector_01 piece
     * (civ-txt/tactics-txt) silently no-ops the position write (fopen
     * fails, write_kv returns) but still updates board-viewer's own
     * local current_z, so this is harmless there too. */
    /* Mode 0 has no separate camera height: c/v move the same z as z/x.
     * In 3D, c/v stay the camera-height keys further down. */
    if (focused_project_root[0] && (key == key_z_down || key == key_z_up ||
        (read_kv_int(state_path, "render_mode", default_render_mode(focused_project_root)) == 0 && (key == key_cam_down || key == key_cam_up)))) {
        char xelector_state_path[PATH_BUF];
        snprintf(xelector_state_path, sizeof(xelector_state_path), "%s/pieces/xelector_01/state.txt", focused_project_root);
        int xz = read_kv_int(xelector_state_path, "pos_z", 0);
        xz += (key == key_z_up || key == key_cam_up) ? 1 : -1;
        char view_pdl_z[PATH_BUF], mani_z[PATH_BUF];      /* a map with hung (negative z) levels lets the xelector go down into them: its view.pdl sets xelector_z_min, in levels relative to the floor (board_manifest floor_z) */
        snprintf(view_pdl_z, sizeof(view_pdl_z), "%s/pieces/system/view.pdl", focused_project_root);
        snprintf(mani_z, sizeof(mani_z), "%s/pieces/system/board_manifest.txt", focused_project_root);
        int z_min = 0, fz_min = read_kv_int(mani_z, "floor_z", -1), rel_min = read_kv_int(view_pdl_z, "xelector_z_min", 99);      /* 99 = the map does not say (pc-hq stacks: down to level 0); 1 = no lower than standing on the floor (a painted map with no hung rock), 0 / negative = into the hung levels */
        if (fz_min >= 0 && rel_min <= 1 && fz_min + rel_min >= 0) z_min = fz_min + rel_min;
        if (xz < z_min) xz = z_min;

        /* UNLIMITED UP (2026-12-21, owner: "my zoom x key is limited ... unlimit it on any board"): the xelector level has no upper cap any more; only the lower bound above stays. The 2D slice (current_z) still has to name a real layer, so it alone is kept inside the manifest z range. */
        char z_base[PATH_BUF];
        int z_count = 0, slice_z = xz;
        if (has_z_manifest(focused_project_root, z_base, sizeof(z_base), &z_count) && z_count > 0) {
            slice_z = clamp_int(xz, z_min, z_count - 1);
        }

        write_kv_int(xelector_state_path, "pos_z", xz);
        write_kv_int(state_path, "current_z", slice_z);

        /* REAL FIX 2026-08-03 - same real possession gating as arrow-
         * key movement above (civ-vs-piece.md §6a/§6b, direct
         * instruction "the tick should only happen when xelector moves
         * hero-avatar"): vertical xelector movement is free/no-cost
         * while NOT possessing hero_01 - only drags the hero along and
         * spends a real tick while actively possessing. */
        char possessed_id_z[64] = "";
        read_kv_str(xelector_state_path, "possessed_id", possessed_id_z, sizeof(possessed_id_z));
        if (strcmp(possessed_id_z, "hero_01") == 0) {
            char hero_state_path_z[PATH_BUF];
            snprintf(hero_state_path_z, sizeof(hero_state_path_z), "%s/pieces/hero_01/state.txt", focused_project_root);
            write_kv_int(hero_state_path_z, "pos_z", xz);
            send_action_to_host(focused_project_root, "MOVE");
        }

        bump_screen_changed(project_root);
        return 0;
    }

    int render_mode = read_kv_int(state_path, "render_mode", default_render_mode(focused_project_root));
    /* (2D camera keys: handled above, they move the 2D camera, never the xelector - owner 2026-10-27) */
    if (!render_mode && focused_project_root[0] &&
        (key == key_pan_forward || key == key_pan_left || key == key_pan_back || key == key_pan_right)) {
        int dx = 0, dy = 0;
        if (key == key_pan_forward) dy = -1;
        else if (key == key_pan_back) dy = 1;
        else if (key == key_pan_left) dx = -1;
        else dx = 1;
        char xelector_state_path[PATH_BUF];
        snprintf(xelector_state_path, sizeof(xelector_state_path), "%s/pieces/xelector_01/state.txt", focused_project_root);
        int selector_x = read_kv_int(xelector_state_path, "pos_x", read_kv_int(state_path, "selector_x", 0));
        int selector_y = read_kv_int(xelector_state_path, "pos_y", read_kv_int(state_path, "selector_y", 0));
        /* The letter grid stops at MAX_BOARD_DIM. A cells.txt page can be wider (centroid live is 504). Stopping at 255 parks the 2D cursor in the middle of that minimap. */
        int lim_x, lim_y; bv_page_lims(focused_project_root, &lim_x, &lim_y);      /* the page, not 256 (helper above) */
        selector_x = clamp_int(selector_x + dx, 0, lim_x);
        selector_y = clamp_int(selector_y + dy, 0, lim_y);
        write_kv_int(state_path, "selector_x", selector_x);
        write_kv_int(state_path, "selector_y", selector_y);
        write_kv_int(xelector_state_path, "pos_x", selector_x);
        write_kv_int(xelector_state_path, "pos_y", selector_y);
        touch_event_at(focused_project_root, selector_x, selector_y);
        char possessed_id[64] = "";
        read_kv_str(xelector_state_path, "possessed_id", possessed_id, sizeof(possessed_id));
        if (strcmp(possessed_id, "hero_01") == 0) {
            char hero_state_path[PATH_BUF];
            snprintf(hero_state_path, sizeof(hero_state_path), "%s/pieces/hero_01/state.txt", focused_project_root);
            write_kv_int(hero_state_path, "pos_x", selector_x);
            write_kv_int(hero_state_path, "pos_y", selector_y);
        }
        bump_screen_changed(project_root);
        return 0;
    }
    if (!render_mode &&
        key != key_pov_1 && key != key_pov_2 && key != key_pov_3 && key != key_pov_4 && key != key_pov_5 && key != key_pov_6) {
        /* Most camera controls are a no-op unless render_mode==1 -
         * matches mutaclysm's own ops/camera_control.c. EXCEPTION
         * (direct instruction 2026-09-09, "1234 should always change
         * ... currently they are blocking"): the '1'-'4' POV keys fall
         * through even in 2D - the handler below switches to 3D and
         * applies the POV, so they always do something. Selector
         * movement above already ran unconditionally. */
        bump_screen_changed(project_root);
        return 0;
    }

    /* is_pov_key: '1'-'4' switch camera_mode while render_mode==1,
     * matching mutaclysm's ops/choice.c exactly.
     * REVERTED 2026-09-09, direct instruction ("we decided to use 1234,
     * and got rid of that cursword thing cuz we aren't doing real 3d on
     * desk"): the 2026-08-31 remap to '5'-'8' (to reserve '1'-'4' for a
     * future "one map" desktop-3D mode shared with cursword) is undone -
     * pc-hq/board-viewer uses '1'-'4' for POV, same as muta. cursword's
     * own desktop camera (khtpm_core_render.c cursword_handle_camera_key)
     * never had numeric mode keys - only the abandoned "one map"
     * reservation, now cleared. This also un-shadows the
     * '5'/'6' FILE_MENU/DESK_MENU dispatch further down (it was dead
     * code while '5'-'8' returned first). */
    if (key == key_pov_1 || key == key_pov_2 || key == key_pov_3 || key == key_pov_4) {
        int camera_mode = (key == key_pov_1) ? 1 : (key == key_pov_2) ? 2
                        : (key == key_pov_3) ? 3 : 4;
        write_kv_int(state_path, "render_mode", 1);   /* POV keys always land you in 3D */
        write_kv_int(state_path, "maker_view", 0);    /* POV 1-4 are the glyph world (rollback from key 7) */
        write_kv_int(state_path, "camera_mode", camera_mode);
        if (camera_mode == 1 || camera_mode == 2) {
            write_kv_int(state_path, "cam_yaw", default_yaw(focused_project_root));
            write_kv_int(state_path, "cam_pitch", camera_mode == 2 ? -4 : 6);
            /* drop any leftover free-roam pan so switching from mode 3/4
             * doesn't fling the follow-camera off with a huge offset */
            write_kv_int(state_path, "cam_pan_x", 0);
            write_kv_int(state_path, "cam_pan_z", 0);
            write_kv_int(state_path, "cam_z_level", camera_mode == 2 ? 0 : default_eye_level(focused_project_root));   /* 2026-12-23: third person must show the WHOLE body: the page eye level (first person, Doom 3) raised the third-person eye to 10 cells and the marine fell out of the frame (owner photo); mode 2 starts at level 0 and a slight look-down */
        } else if (camera_mode == 4) {
            /* Center pan on the selector (same as 'f' reset below, and
             * for the same reason: mode 4's pan is ABSOLUTE map coords,
             * per mutaclysm's own real convention - defaulting to (0,0)
             * centers the view on the board's own CORNER instead of
             * wherever the 2D view was actually looking, a real,
             * user-caught bug - "the location of map should start the
             * same place that 2D emoji does". */
            int sel_x = read_kv_int(state_path, "selector_x", 0);
            int sel_y = read_kv_int(state_path, "selector_y", 0);
            write_kv_int(state_path, "cam_pan_x", sel_x);
            write_kv_int(state_path, "cam_pan_y", sel_y);
            write_kv_int(state_path, "cam_pan_z", 0);
            write_kv_int(state_path, "cam_yaw", 180);
            write_kv_int(state_path, "cam_pitch", -90);
        } else {
            /* REAL FIX 2026-08-04 (direct user report: "2d emoji mode
             * starts in underground, should be above ground" - same
             * real root cause hits mode 3 free-roam too): cam_pan_y IS
             * the real world HEIGHT in mode 3 (unlike mode 4's own
             * cam_pan_y, which is a board ROW, not a height - two
             * genuinely different meanings sharing one field name, see
             * the mode-4 branch just above) - hardcoding 0 puts the
             * free-roam camera at world height 0, which is real
             * underground for any project whose ground surface sits
             * higher than that (piececraft-xyz's own debug map: ~16).
             * Real fix: reuse current_z (already tracked per-project,
             * already the "which Z-layer am I viewing" value every
             * other real reset in this file uses) as the height
             * instead - a real, already-meaningful default, not a
             * magic constant. */
            int cz = read_kv_int(state_path, "current_z", default_current_z(focused_project_root));
            write_kv_int(state_path, "cam_pan_x", 0);
            write_kv_int(state_path, "cam_pan_y", cz);
            write_kv_int(state_path, "cam_pan_z", 0);
            write_kv_int(state_path, "cam_yaw", 180);
            write_kv_int(state_path, "cam_pitch", -90);
        }
        bump_screen_changed(project_root);
        return 0;
    }

    /* REAL, NEW 2026-09-15, direct live request ("we wanted to add a
     * 5th [camera mode] for 'side scroll' (mario) type mode... its
     * supposed to use 'emoji mode' like camera option 0") - Tab
     * toggles render_mode 0 <-> 2 directly (a real render_mode value,
     * not a camera_mode - see bv_render_2d.c's load_side_board() for
     * the real reasoning: this is the SAME flat-render family as mode
     * 0, sliced from the side instead of top-down). Toggling OUT of
     * mode 1 (3D) via Tab also lands on 2 (matches '0''s own "always
     * land somewhere sane" behavior), not a bare flip. */
    if (key == key_pov_6) {   /* key 7: RPG Maker tile terrain in 3D; camera mode / yaw / pitch / pan are NOT touched */
        write_kv_int(state_path, "render_mode", 1);
        write_kv_int(state_path, "maker_view", 1);
        bump_screen_changed(project_root);
        return 0;
    }
    if (key == key_pov_5) {
        write_kv_int(state_path, "render_mode", render_mode == 2 ? 0 : 2);
        bump_screen_changed(project_root);
        return 0;
    }

    int camera_mode = read_kv_int(state_path, "camera_mode", default_camera_mode(focused_project_root));

    if (key == key_cam_snap && camera_mode == 3) {
        /* Player view: yaw north, pitch cam_snap_pitch (default -49, view.pdl-free: state key), pan back onto the anchor, level reset.
         * The pitch keys below clamp to PITCH_MIN..PITCH_MAX so the view can never go under the floor or flip over. */
        int hx = 0, hy = read_kv_int(state_path, "current_z", default_current_z(focused_project_root)), hz = 0, hl = 0;
        {   /* the engine publishes the desk's home framing (the ship in frame) next to the state file */
            char hp[MAX_PATH]; snprintf(hp, sizeof hp, "%s", state_path); char *sl = strrchr(hp, '/');
            if (sl) { snprintf(sl + 1, 24, "cam_home.txt"); FILE *hf = fopen(hp, "r"); if (hf) { if (fscanf(hf, "%d %d %d %d", &hx, &hy, &hz, &hl) != 4) { hx = 0; hz = 0; hl = 0; } fclose(hf); } }
        }
        write_kv_int(state_path, "cam_pan_x", hx);
        write_kv_int(state_path, "cam_pan_y", hy);
        write_kv_int(state_path, "cam_pan_z", hz + read_kv_int(state_path, "cam_snap_back", 12));      /* pulled back so the whole ship is in frame (owner 2026-10-25) */
        write_kv_int(state_path, "cam_yaw", 180);
        write_kv_int(state_path, "cam_pitch", clamp_int(read_kv_int(state_path, "cam_snap_pitch", -49), PITCH_MIN, PITCH_MAX));
        write_kv_int(state_path, "cam_z_level", hl);
        if (read_kv_int(state_path, "cam_base_x", -99999) != -99999) { write_kv_int(state_path, "cam_base_x", read_kv_int(state_path, "selector_x", 0)); write_kv_int(state_path, "cam_base_z", read_kv_int(state_path, "selector_y", 0)); }      /* the free camera base goes back onto the xelector too */
        bump_screen_changed(project_root);
        return 0;
    }
    if (key == key_reset_view || key == key_reset_view_alt) {
        /* Reset, mode-dependent default (camera_control.c's own 'f'
         * handling per mode - see 5-pov-widgit.md §2e table). */
        if (camera_mode == 1 || camera_mode == 2) {
            write_kv_int(state_path, "cam_yaw", default_yaw(focused_project_root));
            write_kv_int(state_path, "cam_pitch", camera_mode == 2 ? -4 : 6);
            /* also clear any w/a/s/d + c/v offset so 'f' fully re-centres */
            write_kv_int(state_path, "cam_pan_x", 0);
            write_kv_int(state_path, "cam_pan_z", 0);
            write_kv_int(state_path, "cam_z_level", camera_mode == 2 ? 0 : default_eye_level(focused_project_root));   /* 2026-12-23: third person must show the WHOLE body: the page eye level (first person, Doom 3) raised the third-person eye to 10 cells and the marine fell out of the frame (owner photo); mode 2 starts at level 0 and a slight look-down */
        } else if (camera_mode == 3) {
            /* Same real "cam_pan_y is a height, not a row" fix as the
             * '1'-'4' switch block above. */
            int cz = read_kv_int(state_path, "current_z", default_current_z(focused_project_root));
            write_kv_int(state_path, "cam_pan_x", 0);
            write_kv_int(state_path, "cam_pan_y", cz);
            write_kv_int(state_path, "cam_pan_z", 0);
            write_kv_int(state_path, "cam_yaw", 180);
            write_kv_int(state_path, "cam_pitch", -90);
        } else if (camera_mode == 4 && focused_project_root[0]) {
            /* Center pan on the selector (this widget's own hero-
             * equivalent anchor - no separate hero to center on). */
            int sel_x = read_kv_int(state_path, "selector_x", 0);
            int sel_y = read_kv_int(state_path, "selector_y", 0);
            write_kv_int(state_path, "cam_pan_x", sel_x);
            write_kv_int(state_path, "cam_pan_y", sel_y);
        }
        bump_screen_changed(project_root);
        return 0;
    }

    /* LOOK AROUND, not slide (owner 2026-12-23: "the camera moved independent of the player in 3rd person, instead of moving head around to see like MGSV"). With arrow_config look_orbit=1 (a page opts in by a camera.pdl TP row; default 0 = every other board keeps the pan), in the first and third person views while a piece is possessed, w a s d are the look stick: a d turn the view left and right around the character, w s tilt it up and down (the same effect as q e and t r), and the camera stays on the character instead of sliding off it. */
    if ((camera_mode == 1 || camera_mode == 2) && focused_project_root[0] && (key == key_pan_forward || key == key_pan_left || key == key_pan_back || key == key_pan_right) && (read_kv_int(arrow_cfg_path, "look_orbit", 0) == 1 || page_look_orbit(focused_project_root))) {
        char lxs[PATH_BUF], lpo[64] = ""; snprintf(lxs, sizeof lxs, "%s/pieces/xelector_01/state.txt", focused_project_root); read_kv_str(lxs, "possessed_id", lpo, sizeof lpo);
        /* 2026-12-23 (owner: "a and d are swapped, like left and right"): the engine yaw grows from north toward WEST, so a turns the view left with yaw_RIGHT (+yaw) and d turns it right with yaw_LEFT (-yaw). q and e keep their own meaning. */
        if (lpo[0] && strcmp(lpo, "none") != 0) key = (key == key_pan_left) ? key_yaw_right : (key == key_pan_right) ? key_yaw_left : (key == key_pan_forward) ? key_pitch_up : key_pitch_down;
    }
    /* q/e yaw, r/t pitch - all camera modes now (direct instruction
     * 2026-09-09 "all the camera modes should have wasd etc ... put
     * them back on"). Mode 4's build_camera already consumes yaw/pitch
     * for its look direction. */
    if (key == key_yaw_left || key == key_yaw_right) {
        int yaw = read_kv_int(state_path, "cam_yaw", 180);
        yaw += (key == key_yaw_right) ? YAW_STEP : -YAW_STEP;
        write_kv_int(state_path, "cam_yaw", yaw);
        bump_screen_changed(project_root);
        return 0;
    }
    if (key == key_pitch_down || key == key_pitch_up) {
        int pitch = read_kv_int(state_path, "cam_pitch", 6);
        pitch += (key == key_pitch_up) ? PITCH_STEP : -PITCH_STEP;
        if ((read_kv_int(arrow_cfg_path, "look_orbit", 0) == 1 || page_look_orbit(focused_project_root)) && (camera_mode == 1 || camera_mode == 2)) pitch = clamp_int(pitch, -45, 35);   /* 2026-12-23: the look stick (look_orbit) tilts through a usable band; the old -80..-25 band threw a first tilt from +6 to -25, a steep look-down at the wall with the character hidden */
        else pitch = clamp_int(pitch, PITCH_MIN, PITCH_MAX);
        write_kv_int(state_path, "cam_pitch", pitch);
        bump_screen_changed(project_root);
        return 0;
    }

    /* w/a/s/d pan - all modes. Modes 3/4 keep their distinct axis
     * mapping (free-roam z/x, bird's-eye y/x); modes 1/2 (first/third
     * person) pan cam_pan_x/z as an offset from the followed anchor -
     * build_camera() adds those in modes 1/2 too now.
     * 2D (render_mode 0) has no detached pan. The same keys step the
     * xelector, and the 2D picture is centred on that cell. */
    if (key == key_pan_forward || key == key_pan_left || key == key_pan_back || key == key_pan_right) {
        if (camera_mode == 4) {
            int pan_y = read_kv_int(state_path, "cam_pan_y", 0);
            int pan_x = read_kv_int(state_path, "cam_pan_x", 0);
            if (key == key_pan_forward) pan_y -= PAN_STEP;
            else if (key == key_pan_back) pan_y += PAN_STEP;
            else if (key == key_pan_left) pan_x -= PAN_STEP;
            else if (key == key_pan_right) pan_x += PAN_STEP;
            write_kv_int(state_path, "cam_pan_y", pan_y);
            write_kv_int(state_path, "cam_pan_x", pan_x);
        } else {
            /* modes 1/2/3: pan on cam_pan_x / cam_pan_z */
            int pan_z = read_kv_int(state_path, "cam_pan_z", 0);
            int pan_x = read_kv_int(state_path, "cam_pan_x", 0);
            /* w<->s and a<->d flipped 2026-09-09 (direct instruction:
             * "close but reverse w with s, and a with d") - modes 1/2/3
             * now pan so the world moves the intuitive way.
             * REVERTED 2026-10-04: controls were counterintuitive for human
             * perspective - human intuition: press left key, camera/view moves
             * left on screen. The flip broke this. */
            if (key == key_pan_forward) pan_z -= PAN_STEP;
            else if (key == key_pan_back) pan_z += PAN_STEP;
            else if (key == key_pan_left) pan_x -= PAN_STEP;
            else if (key == key_pan_right) pan_x += PAN_STEP;
            write_kv_int(state_path, "cam_pan_z", pan_z);
            write_kv_int(state_path, "cam_pan_x", pan_x);
        }
        bump_screen_changed(project_root);
        return 0;
    }

    /* c/v camera z-level - all modes now. */
    if (key == key_cam_down || key == key_cam_up) {
        int z_level = read_kv_int(state_path, "cam_z_level", 0);
        z_level += (key == key_cam_down) ? 1 : -1;
        write_kv_int(state_path, "cam_z_level", z_level);
        bump_screen_changed(project_root);
        return 0;
    }

    /* REAL, NEW 2026-08-30 (CURSWORD-DESKTOP-3D-AND-PIECECRAFT-INSCENE-
     * DESKS-DESIGN.md §8 step 2) - File/Desk/Close are real UI/menu
     * actions (which level/map is loaded, closing the khtpm chrome
     * window), NOT hero abilities - the possession gate below
     * ("user receives hero's move methods") is specifically scoped to
     * things like JUMP/MINE/BUILD that only make sense while
     * controlling the hero. These must work regardless of possession
     * state, so they're dispatched here, BEFORE that gate.
     *
     * REAL BUG FOUND LIVE (2026-08-30, direct report "close button
     * isnt' yet navable... why cant u fix that"): '2'/'3'/'4' looked
     * free from a plain grep of single-char key literals, but this
     * file ALSO has a real, pre-existing `if (key >= '1' && key <=
     * '4')` camera-mode-switch range check (further down, matching the
     * design doc's own real precedent: "1-4 = camera_mode") that
     * returns BEFORE reaching this point - File/Desk/Close would have
     * silently changed the camera mode instead of ever running this
     * code, confirmed via direct instrumented testing (strace + inline
     * debug prints), not guessed. Real, confirmed-free codes instead:
     * '5'/'6'/'7' - checked the FULL real key list this file uses
     * (0,1-4,8,9,z,x,f,q,e,r,t,w,s,a,d,c,v), genuinely nothing else
     * claims 5/6. board_viewer.chtpm's own onClick values must match
     * (KEY:5/KEY:6).
     *
     * REAL ARCHITECTURE CORRECTION (2026-08-30, direct instruction:
     * "isn't it only that actual 2d/3d screen needs to be blitted?
     * everything else can be just a typical hq window") - File/Desk
     * still dispatch through this same real relay (khtpm's own File/
     * Desk Elems call pchq_append_key() directly on click/Enter now,
     * instead of a board_viewer.chtpm button existing for the legacy
     * engine's own click-hit-testing to find - same end result here,
     * unchanged). Close moved OUT of this file entirely - it's now a
     * pure local khtpm action (no cross-process relay needed at all,
     * since closing the khtpm chrome window is 100% local to that
     * process) - the real flag-file mechanism this used is gone. */
    if (focused_project_root[0] && key == key_file_menu) {
        send_action_to_host(focused_project_root, "FILE_MENU");
        bump_screen_changed(project_root);
        return 0;
    }
    if (focused_project_root[0] && key == key_desk_menu) {
        send_action_to_host(focused_project_root, "DESK_MENU");
        bump_screen_changed(project_root);
        return 0;
    }

    /* Real widget->host verb send - see this file's own header comment
     * (2026-08-03 addition). Every key reaching this point is already
     * confirmed inside real INTERACT/nav mode (render_mode==1, checked
     * above) and didn't match any built-in camera control.
     *
     * REAL POSSESSION GATE, added 2026-08-03, direct instruction:
     * "when possessed also, user receives heros move methods, which
     * will include jump/mine etc" - keybinds.txt today only ever
     * declares real hero abilities (JUMP/MINE/BUILD, civ-vs-piece.md
     * §2/§6a), so the whole dispatch below is gated on actively
     * possessing hero_01 - an unpossessed free-roaming xelector has no
     * business jumping/mining, it's just a camera cursor.
     *
     * FINER-GRAINED GATE, 2026-09-10 (PCHQ-ENTITY-MENU-AND-TASKBAR-
     * DESIGN.md milestone E slice 2): a small allow-list of verbs fires
     * regardless of possession - CTX_MENU opens the entity context menu
     * on whatever the free-roaming xelector points at, which by
     * definition is an unpossessed action. Everything else stays
     * hero-only. */
    char possessed_id_verb[64] = "";
    if (focused_project_root[0]) {
        char xelector_state_path_verb[PATH_BUF];
        snprintf(xelector_state_path_verb, sizeof(xelector_state_path_verb), "%s/pieces/xelector_01/state.txt", focused_project_root);
        read_kv_str(xelector_state_path_verb, "possessed_id", possessed_id_verb, sizeof(possessed_id_verb));
    }
    if (focused_project_root[0]) {
        char action[64] = "";
        /* unified keybinds.pdl VERB lines first, then legacy keybinds.txt */
        pdl_verb_lookup(kb_pdl_path, key, action, sizeof(action));
        int verb_always_allowed = (action[0] && strcmp(action, "CTX_MENU") == 0);
        int possessing_hero = (strcmp(possessed_id_verb, "hero_01") == 0);
        if (!action[0] && possessing_hero) {
            char keybinds_path[PATH_BUF];
            snprintf(keybinds_path, sizeof(keybinds_path), "%s/pieces/system/keybinds.txt", focused_project_root);
            FILE *kf = fopen(keybinds_path, "r");
            if (kf) {
                char kline[MAX_LINE];
                while (fgets(kline, sizeof(kline), kf)) {
                    kline[strcspn(kline, "\r\n")] = '\0';
                    if (!kline[0] || kline[0] == '#') continue;
                    char *eq = strchr(kline, '=');
                    if (!eq) continue;
                    *eq = '\0';
                    if (atoi(kline) == key) {
                        snprintf(action, sizeof(action), "%s", eq + 1);
                        break;
                    }
                }
                fclose(kf);
            }
        }
        int possessing_rig = (!strncmp(possessed_id_verb, "rig:", 4));   /* 2026-12-01 (owner: Asa plays the Doom hangar): a rig: token takes the DOOM_HANGAR verbs and nothing else */
        if (action[0] && (possessing_hero || verb_always_allowed || (possessing_rig && !strncmp(action, "DOOM_HANGAR:", 12)))) {
            send_action_to_host(focused_project_root, action);
        }
    }

    bump_screen_changed(project_root);
    return 0;
}

/* 3D free camera follow (owner 2026-10-27: "arrows move the xelector, not the camera; it should pan"). In camera mode 3 the camera has its own base cell (cam_base_x/z, read by bv_render_3d.c); the arrows move only the xelector.
 * The first arrow press writes the base (and the pan the engine would have defaulted to) so nothing jumps; after each move the base follows the xelector only when it would leave the view: the view centre on the ground is
 * the eye plus the forward ray down to the floor, the half-width of the view is about 0.45 * height * tan(fov/2); the base moves by the excess. State used: cam_pan_x/z, cam_z_level, cam_yaw, cam_pitch, cam_home.txt (the desk's opening pan,
 * which the engine subtracts). An approximation by design: a conventional edge-pan, not a projection. */
static void cam3_follow(const char *state_path, int old_sx, int old_sy, int sx, int sy) {
    int bx = read_kv_int(state_path, "cam_base_x", -99999), bz = read_kv_int(state_path, "cam_base_z", -99999);
    int px = read_kv_int(state_path, "cam_pan_x", old_sx), py = read_kv_int(state_path, "cam_pan_y", old_sy), pz = read_kv_int(state_path, "cam_pan_z", 0);
    if (bx == -99999 || bz == -99999) { bx = old_sx; bz = old_sy; write_kv_int(state_path, "cam_pan_x", px); write_kv_int(state_path, "cam_pan_y", py); write_kv_int(state_path, "cam_pan_z", pz); }
    int hx = 0, hy = 0, hz = 0, hl = 0; { char hp[MAX_PATH]; snprintf(hp, sizeof hp, "%s", state_path); char *sl = strrchr(hp, '/'); if (sl) { snprintf(sl + 1, 24, "cam_home.txt"); FILE *hf = fopen(hp, "r"); if (hf) { if (fscanf(hf, "%d %d %d %d", &hx, &hy, &hz, &hl) != 4) hx = hy = hz = hl = 0; fclose(hf); } } }
    double yaw = read_kv_int(state_path, "cam_yaw", 180) * M_PI / 180.0, pitch_d = read_kv_int(state_path, "cam_pitch", -90), pitch = pitch_d * M_PI / 180.0;
    double eyeh = 12.0 + (read_kv_int(state_path, "cam_z_level", hl) - hl) * 2.0, ex = bx + 0.5 + (px - hx), ez = bz + 0.5 + (pz - hz);
    double t = (sin(pitch) < -0.1) ? (eyeh - 1.0) / -sin(pitch) : 0.0, gx = ex + t * cos(pitch) * sin(yaw), gz = ez + t * cos(pitch) * cos(yaw);
    double r = 0.45 * (eyeh - 1.0) * 0.869; if (r < 3.0) r = 3.0;
    double dx = sx + 0.5 - gx, dz = sy + 0.5 - gz;
    if (fabs(dx) > r) bx += (int)lround(dx - (dx > 0 ? r : -r));
    if (fabs(dz) > r) bz += (int)lround(dz - (dz > 0 ? r : -r));
    write_kv_int(state_path, "cam_base_x", bx); write_kv_int(state_path, "cam_base_z", bz);
}
int main(int argc, char **argv) {
    if (argc < 2) return 1;
    resolve_root();
    { char exe[PATH_BUF]; if (realpath(argv[0], exe)) {
        char *s = strrchr(exe, '/'); if (s) *s = 0;          /* .../ops/+x */
        s = strrchr(exe, '/'); if (s) *s = 0;                /* .../ops */
        snprintf(g_dump_sh, sizeof(g_dump_sh), "%s/dump_board_frame.sh", exe);
        snprintf(g_rec_op, sizeof(g_rec_op), "%s/+x/board_rec_op.+x", exe);
    } }
    /* One process, N keys (P-6). key==0 = no-op tick, skip. */
    for (int ai = 1; ai < argc; ai++) {
        int key = atoi(argv[ai]);
        if (key != 0) handle_one_key(key);
    }
    return 0;
}
