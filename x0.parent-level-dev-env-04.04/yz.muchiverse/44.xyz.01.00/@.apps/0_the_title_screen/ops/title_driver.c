/* title_driver (2026-12-13): the HUMAN controller of the active clone on the Mothra Base page. Shape of rmmc_driver.c: tail the key relay, turn each key into the same ops a harness calls, write NO fact itself.
 *   title_driver <app_dir> <relay_file> [--desk <dir>] [--maps <dir>] [--keys <keys.pdl>] [--editor <editor app dir>] [--once] [--from-start] [--owner-pid N] [--poll-ms N]
 * relay_file = lines `<key> <ms>` (arrows 1000 left, 1001 right, 1002 up, 1003 down, space 32, Enter 13, letters by ascii: the editor appends them while a game token is possessed). A byte cursor starts at the END of the file
 * (history is never replayed) unless --from-start; --once reads from the start to the end and exits; the cursor lives in memory only (the relay is append-only INPUT, it decides nothing).
 * keys.pdl (default <app_dir>/keys.pdl, DATA):  KEY | code | left|right|up|down|enter     RULE | poll_ms | n     RULE | step_ms | n
 * For each key, in this order:  title_op where  (the ACTIVE clone and its ledger position; no clone = a message, nothing written)  ->  a clone with no POS yet is placed at `title_step <desk> spawn` (a POS ROW)  ->
 * title_step <desk> <x> <y> <action> decides the move (the RULE lives there: walls, heights, hotspots, geometry cells)  ->  a legal move is a POS row (title_op place)  ->  Enter beside a hotspot runs title_op act <clone> <arg>
 * (starts or finishes a mission, or "not yet"). Position, missions and tears are therefore LEDGER facts (state/clones.ledger, hash chained); nothing is kept in memory between keys.
 * PROJECTIONS (derived, safe to delete, rewritten only when their bytes change, temp + rename): <app_dir>/state/driver_feed.txt (clone, pos, hint, message) and <desk>/events.txt (one row that draws the clone: `x y r g b rig:asa 0 dir 0`, dir 0 up 1 right 2 down 3 left is UNVERIFIED against the engine).
 * Loop mode ends when --owner-pid is gone or on SIGTERM (the house rule: a process the house starts exits with its owner; register it with proc_reg_op when started for real).
 * Exit (--once): 0 all keys handled, 2 usage, 3 an op failed (ledger tampered or unreadable). Idle cost: a stat of the relay every poll_ms (default 100).
 * STEP WINDOW (2026-12-15): the optional row  RULE | step_ms | N  (default 0 = the old behaviour) applies to the four WALKING keys only (actions left, right, up, down). The relay already carries the milliseconds after the key on each line (`<key> <ms>`): a walking key whose ms is less than step_ms after the ms of the last ACCEPTED walking key is DROPPED (no ledger row, no queue, nothing written, no message). The very first walking key is always accepted. Other actions (enter, menu, back, next) are never dropped and never reset the window. The window lives in memory per run. A relay line with no second number counts as ms 0: never dropped when step_ms is 0, and dropped only if it follows an accepted walk at ms 0 inside the window.
 *   PRECEDENT (rmmc keys.pdl, quote): "step_ms: the shortest time between two walk steps (a held arrow key repeats ~55 times a second); a press inside it is dropped, not queued. 120 = about 8 cells a second; 0 = every press steps (the old behaviour, a backlog builds)".
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/title_driver.+x ops/title_driver.c */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <time.h>
#include <sys/stat.h>
#include <sys/wait.h>
#define PB 3200
static volatile sig_atomic_t stop_; static void on_term(int s) { (void)s; stop_ = 1; }
static char app[PB], desk[PB + 128], maps[PB + 128], cur_desk[PB + 256], opbin[PB + 32], stepbin[PB + 32];
static struct { int code; char act[8]; } K[64]; static int nk; static int poll_ms = 100, step_ms;
/* run argv[0] with args, capture stdout (<= n-1 bytes, NUL terminated), stderr dropped; returns the exit code or -1 */
static int run(char *const argv[], char *out, size_t n) {
    int pf[2]; if (pipe(pf)) return -1; pid_t p = fork(); if (p < 0) { close(pf[0]); close(pf[1]); return -1; }
    if (p == 0) { dup2(pf[1], 1); int dn = open("/dev/null", 2); if (dn >= 0) dup2(dn, 2); close(pf[0]); close(pf[1]); execv(argv[0], argv); _exit(127); }
    close(pf[1]); size_t got = 0; ssize_t r; while (got + 1 < n && (r = read(pf[0], out + got, n - 1 - got)) > 0) got += (size_t)r; out[got] = 0; close(pf[0]);
    int st = 0; waitpid(p, &st, 0); return WIFEXITED(st) ? WEXITSTATUS(st) : -1; }
