/* emojio_driver - the live clock of the Emojio city (2026-12-28, plan 16.game/EMOJIO-LIVE-CITY-PLAN-..., D299). Started by the editor from game.pdl ("driver" row): emojio_driver <house_root> <book_dir> <editor_dir>.
 * Once per second, and ONLY while a window that shows this book is visible (not minimized): one `emojio_world_op tick`, then `emojio_world_op desk` (the page's events.txt, a projection of the ledger), then the redraw nudge (126) to every visible window of the book that is in the 2D view (a nudge in the 3D view is a whole 3D render). No window, or only hidden ones: nothing runs, the city sleeps and its ledger stays as it is. The ledger lives at <editor>/state/games/emojio/<page>/ledger.txt; the world op starts it (init) when it is missing and stops growing it at its byte cap.
 * One driver per editor (flock on driver.lock). It ends when its owner (GAME_OWNER_PID, else its parent) is gone. The window finders are copies of tmojio_driver's win_visible / win_is_2d / nudge: STOPGAP, factor them into one shared text-include when a third driver needs them (removal condition).
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -Wno-misleading-indentation -Wno-format-truncation -O2 -o ops/+x/emojio_driver.+x ops/emojio_driver.c */
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#define P 1024
static char HOUSE[P], BOOK[P], EDIT[P], GDIR[P + 40], PAGEID[64] = "city", WORLD[P + 40];
static volatile int stop_;
static void on_sig(int s) { (void)s; stop_ = 1; }
static long now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000L + t.tv_nsec / 1000000L; }
static int kv_get(const char *path, const char *key, char *out, size_t cap) { FILE *f = fopen(path, "r"); if (!f) return 0; char ln[P]; size_t kl = strlen(key); int ok = 0; while (fgets(ln, sizeof ln, f)) if (!strncmp(ln, key, kl) && ln[kl] == '=') { char *e = strpbrk(ln + kl + 1, "\r\n"); if (e) *e = 0; snprintf(out, cap, "%s", ln + kl + 1); ok = 1; } fclose(f); return ok; }
static int run(int na, const char **a) { pid_t pid = fork(); if (pid < 0) return -1; if (pid == 0) { int nul = open("/dev/null", O_WRONLY); if (nul >= 0) { dup2(nul, 1); dup2(nul, 2); } alarm(10); execv(a[0], (char *const *)a); _exit(127); } (void)na; int st = 0; waitpid(pid, &st, 0); return WIFEXITED(st) ? WEXITSTATUS(st) : -1; }
static int world(const char *verb, const char *arg) { char gd[P + 80]; snprintf(gd, sizeof gd, "%s/%s", GDIR, PAGEID); const char *a[8]; int k = 0; a[k++] = WORLD; a[k++] = BOOK; a[k++] = PAGEID; a[k++] = gd; a[k++] = verb; if (arg) a[k++] = arg; a[k] = NULL; return run(k, a); }
static int win_visible(const char *ui) { char sd[P], pp[P + 40], pb[24] = "", rg[P + 80], row[400]; snprintf(sd, sizeof sd, "%s", ui); char *sl = strrchr(sd, '/'); if (!sl) return 0; *sl = 0; sl = strrchr(sd, '/'); if (!sl) return 0; *sl = 0; snprintf(pp, sizeof pp, "%s/module_parent.pid", sd); FILE *f = fopen(pp, "r"); if (!f) return 0; if (!fgets(pb, sizeof pb, f)) { fclose(f); return 0; } fclose(f); long w = atol(pb); if (w <= 1) return 0;
    snprintf(rg, sizeof rg, "%s/#.desktop/livedesk_hq_windows_%ld.txt", HOUSE, w); f = fopen(rg, "r"); if (!f) return 0; row[0] = 0; if (!fgets(row, sizeof row, f)) row[0] = 0; fclose(f); return strstr(row, "|minimized=0|") != NULL; }
