/* page_camera_hook_op.c - a page opens on its own first camera (owner 2026-12-21: "we will start with a zoom in on mothra base").
 *   page_camera_hook_op <house> <book> <page> [--wait SEC] [--dry]
 * Run by the editor as a page_change hook (rpg-edit-hq/board/page_hooks.pdl row; the projector runs it with the window's PCHQ_PKG in the environment). For every other page it does nothing and exits 0.
 * A page opts in with <house>/@.apps/<book>/<book>-pchq/pieces/system/maps/<book>/<page>/camera.pdl:
 *     GLOBE  | <N> | <R>                      the page grid width and the ball radius (default 200 and 92)
 *     FOLLOW | <piece id> | <height> | <yaw> | <pitch> | <pan_x> | <pan_y> | <pan_z>      (see page_camera_op)
 * and the piece ledger next to it (pieces.pdl, written by place_piece_op). Steps: read the GLOBE row; find THIS window's engine session (PCHQ_PKG: <app>/instances/<id> or <app>/<app>-pchq, the session name is
 * `bv_session=` in <that window's board folder>/state/ui.txt); run  <book>/ops/+x/page_camera_op.+x plan  to get `shot x y yaw pitch pan_x pan_y pan_z level`; run the camera director
 * (&.widgits/board-viewer/tools/+x/camdir_op.+x shot <session> ...) once. The engine session may not exist yet when a page opens, so the hook FORKS one short child that waits up to --wait seconds (default 120, one
 * check a second) for bv_session and its bv_state.txt, applies the shot once and exits; the parent returns at once (it must not hold up the projector). --dry prints the plan line and the session and does nothing else
 * (no fork). Never writes a file itself; camdir_op writes the camera keys. Judge: jobs/page_camera_hook_judge.txt.
 * Build: gcc -std=gnu11 -O2 -Wall -Wextra -o ops/+x/page_camera_hook_op.+x ops/page_camera_hook_op.c */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define PB 4352

static int exists(const char *p) {
    struct stat s;
    return stat(p, &s) == 0;
}
static int kv(const char *file, const char *key, char *out, size_t cap) {
    out[0] = 0;
    FILE *f = fopen(file, "r");
    if (!f) {
        return 0;
    }
    char ln[1024];
    size_t kl = strlen(key);
    while (fgets(ln, sizeof ln, f)) {
        if (!strncmp(ln, key, kl) && ln[kl] == '=') {
            snprintf(out, cap, "%s", ln + kl + 1);
            out[strcspn(out, "\r\n")] = 0;
            fclose(f);
            return out[0] != 0;
        }
    }
    fclose(f);
    return 0;
}
/* the engine session of the window that ran this hook; 1 and `out` set, or 0 */
static int window_session(char *out, size_t cap) {
    const char *pkg = getenv("PCHQ_PKG");
    char ui[PB];
    if (!pkg || !*pkg) {
        return 0;
    }
    if (strstr(pkg, "/instances/")) {
        snprintf(ui, sizeof ui, "%s/board/state/ui.txt", pkg);
    } else {
        char up[PB];
        snprintf(up, sizeof up, "%s", pkg);
        char *sl = strrchr(up, '/');
        if (!sl) {
            return 0;
        }
        *sl = 0;
        snprintf(ui, sizeof ui, "%s/board/state/ui.txt", up);
    }
    return kv(ui, "bv_session", out, cap);
}
/* SHOT row (2026-12-22, owner: Doom should open framed like the planets): a page whose camera.pdl has  SHOT | x | y | yaw | pitch | pan_x | pan_y | pan_z | level  opens on that camera, with no piece and no
 * ledger (the FOLLOW path needs both). Eight numbers become the plan line  shot x y yaw pitch pan_x pan_y pan_z level  that camdir_op takes. Returns 1 when a well-formed row was found. */