static void trim(char *s) { char *e = s + strlen(s); while (e > s && (e[-1] == ' ' || e[-1] == '\n' || e[-1] == '\r' || e[-1] == '\t')) *--e = 0; char *b = s; while (*b == ' ') b++; if (b != s) memmove(s, b, strlen(b) + 1); }
static void load_keys(const char *path) {
    FILE *f = fopen(path, "r"); char ln[200]; if (!f) return;
    while (fgets(ln, sizeof ln, f)) { char *g[4]; int k = 0; char *c = ln; while (k < 4) { g[k++] = c; char *b = strstr(c, " | "); if (!b) break; *b = 0; c = b + 3; } for (int i = 0; i < k; i++) trim(g[i]);
        if (!strcmp(g[0], "KEY") && k >= 3 && nk < 64) { K[nk].code = atoi(g[1]); snprintf(K[nk].act, 8, "%.7s", g[2]); nk++; }
        else if (!strcmp(g[0], "RULE") && k >= 3 && !strcmp(g[1], "poll_ms")) { int v = atoi(g[2]); if (v >= 10 && v <= 2000) poll_ms = v; }
        else if (!strcmp(g[0], "RULE") && k >= 3 && !strcmp(g[1], "step_ms")) { int v = atoi(g[2]); if (v >= 0) step_ms = v; } }
    fclose(f); }
/* the four WALKING keys: the only actions the step_ms window applies to */
static int is_walk(const char *a) { return !strcmp(a, "left") || !strcmp(a, "right") || !strcmp(a, "up") || !strcmp(a, "down"); }
/* write a projection only when its bytes change: temp + rename */
static void project(const char *path, const char *text) {
    char old[4096] = ""; FILE *f = fopen(path, "r"); if (f) { size_t n = fread(old, 1, sizeof old - 1, f); old[n] = 0; fclose(f); }
    if (!strcmp(old, text)) return;
    char tmp[PB + 16]; snprintf(tmp, sizeof tmp, "%s.tmp", path); f = fopen(tmp, "w"); if (!f) return; fputs(text, f); fclose(f); rename(tmp, path); }
