/* pchq_board_projector - state publisher for pchq-board.xhtpm.
 *
 * Replaces the session-discovery / active-state reads that
 * run_pchq_board_mode() (khtpm_core_render.c) did inline. Ports:
 *   pchq_find_board_session()  - ledger_peers.+x widget lookup
 *   pchq_is_interact_on()      - active_gui_is_typing.txt
 *
 * argv: [1]=house_root  [2]=package_dir (@.apps/piececraft-hq)
 *       [3]=host_project_id (from <module args="...">, e.g. "piececraft-hq")
 * env fallbacks: KHTPM_HOUSE / KHTPM_PKG
 *
 * Writes <pkg>/state/ui.txt (atomic, only on change):
 *   bv_session=  canvas_raw=  no_session=1|""  interact_label=ON|off
 *   clock=HH:MM
 *   menu_open=file|desk|      file_menu_open=1|""  desk_menu_open=1|""
 *   n_file_opts=2  f_0_label=default-pdl  f_0_active=pchq-menu-active|""
 *                  f_1_label=default-legacy f_1_active=...
 *   n_desk_opts=N  d_0_id=  d_0_label=  d_0_active=pchq-menu-active|""  ...
 *
 * The menu-open state + active_level/active_board come from
 * <pkg>/state/menu.txt (pchq_board_action.sh writes it) and
 * board-viewer's own config, same files run_pchq_board_mode read.
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>
#include <unistd.h>
#include <sys/wait.h>
#include <signal.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <limits.h>
#include "../../../&.widgits/_shared-lib/khtpm_locations.c"   /* loc_resolve_saved(): saved paths resolved against the live house root */
#include "../../../&.widgits/_shared-lib/pchq_book_path.c"   /* bp_book_dir() / bp_list_books(): the one book locator (no symlinks, owner 2026-11-18) */
#include <dirent.h>
/* Windows, 2026-12-24: built through the harness front (build_sh_win.ps1) this file takes its Linux branches; house_posix_more.h gives fork, glob, popen through sh and /proc.
 * The PRJ_WIN32 branches are for a plain MinGW build only. */
#if defined(_WIN32) && !defined(HOUSE_POSIX_MORE_H)
#define PRJ_WIN32
#endif
#ifndef PRJ_WIN32
#include <glob.h>
#endif

#ifdef PRJ_WIN32
#include <direct.h>
#endif

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif
#define UIBUF 65536   /* a 98-desk book (TSOTS) publishes ~7 KB of desk rows alone */
/* Windows-only throttle (a no-session probe popen()s a shell, and cmd.exe
 * spawns made that a storm). Linux deliberately keeps rescanning every
 * pass - a 30s blind window there would leave a relaunched board blank
 * until the next probe even though the engine is already up. */
#ifdef PRJ_WIN32
#define PCHQ_BV_RESCAN_SEC 30
#endif
#ifndef PCHQ_BV_SETTLE_S
#define PCHQ_BV_SETTLE_S 240   /* D117: the session choice is re-checked for this long after start */
#endif
#ifndef PCHQ_BV_RECHECK_S
#define PCHQ_BV_RECHECK_S 10
#endif

#ifndef PRJ_WIN32
/* N3 idle-cost gate (grok's back-to-sonnet-oc16): a pass rebuilt the whole ui text (dozens of files read, the maps dir scanned, entities emitted) every
 * 300 ms though it writes ui.txt only when the text differs. Every file, directory and stat the build touches is now recorded through these wrappers
 * with its (size, mtime ns) taken BEFORE it is read; the next passes only re-stat that list and skip the build while none changed. The inputs are
 * rewritten key=value files (not append-only markers), so size alone cannot see a changed value: size AND mtime in nanoseconds are compared (no
 * seconds-only stat). A full rebuild still runs at least every PRJ_FULL_MS as a net for anything not seen through the wrappers. */
#define PRJ_TRACK_MAX 512
#define PRJ_FULL_MS 5000
static struct { char *path; long long sz, mt; unsigned long long h; int kind; } g_tr[PRJ_TRACK_MAX];      /* kind 0 = (size, mtime ns); 1 = existence + size only; 2 = small file compared by CONTENT when its mtime moved */
static int g_ntr, g_tracking, g_tr_over;
static long long tr_sig(const char *p, long long *sz) { struct stat s; if (stat(p, &s) != 0) { *sz = -1; return -1; } *sz = (long long)s.st_size; return (long long)s.st_mtim.tv_sec * 1000000000LL + s.st_mtim.tv_nsec; }
/* IDLE-COST FIX (audit 2026-12-24): the engine rewrites its frame bitmap (rgb_frame_*.raw, 1.6 MB), its 0-byte flag .gpu_enabled and the tiny active_gui_* / registry files on EVERY frame, with identical bytes. The (size, mtime) test below saw those as
 * changes, so one idle window with a 1 Hz resident clock rebuilt the whole ui text about once a second instead of once per PRJ_FULL_MS. A bitmap or a 0-byte flag is read for its existence and size only (the build never reads the pixels); a small
 * file (<= 256 bytes: flags, the window registry line) is compared by CONTENT when its mtime moved, so a real change of the same size (active_gui_is_typing 0 -> 1) is still seen at once. Everything else keeps (size, mtime ns). */
static unsigned long long tr_hash(const char *p) { FILE *f = fopen(p, "rb"); unsigned long long h = 1469598103934665603ULL; int c; if (!f) return 0; while ((c = fgetc(f)) != EOF) { h ^= (unsigned char)c; h *= 1099511628211ULL; } fclose(f); return h ? h : 1; }
static int tr_kind(const char *p, long long sz) { struct stat s; size_t n = strlen(p); if (sz < 0 || stat(p, &s) != 0 || !S_ISREG(s.st_mode)) return 0; if ((n > 4 && !strcmp(p + n - 4, ".raw")) || sz == 0) return 1; return sz <= 256 ? 2 : 0; }
static void tr_note(const char *p) {
    if (!g_tracking) return;
    for (int i = 0; i < g_ntr; i++) { if (!strcmp(g_tr[i].path, p)) return; }
    if (g_ntr >= PRJ_TRACK_MAX) { g_tr_over = 1; return; } g_tr[g_ntr].path = strdup(p); if (!g_tr[g_ntr].path) { g_tr_over = 1; return; } g_tr[g_ntr].mt = tr_sig(p, &g_tr[g_ntr].sz); g_tr[g_ntr].kind = tr_kind(p, g_tr[g_ntr].sz); g_tr[g_ntr].h = g_tr[g_ntr].kind == 2 ? tr_hash(p) : 0; g_ntr++;
}
static void tr_reset(void) { for (int i = 0; i < g_ntr; i++) { free(g_tr[i].path); g_tr[i].path = NULL; } g_ntr = 0; g_tr_over = 0; }
static int tr_changed(void) {      /* a file modified in the last 100 ms counts as changed: the filesystem clock is coarse, a second same-size write in the same tick would not move (size, mtime) */
    struct timespec n; clock_gettime(CLOCK_REALTIME, &n); long long now = (long long)n.tv_sec * 1000000000LL + n.tv_nsec;
    for (int i = 0; i < g_ntr; i++) {
        long long sz, mt = tr_sig(g_tr[i].path, &sz); if (sz != g_tr[i].sz) return 1;
        if (g_tr[i].kind == 1) continue;
        if (g_tr[i].kind == 2) { if (mt == g_tr[i].mt && !(mt > 0 && now - mt < 100000000LL)) continue; if (tr_hash(g_tr[i].path) != g_tr[i].h) return 1; g_tr[i].mt = mt; continue; }
        if (mt != g_tr[i].mt || (mt > 0 && now - mt < 100000000LL)) return 1;
    } return 0; }
static FILE *tr_fopen(const char *p, const char *m) { if (m && m[0] == 'r') tr_note(p); return fopen(p, m); }
static DIR *tr_opendir(const char *p) { tr_note(p); return opendir(p); }
static int tr_stat(const char *p, struct stat *s) { tr_note(p); return stat(p, s); }
static int tr_access(const char *p, int m) { tr_note(p); return access(p, m); }
#define fopen(p, m) tr_fopen(p, m)
#define opendir(p) tr_opendir(p)
#ifdef HOUSE_POSIX_MORE_H      /* there stat is already a name for khtpm_stat, struct and call */
#undef khtpm_stat
#define khtpm_stat(p, s) tr_stat(p, s)
#else
#define stat(p, s) tr_stat(p, s)
#endif
#define access(p, m) tr_access(p, m)
#endif

/* REAL FIX 2026-10-02 (Windows port) - this file created its state dir with
 * system("mkdir -p '<pkg>/state'"). -p is a coreutils flag and '...' is POSIX
 * quoting; cmd.exe has neither, so the dir was never made and every
 * fopen(tmp_path,"w") + rename() below silently failed - the projector ran
 * forever publishing nothing. Call the platform mkdir directly instead. */
#ifdef PRJ_WIN32
static void ensure_dir(const char *p) {
    _mkdir(p);
}
#endif

static void sanitize(char *s) {
    for (char *p = s; *p; p++) if (*p == '\n' || *p == '\r' || *p == '\t') *p = ' ';
}

/* one OPT/KEY value out of a pipe-delimited .pdl:  "<any> | <name> | <val>" */
static int read_pdl_opt(const char *path, const char *name, int def) {
    FILE *f = fopen(path, "r");
    if (!f) return def;
    char l[256]; int v = def;
    while (fgets(l, sizeof(l), f)) {
        if (l[0] == '#') continue;
        char *p1 = strchr(l, '|'); if (!p1) continue;
        char *p2 = strchr(p1 + 1, '|'); if (!p2) continue;
        char nm[64]; int k = 0;
        for (char *q = p1 + 1; q < p2 && k < 63; q++) if (*q != ' ' && *q != '\t') nm[k++] = *q;
        nm[k] = '\0';
        if (strcmp(nm, name) != 0) continue;
        v = atoi(p2 + 1);
        break;
    }
    fclose(f);
    return v;
}

static void read_kv(const char *path, const char *key, char *out, size_t outsz);

/* Dropdown search (one implementation for the Desk list and the Book list, D163): the renderer live-syncs a dropdown's search
 * cli_io to <pkg>/cli_io_state.txt as `<target_id>=<typed text>`. search_query() reads that key and lowercases it (empty = no
 * filter); search_hit() is the case-insensitive substring test. */
static void search_query(const char *pkg, const char *key, char *q_lc, size_t sz) {
    char qpath[PATH_MAX], raw[64] = "";
    snprintf(qpath, sizeof(qpath), "%s/cli_io_state.txt", pkg);
    read_kv(qpath, key, raw, sizeof(raw));
    size_t i = 0;
    for (; raw[i] && i < sz - 1; i++) q_lc[i] = (raw[i] >= 'A' && raw[i] <= 'Z') ? (char)(raw[i] + 32) : raw[i];
    q_lc[i] = '\0';
}
static int search_hit(const char *label, const char *q_lc) {
    if (!q_lc[0]) return 1;
    char lc[160]; size_t i = 0;
    for (; label[i] && i < sizeof(lc) - 1; i++) lc[i] = (label[i] >= 'A' && label[i] <= 'Z') ? (char)(label[i] + 32) : label[i];
    lc[i] = '\0';
    return strstr(lc, q_lc) != NULL;
}

/* Entity images: for every "ent_<n>_id=<id>" row already in ui, append "ent_<n>_sprite=<entity dir>" when that entity has a
 * sprite.csv (desk pals: xyzfs/users/<u>/home/livedesk/pals/<id>, #.desktop/entities/<id>, or this board's pieces/<id>). The
 * board draws it with <item sprite="${ent.sprite}">, the same entity-sprite attribute the taskbar cells use. Entities
 * without one (xelector, hero) simply get no key and show text only. Returns the new length. */
static size_t append_entity_sprites(char *ui, size_t off, const char *house, const char *host_app) {
    char add[4096]; size_t al = 0; const char *p = ui;
    while ((p = strstr(p, "ent_")) != NULL) {
        int n = 0; char id[128] = ""; const char *q = p + 4;
        if ((p != ui && p[-1] != '\n') || !isdigit((unsigned char)*q)) { p += 4; continue; }
        n = atoi(q); while (isdigit((unsigned char)*q)) q++;
        if (strncmp(q, "_id=", 4) != 0) { p = q; continue; }
        q += 4; { size_t k = 0; while (*q && *q != '\n' && k < sizeof(id) - 1) id[k++] = *q++; id[k] = '\0'; }
        p = q;
        if (!id[0]) continue;
        char dir[PATH_MAX] = "", chk[PATH_MAX];
#ifndef PRJ_WIN32
        glob_t g; char pat[PATH_MAX];
        snprintf(pat, sizeof(pat), "%s/xyzfs/users/*/home/livedesk/pals/%s/sprite.csv", house, id);
        if (glob(pat, 0, NULL, &g) == 0 && g.gl_pathc > 0) {
            snprintf(dir, sizeof(dir), "%s", g.gl_pathv[0]); char *sl = strrchr(dir, '/'); if (sl) *sl = '\0';
        }
        globfree(&g);
#endif
        if (!dir[0]) { snprintf(chk, sizeof(chk), "%s/#.desktop/entities/%s/sprite.csv", house, id); if (access(chk, R_OK) == 0) snprintf(dir, sizeof(dir), "%s/#.desktop/entities/%s", house, id); }
        if (!dir[0]) { snprintf(chk, sizeof(chk), "%s/pieces/%s/sprite.csv", host_app, id); if (access(chk, R_OK) == 0) snprintf(dir, sizeof(dir), "%s/pieces/%s", host_app, id); }
        if (dir[0] && al + strlen(dir) + 32 < sizeof(add)) al += (size_t)snprintf(add + al, sizeof(add) - al, "ent_%d_sprite=%s\n", n, dir);
    }
    if (al && off + al < UIBUF) { memcpy(ui + off, add, al); off += al; ui[off] = '\0'; }
    return off;
}