static int shot_row(const char *cam, char *out, size_t cap) {
    FILE *f = fopen(cam, "r");
    if (!f) {
        return 0;
    }
    char ln[512];
    int ok = 0;
    while (!ok && fgets(ln, sizeof ln, f)) {
        double v[8];
        if (!strncmp(ln, "SHOT", 4) && sscanf(ln, "SHOT | %lf | %lf | %lf | %lf | %lf | %lf | %lf | %lf", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7]) == 8) {
            snprintf(out, cap, "shot %g %g %g %g %g %g %g %g", v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7]);
            ok = 1;
        }
    }
    fclose(f);
    return ok;
}
/* POV row (2026-12-23, owner: "i always want the camera to start as the play pov, on the ground with the player"): `POV | 1` in camera.pdl makes the page open in FIRST PERSON (2 third, 3 free, 4 bird), by sending the house POV key (D152: y u i o) to this window's own session after the shot framed the start cell. Returns the key or 0. */
static char pov_key(const char *cam) {
    FILE *f = fopen(cam, "r");
    if (!f) return 0;
    char ln[256], k = 0;
    while (!k && fgets(ln, sizeof ln, f)) {
        int n;
        if (!strncmp(ln, "POV", 3) && sscanf(ln, "POV | %d", &n) == 1 && n >= 1 && n <= 4) k = "yuio"[n - 1];
    }
    fclose(f);
    return k;
}
/* POSSESS row (2026-12-23, owner: the arrows must move the player; a fresh window had nothing possessed so they moved nothing): `POSSESS | <piece id>` in camera.pdl makes the page open with that token possessed (Doom: rig:asa, the marine). The hook presses the house next-possess key `]` through bv_keys until this window's xelector state says possessed_id=<id> (at most 8 presses, state re-read after each), so it works whatever order the rigs cycle in (the marine is the THIRD press in the hangar). Returns 1 and the id, or 0. */
static int possess_row(const char *cam, char *out, size_t cap) {
    FILE *f = fopen(cam, "r");
    if (!f) return 0;
    char ln[256];
    int ok = 0;
    while (!ok && fgets(ln, sizeof ln, f)) {
        char id[128];
        if (!strncmp(ln, "POSSESS", 7) && sscanf(ln, "POSSESS | %127[^ \t\r\n|]", id) == 1) { snprintf(out, cap, "%s", id); ok = 1; }
    }
    fclose(f);
    return ok;
}
/* YAW row (2026-12-23, owner: copy CoD/Halo/MGSV: you spawn FACING the open space): `YAW | <degrees>` in camera.pdl; the first-person key resets the yaw to the page default, so the hook turns the camera afterwards with the engine own yaw keys (q = -10, e = +10 per press, the shorter way round). Returns -1 when the row is absent. */
static int yaw_row(const char *cam) {
    FILE *f = fopen(cam, "r");
    if (!f) return -1;
    char ln[256];
    int n = -1, v;
    while (n < 0 && fgets(ln, sizeof ln, f)) if (!strncmp(ln, "YAW", 3) && sscanf(ln, "YAW | %d", &v) == 1 && v >= 0 && v < 360) n = v;
    fclose(f);
    return n;
}
/* XLEVEL row (2026-12-23, owner: "do something that makes sense to fix that 3rd person showing the bottom of the map"): `XLEVEL | <n>` in camera.pdl = the cursor height above the page floor (the HUD z). The third-person camera follows the cursor height: a window whose saved cursor sat at pos_z 0 on a page whose floor is 16 put the eye 16 levels UNDER the floor (the view showed the underside of the map). The hook presses the engine level keys x (up) and z (down) until pos_z = floor_z + n; no state is edited by hand. -9999 = no row. */
static int xlevel_row(const char *cam) {
    FILE *f = fopen(cam, "r");
    if (!f) return -9999;
    char ln[256];
    int n = -9999, v;
    while (n == -9999 && fgets(ln, sizeof ln, f)) if (!strncmp(ln, "XLEVEL", 6) && sscanf(ln, "XLEVEL | %d", &v) == 1 && v >= -50 && v <= 50) n = v;
    fclose(f);
    return n;
}
/* TP rows (2026-12-23, owner: "idle: show the player, MGSV view"; copy CoD/Halo/MGSV): `TP | <key> | <value>` rows in camera.pdl set camera-config keys (tp_style, tp_distance, tp_height, tp_look_down_deg, tp_shoulder, fp_eye_height ...)
 * for THIS window only: they are written into <PCHQ_PKG>/pieces/system/arrow_config.txt, which the engine re-reads. The first time, the file is copied to arrow_config.hookbase.txt; EVERY page open then rebuilds the config from that
 * base plus this page's rows, so a page with no TP rows (or no camera.pdl at all) restores the window's own look. A hand edit of arrow_config.txt in the same window is overwritten by the base on the next page open. */