static char maps_arg[PB + 128]; static char lastdir[8] = "down"; static char cur_mount[24];   /* the vehicle the clone is driving ("" = on foot), read from title_op where (the MOUNT row is the authority) */
static int dir_code(const char *d) { return !strcmp(d, "up") ? 0 : !strcmp(d, "right") ? 1 : !strcmp(d, "left") ? 3 : 2; }
/* the desk of a PAGE: <maps>/<page>; --desk overrides the page mothra_base only (the harness cases walk a scratch copy of the base) */
static void set_desk(const char *page) { if (!strcmp(page, "mothra_base") && desk[0]) snprintf(cur_desk, sizeof cur_desk, "%s", desk); else snprintf(cur_desk, sizeof cur_desk, "%s/%s", maps, page); }
/* THE EDITOR'S GAME BAR (2026-12-15): the editor shows whatever <editor>/state/game_ui.txt says while gm_on=1 (a dead rmmc_driver had left "This page has no game: open book RM sandbox" and "page mothra_base has no row in desks.pdl" there, so the title pages looked dead). With --editor the title driver writes its OWN bar there: who is controlled, where, the hint and the last message. A PROJECTION of the ledger (nothing is decided by it), rewritten only when its bytes change. Without --editor (every harness case) nothing is written. */
static char editor[PB];
/* THE BANNER TELLS THE USER WHAT TO DO (2026-12-15): while the editor holds no possessed token (xelector possessed_id=none, e.g. right after n moved the view to another page) the keys never reach this driver, so the banner says to press ] ; once a token is possessed it lists the keys. Read-only look at the editor's state; refreshed about once a second from the loop. */
static char g_hint_clone[80];
static void write_hint(const char *clone) {
    if (!editor[0]) return;
    char cn[80]; snprintf(cn, sizeof cn, "%.70s", clone[0] && strcmp(clone, "none") ? clone : "no clone"); snprintf(g_hint_clone, sizeof g_hint_clone, "%s", cn);
    char p[PB + 400], t[600], ln[300], poss[120] = "none"; snprintf(p, sizeof p, "%s/rpg-edit-hq-pchq/pieces/xelector_01/state.txt", editor);
    FILE *f = fopen(p, "r"); if (f) { while (fgets(ln, sizeof ln, f)) if (!strncmp(ln, "possessed_id=", 13)) { snprintf(poss, sizeof poss, "%.100s", ln + 13); poss[strcspn(poss, "\r\n")] = 0; break; } fclose(f); }
    if (!strcmp(poss, "none") || !poss[0]) snprintf(t, sizeof t, "text=Press ] to take control of %s (keys do nothing until you do)\n", g_hint_clone);
    else snprintf(t, sizeof t, "text=%s: arrows or WASD move, Enter or E acts, N next entity, M menu, Esc back\n", g_hint_clone);
    snprintf(p, sizeof p, "%s/rpg-edit-hq-pchq/pieces/display/hint.txt", editor); project(p, t); }
static char editor[PB];
static void write_bar(const char *clone, const char *page, int x, int y, const char *hint, const char *msg) {
    if (!editor[0]) return;
    char p[PB + 400], t[2400]; snprintf(p, sizeof p, "%s/state/game_ui.txt", editor);
    const char *m = msg[0] ? msg : "arrows move, Enter acts, n next entity"; const char *cl = clone[0] && strcmp(clone, "none") ? clone : "no clone";
    snprintf(t, sizeof t, "gm_on=1\ngm_pid=%ld\ngm_title=Mothra Base\ngmt_0_text=%s: %s at %d,%d\ngmt_1_text=%s\ngmt_2_text=%s\ngm_nt=3\ngm_nb=0\ngm_ne=0\ngm_nl=0\nside_pal=\nside_left=1\nparty_0_label=> %s\nparty_0_id=title_%s\nparty_0_cls=active\nn_party=1\ncoins=0\nnick_line=YOU CONTROL %s\nstat_line=%s\nstat_line2=%s %d,%d\n",
        (long)getpid(), cl, page, x, y, hint, m, cl, cl, cl, m, page, x, y); project(p, t);
    write_hint(cl); }
static void write_projections(const char *clone, const char *page, int x, int y, const char *hint, const char *msg) {
    char p[PB + 400], t[1200]; snprintf(p, sizeof p, "%s/state", app); mkdir(p, 0755);
    snprintf(p, sizeof p, "%s/state/driver_feed.txt", app); snprintf(t, sizeof t, "clone=%s\npage=%s\npos=%d %d\nhint=%s\nmessage=%s\n%s%s%s", clone, page, x, y, hint, msg, cur_mount[0] ? "mount=" : "", cur_mount, cur_mount[0] ? "\n" : ""); project(p, t);
    write_bar(clone, page, x, y, hint, msg);
    if (clone[0] && strcmp(clone, "none")) { snprintf(p, sizeof p, "%s/events.txt", cur_desk); snprintf(t, sizeof t, "%d %d 90 160 220 rig:asa 0 %d 0\n", x, y, dir_code(lastdir)); project(p, t); } }