/* The xelector is an ENTITY in pc-hq (it has a cell, a possessed_id, a menu); the
 * livedesk has no such entity yet - see 18.pc-hq/XELECTOR-ENTITY.md. So it gets
 * its own button on the bottom bar in BOTH modes (page-bound and the private
 * lists), right after the map/hero. Cell comes from pieces/xelector_01/state.txt.
 * Returns 1 if a row was written. */
static int emit_xelector(char *ui, size_t *off, int n, const char *host_app_root) {
    char sp[PATH_MAX], l[128], xx[16] = "", yy[16] = "", zz[16] = "";
    snprintf(sp, sizeof(sp), "%s/pieces/xelector_01/state.txt", host_app_root);
    FILE *f = fopen(sp, "r");
    if (!f) return 0;
    while (fgets(l, sizeof(l), f)) {
        if (!strncmp(l, "pos_x=", 6)) sscanf(l + 6, "%15s", xx);
        else if (!strncmp(l, "pos_y=", 6)) sscanf(l + 6, "%15s", yy);
        else if (!strncmp(l, "pos_z=", 6)) sscanf(l + 6, "%15s", zz);
    }
    fclose(f);
    if (!xx[0] || !yy[0]) return 0;
    *off += (size_t)snprintf(ui + *off, UIBUF - *off,
        "ent_%d_label=xelector\nent_%d_id=xelector_01\nent_%d_kind=xelector\n"
        "ent_%d_x=%s\nent_%d_y=%s\nent_%d_z=%s\n",
        n, n, n, n, xx, n, yy, n, zz[0] ? zz : "0");
    return 1;
}

static int host_view_flag(const char *host, const char *key, int def);
static int host_is_rpg_edit(const char *host) {
    return host && strstr(host, "/@.apps/rpg-edit-hq/") != NULL;
}

/* Footer rows from the synch pin's pdl= while source=desk (or an older
 * pin that still has pdl=). A later livedesk page change does not
 * move this strip. source=board means the board picked its own map:
 * return -1 so the private lists are the strip. One "map" row stands
 * for the solid floor. tree_small stays off this bar. */
static int emit_page_entities(char *ui, size_t *off, const char *house, const char *host_app_root) {
    char ob[PATH_MAX], pdl[PATH_MAX], source[32] = "";
    snprintf(ob, sizeof(ob), "%s/pieces/display/open_book_page.txt", host_app_root);
    read_kv(ob, "source", source, sizeof(source));
    read_kv(ob, "pdl", pdl, sizeof(pdl));
    if (!strcmp(source, "board")) return -1;
    if (strcmp(source, "desk") != 0 && !pdl[0]) return -1;
    {   /* the saved pdl= may be house-relative or a stale absolute path: resolve against the live house root */
        char resolved[PATH_MAX];
        loc_resolve_saved(house, pdl, resolved, sizeof(resolved));
        snprintf(pdl, sizeof(pdl), "%s", resolved);
    }
    FILE *f = fopen(pdl, "r");
    if (!f) return -1;
    int n = 0;
    *off += (size_t)snprintf(ui + *off, UIBUF - *off,
        "ent_0_label=map\nent_0_id=map\nent_0_kind=page\n"
        "ent_0_x=0\nent_0_y=0\nent_0_z=0\n");
    n = 1;
    if (host_view_flag(host_app_root, "ent_bar_xelector",
                       host_is_rpg_edit(host_app_root) ? 0 : 1)
        && emit_xelector(ui, off, n, host_app_root)) n++;
    char line[512];
    while (n < 24 && fgets(line, sizeof(line), f)) {
        if (strncmp(line, "DESK", 4) != 0) continue;
        char name[64], path[256], glyph[64];
        int px, py, cx, cy, tail;
        if (sscanf(line, "DESK | %63[^|] | %255[^|] | %d | %d | %d | %d | %63[^|] | %d",
                   name, path, &px, &py, &cx, &cy, glyph, &tail) != 8) continue;
        char *e = name + strlen(name);
        while (e > name && (e[-1] == ' ' || e[-1] == '\t')) *--e = '\0';
        if (!strcmp(name, "camera_01") || !strcmp(name, "tree_small")
            || !strcmp(name, "chicken") || !strcmp(name, "hero_01")
            || !strcmp(name, "xelector_01")) continue;
        if (cx == 0 && cy == 0 && (px >= 40 || py >= 40 || px <= -40 || py <= -40)) {
            cx = px / 80; cy = py / 80;
        }
        int z = 0;
        if (!strcmp(name, "hero_01") || !strcmp(name, "tree_small")
            || !strcmp(name, "chicken") || !strcmp(name, "xelector_01"))
            z = tail;
        *off += (size_t)snprintf(ui + *off, UIBUF - *off,
            "ent_%d_label=%s\nent_%d_id=%s\nent_%d_kind=page\n"
            "ent_%d_x=%d\nent_%d_y=%d\nent_%d_z=%d\n",
            n, name, n, name, n, n, cx, n, cy, n, z);
        n++;
    }
    fclose(f);
    return n;
}

/* Open desk bar.txt. Numbers start at 1. First rows share the main
 * bar. The rest are the subbar. */
/* Per-slot health state for the bottom bar (rpg-space life, owner 2026-10-25): bar.txt may carry a 6th tab field ok | low | ko; emitted as ent_N_hp_ok / _low / _ko / _none (1 or empty) so a template can draw a coloured bar under the name. */
static char g_ent_hp[32][8], g_ent_lab[32][64];
static size_t emit_hp_flags(char *ui, size_t *off, int n) {
    for (int i = 0; i < n && i < 32; i++) { const char *h = g_ent_hp[i]; int ok = !strcmp(h, "ok"), low = !strcmp(h, "low"), ko = !strcmp(h, "ko");
        *off += (size_t)snprintf(ui + *off, UIBUF - *off, "ent_%d_hp_ok=%s\nent_%d_hp_low=%s\nent_%d_hp_ko=%s\nent_%d_hp_none=%s\n", i, ok ? "1" : "", i, low ? "1" : "", i, ko ? "1" : "", i, (ok || low || ko) ? "" : "1");
        if (ok || low || ko) *off += (size_t)snprintf(ui + *off, UIBUF - *off, "ent_%d_hpb=%s\n", i, ok ? "\xe2\x96\xac\xe2\x96\xac\xe2\x96\xac\xe2\x96\xac" : low ? "\xe2\x96\xac\xc2\xb7\xc2\xb7\xc2\xb7" : "\xe2\x96\xac\xe2\x96\xac\xe2\x96\xac\xe2\x96\xac"); }      /* ent_N_hpb: a small bar after the name (a line break inside an item label drops the whole item in this renderer, so no second line yet) */
    return *off; }
/* view.pdl key=value of the host app (e.g. ent_bar_hero=0 hides the hero entry
 * and ent_bar_xelector=0 hides the xelector entry of the bottom bar). */
static int host_view_flag(const char *host, const char *key, int def) {
    char p[PATH_MAX], l[160]; snprintf(p, sizeof p, "%s/pieces/system/view.pdl", host); FILE *f = fopen(p, "r"); if (!f) return def; size_t kl = strlen(key); int v = def;
    while (fgets(l, sizeof l, f)) if (!strncmp(l, key, kl) && l[kl] == '=') v = atoi(l + kl + 1); fclose(f); return v; }
static int emit_map_events(char *ui, size_t *off, int n, const char *host, int *n_sub) {
    *n_sub = 0;
    char w[PATH_MAX], map[64] = "", desk[64] = "";
    snprintf(w, sizeof(w), "%s/pieces/world_01/state.txt", host);
    FILE *sf = fopen(w, "r");
    if (sf) {
        char l[256];
        while (fgets(l, sizeof(l), sf)) {
            if (!strncmp(l, "map_id=", 7)) sscanf(l + 7, "%63s", map);
            else if (!strncmp(l, "desk_id=", 8)) sscanf(l + 8, "%63s", desk);
        }
        fclose(sf);
    }
    if (!map[0] || !desk[0] || strchr(map, '/') || strchr(desk, '/')) return n;
    char bar[PATH_MAX], bk[PATH_MAX], hr[PATH_MAX] = "";
    loc_house_root(host, hr, sizeof hr); bp_book_dir(host, hr, map, bk, sizeof bk);
    snprintf(bar, sizeof(bar), "%s/%s/bar.txt", bk, desk);
    FILE *f = fopen(bar, "r");
    if (!f) return n;
    char line[256];
    int num = 1;
    while (fgets(line, sizeof(line), f)) {
        int id = 0, x = 0, y = 0;
        char name[48] = "", trig[32] = "", hpk[8] = "";
        if (sscanf(line, "%d\t%47[^\t]\t%d\t%d\t%31s\t%7s", &id, name, &x, &y, trig, hpk) < 5) continue;
        char label[64];
        snprintf(label, sizeof(label), "%d %s", num, name);
        if (n < 16) {
            if (n < 32) { snprintf(g_ent_hp[n], sizeof g_ent_hp[n], "%s", hpk); snprintf(g_ent_lab[n], sizeof g_ent_lab[n], "%s", label); }
            *off += (size_t)snprintf(ui + *off, UIBUF - *off,
                "ent_%d_label=%s\nent_%d_id=%d\nent_%d_kind=mapev\n"
                "ent_%d_x=%d\nent_%d_y=%d\nent_%d_z=0\n",
                n, label, n, id, n, n, x, n, y, n);
            n++;
        } else if (*n_sub < 80) {
            int s = *n_sub;
            *off += (size_t)snprintf(ui + *off, UIBUF - *off,
                "sub_%d_label=%s\nsub_%d_id=%d\nsub_%d_kind=mapev\n"
                "sub_%d_x=%d\nsub_%d_y=%d\nsub_%d_z=0\n",
                s, label, s, id, s, s, x, s, y, s);
            (*n_sub)++;
        }
        num++;
    }
    fclose(f);
    return n;
}

/* MILESTONE C - append entities-bar rows for the <footer>.
 * The open desk page wins. The private hero/animal lists are only
 * the fallback when no page file is bound. Capped at 16. */
static size_t emit_entities(char *ui, size_t off, const char *house, const char *host_app_root, int on) {
    memset(g_ent_hp, 0, sizeof g_ent_hp); memset(g_ent_lab, 0, sizeof g_ent_lab);
    int n = emit_page_entities(ui, &off, house, host_app_root);
    if (n >= 0) {
        int n_sub = 0;
        n = emit_map_events(ui, &off, n, host_app_root, &n_sub); emit_hp_flags(ui, &off, n);
        off += (size_t)snprintf(ui + off, UIBUF - off,
            "n_ent=%d\nn_sub=%d\nentities_bar_on=%s\n", n, n_sub, on ? "1" : "");
        return off;
    }
    n = 0;
    char hp[PATH_MAX];
    snprintf(hp, sizeof(hp), "%s/pieces/hero_01/state.txt", host_app_root);
    FILE *hf = fopen(hp, "r");
    if (hf) {
        char hx[16] = "", hy[16] = "", hz[16] = "", l[128];
        while (fgets(l, sizeof(l), hf)) {
            if (!strncmp(l, "pos_x=", 6)) sscanf(l + 6, "%15s", hx);
            else if (!strncmp(l, "pos_y=", 6)) sscanf(l + 6, "%15s", hy);
            else if (!strncmp(l, "pos_z=", 6)) sscanf(l + 6, "%15s", hz);
        }
        fclose(hf);
        if (hx[0] && hy[0] && hz[0]
            && host_view_flag(host_app_root, "ent_bar_hero",
                              host_is_rpg_edit(host_app_root) ? 0 : 1)) {
            off += (size_t)snprintf(ui + off, UIBUF - off,
                "ent_%d_label=hero\nent_%d_id=hero_01\nent_%d_kind=hero\n"
                "ent_%d_x=%s\nent_%d_y=%s\nent_%d_z=%s\n",
                n, n, n, n, hx, n, hy, n, hz);
            n++;
        }
    }
    if (host_view_flag(host_app_root, "ent_bar_xelector",
                       host_is_rpg_edit(host_app_root) ? 0 : 1)
        && emit_xelector(ui, &off, n, host_app_root)) n++;
    const char *files[2] = { "pieces/world_01/animals.txt",
                             "pieces/world_01/phymoji_entities.txt" };
    for (int fi = 0; fi < 2 && n < 16; fi++) {
        char p[PATH_MAX];
        snprintf(p, sizeof(p), "%s/%s", host_app_root, files[fi]);
        FILE *f = fopen(p, "r");
        if (!f) continue;
        char line[160];
        while (n < 16 && fgets(line, sizeof(line), f)) {
            char id[64]; int x, y, z;
            if (sscanf(line, "%63[^,],%d,%d,%d", id, &x, &y, &z) != 4) continue;
            /* The chicken and the trees are the piececraft test level.
             * A painted desk's bar is its own events. */
            if (strstr(id, "chicken") || strstr(id, "tree")) continue;
            const char *kind = "entity";
            off += (size_t)snprintf(ui + off, UIBUF - off,
                "ent_%d_label=%s\nent_%d_id=%s\nent_%d_kind=%s\n"
                "ent_%d_x=%d\nent_%d_y=%d\nent_%d_z=%d\n",
                n, id, n, id, n, kind, n, x, n, y, n, z);
            n++;
        }
        fclose(f);
    }
    int n_sub = 0;
    n = emit_map_events(ui, &off, n, host_app_root, &n_sub); emit_hp_flags(ui, &off, n);
    off += (size_t)snprintf(ui + off, UIBUF - off,
        "n_ent=%d\nn_sub=%d\nentities_bar_on=%s\n", n, n_sub, on ? "1" : "");
    return off;
}

/* Agents in the bottom bar: <house>/#.desktop/agents.txt, one "name|busy" or "name|idle" row per live agent. A row added or
 * removed adds or removes its button. Busy shows " *" after the name. No file = no buttons. Capped at 16. Kept apart from the
 * ent_N_ rows: an agent has no map cell, so it must not run the selev click. */