static int tp_apply(const char *pkg, const char *cam) {
    char cfg[PB], base[PB], tmp[PB], ln[512];
    snprintf(cfg, sizeof cfg, "%.900s/pieces/system/arrow_config.txt", pkg);
    snprintf(base, sizeof base, "%.900s/pieces/system/arrow_config.hookbase.txt", pkg);
    snprintf(tmp, sizeof tmp, "%.900s/pieces/system/arrow_config.txt.tp.tmp", pkg);
    char key[16][48], val[16][64];
    int n = 0;
    FILE *f = cam ? fopen(cam, "r") : NULL;
    if (f) {
        while (fgets(ln, sizeof ln, f) && n < 16)
            if (!strncmp(ln, "TP", 2) && sscanf(ln, "TP | %47[^ \t|] | %63[^ \t\r\n|]", key[n], val[n]) == 2) n++;
        fclose(f);
    }
    if (!exists(base)) {
        if (n == 0 || !exists(cfg)) return 0;      /* nothing to set and nothing to restore */
        FILE *a = fopen(cfg, "r"), *b = fopen(base, "w");
        if (!a || !b) { if (a) fclose(a); if (b) fclose(b); return 1; }
        while (fgets(ln, sizeof ln, a)) fputs(ln, b);
        fclose(a); fclose(b);
    }
    FILE *in = fopen(base, "r"), *out = fopen(tmp, "w");
    if (!in || !out) { if (in) fclose(in); if (out) fclose(out); return 1; }
    while (fgets(ln, sizeof ln, in)) {
        int drop = 0;
        for (int i = 0; i < n; i++) { size_t L = strlen(key[i]); if (!strncmp(ln, key[i], L) && ln[L] == '=') drop = 1; }
        if (!drop) fputs(ln, out);
    }
    for (int i = 0; i < n; i++) fprintf(out, "%s=%s\n", key[i], val[i]);
    fclose(in);
    if (fclose(out) != 0) { remove(tmp); return 1; }
    return rename(tmp, cfg) == 0 ? n : -1;   /* the number of TP rows applied (0 = restored or nothing), -1 = error */
}
/* LEVEL row: `LEVEL | n` = the camera height level to end at (the engine keys c = +1, v = -1); -999 when absent. */
static int level_row(const char *cam) {
    FILE *f = fopen(cam, "r");
    if (!f) return -999;
    char ln[256];
    int n = -999, v;
    while (n == -999 && fgets(ln, sizeof ln, f)) if (!strncmp(ln, "LEVEL", 5) && sscanf(ln, "LEVEL | %d", &v) == 1 && v >= -20 && v <= 40) n = v;
    fclose(f);
    return n;
}
static void send_key(const char *keys, const char *sess, const char *k) {
    pid_t p = fork();
    if (p == 0) { execl(keys, keys, sess, k, (char *)NULL); _exit(127); }
    int st = 0;
    if (p > 0) waitpid(p, &st, 0);
}
static int plan_line(const char *house, const char *book, const char *cam, const char *ledger, char *out, size_t cap) {
    char tool[PB], plan[PB], n[32] = "200", r[32] = "92", cmd[PB * 3];
    FILE *f = fopen(cam, "r");
    if (f) {
        char ln[512];
        while (fgets(ln, sizeof ln, f)) {
            if (!strncmp(ln, "GLOBE", 5)) {
                char a[64] = "", b[64] = "";
                if (sscanf(ln, "GLOBE | %63s | %63s", a, b) == 2) {
                    snprintf(n, sizeof n, "%s", a);
                    snprintf(r, sizeof r, "%s", b);
                }
            }
        }
        fclose(f);
    }
    snprintf(tool, sizeof tool, "%s/@.apps/%s/ops/+x/latlon_cell_op.+x", house, book);
    snprintf(plan, sizeof plan, "%s/@.apps/%s/ops/+x/page_camera_op.+x", house, book);
    if (!exists(plan) || !exists(tool)) {
        return 0;
    }
    snprintf(cmd, sizeof cmd, "'%s' plan '%s' '%s' '%s' '%s' '%s' 2>/dev/null", plan, cam, ledger, tool, n, r);
    FILE *p = popen(cmd, "r");
    if (!p) {
        return 0;
    }
    out[0] = 0;
    if (!fgets(out, (int)cap, p)) {
        out[0] = 0;
    }
    int rc = pclose(p);
    out[strcspn(out, "\r\n")] = 0;
    return rc == 0 && !strncmp(out, "shot ", 5);
}

