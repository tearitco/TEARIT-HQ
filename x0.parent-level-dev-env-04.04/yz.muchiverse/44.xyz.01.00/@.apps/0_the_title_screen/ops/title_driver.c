/* title_driver (2026-12-13): the HUMAN controller of the active clone on the Mothra Base page. Shape of rmmc_driver.c: tail the key relay, turn each key into the same ops a harness calls, write NO fact itself.
 *   title_driver <app_dir> <relay_file> [--desk <dir>] [--keys <keys.pdl>] [--once] [--from-start] [--owner-pid N] [--poll-ms N]
 * relay_file = lines `<key> <ms>` (arrows 1000 left, 1001 right, 1002 up, 1003 down, space 32, Enter 13, letters by ascii: the editor appends them while a game token is possessed). A byte cursor starts at the END of the file
 * (history is never replayed) unless --from-start; --once reads from the start to the end and exits; the cursor lives in memory only (the relay is append-only INPUT, it decides nothing).
 * keys.pdl (default <app_dir>/keys.pdl, DATA):  KEY | code | left|right|up|down|enter     RULE | poll_ms | n
 * For each key, in this order:  title_op where  (the ACTIVE clone and its ledger position; no clone = a message, nothing written)  ->  a clone with no POS yet is placed at `title_step <desk> spawn` (a POS ROW)  ->
 * title_step <desk> <x> <y> <action> decides the move (the RULE lives there: walls, heights, hotspots, geometry cells)  ->  a legal move is a POS row (title_op place)  ->  Enter beside a hotspot runs title_op act <clone> <arg>
 * (starts or finishes a mission, or "not yet"). Position, missions and tears are therefore LEDGER facts (state/clones.ledger, hash chained); nothing is kept in memory between keys.
 * PROJECTIONS (derived, safe to delete, rewritten only when their bytes change, temp + rename): <app_dir>/state/driver_feed.txt (clone, pos, hint, message) and <desk>/events.txt (one row that draws the clone: `x y r g b rig:asa 0 dir 0`, dir 0 up 1 right 2 down 3 left is UNVERIFIED against the engine).
 * Loop mode ends when --owner-pid is gone or on SIGTERM (the house rule: a process the house starts exits with its owner; register it with proc_reg_op when started for real).
 * Exit (--once): 0 all keys handled, 2 usage, 3 an op failed (ledger tampered or unreadable). Idle cost: a stat of the relay every poll_ms (default 100).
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
static char app[PB], desk[PB + 128], opbin[PB + 32], stepbin[PB + 32];
static struct { int code; char act[8]; } K[64]; static int nk; static int poll_ms = 100;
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
        else if (!strcmp(g[0], "RULE") && k >= 3 && !strcmp(g[1], "poll_ms")) { int v = atoi(g[2]); if (v >= 10 && v <= 2000) poll_ms = v; } }
    fclose(f); }
/* write a projection only when its bytes change: temp + rename */
static void project(const char *path, const char *text) {
    char old[4096] = ""; FILE *f = fopen(path, "r"); if (f) { size_t n = fread(old, 1, sizeof old - 1, f); old[n] = 0; fclose(f); }
    if (!strcmp(old, text)) return;
    char tmp[PB + 16]; snprintf(tmp, sizeof tmp, "%s.tmp", path); f = fopen(tmp, "w"); if (!f) return; fputs(text, f); fclose(f); rename(tmp, path); }
static char lastdir[8] = "down";
static int dir_code(const char *d) { return !strcmp(d, "up") ? 0 : !strcmp(d, "right") ? 1 : !strcmp(d, "left") ? 3 : 2; }
static void write_projections(const char *clone, int x, int y, const char *hint, const char *msg) {
    char p[PB + 200], t[1200]; snprintf(p, sizeof p, "%s/state", app); mkdir(p, 0755);
    snprintf(p, sizeof p, "%s/state/driver_feed.txt", app); snprintf(t, sizeof t, "clone=%s\npos=%d %d\nhint=%s\nmessage=%s\n", clone, x, y, hint, msg); project(p, t);
    if (clone[0] && strcmp(clone, "none")) { snprintf(p, sizeof p, "%s/events.txt", desk); snprintf(t, sizeof t, "%d %d 90 160 220 rig:asa 0 %d 0\n", x, y, dir_code(lastdir)); project(p, t); } }