/* the stats and mission pages are PROJECTIONS: rebuild their desk from the ledger just before the clone arrives (title_op writes state/<page>.pdl, room_op builds the desk) */
static void refresh_page(const char *page) {
    char rb[PB + 32], rp[PB + 64], dk[PB + 160]; char *av[8]; char o[256]; const char *verb = !strcmp(page, "menu_vehicles") ? "vehicles" : !strcmp(page, "menu_missions") ? "missions" : !strcmp(page, "load_clone") ? "clones" : !strncmp(page, "shop_", 5) ? "shop" : NULL; if (!verb) return;
    snprintf(rb, sizeof rb, "%s/ops/+x/room_op.+x", app); if (access(rb, X_OK)) return;
    av[0] = opbin; av[1] = app; av[2] = (char *)verb; av[3] = !strncmp(page, "shop_", 5) ? (char *)page + 5 : NULL; av[4] = NULL; run(av, o, sizeof o);   /* a department page: shop <dept> */
    snprintf(rp, sizeof rp, "%s/state/%s.pdl", app, page); snprintf(dk, sizeof dk, "%s/%s", maps, page);
    av[0] = rb; av[1] = (char *)"build"; av[2] = rp; av[3] = (char *)page; av[4] = dk; av[5] = NULL; run(av, o, sizeof o); }
/* THE EDITOR'S PAGE SWITCH (2026-12-14, roadmap A1): with --editor <the editor app dir> a teleport also tells the LIVE editor to show the new page, by the editor's own Desk action (pchq_board_action.sh <bv_session> desk <page>, which writes
 * CONFIRM_SET_DESK:<page> into the editor's command inbox, the same path its Desk menu takes). The ledger row is written FIRST and stays the authority; this only moves the picture. Without --editor (every harness case) nothing outside the app is touched. */
static char editor[PB];
static void switch_editor(const char *page) {
    if (!editor[0]) return;
    char ui[PB + 64], line[PB + 64], session[PB + 64] = "", script[PB + 64], o[256]; snprintf(ui, sizeof ui, "%s/board/state/ui.txt", editor);
    FILE *f = fopen(ui, "r"); if (!f) return; while (fgets(line, sizeof line, f)) if (!strncmp(line, "bv_session=", 11)) { snprintf(session, sizeof session, "%s", line + 11); session[strcspn(session, "\r\n")] = 0; break; } fclose(f);
    if (!session[0]) return;
    snprintf(script, sizeof script, "%s/../piececraft-hq/ops/pchq_board_action.sh", app); if (access(script, R_OK)) return;
    char *av[6]; av[0] = (char *)"/bin/sh"; av[1] = script; av[2] = session; av[3] = (char *)"desk"; av[4] = (char *)page; av[5] = NULL; run(av, o, sizeof o); }
/* move the clone to another page: a PAGE row, the old page loses its clone row, the new page is refreshed, the clone is placed at its spawn */
static int do_goto(const char *clone, const char *oldpage, const char *page, char *msg, size_t mn) {
    char out[512], *av[8]; av[0] = opbin; av[1] = app; av[2] = (char *)"goto"; av[3] = (char *)clone; av[4] = (char *)page; av[5] = NULL; if (run(av, out, sizeof out) != 0) return 3;
    char op[PB + 400]; set_desk(oldpage); snprintf(op, sizeof op, "%s/events.txt", cur_desk); project(op, "");
    refresh_page(page); set_desk(page); switch_editor(page); snprintf(msg, mn, "-> %s", page); return 0; }