static size_t emit_agents(char *ui, size_t off, const char *house) {
    char p[PATH_MAX], l[160]; int n = 0;
    snprintf(p, sizeof p, "%s/#.desktop/agents.txt", house);
    FILE *f = fopen(p, "r");
    while (f && n < 16 && fgets(l, sizeof l, f)) {
        l[strcspn(l, "\r\n")] = '\0';
        char *st = strchr(l, '|');
        if (!st || st == l) continue;
        *st++ = '\0';
        off += (size_t)snprintf(ui + off, UIBUF - off, "agt_%d_label=%.47s%s\n", n, l, strcmp(st, "busy") ? "" : " *");
        n++;
    }
    if (f) fclose(f);
    off += (size_t)snprintf(ui + off, UIBUF - off, "n_agt=%d\n", n);
    return off;
}

/* one "key=value" line out of a flat key=value file */
static void read_kv(const char *path, const char *key, char *out, size_t outsz) {
    out[0] = '\0';
    FILE *f = fopen(path, "r");
    if (!f) return;
    size_t klen = strlen(key);
    char line[1024];
    while (fgets(line, sizeof(line), f)) {
        if (strncmp(line, key, klen) == 0 && line[klen] == '=') {
            char *v = line + klen + 1;
            v[strcspn(v, "\r\n")] = '\0';
            snprintf(out, outsz, "%s", v);
            break;
        }
    }
    fclose(f);
}

/* REAL, NEW 2026-09-29, direct live report ("well its cause i minimized
 * the window, but for long game sessions that needs to be chill" ->
 * "yes no need to render if minimized, also we will keep game logic
 * alive, unless minimize-pauses-game is set"). khtpm_core_render.c's
 * own MINIMIZE handler already publishes "minimized=1|0" as one field
 * of a pipe-joined single-line record in
 * #.desktop/livedesk_hq_windows_<renderer_pid>.txt (NOT the newline-
 * separated key=value shape read_kv() parses - it's one line, several
 * "|key=val|" fields) - that's the ONLY existing, already-real signal
 * that this specific board window is minimized. This process is
 * fork()ed directly by khtpm_core_render.c's launch_module() (no
 * setsid in between), so getppid() here IS that renderer's own pid for
 * as long as both are alive - the exact same assumption
 * dock_poll_strip_state()-style per-pid registry lookups already make
 * elsewhere in this house. Propagated into the live board-viewer
 * session (not read directly by bv_dispatch.+x, which has no reason to
 * know about khtpm registries) as a plain "1"/"0" file - see
 * bv_dispatch.c's own read of it for the render-skip/pause logic. */
#ifdef PRJ_WIN32
/* REAL WIN FIX 2026-12-18: getppid() does not exist on Windows. The
 * renderer's pid is still what names the registry file, so walk the
 * process snapshot for this process's real parent instead of a guess. */
#include <tlhelp32.h>
static int board_parent_pid(void) {
    DWORD me = GetCurrentProcessId();
    int ppid = (int)me;
    HANDLE h = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (h != INVALID_HANDLE_VALUE) {
        PROCESSENTRY32 pe;
        pe.dwSize = sizeof(pe);
        if (Process32First(h, &pe)) {
            do {
                if (pe.th32ProcessID == me) { ppid = (int)pe.th32ParentProcessID; break; }
            } while (Process32Next(h, &pe));
        }
        CloseHandle(h);
    }
    return ppid;
}
#define getppid() board_parent_pid()
#endif
static int renderer_says_minimized(const char *house) {
    char path[PATH_MAX];
    snprintf(path, sizeof(path), "%s/#.desktop/livedesk_hq_windows_%d.txt", house, (int)getppid());
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    char line[1024];
    int minimized = 0;
    if (fgets(line, sizeof(line), f)) {
        if (strstr(line, "|minimized=1|")) minimized = 1;
    }
    fclose(f);
    return minimized;
}
/* ENGINE LABEL (D154, owner 2026-11-27: "it says playing on screen ... would be good if in red letters somewhere it said its not expected to work"): is the 3D engine process of this board alive? */
/* The engine daemon writes <session>/pieces/display/.gpu_render.pid; a board that runs it has .gpu_enabled beside it. Alive = the pid answers kill(pid, 0) and is not a zombie. 1 alive, 0 dead, -1 this board has no daemon (one-shot renders). */
/* REAL WIN FIX 2026-12-18 (also helps headless-Linux CPU builds): the
 * label said "ENGINE OFF - keys will not work" on the CPU one-shot path,
 * where no daemon pid ever exists but bv_render_3d demonstrably renders
 * a fresh overlay every tick. Dead/missing daemon pid now falls back to
 * overlay-receipt freshness: a receipt written within the last minute
 * means the engine is producing frames, keys included. */
static int file_fresh_within(const char *path, long long max_age_ms) {
#ifdef PRJ_WIN32
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (!GetFileAttributesExA(path, GetFileExInfoStandard, &fad)) return 0;
    FILETIME now; GetSystemTimeAsFileTime(&now);
    unsigned long long w = ((unsigned long long)fad.ftLastWriteTime.dwHighDateTime << 32) | fad.ftLastWriteTime.dwLowDateTime;
    unsigned long long n = ((unsigned long long)now.dwHighDateTime << 32) | now.dwLowDateTime;
    if (n <= w) return 1;
    return (n - w) <= (unsigned long long)max_age_ms * 10000ULL;
#else
    struct stat st;
    if (stat(path, &st) != 0) return 0;
    struct timespec ts; clock_gettime(CLOCK_REALTIME, &ts);
    long long age_ms = (long long)(ts.tv_sec - st.st_mtim.tv_sec) * 1000LL + (ts.tv_nsec - st.st_mtim.tv_nsec) / 1000000LL;
    return age_ms >= 0 && age_ms <= max_age_ms;
#endif
}
static int pchq_engine_state(const char *bv_session) {
    char gf[PATH_MAX], gp[PATH_MAX]; snprintf(gf, sizeof gf, "%s/pieces/display/.gpu_enabled", bv_session); snprintf(gp, sizeof gp, "%s/pieces/display/.gpu_render.pid", bv_session);
    if (access(gf, F_OK) != 0) return -1;
    long pid = 0; FILE *pf = fopen(gp, "r"); if (pf) { if (fscanf(pf, "%ld", &pid) != 1) pid = 0; fclose(pf); }
    if (pid <= 0 || (kill((pid_t)pid, 0) != 0 && errno != EPERM)) {
        char rp[PATH_MAX]; snprintf(rp, sizeof rp, "%s/pieces/display/rgb_frame_3d_overlay.receipt.txt", bv_session);
        if (file_fresh_within(rp, 60000)) return 1;   /* CPU one-shot path: fresh overlay = engine alive */
        return 0;
    }
#ifndef PRJ_WIN32
    char sp[64], sl[512]; snprintf(sp, sizeof sp, "/proc/%ld/stat", pid); FILE *sf = fopen(sp, "r");
    if (sf) { if (fgets(sl, sizeof sl, sf)) { char *rp = strrchr(sl, ')'); if (rp && rp[1] == ' ' && rp[2] == 'Z') { fclose(sf); return 0; } } fclose(sf); }
#endif
    /* _WIN32: kill(pid,0) above is already a real OpenProcess existence
     * probe (khtpm_win_compat.c), and Windows has no zombie state to
     * filter - the /proc stat parse is Linux-only. */
    return 1;
}
static void write_window_minimized_flag(const char *bv_session, int minimized) {
    char path[PATH_MAX], tmp[PATH_MAX];
    snprintf(path, sizeof(path), "%s/pieces/display/window_minimized.txt", bv_session);
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    fprintf(f, "%d\n", minimized ? 1 : 0);
    fclose(f);
    rename(tmp, path);
}

/* game.pdl uses "SECTION | KEY | VALUE" pipe columns, not KEY=VALUE -
 * read_kv() above can't parse it (confirmed live: silently returned
 * empty for every key). Matches pc_generate_chunk.c's own
 * load_extrusion_table() column-split logic. */
static void read_pdl_kv(const char *path, const char *key, char *out, size_t outsz) {
    out[0] = '\0';
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        char *p1 = strchr(line, '|');
        if (!p1) continue;
        char *p2 = strchr(p1 + 1, '|');
        if (!p2) continue;
        char k[64]; int klen = (int)(p2 - (p1 + 1));
        while (*(p1 + 1) == ' ') p1++;
        klen = (int)(p2 - (p1 + 1));
        if (klen <= 0 || klen >= (int)sizeof(k)) continue;
        memcpy(k, p1 + 1, (size_t)klen);
        k[klen] = '\0';
        int kl = (int)strlen(k);
        while (kl > 0 && k[kl - 1] == ' ') k[--kl] = '\0';
        if (strcmp(k, key) != 0) continue;
        char *v = p2 + 1;
        while (*v == ' ') v++;
        v[strcspn(v, "\r\n")] = '\0';
        int vl = (int)strlen(v);
        while (vl > 0 && v[vl - 1] == ' ') v[--vl] = '\0';
        snprintf(out, outsz, "%s", v);
        break;
    }
    fclose(f);
}

/* 2026-11-07 (decision D52): data-driven page hooks. A board package may carry <pkg>/page_hooks.pdl with rows `HOOK | page_change | <op, relative to the house, under an ops/+x/ folder> | <args>`;
 * when the board's book or page changes, and once at the first sample, each row is run (args are whole tokens, NO shell; ${HOUSE} ${BOOK} ${PAGE} are replaced; `..` and absolute paths are refused;
 * 5 s watchdog, output discarded). Why: the editor's Harness rows depend on the open book and page, and the labels are published HERE, so this is the one place that knows when they change; the
 * projector stays generic (it names no app) and every board that wants a refresh declares it in data. */