/* The editor passes the book LABEL (game.pdl `GAME | title`, e.g. "Earth moth") as ${BOOK}, not its folder id (earth-moth). A folder named like the argument wins (it is already the id); otherwise the first book folder whose game.pdl title or name equals it (ignoring case) gives the id. */
static int resolve_book(const char *house, const char *arg, char *id, size_t cap) {
    char p[PB];
    snprintf(p, sizeof p, "%s/@.apps/%s", house, arg);
    if (exists(p)) {
        snprintf(id, cap, "%s", arg);
        return 1;
    }
    snprintf(p, sizeof p, "%s/@.apps", house);
    DIR *d = opendir(p);
    if (!d) {
        return 0;
    }
    struct dirent *e;
    int found = 0;
    while (!found && (e = readdir(d))) {
        if (e->d_name[0] == '.') {
            continue;
        }
        char gp[PB], ln[512];
        snprintf(gp, sizeof gp, "%s/@.apps/%s/game.pdl", house, e->d_name);
        FILE *f = fopen(gp, "r");
        if (!f) {
            continue;
        }
        while (!found && fgets(ln, sizeof ln, f)) {
            char k[64] = "", v[256] = "";
            if (sscanf(ln, "GAME | %63s | %255[^\r\n]", k, v) == 2 && (!strcmp(k, "title") || !strcmp(k, "name")) && !strcasecmp(v, arg)) {
                snprintf(id, cap, "%s", e->d_name);
                found = 1;
            }
        }
        fclose(f);
    }
    closedir(d);
    return found;
}

/* Take the page's POSSESS token and stand the cursor on the floor (XLEVEL): the same two steps the page-change hook ends with, and what a stamp PLACE needs after it rebuilds the desk (the rebuild resets possessed_id to none and the cursor level to 0; owner 2026-12-23: the camera must stay on the ledger marine). */
static void possess_and_level(const char *cam, const char *pkg, const char *sess, const char *keys) {
    char want[128];
    if (pkg && *pkg && possess_row(cam, want, sizeof want)) {
        char xel[PB], cur[128];
        snprintf(xel, sizeof xel, "%s/pieces/xelector_01/state.txt", pkg);
        for (int t = 0; t < 8; t++) {
            sleep(2);
            cur[0] = 0;
            kv(xel, "possessed_id", cur, sizeof cur);
            if (!strcmp(cur, want)) break;
            send_key(keys, sess, "]");
        }
    }
    int xl = xlevel_row(cam);
    if (pkg && *pkg && xl != -9999) {   /* put the cursor on the floor (closed loop on the engine level keys, at most 3 rounds) */
        char xel2[PB], man[PB], vb[64]; snprintf(xel2, sizeof xel2, "%s/pieces/xelector_01/state.txt", pkg); snprintf(man, sizeof man, "%s/pieces/system/board_manifest.txt", pkg);
        for (int round = 0; round < 3; round++) {
            vb[0] = 0; kv(man, "floor_z", vb, sizeof vb); int fz = atoi(vb); vb[0] = 0; kv(xel2, "pos_z", vb, sizeof vb); int pz = atoi(vb);
            int need = fz + xl - pz; if (need == 0 || !vb[0]) break;
            char burst[48]; int cnt = need > 0 ? need : -need; if (cnt > 40) cnt = 40; for (int i = 0; i < cnt; i++) burst[i] = need > 0 ? 'x' : 'z'; burst[cnt] = 0;
            send_key(keys, sess, burst); sleep(2 + cnt / 8);
        }
    }
}

/* Go on in the background: 1 in the process that goes on, 0 in the one that returns to the editor at once, -1 on failure. Linux forks. Windows has no fork, so the program starts itself once more with the same
 * arguments and a mark in its environment (2026-12-24); that copy does the first steps again, which only read, or write the same config. */