/* handle ONE action; returns 0 ok, 3 an op failed hard */
static int handle(const char *act_in) {
    char out[2048], xs[16], ys[16]; char *av[8]; const char *act = act_in; char msg[300] = "", hint[200] = "-";
    av[0] = opbin; av[1] = app; av[2] = (char *)"where"; av[3] = NULL; int rc = run(av, out, sizeof out);
    if (rc == 5) { set_desk("mothra_base"); write_projections("none", "-", 0, 0, "-", "no active clone: choose NEW CLONE first"); return 0; }
    if (rc != 0) return 3;
    char clone[16] = "", px[16] = "", page[40] = "mothra_base"; int x = 0, y = 0;
    { char *tk[8]; int n = 0; for (char *t = strtok(out, " \n"); t && n < 8; t = strtok(NULL, " \n")) tk[n++] = t;   /* <clone> POS <x> <y> PAGE <page>  or  <clone> POS none PAGE <page> */
      if (n < 5) return 3;
      cur_mount[0] = 0; for (int q = 0; q + 1 < n; q++) if (!strcmp(tk[q], "MOUNT")) snprintf(cur_mount, sizeof cur_mount, "%.23s", tk[q + 1]);
      snprintf(clone, sizeof clone, "%s", tk[0]); snprintf(px, sizeof px, "%s", tk[2]);
      if (!strcmp(px, "none")) { if (n >= 5) snprintf(page, sizeof page, "%s", tk[4]); } else { if (n < 6) return 3; x = atoi(tk[2]); y = atoi(tk[3]); snprintf(page, sizeof page, "%s", tk[5]); } }
    if (!strcmp(act, "next")) {   /* n: possess the next entity (title_op next, a ledger row), then show where it is */
        char o2[256]; char *a2[5]; a2[0] = opbin; a2[1] = app; a2[2] = (char *)"next"; a2[3] = NULL; run(a2, o2, sizeof o2);
        a2[2] = (char *)"where"; run(a2, out, sizeof out);
        { char *tk[8]; int n = 0; for (char *t = strtok(out, " \n"); t && n < 8; t = strtok(NULL, " \n")) tk[n++] = t; if (n > 0) snprintf(clone, sizeof clone, "%s", tk[0]); for (int q = 0; q + 1 < n; q++) if (!strcmp(tk[q], "PAGE")) { switch_editor(tk[q + 1]); break; } }   /* N: the editor picture follows the entity to its page (2026-12-15: Ava lived on mothra_base while the screen showed planet_city, so the keys seemed dead) */
        o2[strcspn(o2, "\n")] = 0; snprintf(msg, sizeof msg, "%s", o2); strcpy(px, "none"); act = "enter";
    }
    if (!strcmp(act, "menu") || !strcmp(act, "back")) {
        const char *to = !strcmp(act, "menu") ? (!strncmp(page, "menu_", 5) ? "mothra_base" : "menu_base") : (!strncmp(page, "menu_", 5) ? "mothra_base" : NULL);   /* Esc never reaches a game (the editor window takes it: release possession, then leave interact), so M is a TOGGLE: in a menu page it goes back (2026-12-15, found by driving it) */
        if (!to || !strcmp(to, page)) { set_desk(page); write_projections(clone, page, x, y, "-", "nothing to go back to"); return 0; }
        if (do_goto(clone, page, to, msg, sizeof msg)) return 3;
        snprintf(page, sizeof page, "%s", to); strcpy(px, "none"); snprintf(msg, sizeof msg, "%s", !strncmp(to, "menu_", 5) ? "menu - walk onto a label and press Enter, M goes back" : "back at the base"); }
    set_desk(page);
    if (!strcmp(px, "none")) {
        av[0] = stepbin; av[1] = cur_desk; av[2] = (char *)"spawn"; av[3] = NULL; rc = run(av, out, sizeof out); if (rc != 0 || sscanf(out, "POS %d %d", &x, &y) != 2) return 3;
        snprintf(xs, sizeof xs, "%d", x); snprintf(ys, sizeof ys, "%d", y);
        av[0] = opbin; av[1] = app; av[2] = (char *)"place"; av[3] = clone; av[4] = xs; av[5] = ys; av[6] = NULL; if (run(av, out, sizeof out) != 0) return 3; }
    if (!strcmp(act, "menu") || !strcmp(act, "back")) { write_projections(clone, page, x, y, "-", msg); return 0; }
    snprintf(xs, sizeof xs, "%d", x); snprintf(ys, sizeof ys, "%d", y);
    av[0] = stepbin; av[1] = cur_desk; av[2] = xs; av[3] = ys; av[4] = (char *)act; av[5] = NULL; rc = run(av, out, sizeof out); if (rc != 0) return 3;
    int nx = x, ny = y;
    if (!strcmp(act, "enter")) {
        char verb[40] = "", arg[80] = ""; if (sscanf(out, "ACT %39s %79s", verb, arg) == 2) {
            if (!strcmp(verb, "goto")) { if (do_goto(clone, page, arg, msg, sizeof msg)) return 3;
                av[0] = opbin; av[1] = app; av[2] = (char *)"where"; av[3] = NULL; if (run(av, out, sizeof out) != 0) return 3;   /* the new page: place at its spawn */
                av[0] = stepbin; av[1] = cur_desk; av[2] = (char *)"spawn"; av[3] = NULL; if (run(av, out, sizeof out) != 0 || sscanf(out, "POS %d %d", &nx, &ny) != 2) return 3;
                snprintf(xs, sizeof xs, "%d", nx); snprintf(ys, sizeof ys, "%d", ny); av[0] = opbin; av[1] = app; av[2] = (char *)"place"; av[3] = clone; av[4] = xs; av[5] = ys; av[6] = NULL; if (run(av, out, sizeof out) != 0) return 3;
                snprintf(page, sizeof page, "%s", arg); }
            else if (!strcmp(verb, "pick")) {   /* the chooser page: make that clone the active one; it resumes where IT stood, and a clone left on an overlay page (a menu or the chooser) resumes on the base */
                av[0] = opbin; av[1] = app; av[2] = (char *)"pick"; av[3] = arg; av[4] = NULL; if (run(av, out, sizeof out) != 0) return 3;
                av[0] = opbin; av[1] = app; av[2] = (char *)"where"; av[3] = NULL; if (run(av, out, sizeof out) != 0) return 3;
                char *tk[8]; int n = 0; for (char *t = strtok(out, " \n"); t && n < 8; t = strtok(NULL, " \n")) tk[n++] = t; if (n < 5) return 3;
                snprintf(clone, sizeof clone, "%s", tk[0]); char pg[40]; snprintf(pg, sizeof pg, "%s", !strcmp(tk[2], "none") ? tk[4] : (n >= 6 ? tk[5] : "mothra_base"));
                if (!strncmp(pg, "menu_", 5) || !strcmp(pg, "load_clone")) { if (do_goto(clone, pg, "mothra_base", msg, sizeof msg)) return 3; snprintf(pg, sizeof pg, "mothra_base"); } else snprintf(msg, sizeof msg, "ACTIVE %s", clone);
                set_desk(pg); snprintf(page, sizeof page, "%s", pg); if (!strcmp(tk[2], "none") || !strcmp(msg, "-> mothra_base")) { nx = 0; ny = 0; } else { nx = atoi(tk[2]); ny = atoi(tk[3]); } }
            else { av[0] = opbin; av[1] = app; av[2] = (char *)"act"; av[3] = clone; av[4] = arg; av[5] = NULL; char o2[280]; rc = run(av, o2, sizeof o2); if (rc != 0) return 3; { size_t L2 = strlen(o2); while (L2 && o2[L2 - 1] == 0x0a) o2[--L2] = 0; for (char *q = o2; *q; q++) if (*q == 0x0a) *q = 0x3b; }   /* every line the action printed, joined with ; (a purchase that also finishes a mission says both) */
                snprintf(msg, sizeof msg, "%s", o2); } }
        else if (cur_mount[0]) { char o3[280]; av[0] = opbin; av[1] = app; av[2] = (char *)"dismount"; av[3] = clone; av[4] = NULL; if (run(av, o3, sizeof o3) != 0) return 3; o3[strcspn(o3, "\n")] = 0; snprintf(msg, sizeof msg, "%s", o3); }   /* Enter with no hotspot beside you while driving = get out (a DISMOUNT row) */
        else snprintf(msg, sizeof msg, "nothing here"); }
    else {
        snprintf(lastdir, sizeof lastdir, "%s", act);
        int px2, py2; if (sscanf(out, "POS %d %d", &px2, &py2) == 2) { nx = px2; ny = py2; }
        if (cur_mount[0] && !strstr(out, "BLOCKED")) {   /* DRIVING (2026-12-14): one key = the vehicle's cells per key (title_op speed: the rmmc physics) taken one by one with the SAME step rule, stopping at the first wall; ONE POS row is written for the whole move */
            char sp[200]; long cpk = 1; av[0] = opbin; av[1] = app; av[2] = (char *)"speed"; av[3] = clone; av[4] = NULL;
            if (run(av, sp, sizeof sp) == 0) { char sv[40]; long c2 = 0; if (sscanf(sp, "SPEED %39s %ld", sv, &c2) == 2 && c2 > 1) cpk = c2; }
            for (long s2 = 1; s2 < cpk; s2++) { snprintf(xs, sizeof xs, "%d", nx); snprintf(ys, sizeof ys, "%d", ny);
                av[0] = stepbin; av[1] = cur_desk; av[2] = xs; av[3] = ys; av[4] = (char *)act; av[5] = NULL; if (run(av, out, sizeof out) != 0) return 3;
                int qx, qy; if (sscanf(out, "POS %d %d", &qx, &qy) != 2) break; nx = qx; ny = qy; if (strstr(out, "BLOCKED")) break; } }
        if (strstr(out, "BLOCKED")) snprintf(msg, sizeof msg, "blocked");
        char *h = strstr(out, "HINT "); if (h) { snprintf(hint, sizeof hint, "%s", h + 5); hint[strcspn(hint, "\n")] = 0; }
        if (nx != x || ny != y) { snprintf(xs, sizeof xs, "%d", nx); snprintf(ys, sizeof ys, "%d", ny); av[0] = opbin; av[1] = app; av[2] = (char *)"place"; av[3] = clone; av[4] = xs; av[5] = ys; av[6] = NULL; if (run(av, out, sizeof out) != 0) return 3; } }
    { char wo[300]; av[0] = opbin; av[1] = app; av[2] = (char *)"where"; av[3] = NULL; cur_mount[0] = 0;   /* the MOUNT rows are the authority: ask again after the action */
      if (run(av, wo, sizeof wo) == 0) { char *tk[8]; int n2 = 0; for (char *t = strtok(wo, " \n"); t && n2 < 8; t = strtok(NULL, " \n")) tk[n2++] = t; for (int q = 0; q + 1 < n2; q++) if (!strcmp(tk[q], "MOUNT")) snprintf(cur_mount, sizeof cur_mount, "%.23s", tk[q + 1]); } }
    write_projections(clone, page, nx, ny, hint, msg); return 0; }