static void run_page_hooks(const char *house, const char *pkg, const char *book, const char *page) {
    char path[PATH_MAX]; snprintf(path, sizeof path, "%s/page_hooks.pdl", pkg);
    FILE *fp = fopen(path, "r"); if (!fp) return;
    char ln[2048];
    while (fgets(ln, sizeof ln, fp)) {
        if (ln[0] == '#') continue;
        char *f[5]; int n = 0; char *p = ln; f[n++] = p;
        for (; *p && n < 5; p++) if (*p == '|') { *p = 0; f[n++] = p + 1; }
        if (n < 4) continue;
        for (int i = 0; i < n; i++) { while (*f[i] == ' ') f[i]++; char *e = f[i] + strlen(f[i]); while (e > f[i] && (e[-1] == ' ' || e[-1] == '\n' || e[-1] == '\r')) *--e = 0; }
        if (strcmp(f[0], "HOOK") || strcmp(f[1], "page_change")) continue;
        if (!f[2][0] || f[2][0] == '/' || strstr(f[2], "..") || !strstr(f[2], "/ops/+x/")) continue;
        char exe[PATH_MAX]; snprintf(exe, sizeof exe, "%s/%s", house, f[2]); if (access(exe, X_OK) != 0) continue;
        static char ex[10][PATH_MAX]; char *av[12]; int ac = 0; av[ac++] = exe;
        char buf[2048]; snprintf(buf, sizeof buf, "%s", f[3]); char *sp;
        for (char *t = strtok_r(buf, " ", &sp); t && ac < 10; t = strtok_r(NULL, " ", &sp)) {
            char *o = ex[ac]; size_t on = 0;
            for (const char *q = t; *q && on + 1 < PATH_MAX; ) {
                const char *nm[] = { "${HOUSE}", "${BOOK}", "${PAGE}" }; const char *vl[] = { house, book, page }; int hit = 0;
                for (int k = 0; k < 3; k++) { size_t l = strlen(nm[k]); if (!strncmp(q, nm[k], l)) { for (const char *v = vl[k]; *v && on + 1 < PATH_MAX; v++) o[on++] = *v; q += l; hit = 1; break; } }
                if (!hit) o[on++] = *q++;
            }
            o[on] = 0; av[ac++] = o;
        }
        av[ac] = NULL;
#ifdef PRJ_WIN32
        /* REAL WIN FIX 2026-12-18: fork/execv/waitpid do not exist on
         * Windows. Same contract: run the hook, give it 5 s, kill it if
         * it overruns. Quoting follows CommandLineToArgvW (the same rule
         * khtpm_strip_posix_win.c's spawn uses). */
        {
            char cl[4096] = "";
            for (int i = 0; av[i] && i < 10; i++) {
                if (i) strncat(cl, " ", sizeof(cl) - strlen(cl) - 1);
                size_t o = strlen(cl);
                if (o + 2 < sizeof(cl)) cl[o++] = '"';
                for (const char *q = av[i]; *q && o + 2 < sizeof(cl); q++) {
                    if (*q == '"') cl[o++] = '\\';
                    cl[o++] = *q;
                }
                if (o + 1 < sizeof(cl)) cl[o++] = '"';
                cl[o] = 0;
            }
            wchar_t wexe[PATH_MAX], wcl[4096];
            MultiByteToWideChar(CP_UTF8, 0, exe, -1, wexe, PATH_MAX);
            MultiByteToWideChar(CP_UTF8, 0, cl, -1, wcl, 4096);
            STARTUPINFOW si; PROCESS_INFORMATION pi;
            ZeroMemory(&si, sizeof(si)); si.cb = sizeof(si);
            ZeroMemory(&pi, sizeof(pi));
            if (CreateProcessW(wexe, wcl, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
                if (WaitForSingleObject(pi.hProcess, 5000) == WAIT_TIMEOUT) TerminateProcess(pi.hProcess, 1);
                CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
            }
        }
#else
        pid_t c = fork(); if (c < 0) continue;
        if (c == 0) { int nul = open("/dev/null", O_RDWR); if (nul >= 0) { dup2(nul, 0); dup2(nul, 1); dup2(nul, 2); } execv(exe, av); _exit(127); }
        for (int i = 0; i < 100; i++) { int st; pid_t r = waitpid(c, &st, WNOHANG); if (r == c || r < 0) { c = 0; break; } usleep(50000); }
        if (c > 0) { kill(c, SIGKILL); waitpid(c, NULL, 0); }
#endif
    }
    fclose(fp);
}

/* The xhtpm's package dir (argv[2]). A game board is @.apps/<game>/board, and its data is the sibling <game>-pchq. */
static const char *g_board_pkg = "";

/* pc-hq sessions (PCHQ-SESSIONS-DESIGN.md): the DATA folder of the instance this board belongs to.
 * PCHQ_PKG (set by open_pchq_board.sh) wins. Otherwise @.apps/<host id> for the default piececraft-hq board.
 * Edge case (2026-10-16): relaunching khtpm_core_render on a game template without PCHQ_PKG still spawns this
 * projector. host id is then "df-hq-pchq", and @.apps/df-hq-pchq does not exist — the data is
 * @.apps/df-hq/df-hq-pchq, the sibling of the board folder. Missing that lookup left canvas_raw empty, so the
 * map was gone and INT (the board-viewer frame, fed by this canvas) could not arm. */
static const char *host_root(const char *house, const char *host_id) {
    static char buf[PATH_MAX];
    const char *ip = getenv("PCHQ_PKG");
    if (ip && ip[0]) { snprintf(buf, sizeof(buf), "%s", ip); return buf; }
    char fallback[PATH_MAX];
    snprintf(fallback, sizeof(fallback), "%s/@.apps/%s", house, host_id);
    if (access(fallback, F_OK) == 0) { snprintf(buf, sizeof(buf), "%s", fallback); return buf; }
    if (g_board_pkg && g_board_pkg[0] && host_id && host_id[0]) {
        char alt[PATH_MAX], resolved[PATH_MAX];
        snprintf(alt, sizeof(alt), "%s/../%s", g_board_pkg, host_id);
#ifdef PRJ_WIN32
        /* REAL WIN FIX 2026-12-18: MinGW has no POSIX realpath();
         * _fullpath is its CRT equivalent (absolute, normalized). */
        if (_fullpath(resolved, alt, PATH_MAX)) { snprintf(buf, sizeof(buf), "%s", resolved); return buf; }
#else
        if (realpath(alt, resolved)) { snprintf(buf, sizeof(buf), "%s", resolved); return buf; }
#endif
    }
    snprintf(buf, sizeof(buf), "%s", fallback);
    return buf;
}

static int file_has_nonzero(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    char l[32] = "";
    int r = (fgets(l, sizeof(l), f) && atoi(l) != 0);
    fclose(f);
    return r;
}

/* scoped port of run_pchq_board_mode()'s pchq_find_board_session():
 * ledger_peers.+x needs PRISC_PROJECT_ROOT + that dir's
 * pieces/system/house_root.txt; write the latter once (idempotent). */
static int find_board_session(const char *house, const char *host_id, char *out, size_t outsz) {
    out[0] = '\0';
    char static_root[PATH_MAX], hr_path[PATH_MAX];
    snprintf(static_root, sizeof(static_root), "%s", host_root(house, host_id));
    snprintf(hr_path, sizeof(hr_path), "%s/pieces/system/house_root.txt", static_root);
    FILE *hrf = fopen(hr_path, "w");
    if (hrf) { fprintf(hrf, "%s\n", house); fclose(hrf); }

#ifdef PRJ_WIN32
    char cmd[PATH_MAX * 3];
    snprintf(cmd, sizeof(cmd),
             "set \"PRISC_PROJECT_ROOT=%s\" && \"%s\\&.widgits\\board-viewer\\ops\\+x\\ledger_peers.exe\" widget 2>nul",
             static_root, house);
#else
    char cmd[PATH_MAX * 2];
    /* 2026-10-01, real live catch: this used to end in `2>/dev/null`.
     * board-viewer's ops/+x/ is gitignored (.gitignore:9 `*.+x`), so a
     * `git clean -xdf` or branch switch empties it; the missing binary
     * then failed INSIDE this popen and 2>/dev/null threw the only clue
     * away. find_board_session() just returned 0, the projector published
     * no_session=1 with an empty canvas_raw, and the board rendered blank
     * - indistinguishable from "the 2D/3D view is broken". Check the
     * binary up front and say so plainly on stderr. */
    {
        char peer_bin[PATH_MAX];
        snprintf(peer_bin, sizeof(peer_bin),
                 "%s/&.widgits/board-viewer/ops/+x/ledger_peers.+x", house);
        if (access(peer_bin, X_OK) != 0) {
            fprintf(stderr,
                    "pchq_board_projector: %s is MISSING - no board session can be\n"
                    "  discovered, so canvas_raw stays empty and the board view will be\n"
                    "  BLANK. This is not a rendering bug. Build it with:\n"
                    "    cd <house>/&.widgits/board-viewer && sh scripts/build.sh\n",
                    peer_bin);
        }
    }
    snprintf(cmd, sizeof(cmd),
             "PRISC_PROJECT_ROOT='%s' '%s/&.widgits/board-viewer/ops/+x/ledger_peers.+x' widget 2>/dev/null",
             static_root, house);
#endif
    FILE *pf = popen(cmd, "r");
    if (!pf) return 0;

    char want[256];
    snprintf(want, sizeof(want), "board-viewer:%s", host_id);
    /* 2026-12-20 (owner: "the engine needs a fix"): an EXTRA editor window (PCHQ_PKG = <app>/instances/<sid>, made by the app's open_board.sh) registers its engine session as
     * board-viewer:<sid>, but every projector asked for board-viewer:<host id>, so a second window latched onto the FIRST window's engine and showed its picture. When PCHQ_PKG sits in a
     * folder named `instances`, look for that instance's own session. Any other board (PCHQ_PKG unset or not under instances) keeps the old name. */
    {
        const char *ip = getenv("PCHQ_PKG");
        if (ip && ip[0]) {
            char ipc[PATH_MAX]; snprintf(ipc, sizeof(ipc), "%s", ip);
            size_t n = strlen(ipc); while (n > 1 && ipc[n - 1] == '/') ipc[--n] = '\0';
            char *base = strrchr(ipc, '/');
            if (base && base > ipc) {
                *base++ = '\0';
                char *par = strrchr(ipc, '/'); par = par ? par + 1 : ipc;
                if (!strcmp(par, "instances") && base[0]) snprintf(want, sizeof(want), "board-viewer:%s", base);
            }
        }
    }
    char line[1024];
    int found = 0;
    while (fgets(line, sizeof(line), pf)) {
        line[strcspn(line, "\r\n")] = '\0';
        char *save = NULL;
        char *sess_tok = strtok_r(line, "|", &save);
        strtok_r(NULL, "|", &save);
        strtok_r(NULL, "|", &save);
        char *proj_tok = strtok_r(NULL, "|", &save);
        if (proj_tok && sess_tok && strcmp(proj_tok, want) == 0) {
            /* ledger_peers keeps a row ONLINE as long as its PID lives,
             * but a hard-killed test can leave the wrapper bash alive
             * with its session dir already rm -rf'd. A session whose dir
             * is gone must NOT be reported - it makes canvas_raw point
             * at a missing .raw = blank window. Keep scanning for a
             * newer, real one. */
            struct stat sst;
            if (stat(sess_tok, &sst) == 0 && S_ISDIR(sst.st_mode)) {
                snprintf(out, outsz, "%s", sess_tok);
                found = 1;
                break;
            }
        }
    }
    pclose(pf);
    return found;
}

#ifndef PRJ_WIN32
/* SELF-HEAL: A WINDOW WITH NO ENGINE STARTS ONE (2026-12-28, owner: "why is rpg-edit emojio board stuck on loading? never should happen").
 * What happened: the editor's engine is registered as OWNED by its window. The window died (around 13:34), the registry correctly ended the engine (13:36:39, "owner is
 * gone"), and the window that came back was started WITHOUT the launcher (open_pchq_board.sh is the only thing that started an engine), so it sat on `loading...` for ever:
 * this projector found no session and published no_session=1, nothing more. Now it does something about it: when no live session has been found for HEAL_AFTER_S seconds it
 * starts the engine the way the launcher's start_engine() does (`PCHQ_ENGINE_MODE=1 [PCHQ_PKG=<data>] PCHQ_FOCUS_PROJECT_ROOT=<data> sh piececraft-hq/button.sh run <data>`), through
 * the registry funnel kh_spawn.sh and OWNED BY THIS WINDOW (the same ownership the launcher gives it: window gone, engine ended; the next window heals again), log kept in
 * /tmp/pchq-engine-<instance>.log. Guards, all cheap: nothing at all while a session exists; not while an engine launch is already running (the launcher's own engine_up pgrep) or
 * its start lock is held; not on a busy machine (cpu_admit_op, hq-cpu-safety section 13); at most one try per HEAL_EVERY_S and HEAL_MAX tries per window life. Cost when healthy: zero. */
#define HEAL_AFTER_S 12
#define HEAL_EVERY_S 90
#define HEAL_MAX 3
static void heal_engine(const char *house, const char *host_id, int have) {
    static time_t since = 0, last_try = 0; static int tries = 0; time_t now = time(NULL);
    if (have) { since = 0; return; }
    if (!since) { since = now; return; }
    if (now - since < HEAL_AFTER_S || tries >= HEAL_MAX || (last_try && now - last_try < HEAL_EVERY_S)) return;
    char data[PATH_MAX], pkg[PATH_MAX], btn[PATH_MAX], cmd[PATH_MAX * 4];
    snprintf(data, sizeof(data), "%s", host_root(house, host_id));
    snprintf(pkg, sizeof(pkg), "%s/@.apps/piececraft-hq", house);
    snprintf(btn, sizeof(btn), "%s/button.sh", pkg);
    if (access(btn, R_OK) != 0 || access(data, F_OK) != 0) { tries = HEAL_MAX; return; }   /* nothing to start it with: say nothing more */
    const char *inst = strrchr(data, '/'); inst = inst ? inst + 1 : data;
    last_try = now;
    snprintf(cmd, sizeof(cmd), "pgrep -f 'piececraft-hq/button.sh run(-widget)? [^ ]*/%s( |$)' >/dev/null 2>&1", inst);
    if (system(cmd) == 0) return;                                   /* an engine launch is already running: let it finish (not a try) */
    snprintf(cmd, sizeof(cmd), "'%s/&.widgits/_shared-lib/ops/+x/cpu_admit_op.+x' '%s' check pchq_engine_heal >/dev/null 2>&1", house, house);
    if (access(house, F_OK) == 0 && system(cmd) != 0) return;     /* busy machine: ask again in HEAL_EVERY_S (not a try) */
    char lock[PATH_MAX]; snprintf(lock, sizeof(lock), "%s/pieces/system/.engine-start.lock", data);
    if (mkdir(lock, 0755) != 0) return;                             /* the launcher holds the start lock */
    tries++;
    fprintf(stderr, "pchq_board_projector: no engine session for %ds (instance %s): starting one (try %d of %d), log /tmp/pchq-engine-%s.log\n", (int)(now - since), inst, tries, HEAL_MAX, inst);
    int same = (strcmp(data, pkg) == 0);
    snprintf(cmd, sizeof(cmd),
             "KH_ROLE=engine KH_APP='%s' sh '%s/&.widgits/_shared-lib/kh_spawn.sh' '%s' %d pchq-engine -- sh -c "
             "'exec env PCHQ_ENGINE_MODE=1 %s PCHQ_FOCUS_PROJECT_ROOT=\"$1\" sh \"$2\" run \"$1\" >>\"/tmp/pchq-engine-%s.log\" 2>&1' heal '%s' '%s' >/dev/null 2>&1",
             inst, house, house, (int)getppid(), same ? "" : "PCHQ_PKG=\"$1\"", inst, data, btn);
    if (system(cmd) != 0) fprintf(stderr, "pchq_board_projector: the engine start command failed\n");
    rmdir(lock);                                                    /* the launcher's own pgrep guard (a running wrapper) now stops a second start */
}
#endif

/* 2026-11-08 the book label shows the book's DISPLAY name: the `GAME | title | <name>` row of <house>/@.apps/<id>/game.pdl (Teropoly), else the folder id (which stays the identifier everywhere else). A pure data lookup, no per-game code; an id with a slash or `..` is never opened. */
static void book_display(const char *house, const char *id, char *out, size_t cap) {
    snprintf(out, cap, "%s", id); if (!id[0] || strchr(id, '/') || strstr(id, "..")) return;
    char p[PATH_MAX]; snprintf(p, sizeof p, "%s/@.apps/%s/game.pdl", house, id); FILE *f = fopen(p, "r");
    if (!f) { char bk[PATH_MAX]; if (bp_book_dir("/nonexistent", house, id, bk, sizeof bk)) { snprintf(p, sizeof p, "%s/game.pdl", bk); f = fopen(p, "r"); } }   /* a book with no app of its own (tsots, doom ...): its own game.pdl, found by the shared locator */
    if (!f) return; char ln[512];
    while (fgets(ln, sizeof ln, f)) {
        char *c = ln; while (*c == ' ') c++; if (strncmp(c, "GAME", 4)) continue; char *a = strchr(c, '|'); if (!a) continue; char *b = strchr(a + 1, '|'); if (!b) continue;
        char key[32]; snprintf(key, sizeof key, "%.*s", (int)(b - a - 1), a + 1); char *k = key; while (*k == ' ') k++; char *e = k + strlen(k); while (e > k && e[-1] == ' ') *--e = 0; if (strcmp(k, "title")) continue;
        char *v = b + 1; while (*v == ' ') v++; e = v + strlen(v); while (e > v && (e[-1] == '\n' || e[-1] == '\r' || e[-1] == ' ')) *--e = 0; if (v[0]) snprintf(out, cap, "%s", v); break;
    }
    fclose(f);
}
/* quad_compose - the Shift+P 2x2 view (bv_state view_quad, bv_menu_input.c; owner's Doom hangar request 2026-12-01).
 * One RGBA frame of w*h pixels is built from two RGBA frames of the same size: pane a = the 3D frame (top-left) and pane b = the
 * flat 2D frame (top-right), each 2x2-averaged down to (w/2)x(h/2). Pane c (bottom-left) = the HUD text and pane d (bottom-right) = the
 * play state text (quad_text_panes). Writes <out>.tmp then renames, so the window never reads a half-written frame. Returns 0, or -1 when a
 * source is missing or short. Cost: two reads and one write of w*h*4 bytes (1116x401: about 1.8 MB each), called only when a source changed. */
/* Panes c and d (Shift+P step 3): text. The font is the house's own 8x16 ASCII bitmap, pieces/registry/fonts/ascii/<code>/glyph.txt
 * ('#' = on), the same files bv_render_3d.c reads; each glyph is loaded once per process. Every value is READ, never written:
 * bv_state.txt (focused_project_root, selector_x/y, current_z, possessed_id) and the desk's play_state.txt (the ledger projection). */
#define QG_W 8
#define QG_H 16
#define QG_MON 8
static unsigned char g_qg[95][QG_H];           /* ASCII 32..126, one byte per row, bit 7 = leftmost column */
static int g_qg_tried[95];
static char g_qps_scan_map[64], g_qps_found[PATH_MAX];   /* the play_state scan runs once per map name, then its answer is re-checked */
static void quad_glyph_load(const char *root, int ch) {
    int gi = ch - 32;
    if (gi < 0 || gi >= 95 || g_qg_tried[gi]) return;
    g_qg_tried[gi] = 1;
    char path[PATH_MAX]; snprintf(path, sizeof(path), "%s/pieces/registry/fonts/ascii/%d/glyph.txt", root, ch);
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[64];
    for (int r = 0; r < QG_H && fgets(line, sizeof(line), f); r++) {
        unsigned char bits = 0;
        for (int c = 0; c < QG_W && line[c] && line[c] != '\n'; c++) if (line[c] == '#') bits |= (unsigned char)(0x80 >> c);
        g_qg[gi][r] = bits;
    }
    fclose(f);
}
static void quad_text(const char *root, unsigned char *o, int w, int h, int x0, int y0, int maxc, const char *s) {
    for (int i = 0; s[i] && i < maxc; i++) {
        unsigned char ch = (unsigned char)s[i];
        if (ch < 32 || ch > 126) ch = '?';
        quad_glyph_load(root, ch);
        int gi = ch - 32;
        for (int r = 0; r < QG_H; r++) {
            int y = y0 + r; if (y < 0 || y >= h) continue;
            for (int c = 0; c < QG_W; c++) {
                if (!(g_qg[gi][r] & (0x80 >> c))) continue;
                int x = x0 + i * QG_W + c; if (x < 0 || x >= w) continue;
                unsigned char *p = o + ((size_t)y * w + x) * 4; p[0] = 255; p[1] = 230; p[2] = 80; p[3] = 255;
            }
        }
    }
}
/* open() rather than fopen(): the projector's change tracking wraps fopen/stat/access, and a 240-desk probe must not be tracked. */
static int quad_exists(const char *p) { int fd = open(p, O_RDONLY); if (fd < 0) return 0; close(fd); return 1; }
/* The desk's play_state.txt on the current map: the world's desk_id when it has one, else the map's one desk that has one. */
static int quad_play_path(const char *root, char *out, size_t n) {
    char wst[PATH_MAX], map[64] = "", desk[64] = "", mdir[PATH_MAX], p[PATH_MAX];
    snprintf(wst, sizeof(wst), "%s/pieces/world_01/state.txt", root);
    read_kv(wst, "map_id", map, sizeof(map));
    read_kv(wst, "desk_id", desk, sizeof(desk));
    if (!map[0] || strchr(map, '/')) return 0;
    snprintf(mdir, sizeof(mdir), "%s", bp_dir(root, map));
    if (desk[0] && !strchr(desk, '/')) {
        snprintf(p, sizeof(p), "%s/%s/play_state.txt", mdir, desk);
        if (quad_exists(p)) { snprintf(out, n, "%s", p); return 1; }
    }
    if (!strcmp(g_qps_scan_map, map)) {
        if (g_qps_found[0] && quad_exists(g_qps_found)) { snprintf(out, n, "%s", g_qps_found); return 1; }
        return 0;
    }
    snprintf(g_qps_scan_map, sizeof(g_qps_scan_map), "%s", map);
    g_qps_found[0] = '\0';
    DIR *d = opendir(mdir);
    if (!d) return 0;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        snprintf(p, sizeof(p), "%s/%s/play_state.txt", mdir, e->d_name);
        if (quad_exists(p)) { snprintf(g_qps_found, sizeof(g_qps_found), "%s", p); break; }
    }
    closedir(d);
    if (!g_qps_found[0]) return 0;
    snprintf(out, n, "%s", g_qps_found); return 1;
}
static const char *qdv(const char *s) { return s[0] ? s : "-"; }
/* Panes c (bottom-left, HUD) and d (bottom-right, play state): text rows of the bottom half, below the divider (rows hh-1, hh). */
static void quad_text_panes(const char *root, unsigned char *o, int w, int h, int hw, int hh) {
    char ps[PATH_MAX] = "", line[1024];
    int have_ps = quad_play_path(root, ps, sizeof(ps));
    char px[32] = "", py[32] = "", status[32] = "", hp[32] = "", ammo[32] = "", turns[32] = "", sdir[16] = "", slen[16] = "";
    /* possession and the xelector's z: the xelector's own state (bv_compose_frame.c reads possessed_id from the same file) */
    char poss[64] = "", z[16] = "", xs[PATH_MAX];
    snprintf(xs, sizeof(xs), "%s/pieces/xelector_01/state.txt", root);
    read_kv(xs, "possessed_id", poss, sizeof(poss));
    read_kv(xs, "pos_z", z, sizeof(z));
    char dname[64] = "";
    if (have_ps) {
        read_kv(ps, "pos_x", px, sizeof(px)); read_kv(ps, "pos_y", py, sizeof(py));
        read_kv(ps, "status", status, sizeof(status)); read_kv(ps, "hp", hp, sizeof(hp));
        read_kv(ps, "ammo", ammo, sizeof(ammo)); read_kv(ps, "turns", turns, sizeof(turns));
        read_kv(ps, "shot_dir", sdir, sizeof(sdir)); read_kv(ps, "shot_len", slen, sizeof(slen));
        char *sl = strrchr(ps, '/'); if (sl) { *sl = '\0'; char *s2 = strrchr(ps, '/'); if (s2) snprintf(dname, sizeof(dname), "%s", s2 + 1); *sl = '/'; }
    }
    static char mid[QG_MON][32], mst[QG_MON][24], mx[QG_MON][16], my[QG_MON][16], mhp[QG_MON][16];
    int nm = 0;
    if (have_ps) {
        FILE *f = fopen(ps, "r");
        if (f) {
            while (fgets(line, sizeof(line), f)) {
                line[strcspn(line, "\r\n")] = '\0';
                if (strncmp(line, "mon.", 4)) continue;
                char *dot = strchr(line + 4, '.'), *eq = strchr(line, '=');
                if (!dot || !eq || eq < dot) continue;
                size_t il = (size_t)(dot - (line + 4));
                if (il == 0 || il >= sizeof(mid[0])) continue;
                char id[32]; memcpy(id, line + 4, il); id[il] = '\0';
                int k = -1;
                for (int i = 0; i < nm; i++) if (!strcmp(mid[i], id)) { k = i; break; }
                if (k < 0) {
                    if (nm >= QG_MON) continue;
                    k = nm++; snprintf(mid[k], sizeof(mid[k]), "%s", id);
                    mst[k][0] = mx[k][0] = my[k][0] = mhp[k][0] = '\0';
                }
                const char *field = dot + 1, *val = eq + 1;
                if (!strncmp(field, "state=", 6)) snprintf(mst[k], sizeof(mst[k]), "%s", val);
                else if (!strncmp(field, "x=", 2)) snprintf(mx[k], sizeof(mx[k]), "%s", val);
                else if (!strncmp(field, "y=", 2)) snprintf(my[k], sizeof(my[k]), "%s", val);
                else if (!strncmp(field, "hp=", 3)) snprintf(mhp[k], sizeof(mhp[k]), "%s", val);
            }
            fclose(f);
        }
    }
    struct timespec ts; clock_gettime(CLOCK_REALTIME, &ts);
    struct tm tmv;
#ifdef PRJ_WIN32
    localtime_s(&tmv, &ts.tv_sec);   /* REAL WIN FIX 2026-12-18: MinGW's CRT has localtime_s, not localtime_r under strict c11 */
#else
    localtime_r(&ts.tv_sec, &tmv);
#endif
    char ftime[32]; snprintf(ftime, sizeof(ftime), "%02d:%02d:%02d.%03ld", tmv.tm_hour, tmv.tm_min, tmv.tm_sec, ts.tv_nsec / 1000000L);
    int y0 = hh + 1 + 4, step = QG_H + 2;
    char cl[8][96]; int nc = 0;
    snprintf(cl[nc++], 96, "HUD pos x=%s y=%s", qdv(px), qdv(py));
    snprintf(cl[nc++], 96, "poss %s  z=%s", qdv(poss), qdv(z));
    snprintf(cl[nc++], 96, "frame %s", ftime);
    snprintf(cl[nc++], 96, "status=%s hp=%s ammo=%s turns=%s", qdv(status), qdv(hp), qdv(ammo), qdv(turns));
    int cmax = (hw - 4) / QG_W;
    for (int i = 0; i < nc && y0 + i * step + QG_H <= h; i++) quad_text(root, o, w, h, 4, y0 + i * step, cmax, cl[i]);
    int dx0 = hw + 1 + 4, dmax = (w - dx0 - 4) / QG_W;
    char dl[QG_MON + 3][96]; int nd = 0;
    if (have_ps) snprintf(dl[nd++], 96, "play state %s", dname[0] ? dname : "?");
    else snprintf(dl[nd++], 96, "no play_state.txt on this map");
    for (int i = 0; i < nm && nd < QG_MON + 2; i++)
        snprintf(dl[nd++], 96, "mon.%s state=%s x=%s y=%s hp=%s", mid[i], qdv(mst[i]), qdv(mx[i]), qdv(my[i]), qdv(mhp[i]));
    snprintf(dl[nd++], 96, "shot_dir=%s shot_len=%s", qdv(sdir), qdv(slen));
    for (int i = 0; i < nd && y0 + i * step + QG_H <= h; i++) quad_text(root, o, w, h, dx0, y0 + i * step, dmax, dl[i]);
}
static int quad_compose(const char *p3d, const char *p2d, const char *out, int w, int h, const char *st_path) {
    if (w < 4 || h < 4 || w > 8192 || h > 8192) return -1;
    size_t n = (size_t)w * (size_t)h * 4;
    unsigned char *a = malloc(n), *b = malloc(n), *o = malloc(n);
    int ok = (a && b && o);
    if (ok) { FILE *f = fopen(p3d, "rb"); ok = f && fread(a, 1, n, f) == n; if (f) fclose(f); }
    if (ok) { FILE *f = fopen(p2d, "rb"); ok = f && fread(b, 1, n, f) == n; if (f) fclose(f); }
    if (ok) {
        int hw = w / 2, hh = h / 2;
        for (size_t i = 0; i < n; i += 4) { o[i] = 24; o[i + 1] = 24; o[i + 2] = 28; o[i + 3] = 255; }
        for (int py = 0; py < hh; py++) for (int px = 0; px < hw; px++) {
            for (int pane = 0; pane < 2; pane++) {
                const unsigned char *src = pane ? b : a;
                int ox = pane ? hw : 0;
                const unsigned char *p00 = src + ((size_t)(py * 2) * w + (size_t)(px * 2)) * 4;
                const unsigned char *p01 = p00 + 4, *p10 = p00 + (size_t)w * 4, *p11 = p10 + 4;
                unsigned char *d = o + ((size_t)py * w + (size_t)(ox + px)) * 4;
                for (int c = 0; c < 3; c++) d[c] = (unsigned char)((p00[c] + p01[c] + p10[c] + p11[c] + 2) / 4);
                d[3] = 255;
            }
        }
        for (int y = 0; y < h; y++) for (int dx = 0; dx < 2; dx++) {   /* 2 px black divider between the columns */
            int x = hw - 1 + dx; if (x < w) { unsigned char *d = o + ((size_t)y * w + x) * 4; d[0] = d[1] = d[2] = 0; d[3] = 255; } }
        for (int x = 0; x < w; x++) for (int dy = 0; dy < 2; dy++) {   /* and between the rows */
            int y = hh - 1 + dy; if (y < h) { unsigned char *d = o + ((size_t)y * w + x) * 4; d[0] = d[1] = d[2] = 0; d[3] = 255; } }
        char root[PATH_MAX] = "";
        read_kv(st_path, "focused_project_root", root, sizeof(root));
        quad_text_panes(root, o, w, h, hw, hh);   /* panes c and d (text, read-only) */
        char tmp[PATH_MAX + 8]; snprintf(tmp, sizeof(tmp), "%s.tmp", out);
        FILE *g = fopen(tmp, "wb");
        ok = g && fwrite(o, 1, n, g) == n; if (g) fclose(g);
        if (ok) ok = rename(tmp, out) == 0;
    }
    free(a); free(b); free(o);
    return ok ? 0 : -1;
}