static int win_is_2d(const char *ui) { char ses[P] = "", bs[P + 40], v[16] = ""; if (!kv_get(ui, "bv_session", ses, sizeof ses) || !ses[0]) return 0; snprintf(bs, sizeof bs, "%s/pieces/system/bv_state.txt", ses); return kv_get(bs, "render_mode", v, sizeof v) && v[0] == '0'; }
static void nudge_ui(const char *ui) { char ses[P] = "", rl[P + 64]; if (!kv_get(ui, "bv_session", ses, sizeof ses) || !ses[0]) return; snprintf(rl, sizeof rl, "%s/pieces/apps/player_app/interact_relay.txt", ses); FILE *r = fopen(rl, "a"); if (r) { fputs("126\n", r); fclose(r); } }
/* FEED PER BOOK (the rule of tmojio_driver and earth_moth_driver): the window's projector reads state/feeds/emojio/game_ui.txt; the SHARED state/game_ui.txt belongs to the base window's book, so it is written only while the base window shows emojio (otherwise another game's panel would be blanked or, as seen 2026-12-28, a stale one shown). */
static int base_mine;
static void put_file(const char *path, const char *buf) { char tmp[P + 8]; snprintf(tmp, sizeof tmp, "%s.tmp", path); FILE *f = fopen(tmp, "w"); if (!f) return; fputs(buf, f); fclose(f); rename(tmp, path); }
static int capture(const char *verb, char *out, size_t cap) { char gd[P + 80]; snprintf(gd, sizeof gd, "%s/%s", GDIR, PAGEID); int fd[2]; out[0] = 0; if (pipe(fd)) return -1; pid_t pid = fork(); if (pid < 0) return -1;
    if (pid == 0) { close(fd[0]); dup2(fd[1], 1); int nul = open("/dev/null", O_WRONLY); if (nul >= 0) dup2(nul, 2); close(fd[1]); alarm(10); execl(WORLD, WORLD, BOOK, PAGEID, gd, verb, (char *)NULL); _exit(127); }
    close(fd[1]); size_t n = 0; ssize_t r; while ((r = read(fd[0], out + n, cap - 1 - n)) > 0) n += (size_t)r; out[n] = 0; close(fd[0]); int st = 0; waitpid(pid, &st, 0); return WIFEXITED(st) ? WEXITSTATUS(st) : -1; }