#ifdef _WIN32
#include <windows.h>
static int to_background(int argc, char **argv) {
    char exe[MAX_PATH * 4], cl[8192]; size_t n = 0; STARTUPINFOA si = { .cb = sizeof si }; PROCESS_INFORMATION pi;
    if (getenv("PAGE_CAMERA_WAITER")) { _putenv("PAGE_CAMERA_WAITER="); return 1; }
    if (!GetModuleFileNameA(NULL, exe, sizeof exe)) return -1;
    for (int i = 0; i < argc; i++) {
        const char *a = i ? argv[i] : exe;
        if (strchr(a, '"') || n + strlen(a) + 8 > sizeof cl) return -1;      /* no id, path or number here holds a quote */
        n += (size_t)sprintf(cl + n, "%s\"%s\"", i ? " " : "", a);
    }
    _putenv("PAGE_CAMERA_WAITER=1");
    int ok = CreateProcessA(exe, cl, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi);
    if (!ok) return -1;
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess); return 0;
}
#else
static int to_background(int argc, char **argv) { (void)argc; (void)argv; pid_t c = fork(); return c < 0 ? -1 : c == 0; }
#endif
int main(int argc, char **argv) {
    if (argc < 4) {
        fprintf(stderr, "usage: page_camera_hook_op <house> <book> <page> [--wait SEC] [--dry] [--possess-only]\n");
        return 2;
    }
    const char *house = argv[1], *page = argv[3];
    char book[128];
    if (!resolve_book(house, argv[2], book, sizeof book)) {
        return 0;   /* not a book we know: nothing to do */
    }
    int wait_s = 120, dry = 0, poss_only = 0;
    for (int i = 4; i < argc; i++) {
        if (!strcmp(argv[i], "--wait") && i + 1 < argc) {
            wait_s = atoi(argv[++i]);
        } else if (!strcmp(argv[i], "--dry")) {
            dry = 1;
        } else if (!strcmp(argv[i], "--possess-only")) {
            poss_only = 1;
        } else {
            fprintf(stderr, "page_camera_hook_op: unknown argument %s\n", argv[i]);
            return 2;
        }
    }
    char dir[PB], cam[PB], ledger[PB], line[256];
    snprintf(dir, sizeof dir, "%s/@.apps/%s/%s-pchq/pieces/system/maps/%s/%s", house, book, book, book, page);
    snprintf(cam, sizeof cam, "%s/camera.pdl", dir);
    if (!exists(cam)) {      /* the editor may pass the page LABEL ("E1M1 Hangar"): the folder id is that label lower-cased with underscores */
        char pid[128];
        size_t k = 0;
        for (const char *q = page; *q && *q != '(' && k + 1 < sizeof pid; q++) {   /* 2026-12-24: a label like "Interior Alpha (white walls)" is the desk id up to the bracket */
            pid[k++] = *q == ' ' ? '_' : (char)((*q >= 'A' && *q <= 'Z') ? *q + 32 : *q);
        }
        while (k > 0 && pid[k - 1] == '_') k--;
        pid[k] = 0;
        snprintf(dir, sizeof dir, "%s/@.apps/%s/%s-pchq/pieces/system/maps/%s/%s", house, book, book, book, pid);
        snprintf(cam, sizeof cam, "%s/camera.pdl", dir);
        snprintf(ledger, sizeof ledger, "%s/pieces.pdl", dir);
    }
    snprintf(ledger, sizeof ledger, "%s/pieces.pdl", dir);
    int tp_n = 0;
    { const char *tpk = getenv("PCHQ_PKG"); if (tpk && *tpk && !dry) { int r_ = tp_apply(tpk, exists(cam) ? cam : NULL); if (r_ > 0) tp_n = r_; } }   /* per window; also restores the base on pages without TP rows */
    if (!exists(cam)) {
        return 0;   /* this page has no first camera: nothing to do */
    }
    if (!shot_row(cam, line, sizeof line)) {      /* a plain SHOT row wins; otherwise the globe FOLLOW path (needs the piece ledger) */
        if (!exists(ledger)) {
            return 0;
        }
        if (!plan_line(house, book, cam, ledger, line, sizeof line)) {
            fprintf(stderr, "page_camera_hook_op: no plan for %s/%s\n", book, page);
            return 3;
        }
    }
    char sess[PB];
    if (dry) {
        printf("%s\nsession=%s\n", line, window_session(sess, sizeof sess) ? sess : "-");
        return 0;
    }
    int bg = to_background(argc, argv);
    if (bg != 1) {
        return bg < 0 ? 1 : 0;   /* the parent returns at once */
    }
    if (!freopen("/dev/null", "w", stdout) || !freopen("/dev/null", "w", stderr)) {
        _exit(126);
    }
    char state[PB];
    int ok = 0;
    for (int t = 0; t < wait_s && !ok; t++) {
        if (window_session(sess, sizeof sess)) {
            snprintf(state, sizeof state, "%s/pieces/system/bv_state.txt", sess);
            ok = exists(state);
        }
        if (!ok) {
            sleep(1);
        }
    }
    if (!ok) {
        _exit(4);
    }
    sleep(3);   /* let the engine finish its first frame so the shot is not overwritten by the page's own start camera */
    if (poss_only) {   /* a stamp PLACE rebuilt the desk: only re-take the marine and stand on the floor, no shot, no view key, no yaw */
        char kp[PB]; snprintf(kp, sizeof kp, "%s/&.widgits/board-viewer/tools/+x/bv_keys.+x", house);
        possess_and_level(cam, getenv("PCHQ_PKG"), sess, kp);
        _exit(0);
    }
    char *f[10];
    int k = 0;
    for (char *tok = strtok(line, " "); tok && k < 10; tok = strtok(NULL, " ")) {
        f[k++] = tok;
    }
    if (k != 9) {
        _exit(5);
    }
    char camdir[PB];
    snprintf(camdir, sizeof camdir, "%s/&.widgits/board-viewer/tools/+x/camdir_op.+x", house);
    char pk = pov_key(cam);
    if (!pk) {
        execl(camdir, camdir, "shot", sess, f[1], f[2], f[3], f[4], f[5], f[6], f[7], f[8], (char *)NULL);
        _exit(127);
    }
    pid_t g = fork();   /* POV page: frame the start cell first, then switch to the play view */
    if (g == 0) {
        execl(camdir, camdir, "shot", sess, f[1], f[2], f[3], f[4], f[5], f[6], f[7], f[8], (char *)NULL);
        _exit(127);
    }
    int wst = 0;
    if (g > 0) waitpid(g, &wst, 0);
    sleep(2);
    char keys[PB], ks[2] = { pk, 0 };
    snprintf(keys, sizeof keys, "%s/&.widgits/board-viewer/tools/+x/bv_keys.+x", house);
    send_key(keys, sess, ks);
    possess_and_level(cam, getenv("PCHQ_PKG"), sess, keys);
    int ty = yaw_row(cam);
    if (ty >= 0) {   /* closed loop: press up to 3 keys, wait, re-read the yaw (possession and the view key move it too), stop within 5 degrees; at most 16 rounds */
        char st[PB];
        snprintf(st, sizeof st, "%s/pieces/system/bv_state.txt", sess);
        for (int round = 0; round < 16; round++) {
            char cy[32] = "";
            sleep(1);
            kv(st, "cam_yaw", cy, sizeof cy);
            int d = ((ty - atoi(cy)) % 360 + 360) % 360;   /* clockwise degrees still to turn */
            if (d <= 5 || d >= 355) break;
            int steps = (d + 5) / 10, back = 0;
            if (steps > 18) { steps = 36 - steps; back = 1; }
            if (steps > 3) steps = 3;
            char ks2[4] = "";
            for (int i = 0; i < steps; i++) ks2[i] = back ? 'q' : 'e';
            send_key(keys, sess, ks2);
        }
    }
    int tl = level_row(cam);
    if (tl != -999) {   /* closed loop on cam_z_level, like the yaw: up to 3 keys a round, at most 12 rounds */
        char st[PB];
        snprintf(st, sizeof st, "%s/pieces/system/bv_state.txt", sess);
        for (int round = 0; round < 12; round++) {
            char cl[32] = "";
            sleep(1);
            kv(st, "cam_z_level", cl, sizeof cl);
            int d = tl - atoi(cl);
            if (d == 0) break;
            int steps = d < 0 ? -d : d;
            if (steps > 3) steps = 3;
            char ks3[4] = "";
            for (int i = 0; i < steps; i++) ks3[i] = d > 0 ? 'c' : 'v';
            send_key(keys, sess, ks3);
        }
    }
    if (tp_n > 0) {   /* the engine only re-evaluates the third-person camera after a camera key (measured 2026-12-23: the same TP rows gave an under-floor view hands-free and the right view after one c, v): one nudge up and back down */
        sleep(2);
        send_key(keys, sess, "c");
        sleep(2);
        send_key(keys, sess, "v");
    }
    _exit(0);
}