/* FEED PER WINDOW (2026-12-21, owner: the sidebar and its feed are specific per board window, not shared): a window whose state folder holds feed_sync.pdl (rows `FEEDS | <folder of per-book feeds>`, `SHARED | <fallback folder>`, `WORLD | <this window's world_01/state.txt>`) gets its own copy of game_ui.txt and stamps_ui.txt here, taken from FEEDS/<the book this window shows>/ or, when that game has no per-book feed yet, from SHARED. The window's vars= reads the copy, so two windows on two books keep their own bars. Data only: no game name in this file. */
static int fs_read(const char *p, char *b, size_t cap) { FILE *f = fopen(p, "r"); if (!f) return -1; size_t n = fread(b, 1, cap - 1, f); int more = fgetc(f) != EOF; fclose(f); b[n] = 0; return more ? -2 : (int)n; }
static void feed_sync(const char *state_dir) {
    char cfg[PATH_MAX + 32], cb[4096], feeds[PATH_MAX] = "", shared[PATH_MAX] = "", world[PATH_MAX] = "", book[96] = "";
    snprintf(cfg, sizeof cfg, "%s/feed_sync.pdl", state_dir); if (fs_read(cfg, cb, sizeof cb) < 0) return;
    for (char *l = strtok(cb, "\n"); l; l = strtok(NULL, "\n")) { char *a = strchr(l, '|'); if (!a) continue; char *v = a + 1; while (*v == ' ') v++; char *e = v + strlen(v); while (e > v && (e[-1] == ' ' || e[-1] == '\r')) *--e = 0;
        if (!strncmp(l, "FEEDS", 5)) snprintf(feeds, sizeof feeds, "%s", v); else if (!strncmp(l, "SHARED", 6)) snprintf(shared, sizeof shared, "%s", v); else if (!strncmp(l, "WORLD", 5)) snprintf(world, sizeof world, "%s", v); }
    /* PICK rows (2026-12-21, D256 option B; the projector stays generic): `PICK | <dst name> | <source path with %v> | <flag file 1> | <flag file 2> | <default value>`. The value is the first word found in flag file 1, else flag file 2, else the default; %v in the source path becomes that word and the source is copied to <state dir>/<dst name> (compared first, written atomically). A window uses it to follow ITS OWN switch (rpg-edit-hq: its chat mode -> state/chat_ui.txt). A missing source leaves the old copy alone. */
    { char pb[4096]; if (fs_read(cfg, pb, sizeof pb) >= -2) for (char *l = strtok(pb, "\n"); l; l = strtok(NULL, "\n")) {
        if (strncmp(l, "PICK", 4)) continue;
        char *f[8]; int nf = 0; for (char *p = l;;) { char *b = strchr(p, '|'); if (b) *b = 0; while (*p == ' ') p++; char *e = p + strlen(p); while (e > p && (e[-1] == ' ' || e[-1] == '\r')) *--e = 0; if (nf < 8) f[nf++] = p; if (!b) break; p = b + 1; }
        if (nf < 6 || strchr(f[1], '/') || !f[1][0]) continue;
        char val[40] = ""; for (int k = 3; k < 5 && !val[0]; k++) { char fb[128]; if (fs_read(f[k], fb, sizeof fb) >= 0) { fb[strcspn(fb, "\r\n")] = 0; int ok = fb[0] != 0; for (char *c = fb; *c; c++) if (!((*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9') || *c == '_' || *c == '-')) ok = 0; if (ok) snprintf(val, sizeof val, "%.39s", fb); } }
        if (!val[0]) snprintf(val, sizeof val, "%.39s", f[5]);
        char *pv = strstr(f[2], "%v"); if (!pv) continue;
        char src[PATH_MAX + 160], dst[PATH_MAX + 96]; snprintf(src, sizeof src, "%.*s%s%s", (int)(pv - f[2]), f[2], val, pv + 2); snprintf(dst, sizeof dst, "%s/%s", state_dir, f[1]);
        static char sb[65536], db[65536]; int n = fs_read(src, sb, sizeof sb); if (n < 0) continue; if (n == -2) n = (int)strlen(sb);
        int m = fs_read(dst, db, sizeof db); if (m == -2) m = (int)strlen(db); if (m == n && !memcmp(sb, db, (size_t)n)) continue;
        char tmp[PATH_MAX + 120]; snprintf(tmp, sizeof tmp, "%s.tmp", dst); FILE *w = fopen(tmp, "w"); if (!w) continue; fwrite(sb, 1, (size_t)n, w); fclose(w); rename(tmp, dst); } }
    if (!feeds[0] || !shared[0]) return;
    if (world[0]) { char wb[2048]; if (fs_read(world, wb, sizeof wb) >= -2) for (char *l = strtok(wb, "\n"); l; l = strtok(NULL, "\n")) if (!strncmp(l, "map_id=", 7)) snprintf(book, sizeof book, "%.90s", l + 7); }
    for (const char *c = book; *c; c++) if (!((*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9') || *c == '_' || *c == '-')) { book[0] = 0; break; }
    static const char *names[3] = { "game_ui.txt", "stamps_ui.txt", "portals_ui.txt" };   /* D281 (2026-12-23): the Doom teleport portals bar */
    for (int i = 0; i < 3; i++) {
        char src[PATH_MAX + 160], dst[PATH_MAX + 64]; static char sb[65536], db[65536];
        snprintf(src, sizeof src, "%s/%s/%s", feeds, book, names[i]); int n = book[0] ? fs_read(src, sb, sizeof sb) : -1;
        if (n < 0) { snprintf(src, sizeof src, "%s/%s", shared, names[i]); n = fs_read(src, sb, sizeof sb); }
        if (n < 0) continue;      /* -2 = longer than the buffer: the first 64 KB are used */
        if (n == -2) n = (int)strlen(sb);
        snprintf(dst, sizeof dst, "%s/%s", state_dir, names[i]); int m = fs_read(dst, db, sizeof db); if (m == -2) m = (int)strlen(db);
        if (m == n && !memcmp(sb, db, (size_t)n)) continue;
        char tmp[PATH_MAX + 80]; snprintf(tmp, sizeof tmp, "%s.tmp", dst); FILE *w = fopen(tmp, "w"); if (!w) continue; fwrite(sb, 1, (size_t)n, w); fclose(w); rename(tmp, dst);
    }
}
int main(int argc, char **argv) {
    if (argc == 4 && !strcmp(argv[1], "--book-label")) { char d[80]; book_display(argv[2], argv[3], d, sizeof d); printf("book:%s\n", d); return 0; }   /* test mode: the label a book would get (see harness case book_label) */
    /* 2026-10-02, real live catch (board window went BLACK): the board
     * template spawns us as
     *   <module src=".../pchq_board_projector.+x" args="piececraft-hq"/>
     * so the module runner hands us argv[1]="piececraft-hq" - a BARE ID,
     * not a path. This parser blindly took argv[1] as `house`, so house
     * became the relative string "piececraft-hq", static_root resolved to
     * "piececraft-hq/@.apps/piececraft-hq", the ledger_peers popen path
     * did not exist, and find_board_session() silently returned 0 ->
     * no_session=1 with an EMPTY canvas_raw -> the canvas blits nothing
     * and the board is black. Only a hand-run projector with real paths
     * ever worked, which is why this looked like a rendering bug.
     *
     * Disambiguate instead of guessing: a value containing '/', or one
     * that names an existing directory, is a PATH; anything else is the
     * host id. Keeps all three historical spawn forms working. */
    const char *a1 = (argc > 1 && argv[1][0]) ? argv[1] : NULL;
    const char *host_from_a1 = (a1 && !strchr(a1, '/')) ? a1 : NULL;

    const char *house = (a1 && !host_from_a1) ? a1
                      : (getenv("KHTPM_HOUSE") ? getenv("KHTPM_HOUSE") : ".");
    const char *pkg = (argc > 2 && argv[2][0] && strchr(argv[2], '/')) ? argv[2]
                    : (getenv("KHTPM_PKG") ? getenv("KHTPM_PKG") : ".");
    const char *host_id = (argc > 3 && argv[3][0]) ? argv[3]
                        : host_from_a1 ? host_from_a1 : "piececraft-hq";
    g_board_pkg = pkg;

    char out_path[PATH_MAX], tmp_path[PATH_MAX], menu_path[PATH_MAX];
#ifdef PRJ_WIN32
    char state_dir[PATH_MAX];
    snprintf(state_dir, sizeof(state_dir), "%s/state", pkg);
    ensure_dir(pkg);
    ensure_dir(state_dir);
    snprintf(out_path, sizeof(out_path), "%s/ui.txt", state_dir);
    snprintf(tmp_path, sizeof(tmp_path), "%s/ui.txt.tmp", state_dir);
    snprintf(menu_path, sizeof(menu_path), "%s/menu.txt", state_dir);
#else
    snprintf(out_path, sizeof(out_path), "%s/state/ui.txt", pkg);
    snprintf(tmp_path, sizeof(tmp_path), "%s/state/ui.txt.tmp", pkg);
    snprintf(menu_path, sizeof(menu_path), "%s/state/menu.txt", pkg);
    { char cmd[PATH_MAX + 32]; snprintf(cmd, sizeof(cmd), "mkdir -p '%s/state'", pkg);
      int r = system(cmd); (void)r; }
#endif

    static char ui[UIBUF], last[UIBUF];
    last[0] = '\0';

    /* Session discovery is a popen() of a whole binary (ledger_peers.+x)
     * - it was run EVERY 300ms loop, forever, per board window. The
     * board-viewer session dir almost never changes: discover it once,
     * then only re-scan when we don't have one or the cached dir has
     * disappeared (session ended). */
    static char bv_cache[PATH_MAX] = "";
#ifdef PRJ_WIN32
    static time_t bv_last_scan = 0;
#endif

    long long last_full_ms = 0; unsigned long n_build = 0, n_skip = 0; const char *want_stats = getenv("PCHQ_PROJ_STATS");
    for (;;) {
        { char fsd[PATH_MAX]; snprintf(fsd, sizeof fsd, "%s/state", pkg); feed_sync(fsd); }      /* FEED PER WINDOW: this window's own copy of the game feed (a no-op without state/feed_sync.pdl) */
#ifndef PRJ_WIN32
        {   struct timespec tsn; clock_gettime(CLOCK_MONOTONIC, &tsn); long long nowm = (long long)tsn.tv_sec * 1000LL + tsn.tv_nsec / 1000000;
            if (g_ntr > 0 && !g_tr_over && nowm - last_full_ms < PRJ_FULL_MS && !tr_changed()) { n_skip++; usleep(300000); continue; }      /* nothing it reads changed: same ui, no rebuild */
            last_full_ms = nowm; tr_reset(); g_tracking = 1; n_build++;
            if (want_stats && (n_build + n_skip) % 50 == 0) fprintf(stderr, "projector: builds=%lu skips=%lu tracked=%d\n", n_build, n_skip, g_ntr); }
#endif
        char bv[PATH_MAX] = "";
        int have;
        {
            struct stat cst;
            /* REAL BUG FIX 2026-10-02 (Windows, live: opening one pc-hq board
             * spawned an unbounded stream of shell processes). bv_cache was
             * only ever assigned on the SUCCESS path, so every iteration that
             * found nothing re-entered find_board_session() -> popen() of
             * ledger_peers - ~3.3x/second forever. The cache above this comment
             * was added precisely to stop that, but it can only engage once a
             * session EXISTS, and on a machine with no board-viewer session it
             * never does - so the exact pathology it was written to prevent
             * came straight back. Rate-limit the rescan instead: identical
             * behaviour whenever a session is present (still zero rescans), and
             * when there is none it drops to one probe per RESCAN window. */
#ifdef PRJ_WIN32
            time_t now = time(NULL);
            if (bv_cache[0] && stat(bv_cache, &cst) == 0 && S_ISDIR(cst.st_mode)) {
                snprintf(bv, sizeof(bv), "%s", bv_cache);
                have = 1;
            } else if (now - bv_last_scan >= PCHQ_BV_RESCAN_SEC) {
                have = find_board_session(house, host_id, bv, sizeof(bv));
                snprintf(bv_cache, sizeof(bv_cache), "%s", have ? bv : "");
                bv_last_scan = now;
            } else {
                have = 0;
            }
#else
            /* 2026-11-22 IN: ON FIX (D117): at launch this projector can start BEFORE its own engine session registers; the ledger then still names the LATEST
             * earlier session of the same project (a leaked one from a previous take whose directory still exists), the cache pinned it for ever, and every click
             * (In:, keys, File) went to a dead session: `In: off` never turned ON. So for the first PCHQ_BV_SETTLE_S seconds the cache is re-checked every
             * PCHQ_BV_RECHECK_S seconds and follows the ledger when it now names another live session. Cost: at most 24 popen of ledger_peers per window life. */
            static time_t t_first = 0, t_check = 0; time_t tnow = time(NULL); if (!t_first) t_first = tnow;
            int recheck = bv_cache[0] && tnow - t_first < PCHQ_BV_SETTLE_S && tnow - t_check >= PCHQ_BV_RECHECK_S;
            if (bv_cache[0] && !recheck && stat(bv_cache, &cst) == 0 && S_ISDIR(cst.st_mode)) {
                snprintf(bv, sizeof(bv), "%s", bv_cache);
                have = 1;
            } else {
                if (recheck) t_check = tnow;
                have = find_board_session(house, host_id, bv, sizeof(bv));
                if (have || !recheck) snprintf(bv_cache, sizeof(bv_cache), "%s", have ? bv : "");
                else { snprintf(bv, sizeof(bv), "%s", bv_cache); have = 1; }
            }
#endif
        }

#ifndef PRJ_WIN32
        heal_engine(house, host_id, have);   /* no engine session for HEAL_AFTER_S seconds: start one (see heal_engine) */
#endif
        char raw[PATH_MAX] = "", typing[PATH_MAX] = "", h1[PATH_MAX] = "", h2[PATH_MAX] = "";
        if (have) {
            write_window_minimized_flag(bv, renderer_says_minimized(house));
            /* Pick the canvas source by render_mode (bv_state.txt):
             *   render_mode==1 -> rgb_frame_3d_overlay.raw  (bv_render_3d
             *       raymarch, no chrome - the khtpm window draws its own
             *       toolbar)
             *   render_mode==0 -> rgb_frame_2d.raw  (bv_render_2d, the
             *       flat RPG-Maker-style tile grid - PCHQ-2D-TILE-VIEW.md.
             *       Chrome-free by construction; replaces the old
             *       rgb_frame.raw / chtpm_rgb_render text-chrome hack.)
             * Fallback to whichever exists so the canvas is never blank. */
            char st_path[PATH_MAX], overlay[PATH_MAX], flat2d[PATH_MAX];
            snprintf(st_path, sizeof(st_path), "%s/pieces/system/bv_state.txt", bv);
            snprintf(overlay, sizeof(overlay), "%s/pieces/display/rgb_frame_3d_overlay.raw", bv);
            snprintf(flat2d,  sizeof(flat2d),  "%s/pieces/display/rgb_frame_2d.raw", bv);
            char rm[8] = ""; read_kv(st_path, "render_mode", rm, sizeof(rm));
            /* REAL FIX 2026-09-15, direct live request ("we wanted to
             * add a 5th [camera mode] for side scroll") - render_mode
             * ==2 (the new side-scroll slice) is flat/2D, same
             * bv_render_2d pipeline as mode 0, NOT the 3D overlay - the
             * old "any nonzero value means 3D" default would have
             * misrouted it to rgb_frame_3d_overlay.raw, which mode 2
             * never writes. */
            int rm_val = atoi(rm);
            int mode3d = (rm[0] == '\0') ? 1 : (rm_val == 1);
            struct stat so, sc;
            int have_o = (stat(overlay, &so) == 0 && so.st_size > 0);
            int have_c = (stat(flat2d,  &sc) == 0 && sc.st_size > 0);
            { static char seen2d[PATH_MAX];   /* a 2D board that has shown its flat picture once keeps pointing at it while it is being replaced: never the stale 3D one in between */
              if (have_c) snprintf(seen2d, sizeof(seen2d), "%s", flat2d); else if (!mode3d && !strcmp(seen2d, flat2d)) have_c = 1; }
            if (mode3d && have_o)       snprintf(raw, sizeof(raw), "%s", overlay);
            else if (!mode3d && have_c) snprintf(raw, sizeof(raw), "%s", flat2d);
            else if (have_o)            snprintf(raw, sizeof(raw), "%s", overlay);
            else                       snprintf(raw, sizeof(raw), "%s", flat2d);
            /* Shift+P 2x2 view (bv_state view_quad): the window shows one composed frame, pane a = 3D, pane b = flat (quad_compose above).
             * Same size as the 3D overlay (its receipt holds overlay_w/overlay_h). A failed compose keeps the normal canvas choice above. */
            {
                char vq[8] = "";
                read_kv(st_path, "view_quad", vq, sizeof(vq));
                if (atoi(vq) == 1 && have_o && have_c) {
                    char quadp[PATH_MAX], rec3[PATH_MAX], ws[16] = "", hs[16] = "";
                    snprintf(quadp, sizeof(quadp), "%s/pieces/display/rgb_frame_quad.raw", bv);
                    snprintf(rec3, sizeof(rec3), "%s/pieces/display/rgb_frame_3d_overlay.receipt.txt", bv);
                    read_kv(rec3, "overlay_w", ws, sizeof(ws));
                    read_kv(rec3, "overlay_h", hs, sizeof(hs));
                    if (quad_compose(overlay, flat2d, quadp, atoi(ws), atoi(hs), st_path) == 0) snprintf(raw, sizeof(raw), "%s", quadp);
                }
            }
            snprintf(typing, sizeof(typing), "%s/pieces/display/active_gui_is_typing.txt", bv);
            /* REAL FIX 2026-09-04 (live debug: relayed keys landed in
             * player_app/history.txt - confirmed via direct byte-level
             * test - but the camera never moved). Root cause: THIS
             * session's actual live board-viewer engine is
             * pal/main_module.pal, interpreted by prisc+x (confirmed
             * via `ps` - a real process for every session, not the
             * older chtpm_parser.c poll loop pchq_append_key() was
             * modeled on). Its own camera loop
             * (`read_history pieces/apps/player_app/interact_relay.txt
             * x2, x1`) reads bare-decimal keys from a DIFFERENT file -
             * player_app/interact_relay.txt, not history.txt - see
             * &.widgits/board-viewer/pal/main_module.pal and
             * &.widgits/_shared-lib/system/prisc+x.c's own
             * OP_READ_HISTORY handler for the exact read format (same
             * bare-decimal-int convention khtpm already writes, just
             * the wrong filename). h2 (keyboard/history.txt) is left
             * unchanged - chtpm_parser_pal's own separate UI-menu
             * overlay process (board_viewer.chtpm's INTERACT toggle,
             * confirmed live via active_gui_is_typing.txt) still reads
             * that one; camera and UI-menu are two independent
             * consumers of two independent files. */
            snprintf(h1, sizeof(h1), "%s/pieces/apps/player_app/interact_relay.txt", bv);
            snprintf(h2, sizeof(h2), "%s/pieces/keyboard/history.txt", bv);
        }
        int interact = have && file_has_nonzero(typing);
        char engine_label[72] = "Engine: -", engine_class[16] = "";      /* D154: shown first in the toolbar; red (engine-off) when the daemon is gone */
        if (have) { int es = pchq_engine_state(bv); if (es == 1) snprintf(engine_label, sizeof engine_label, "Engine: ON"); else if (es == 0) { snprintf(engine_label, sizeof engine_label, "ENGINE OFF - keys will not work"); snprintf(engine_class, sizeof engine_class, "engine-off"); } else snprintf(engine_label, sizeof engine_label, "Engine: on demand"); }
        /* Each board window has its own pid (board_window.pid). The header Engine cell shows it so two boards are not both a generic name. */
        {
            char pp[PATH_MAX], pline[32] = "";
            snprintf(pp, sizeof pp, "%s/pieces/system/board_window.pid", host_root(house, host_id));
            FILE *pf = fopen(pp, "r");
            if (pf) { if (fgets(pline, sizeof pline, pf)) { int wpid = atoi(pline); if (wpid > 1) { char tmp[72]; snprintf(tmp, sizeof tmp, "%s #%d", engine_label, wpid); snprintf(engine_label, sizeof engine_label, "%s", tmp); } } fclose(pf); }
        }
#if !defined(PRJ_WIN32) && !defined(PCHQ_NO_ESC_FIRST)
        {   /* D117 (2026-11-22): ESC BACKS OUT ONE LEVEL on every board of this projector (owner 2026-11-05; petslike_core publishes it for its boards): while the xelector holds a possession, publish
             * <board>/state/esc_first.txt = 57 ('9', the release key) ONCE per possession; khtpm_core_render sends it for the next Esc and deletes the file, so the first Esc releases, the second leaves In.
             * Once per possession (last_pub) so a release in flight never re-arms a second 9 (which would possess again). */
            static char last_pub[64] = ""; char xp[PATH_MAX], poss[64] = "", ef[PATH_MAX];
            snprintf(xp, sizeof xp, "%s/pieces/xelector_01/state.txt", host_root(house, host_id)); read_kv(xp, "possessed_id", poss, sizeof poss);
            int held = interact && poss[0] && strcmp(poss, "none") != 0;
            snprintf(ef, sizeof ef, "%s/state/esc_first.txt", pkg);
            if (held && strcmp(last_pub, poss) != 0) { FILE *ew = fopen(ef, "w"); if (ew) { fputs("57\n", ew); fclose(ew); } snprintf(last_pub, sizeof last_pub, "%s", poss); }
            else if (!held) { if (last_pub[0]) remove(ef); last_pub[0] = '\0'; }
        }
#endif

        /* board-viewer's own config (same keys run_pchq_board_mode read
         * via pchq_read_config_kv) - live under @.apps/<host>/ */
        char cfg[PATH_MAX], active_level[64] = "", active_board[64] = "";
        snprintf(cfg, sizeof(cfg), "%s/pieces/system/board_config.txt", host_root(house, host_id));
        read_kv(cfg, "active_board", active_board, sizeof(active_board));
        /* REAL FIX 2026-09-15, direct live report ("where did the
         * default game map go... it should be a 'default' folder
         * available in File menu") - active_level used to read
         * board_config.txt's own active_level key, which this same
         * session's file-hq/load-map fix stopped writing (confirmed
         * dead - nothing in the engine ever read it either). Left
         * stale here, this row highlighting would silently drift from
         * reality. The real, live-updated source is world_01/state.txt's
         * own map_id (the same field CONFIRM_START_MAP/pc_generate_
         * chunk.c actually write/read) - empty map_id means the flat/
         * procedural "default" world, not a named map. */
        char world_state_al[PATH_MAX];
        snprintf(world_state_al, sizeof(world_state_al), "%s/pieces/world_01/state.txt", host_root(house, host_id));
        read_kv(world_state_al, "map_id", active_level, sizeof(active_level));
        /* REAL FIX 2026-09-15, direct live report ("Desk dropdown shows
         * 'mineclonia sample' regardless of what's actually loaded") -
         * active_board had the exact same staleness bug as active_level
         * above (same dead board_config.txt key, never migrated when
         * active_level was fixed). The real, live source is the
         * currently-loaded project's own game.pdl (file=dir, desk=map
         * hierarchy) - project = map_id if set, else the real "default"
         * project (never a bare literal "default" string - that project
         * has its own real game.pdl too).
         *
         * REAL, NEW 2026-09-15 (2), direct live follow-up ("what if we
         * made a default desk 2... so i could validate desk switching
         * works") - the Desk dropdown used to always publish exactly
         * one fake row (n_desk_opts=1, hardcoded desk_1_label). Now
         * reads game.pdl's own real n_desks and desk_N_id/desk_N_label
         * rows and publishes all of them, with the CURRENTLY active one
         * (world_01/state.txt's own live desk_id, same convention as
         * map_id) marked pchq-menu-active - a real, clickable list
         * instead of a static label. */
        char active_desk_id[64] = "";
        read_kv(world_state_al, "desk_id", active_desk_id, sizeof(active_desk_id));
        if (!active_desk_id[0]) snprintf(active_desk_id, sizeof(active_desk_id), "desk1");
        char proj_id[64];
        snprintf(proj_id, sizeof(proj_id), "%s", active_level[0] ? active_level : "default");
        /* Books live in the instance data folder (PCHQ_PKG), not in the
         * board template directory the renderer passes as pkg. Scanning
         * pkg left n_file_opts at the fixed head+tail (default, File
         * Explorer, default-legacy) and the page list at one fake desk. */
        char data_root[PATH_MAX];
        snprintf(data_root, sizeof(data_root), "%s", host_root(house, host_id));
        char game_pdl[PATH_MAX];
        { char bkd[PATH_MAX]; bp_book_dir(data_root, house, proj_id, bkd, sizeof bkd); snprintf(game_pdl, sizeof(game_pdl), "%s/game.pdl", bkd); }
        char proj_label[64] = "";
        read_pdl_kv(game_pdl, "label", proj_label, sizeof(proj_label));
        char n_desks_s[8] = "";
        read_pdl_kv(game_pdl, "n_desks", n_desks_s, sizeof(n_desks_s));
        int n_desks = n_desks_s[0] ? atoi(n_desks_s) : 1;
        if (n_desks < 1) n_desks = 1;
        if (n_desks > 128) n_desks = 128;   /* was 8 ("v1 cap"): a book such as TSOTS has 98 pages; the Desk dropdown scrolls when long */
        char cur_desk_label[64] = "";
        for (int di = 1; di <= n_desks; di++) {
            char k_id[32], k_lbl[32];
            snprintf(k_id, sizeof(k_id), "desk_%d_id", di);
            snprintf(k_lbl, sizeof(k_lbl), "desk_%d_label", di);
            char d_id[64] = "", d_lbl[64] = "";
            read_pdl_kv(game_pdl, k_id, d_id, sizeof(d_id));
            read_pdl_kv(game_pdl, k_lbl, d_lbl, sizeof(d_lbl));
            if (!d_id[0]) snprintf(d_id, sizeof(d_id), "desk%d", di);
            /* REAL FIX 2026-09-30, direct instruction ("FILE:DESK tb
             * headers are old before BOOK PAGE RENAME"): default
             * fallback label only, when game.pdl gives no desk_N_label
             * of its own - d_id/desk_N_id/the "desk" key names
             * themselves stay as-is, same precedent as everywhere else
             * this rename touches (khtpm_taskbar_manager.c, the two
             * pchq-board*.xhtpm tab labels). */
            if (!d_lbl[0]) snprintf(d_lbl, sizeof(d_lbl), "Page %d", di);
            if (strcmp(d_id, active_desk_id) == 0)
                snprintf(cur_desk_label, sizeof(cur_desk_label), "%s", d_lbl);
        }
        if (proj_label[0] && cur_desk_label[0])
            snprintf(active_board, sizeof(active_board), "%s - %s", proj_label, cur_desk_label);
        else if (proj_label[0])
            snprintf(active_board, sizeof(active_board), "%s", proj_label);
        else
            snprintf(active_board, sizeof(active_board), "default-map-1");
        int is_legacy = (strcmp(active_level, "default-legacy") == 0);
        sanitize(active_board);

        char menu_open[16] = "";
        read_kv(menu_path, "open", menu_open, sizeof(menu_open));

        /* 2026-09-09, direct instruction ("time on display should show
         * clock time, not real time"): the toolbar clock is the GAME
         * clock (world_01/state.txt game_time_epoch_sec, the same value
         * bv_render_3d.c drives the sun/sky from), not the wall clock.
         * Falls back to "--:--" if the world file has no epoch yet. */
        char world_state[PATH_MAX], epoch_s[32] = "";
        snprintf(world_state, sizeof(world_state),
                 "%s/pieces/world_01/state.txt", host_root(house, host_id));
        read_kv(world_state, "game_time_epoch_sec", epoch_s, sizeof(epoch_s));
        char clock_s[8] = "--:--";
        if (epoch_s[0]) {
            long long ep = atoll(epoch_s);
            long long tod = ep % 86400; if (tod < 0) tod += 86400;
            snprintf(clock_s, sizeof(clock_s), "%02lld:%02lld",
                     tod / 3600, (tod % 3600) / 60);
        }

        /* REAL FIX 2026-09-15, direct live correction ("i think it
         * thinks player means 'player of entity' it actually is player
         * control for game start stop... its the same yes [as PLAY-
         * MODE-ENTITY-HARNESS-DESIGN.md's own Play Mode]") - the
         * position-readback this comment used to describe was the
         * WRONG read of the original 2026-09-04 stub note; replaced
         * with the real thing: the same house-wide Play Mode flag the
         * desktop taskbar's own "8.player" menu already toggles
         * (#.desktop/khtpm_play_mode.state.txt, `mode=on|off`) -
         * that design doc's own §2 says pc-hq needs exactly this
         * button added. pchq_board_action.sh's own `player` verb
         * flips this same file; this just reads it back for display. */
        char pm_path[PATH_MAX];
        snprintf(pm_path, sizeof(pm_path), "%s/#.desktop/khtpm_play_mode.state.txt", house);
        char pm_mode[16] = "";
        read_kv(pm_path, "mode", pm_mode, sizeof(pm_mode));
        char player_label[32];
        char playtest_label[24];
        /* play-test = `mode=on` plus a second line `playtest=1` in the same file (PLAY-MODES-AND-MAP-ACCESS-DESIGN.md); label TEST, and the dropdown row's own label */
        char pm_pt[16] = "";
        read_kv(pm_path, "playtest", pm_pt, sizeof(pm_pt));
        int is_playtest = strcmp(pm_mode, "on") == 0 && strcmp(pm_pt, "1") == 0;
        snprintf(player_label, sizeof(player_label), "Player: %s",
                 is_playtest ? "TEST" : (strcmp(pm_mode, "on") == 0 ? "ON" : "OFF"));
        snprintf(playtest_label, sizeof(playtest_label), "play-test: %s", is_playtest ? "ON" : "OFF");
        char book_label[80], page_label[80];
        char own_page[64];
        snprintf(own_page, sizeof(own_page), "%s",
                 cur_desk_label[0] ? cur_desk_label : active_desk_id);
        /* The board's own map and desk, even after Synch retargets the
         * labels. Taskbar Synch reads this to know which pc-hq was open. */
        {
            char lastp[PATH_MAX];
            snprintf(lastp, sizeof(lastp), "%s/#.desktop/last_pchq_book_page.txt", house);
            FILE *lf = fopen(lastp, "w");
            if (lf) {
                fprintf(lf, "book=%s\npage=%s\n", proj_id, own_page);
                fclose(lf);
            }
        }
        { char bd[80]; book_display(house, proj_id, bd, sizeof bd); snprintf(book_label, sizeof(book_label), "book:%s", bd); }
        snprintf(page_label, sizeof(page_label), "page:%s", own_page);
        /* Player > Synch writes this from the same session.pdl the
         * taskbar reads. While it exists, both bars show one book and page. */
        {
            char ob[PATH_MAX], ob_book[80] = "", ob_page[80] = "";
            snprintf(ob, sizeof(ob),
                     "%s/pieces/display/open_book_page.txt", host_root(house, host_id));
            read_kv(ob, "book", ob_book, sizeof(ob_book));
            read_kv(ob, "page", ob_page, sizeof(ob_page));
            char ob_src[32] = "";
            read_kv(ob, "source", ob_src, sizeof(ob_src));
            /* source=board is a later pick inside pc-hq. The name
             * stays on this board's own map. source=desk shows the
             * book and page Synch wrote. A later desk switch does
             * not move them until the next Synch. */
            if (strcmp(ob_src, "board") != 0 && ob_book[0] && ob_page[0]) {
                { char bd[80]; book_display(house, ob_book, bd, sizeof bd); snprintf(book_label, sizeof(book_label), "book:%s", bd); }
                snprintf(page_label, sizeof(page_label), "page:%s", ob_page);
            }
        }
        sanitize(book_label);
        sanitize(page_label);
        /* The 3D pane raymarches only when a key arrives or
         * bv_screen_changed.txt grows. The bar already follows
         * world_01. A book or page change appends one byte so the
         * pane reloads that desk. The first sample only remembers
         * the labels, so a projector start does not redraw. */
        {
            static char held_book[80] = "", held_page[80] = "";
            static int held_init = 0;
            if (have && bv[0] && held_init &&
                (strcmp(held_book, book_label) != 0 || strcmp(held_page, page_label) != 0)) {
                char mk[PATH_MAX];
                snprintf(mk, sizeof(mk), "%s/pieces/display/bv_screen_changed.txt", bv);
                FILE *mf = fopen(mk, "a");
                if (mf) { fputc('B', mf); fclose(mf); }
            }
            if (have && bv[0]) {
                int changed = !held_init || strcmp(held_book, book_label) != 0 || strcmp(held_page, page_label) != 0;
                snprintf(held_book, sizeof(held_book), "%s", book_label);
                snprintf(held_page, sizeof(held_page), "%s", page_label);
                held_init = 1;
                /* the hooks get the book and page as ARGUMENTS (not by reading ui.txt, which this tick has not written yet) */
                if (changed) run_page_hooks(house, pkg, strncmp(book_label, "book:", 5) == 0 ? book_label + 5 : book_label, strncmp(page_label, "page:", 5) == 0 ? page_label + 5 : page_label);
            }
        }

        size_t off = 0;
        off += (size_t)snprintf(ui + off, UIBUF - off,
            "bv_session=%s\ncanvas_raw=%s\nno_session=%s\n"
            "bv_h1=%s\nbv_h2=%s\ninteract_class=%s\ninteract_armed=%d\n"
            "interact_label=%s\nclock=%s\nplayer_label=%s\nplaytest_label=%s\n"
            "book_label=%s\npage_label=%s\nengine_label=%s\nengine_class=%s\n"
            "menu_open=%s\nfile_menu_open=%s\ndesk_menu_open=%s\n",
            bv, raw, have ? "" : "1",
            h1, h2, interact ? "interact-active" : "", interact ? 1 : 0,
            interact ? "ON" : "off", clock_s, player_label, playtest_label,
            book_label, page_label, engine_label, engine_class,
            menu_open,
            strcmp(menu_open, "file") == 0 ? "1" : "",
            strcmp(menu_open, "desk") == 0 ? "1" : "");

        /* File menu = the books on disk (owner 2026-10-09: a new book must appear without a code change). Fixed head: "default" (the
         * always-available way back to the flat starting world, 2026-09-15) and Open File Explorer; then EVERY folder under
         * pieces/system/maps/ that has a game.pdl (except "default"), sorted by folder name, labelled "<icon> <label>" from its own
         * game.pdl GAME rows (folder name when there is no label); fixed tail: default-legacy. Verb load-map, arg = the folder name. */
        {
            static char book_ids[64][64];
            int n_books = bp_list_books(data_root, house, book_ids, 64);   /* the instance's own books, every app's books and the pc-hq store (pchq_book_path.c) */
            for (int bi = 1; bi < n_books; bi++) {          /* insertion sort: stable menu order, no qsort needed */
                char tmp[64]; snprintf(tmp, sizeof(tmp), "%s", book_ids[bi]);
                int bj = bi - 1;
                while (bj >= 0 && strcmp(book_ids[bj], tmp) > 0) { snprintf(book_ids[bj + 1], sizeof(book_ids[0]), "%s", book_ids[bj]); bj--; }
                snprintf(book_ids[bj + 1], sizeof(book_ids[0]), "%s", tmp);
            }
            size_t off_fn = off;                            /* n_file_opts is patched in once the books are counted */
            off += (size_t)snprintf(ui + off, UIBUF - off, "n_file_opts=000\n");
            /* Book search (D163): cli_io bk-search, target_id tb-book, key `tb-book`. With text typed only the BOOK rows whose label contains it are published (the fixed head/tail rows are dropped); book_first_id is the first match (what Enter opens); book_none=no books match when nothing matches. */
            char book_q_lc[64] = "", book_first_id[64] = "", book_none[32] = "";
            search_query(pkg, "tb-book", book_q_lc, sizeof(book_q_lc));
            int nf = 0;
            if (!book_q_lc[0]) {
                off += (size_t)snprintf(ui + off, UIBUF - off,
                    "f_0_label=\xF0\x9F\x95\xB9\xEF\xB8\x8F default\nf_0_verb=load-map\nf_0_arg=default\nf_0_active=%s\n"
                "f_1_label=Open File Explorer\nf_1_verb=file-hq\nf_1_arg=\nf_1_active=\n",
                    active_level[0] ? "" : "pchq-menu-active");
                nf = 2;
            }
            for (int bi = 0; bi < n_books; bi++) {
                char gp[PATH_MAX], bkd[PATH_MAX], icon[32] = "", lbl[64] = "", full[112];
                bp_book_dir(data_root, house, book_ids[bi], bkd, sizeof bkd); snprintf(gp, sizeof(gp), "%s/game.pdl", bkd);
                read_pdl_kv(gp, "icon", icon, sizeof(icon));
                read_pdl_kv(gp, "label", lbl, sizeof(lbl));
                if (!lbl[0] || strcmp(lbl, "RPG-Pet") == 0) snprintf(lbl, sizeof(lbl), "%s", book_ids[bi]);
                if (icon[0]) snprintf(full, sizeof(full), "%s %s", icon, lbl); else snprintf(full, sizeof(full), "%s", lbl);
                sanitize(full);
                if (!search_hit(full, book_q_lc)) continue;
                if (!book_first_id[0] && book_q_lc[0]) snprintf(book_first_id, sizeof(book_first_id), "%s", book_ids[bi]);   /* empty text: Enter opens nothing (a stray Enter must not switch books) */
                off += (size_t)snprintf(ui + off, UIBUF - off,
                    "f_%d_label=%s\nf_%d_verb=load-map\nf_%d_arg=%s\nf_%d_active=%s\n",
                    nf, full, nf, nf, book_ids[bi], nf,
                    strcmp(active_level, book_ids[bi]) == 0 ? "pchq-menu-active" : "");
                nf++;
            }
            if (!book_q_lc[0]) {
                off += (size_t)snprintf(ui + off, UIBUF - off,
                    "f_%d_label=default-legacy\nf_%d_verb=file\nf_%d_arg=1\nf_%d_active=%s\n",
                    nf, nf, nf, nf, is_legacy ? "pchq-menu-active" : "");
                nf++;
            }
            if (book_q_lc[0] && !book_first_id[0]) snprintf(book_none, sizeof(book_none), "no books match");
            off += (size_t)snprintf(ui + off, UIBUF - off, "book_first_id=%s\nbook_none=%s\n", book_first_id, book_none);
            { char cnt[16]; snprintf(cnt, sizeof(cnt), "%03d", nf > 999 ? 999 : nf); memcpy(ui + off_fn + strlen("n_file_opts="), cnt, 3); }
        }

        /* REAL, NEW 2026-09-15 (2) - real, per-desk rows (was always
         * exactly one fake row). Re-reads game.pdl's desk_N_id/
         * desk_N_label rows (same n_desks computed above) so every
         * declared desk shows up as its own clickable row. */
        /* Desk search: the Desk dropdown's search field (cli_io dm-search, target_id tb-desk) is live-synced by the renderer to
         * <pkg>/cli_io_state.txt as `tb-desk=<typed text>` on every keystroke. Only desks whose label contains that text
         * (case-insensitive) are published, so the dropdown narrows as the owner types; empty = the full list. desk_first_id
         * (the first match) is what the field's Enter action opens. */
        char desk_q_lc[64] = "", desk_first_id[64] = "";
        search_query(pkg, "tb-desk", desk_q_lc, sizeof(desk_q_lc));
        size_t off_n = off;                              /* n_desk_opts is written after the matches are counted */
        off += (size_t)snprintf(ui + off, UIBUF - off, "n_desk_opts=000\n");
        int n_shown = 0;
        for (int di = 1; di <= n_desks; di++) {
            char k_id[32], k_lbl[32];
            snprintf(k_id, sizeof(k_id), "desk_%d_id", di);
            snprintf(k_lbl, sizeof(k_lbl), "desk_%d_label", di);
            char d_id[64] = "", d_lbl[64] = "";
            read_pdl_kv(game_pdl, k_id, d_id, sizeof(d_id));
            read_pdl_kv(game_pdl, k_lbl, d_lbl, sizeof(d_lbl));
            if (!d_id[0]) snprintf(d_id, sizeof(d_id), "desk%d", di);
            if (!d_lbl[0]) snprintf(d_lbl, sizeof(d_lbl), "Page %d", di);
            if (!search_hit(d_lbl, desk_q_lc)) continue;
            if (!n_shown) snprintf(desk_first_id, sizeof(desk_first_id), "%s", d_id);
            off += (size_t)snprintf(ui + off, UIBUF - off,
                "d_%d_id=%s\nd_%d_label=%s\nd_%d_active=%s\n",
                n_shown, d_id, n_shown, d_lbl, n_shown,
                strcmp(d_id, active_desk_id) == 0 ? "pchq-menu-active" : "");
            n_shown++;
        }
        { char cnt[16]; snprintf(cnt, sizeof(cnt), "%03d", n_shown > 999 ? 999 : n_shown); memcpy(ui + off_n + strlen("n_desk_opts="), cnt, 3); }
        off += (size_t)snprintf(ui + off, UIBUF - off, "desk_first_id=%s\n", desk_first_id);

        /* MILESTONE C - the <footer> entities bar */
        {
            char host_app[PATH_MAX], pdl[PATH_MAX];
            snprintf(host_app, sizeof(host_app), "%s", host_root(house, host_id));
            snprintf(pdl, sizeof(pdl), "%s/pieces/system/pchq.pdl", host_app);
            int ebar = read_pdl_opt(pdl, "entities_bar", 0);
            off = emit_entities(ui, off, house, host_app, ebar);
            off = append_entity_sprites(ui, off, house, host_app);
            off = emit_agents(ui, off, house);
        }

        if (strcmp(ui, last) != 0) {
            FILE *w = fopen(tmp_path, "w");
            if (w) { fputs(ui, w); fclose(w); rename(tmp_path, out_path); }
            snprintf(last, sizeof(last), "%s", ui);
        }
#ifndef PRJ_WIN32
        g_tracking = 0;
#endif
        usleep(300000);
    }
    return 0;
}