static void feed(void) {
    static char st[8192], buf[12000]; if (capture("state", st, sizeof st) != 0) return; long tick = 0, people = 0, inside = 0, bld = 0; char *ln = st, *nx; size_t o = 0; int nl = 0;
    o += (size_t)snprintf(buf + o, sizeof buf - o, "gm_on=1\ngm_pid=%ld\ngm_pop=\ngmbar_on=1\ngmbar_side=ov-right\ngmbar_title=Emojio: the live city. + and - zoom, the view scrolls with the cursor. Nobody to drive yet.\ngm_chat_title=EMOJIO\nside_pal=\nside_left=\nn_chat=0\nchat_is_hai=\nchat_is_edit=\nchat_is_net=\nn_party=0\nnick_line=Emojio\n", (long)getpid());
    char rows[8000] = ""; size_t ro = 0;
    while (ln && *ln) { nx = strchr(ln, '\n'); if (nx) *nx = 0;
        if (!strncmp(ln, "WORLD | ", 8)) sscanf(ln, "WORLD | %ld | %ld | %ld | %ld", &tick, &people, &inside, &bld);
        else if (!strncmp(ln, "E | ", 4) && nl < 14) { int id, x, y, in, tg; char job[24]; if (sscanf(ln, "E | %d | %23s | %d | %d | %d | %d", &id, job, &x, &y, &in, &tg) == 6) { char t[120]; if (in) snprintf(t, sizeof t, "%s: inside building %d", job, tg); else snprintf(t, sizeof t, "%s: walking at %d,%d", job, x, y); ro += (size_t)snprintf(rows + ro, sizeof rows - ro, "gml_%d_text=%s\ngml_%d_cls=\n", nl, t, nl); nl++; } }
        ln = nx ? nx + 1 : NULL; }
    o += (size_t)snprintf(buf + o, sizeof buf - o, "stat_line=tick %ld   %ld people, %ld inside a building\nstat_line2=%ld buildings\n%sgm_nl=%d\ngmbar_n=0\n", tick, people, inside, bld, rows, nl);
    char d[P + 40], p[P + 80]; snprintf(d, sizeof d, "%s/state/feeds", EDIT); mkdir(d, 0755); snprintf(d, sizeof d, "%s/state/feeds/emojio", EDIT); mkdir(d, 0755); snprintf(p, sizeof p, "%s/game_ui.txt", d); put_file(p, buf);
    if (base_mine) { snprintf(p, sizeof p, "%s/state/game_ui.txt", EDIT); put_file(p, buf); }
}
/* the ui.txt paths of the windows showing this book (base window and live extra windows whose world map is emojio) */
static int windows(char (*out)[P + 80], int max) {
    int n = 0; char wp[P + 80], v[96] = ""; base_mine = 0;
    snprintf(wp, sizeof wp, "%s/rpg-edit-hq-pchq/pieces/world_01/state.txt", EDIT); if (kv_get(wp, "map_id", v, sizeof v) && !strcmp(v, "emojio") && n < max) { base_mine = 1; snprintf(out[n++], P + 80, "%s/board/state/ui.txt", EDIT); }
    char idir[P + 16]; snprintf(idir, sizeof idir, "%s/instances", EDIT); DIR *dd = opendir(idir); if (!dd) return n; struct dirent *de;
    while ((de = readdir(dd)) && n < max) { if (de->d_name[0] == '.') continue; char pp[P + 400], pb[32] = ""; v[0] = 0; snprintf(pp, sizeof pp, "%s/%s/pieces/system/board_window.pid", idir, de->d_name); FILE *f = fopen(pp, "r"); if (!f) continue; if (!fgets(pb, sizeof pb, f)) { fclose(f); continue; } fclose(f); long w = atol(pb); if (w <= 1 || kill((pid_t)w, 0) != 0) continue;
        snprintf(pp, sizeof pp, "%s/%s/pieces/world_01/state.txt", idir, de->d_name); if (!kv_get(pp, "map_id", v, sizeof v) || strcmp(v, "emojio")) continue; snprintf(out[n++], P + 80, "%s/%s/board/state/ui.txt", idir, de->d_name); }
    closedir(dd); return n;
}
int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "usage: emojio_driver <house_root> <book_dir> <editor_dir>\n"); return 2; }
    snprintf(HOUSE, sizeof HOUSE, "%s", argv[1]); snprintf(BOOK, sizeof BOOK, "%s", argv[2]); snprintf(EDIT, sizeof EDIT, "%s", argv[3]); snprintf(WORLD, sizeof WORLD, "%s/ops/+x/emojio_world_op.+x", BOOK); snprintf(GDIR, sizeof GDIR, "%s/state/games/emojio", EDIT);
    if (access(WORLD, X_OK)) { fprintf(stderr, "emojio_driver: build the world op first (%s)\n", WORLD); return 1; }
    char d[P + 40]; snprintf(d, sizeof d, "%s/state/games", EDIT); mkdir(d, 0755); mkdir(GDIR, 0755);
    char lk[P + 80]; snprintf(lk, sizeof lk, "%s/driver.lock", GDIR); int lf = open(lk, O_RDWR | O_CREAT, 0644); if (lf < 0 || flock(lf, LOCK_EX | LOCK_NB)) return 0;
    long owner = 0; { const char *ow = getenv("GAME_OWNER_PID"); owner = ow ? atol(ow) : 0; }
    struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_handler = on_sig; sigaction(SIGTERM, &sa, NULL); sigaction(SIGINT, &sa, NULL);
    char gd[P + 80], led[P + 100], desk[P + 120]; snprintf(gd, sizeof gd, "%s/%s", GDIR, PAGEID); snprintf(led, sizeof led, "%s/ledger.txt", gd); snprintf(desk, sizeof desk, "%s/emojio-pchq/pieces/system/maps/emojio/%s/events.txt", BOOK, PAGEID);
    if (access(led, F_OK) != 0) world("init", NULL);
    long next = 0; int capped = 0; static char ui[8][P + 80];
    while (!stop_) {
        if (owner > 0 ? (kill((pid_t)owner, 0) != 0 && errno == ESRCH) : getppid() == 1) break;
        long t = now_ms();
        if (t >= next) { next = t + 1000; int nw = windows(ui, 8), vis = 0; for (int i = 0; i < nw; i++) if (win_visible(ui[i])) vis++;
            if (vis && !capped) { int rc = world("tick", NULL); if (rc == 4) capped = 1; else if (rc == 0) { world("desk", desk); feed(); for (int i = 0; i < nw; i++) if (win_visible(ui[i]) && win_is_2d(ui[i])) nudge_ui(ui[i]); } } }
        usleep(200000);
    }
    return 0;
}