int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: title_driver <app_dir> <relay_file> [--desk D] [--maps M] [--keys K] [--editor E] [--once] [--from-start] [--owner-pid N] [--poll-ms N]\n"); return 2; }
    snprintf(app, sizeof app, "%s", argv[1]); const char *relay = argv[2]; int once = 0, from_start = 0, owner = 0; char keys[PB + 20]; snprintf(keys, sizeof keys, "%s/keys.pdl", app); desk[0] = 0; int pm = 0;
    for (int i = 3; i < argc; i++) { if (!strcmp(argv[i], "--once")) once = 1; else if (!strcmp(argv[i], "--from-start")) from_start = 1; else if (!strcmp(argv[i], "--desk") && i + 1 < argc) snprintf(desk, sizeof desk, "%s", argv[++i]);
        else if (!strcmp(argv[i], "--maps") && i + 1 < argc) snprintf(maps_arg, sizeof maps_arg, "%s", argv[++i]);
        else if (!strcmp(argv[i], "--editor") && i + 1 < argc) snprintf(editor, sizeof editor, "%s", argv[++i]);
        else if (!strcmp(argv[i], "--keys") && i + 1 < argc) snprintf(keys, sizeof keys, "%s", argv[++i]); else if (!strcmp(argv[i], "--owner-pid") && i + 1 < argc) owner = atoi(argv[++i]); else if (!strcmp(argv[i], "--poll-ms") && i + 1 < argc) pm = atoi(argv[++i]); else { fprintf(stderr, "title_driver: unknown argument %s\n", argv[i]); return 2; } }
    snprintf(maps, sizeof maps, "%s/0_the_title_screen-pchq/pieces/system/maps/0_the_title_screen", app); if (maps_arg[0]) snprintf(maps, sizeof maps, "%s", maps_arg);   /* each PAGE is a desk folder under it; the base page is <maps>/mothra_base unless --desk says otherwise */
    snprintf(opbin, sizeof opbin, "%s/ops/+x/title_op.+x", app); snprintf(stepbin, sizeof stepbin, "%s/ops/+x/title_step.+x", app);
    if (access(opbin, X_OK) || access(stepbin, X_OK)) { fprintf(stderr, "title_driver: title_op.+x or title_step.+x is missing under %s/ops/+x\n", app); return 2; }
    load_keys(keys); { char fp[PB + 40]; snprintf(fp, sizeof fp, "%s/feel.pdl", app); load_keys(fp); }   /* feel.pdl (2026-12-15): the movement FEEL numbers (RULE | step_ms | N) live beside keys.pdl, so the shared keys file (copied by 8 harness cases and compared with the web copy) stays untouched */
    if (!nk) { fprintf(stderr, "title_driver: no KEY rows in %s\n", keys); return 2; } if (pm >= 10 && pm <= 2000) poll_ms = pm;
    struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_handler = on_term; sigaction(SIGTERM, &sa, NULL); sigaction(SIGINT, &sa, NULL);
    long cur = 0; struct stat st; if (!once && !from_start) { if (stat(relay, &st) == 0) cur = (long)st.st_size; }
    if (editor[0] && !once) {   /* the first bar, before any key: from the driver's own last feed (a PROJECTION of the ledger), so a stale bar left by another game is replaced at once */
        char fp[PB + 400], ln[400], cl[400] = "none", pg[400] = "-", hn[400] = "-", ms[400] = ""; int px = 0, py = 0; snprintf(fp, sizeof fp, "%s/state/driver_feed.txt", app); FILE *ff = fopen(fp, "r");
        if (ff) { while (fgets(ln, sizeof ln, ff)) { ln[strcspn(ln, "\n")] = 0; if (!strncmp(ln, "clone=", 6)) snprintf(cl, sizeof cl, "%s", ln + 6); else if (!strncmp(ln, "page=", 5)) snprintf(pg, sizeof pg, "%s", ln + 5); else if (!strncmp(ln, "pos=", 4)) sscanf(ln + 4, "%d %d", &px, &py); else if (!strncmp(ln, "hint=", 5)) snprintf(hn, sizeof hn, "%s", ln + 5); else if (!strncmp(ln, "message=", 8)) snprintf(ms, sizeof ms, "%s", ln + 8); } fclose(ff); }
        { char wo[300], *wv[5] = { opbin, app, (char *)"where", NULL, NULL }; run(wv, wo, sizeof wo); char *pp = strstr(wo, " PAGE "); if (pp) { snprintf(pg, sizeof pg, "%.60s", pp + 6); pg[strcspn(pg, " \n")] = 0; } char *ps = strstr(wo, " POS "); if (ps) sscanf(ps + 5, "%d %d", &px, &py); if (ps) { snprintf(cl, sizeof cl, "%.60s", wo); cl[strcspn(cl, " ")] = 0; } }
        write_bar(cl, pg, px, py, hn, ms); }
    char buf[512]; int rc = 0;
    int tick_ = 0;
    int walk_n = 0; long walk_ms = 0;   /* the step window: ms of the last ACCEPTED walking key (per run, in memory only) */
    while (!stop_) {
        if (stat(relay, &st) == 0 && (long)st.st_size < cur) cur = 0;   /* the relay was trimmed or replaced: start over from its beginning */
        if (stat(relay, &st) == 0 && (long)st.st_size > cur) {
            FILE *f = fopen(relay, "r"); if (f) { fseek(f, cur, SEEK_SET);
                while (fgets(buf, sizeof buf, f)) { size_t L = strlen(buf); if (L == 0 || buf[L - 1] != '\n') break;   /* a half-written last line waits for its newline */
                    cur += (long)L; int code = 0; long ms = 0; sscanf(buf, "%d %ld", &code, &ms);   /* `<key> <ms>`: no second number = ms 0 */
                    for (int i = 0; i < nk; i++) if (K[i].code == code) {
                        if (step_ms > 0 && is_walk(K[i].act)) { if (walk_n && ms >= walk_ms && ms - walk_ms < (long)step_ms) break; walk_n = 1; walk_ms = ms; }   /* inside the window: dropped, not queued (no ledger row, nothing written) */
                        int r = handle(K[i].act); if (r) rc = r; break; } }
                fclose(f); } }
        if (!once && editor[0] && ++tick_ >= 1000 / (poll_ms > 0 ? poll_ms : 100)) { tick_ = 0; write_hint(g_hint_clone); }   /* about once a second: the banner follows the possession state */
        if (once) break;
        if (owner > 0 && kill(owner, 0) && errno == ESRCH) break;
        struct timespec ts = { 0, (long)poll_ms * 1000000L }; nanosleep(&ts, NULL); }
    return rc; }