/* handle ONE action; returns 0 ok, 3 an op failed hard */
static int handle(const char *act) {
    char out[2048], a1[PB + 32], xs[16], ys[16]; char *av[8];
    av[0] = opbin; av[1] = app; av[2] = (char *)"where"; av[3] = NULL; int rc = run(av, out, sizeof out);
    if (rc == 5) { write_projections("none", 0, 0, "-", "no active clone: choose NEW CLONE first"); return 0; }
    if (rc != 0) return 3;
    char clone[16] = ""; int x = 0, y = 0; char px[16] = "";
    if (sscanf(out, "%15s POS %15s %15s", clone, px, ys) < 2) return 3;
    if (!strcmp(px, "none")) {
        av[0] = stepbin; av[1] = desk; av[2] = (char *)"spawn"; av[3] = NULL; rc = run(av, out, sizeof out); if (rc != 0 || sscanf(out, "POS %d %d", &x, &y) != 2) return 3;
        snprintf(xs, sizeof xs, "%d", x); snprintf(ys, sizeof ys, "%d", y);
        av[0] = opbin; av[1] = app; av[2] = (char *)"place"; av[3] = clone; av[4] = xs; av[5] = ys; av[6] = NULL; if (run(av, out, sizeof out) != 0) return 3; }
    else { x = atoi(px); y = atoi(ys); }
    (void)a1;
    snprintf(xs, sizeof xs, "%d", x); snprintf(ys, sizeof ys, "%d", y);
    av[0] = stepbin; av[1] = desk; av[2] = xs; av[3] = ys; av[4] = (char *)act; av[5] = NULL; rc = run(av, out, sizeof out); if (rc != 0) return 3;
    char hint[200] = "-", msg[300] = ""; int nx = x, ny = y;
    if (!strcmp(act, "enter")) {
        char verb[40] = "", arg[80] = ""; if (sscanf(out, "ACT %39s %79s", verb, arg) == 2) {
            av[0] = opbin; av[1] = app; av[2] = (char *)"act"; av[3] = clone; av[4] = arg; av[5] = NULL; char o2[280]; rc = run(av, o2, sizeof o2); if (rc != 0) return 3; o2[strcspn(o2, "\n")] = 0; snprintf(msg, sizeof msg, "%s", o2); }
        else snprintf(msg, sizeof msg, "nothing here"); }
    else {
        snprintf(lastdir, sizeof lastdir, "%s", act);
        char *l = out; int px2, py2; if (sscanf(l, "POS %d %d", &px2, &py2) == 2) { nx = px2; ny = py2; }
        if (strstr(out, "BLOCKED")) snprintf(msg, sizeof msg, "blocked");
        char *h = strstr(out, "HINT "); if (h) { snprintf(hint, sizeof hint, "%s", h + 5); hint[strcspn(hint, "\n")] = 0; }
        if (nx != x || ny != y) { snprintf(xs, sizeof xs, "%d", nx); snprintf(ys, sizeof ys, "%d", ny); av[0] = opbin; av[1] = app; av[2] = (char *)"place"; av[3] = clone; av[4] = xs; av[5] = ys; av[6] = NULL; if (run(av, out, sizeof out) != 0) return 3; } }
    write_projections(clone, nx, ny, hint, msg); return 0; }
int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: title_driver <app_dir> <relay_file> [--desk D] [--keys K] [--once] [--from-start] [--owner-pid N] [--poll-ms N]\n"); return 2; }
    snprintf(app, sizeof app, "%s", argv[1]); const char *relay = argv[2]; int once = 0, from_start = 0, owner = 0; char keys[PB + 20]; snprintf(keys, sizeof keys, "%s/keys.pdl", app); desk[0] = 0; int pm = 0;
    for (int i = 3; i < argc; i++) { if (!strcmp(argv[i], "--once")) once = 1; else if (!strcmp(argv[i], "--from-start")) from_start = 1; else if (!strcmp(argv[i], "--desk") && i + 1 < argc) snprintf(desk, sizeof desk, "%s", argv[++i]);
        else if (!strcmp(argv[i], "--keys") && i + 1 < argc) snprintf(keys, sizeof keys, "%s", argv[++i]); else if (!strcmp(argv[i], "--owner-pid") && i + 1 < argc) owner = atoi(argv[++i]); else if (!strcmp(argv[i], "--poll-ms") && i + 1 < argc) pm = atoi(argv[++i]); else { fprintf(stderr, "title_driver: unknown argument %s\n", argv[i]); return 2; } }
    if (!desk[0]) snprintf(desk, sizeof desk, "%s/0_the_title_screen-pchq/pieces/system/maps/0_the_title_screen/mothra_base", app);
    snprintf(opbin, sizeof opbin, "%s/ops/+x/title_op.+x", app); snprintf(stepbin, sizeof stepbin, "%s/ops/+x/title_step.+x", app);
    if (access(opbin, X_OK) || access(stepbin, X_OK)) { fprintf(stderr, "title_driver: title_op.+x or title_step.+x is missing under %s/ops/+x\n", app); return 2; }
    load_keys(keys); if (!nk) { fprintf(stderr, "title_driver: no KEY rows in %s\n", keys); return 2; } if (pm >= 10 && pm <= 2000) poll_ms = pm;
    struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_handler = on_term; sigaction(SIGTERM, &sa, NULL); sigaction(SIGINT, &sa, NULL);
    long cur = 0; struct stat st; if (!once && !from_start) { if (stat(relay, &st) == 0) cur = (long)st.st_size; }
    char buf[512]; int rc = 0;
    while (!stop_) {
        if (stat(relay, &st) == 0 && (long)st.st_size < cur) cur = 0;   /* the relay was trimmed or replaced: start over from its beginning */
        if (stat(relay, &st) == 0 && (long)st.st_size > cur) {
            FILE *f = fopen(relay, "r"); if (f) { fseek(f, cur, SEEK_SET);
                while (fgets(buf, sizeof buf, f)) { size_t L = strlen(buf); if (L == 0 || buf[L - 1] != '\n') break;   /* a half-written last line waits for its newline */
                    cur += (long)L; int code = atoi(buf); for (int i = 0; i < nk; i++) if (K[i].code == code) { int r = handle(K[i].act); if (r) rc = r; break; } }
                fclose(f); } }
        if (once) break;
        if (owner > 0 && kill(owner, 0) && errno == ESRCH) break;
        struct timespec ts = { 0, (long)poll_ms * 1000000L }; nanosleep(&ts, NULL); }
    return rc; }
