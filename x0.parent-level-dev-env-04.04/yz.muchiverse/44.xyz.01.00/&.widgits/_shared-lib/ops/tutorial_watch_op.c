/* tutorial_watch_op.c - the WATCH button of a lesson (P2 to P4 of the tutorial video pipeline, D219 / D226, plan section 18): the lesson ships a RECIPE, the film is made when the user asks, nothing is shipped.
 *
 *   tutorial_watch_op start  <book> <video-id> [<pkg> <house>]   the window's button (the renderer appends <pkg> <house>); refuses with a message in the window when no film / no render host / a job runs
 *   tutorial_watch_op run    <house> <book> <video-id>           the worker (started by `start` through kh_spawn.sh under cpu_gate): photograph, frames, narrate, assemble, deliver, play
 *   tutorial_watch_op status <house> <book> <video-id>           print the status file
 *
 * Stages and their weights (placeholders until measured on the first renders): shoot 25, frames 5, narrate 45, assemble 20, deliver 5. The photographs come from <lesson>.scenes.pdl (`APP | <app dir>` and
 * `SCENE | step | scene_shot args` rows, tutorial_shoot_op scene) when that file exists; steps with no photo become slides. The render machine is a PREFERENCE: #.desktop/render_host.txt, one line
 * `RENDER_HOST=user@host`. No such file = the window SAYS so; there is never a silent fallback to another machine.
 * Files (one film at a time, CAPPED, standard row in RUNTIME-FILE-GROWTH-STANDARD.md): #.desktop/tutorial_watch/<book>.<video>.status (overwritten: stage= pct= msg= pid= updated=),
 * <book>.<video>.log (overwritten per run); in /tmp: tutorial_watch/ = the ONE delivered film (the previous one is removed first) and tutorial_watch_work_<book>.<video>/ (scratch, removed after a good run, wiped at the start of the next).
 * The window's own status line (&.hq-apps/tutorial-hq/state/ui.txt `status=`) is rewritten at every stage, so the bar moves while the lesson text stays readable.
 * EXPORT: the VIDEO row `out` field decides (XO = the owner's XO folder of the day, e.g. XO/32.Dec/dec-8/, the default for the house's films; - = none); the /tmp copy is only what the player plays.
 * Exit: 0 ok, 2 usage or unsafe word, 3 a needed file / render host / live board is missing, 4 a job is already running, 6 a stage failed.
 * Build: gcc -std=gnu11 -Wall -Wextra -O2 -o ops/+x/tutorial_watch_op.+x ops/tutorial_watch_op.c */
#define _GNU_SOURCE
#include <ctype.h>
#include <dirent.h>
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define P 1024
static char HOUSE[P], BOOK[80], VID[80], WDIR[P], STAT[P], LOG[P];
static char OUTD[] = "/tmp/tutorial_watch";   /* scratch + the ONE delivered film: the film op only accepts plain path characters, and the house paths carry # and & */

static int word_ok(const char *s) { if (!*s || strlen(s) > 60) return 0; for (; *s; s++) if (!(isalnum((unsigned char)*s) || *s == '_' || *s == '-' || *s == '.')) return 0; return 1; }
static int host_ok(const char *s) { if (!*s || strlen(s) > 80) return 0; for (; *s; s++) if (!(isalnum((unsigned char)*s) || *s == '_' || *s == '@' || *s == '.' || *s == '-')) return 0; return 1; }
static char *trim(char *s) { while (*s == ' ' || *s == '\t') s++; char *e = s + strlen(s); while (e > s && (e[-1] == ' ' || e[-1] == '\n' || e[-1] == '\r' || e[-1] == '\t')) *--e = 0; return s; }

/* one `status=` style line of the lesson window (ui.txt), rewritten atomically, the other lines kept (same rule as harness_menu_op tut_put) */
static void ui_status(const char *msg) {
    char ui[P], tmp[P]; snprintf(ui, sizeof ui, "%s/&.hq-apps/tutorial-hq/state/ui.txt", HOUSE); snprintf(tmp, sizeof tmp, "%s.watch.tmp", ui);
    static char buf[P * 12]; FILE *f = fopen(ui, "r"); if (!f) return; size_t n = fread(buf, 1, sizeof buf - 1, f); fclose(f); buf[n] = 0;
    FILE *o = fopen(tmp, "w"); if (!o) return; fprintf(o, "status=%s\n", msg);
    for (char *p = buf; *p; ) { char *e = strchr(p, '\n'); size_t l = e ? (size_t)(e - p + 1) : strlen(p); if (strncmp(p, "status=", 7)) fwrite(p, 1, l, o); p += l; }
    fclose(o); if (rename(tmp, ui)) remove(tmp);
}
static void paths(void) {
    snprintf(WDIR, sizeof WDIR, "%s/#.desktop/tutorial_watch", HOUSE); snprintf(STAT, sizeof STAT, "%s/%s.%s.status", WDIR, BOOK, VID); snprintf(LOG, sizeof LOG, "%s/%s.%s.log", WDIR, BOOK, VID);
}
static void put_status(const char *stage, int pct, const char *msg) {
    char tmp[P]; snprintf(tmp, sizeof tmp, "%s.tmp", STAT); FILE *f = fopen(tmp, "w"); if (!f) return;
    static long started; if (!started) started = (long)time(NULL);
    fprintf(f, "stage=%s\npct=%d\nmsg=%s\npid=%d\nupdated=%ld\n", stage, pct, msg, (int)getpid(), (long)time(NULL)); fclose(f); if (rename(tmp, STAT)) remove(tmp);
    char bar[40]; int fill = pct / 10; if (fill < 0) fill = 0; if (fill > 10) fill = 10; for (int i = 0; i < 10; i++) bar[i] = i < fill ? '#' : '-'; bar[10] = 0;
    char line[300]; snprintf(line, sizeof line, "Film: [%s] %d%%  %s", bar, pct, msg); ui_status(line);
}
static int read_kv(const char *file, const char *key, char *out, size_t n) {
    FILE *f = fopen(file, "r"); if (!f) return 0; char b[P]; size_t kl = strlen(key); int ok = 0;
    while (fgets(b, sizeof b, f)) if (!strncmp(b, key, kl) && b[kl] == '=') { snprintf(out, n, "%s", trim(b + kl + 1)); ok = 1; }
    fclose(f); return ok;
}
static int job_running(void) {
    char v[P]; if (!read_kv(STAT, "stage", v, sizeof v)) return 0; if (!strcmp(v, "done") || !strcmp(v, "failed")) return 0;
    char pv[64]; if (!read_kv(STAT, "pid", pv, sizeof pv)) return 0; long pid = atol(pv); return pid > 1 && !kill((pid_t)pid, 0);
}
static int exe_run(char *const av[], int to_log) {
    pid_t p = fork(); if (p < 0) return 127;
    if (!p) { if (to_log) { int fd = open(LOG, O_WRONLY | O_CREAT | O_APPEND, 0644); if (fd >= 0) { dup2(fd, 1); dup2(fd, 2); close(fd); } } execvp(av[0], av); _exit(127); }
    int s = 0; if (waitpid(p, &s, 0) < 0) return 127; return WIFEXITED(s) ? WEXITSTATUS(s) : 128;
}
/* the recipe's lesson file, relative to the book, by video id: VIDEO | id | lesson id | lines ...  then TUTORIAL | lesson id | page | label | lesson file (in tutorials.pdl AND videos.pdl) */
static int lesson_file(char *out, size_t n) {
    static const char *files[] = { "tutorials.pdl", "videos.pdl" }; char lesson[80] = "";
    for (int pass = 0; pass < 2 && !lesson[0]; pass++) { char p[P]; snprintf(p, sizeof p, "%s/@.apps/%s/%s", HOUSE, BOOK, files[pass]); FILE *f = fopen(p, "r"); if (!f) continue; char b[P];
        while (fgets(b, sizeof b, f)) { if (strncmp(b, "VIDEO | ", 8)) continue; char *q = b + 8, *e = strstr(q, " | "); if (!e) continue; *e = 0; if (strcmp(trim(q), VID)) continue; q = e + 3; e = strstr(q, " | "); if (e) *e = 0; snprintf(lesson, sizeof lesson, "%s", trim(q)); }
        fclose(f); }
    if (!lesson[0]) return 0;
    for (int pass = 0; pass < 2; pass++) { char p[P]; snprintf(p, sizeof p, "%s/@.apps/%s/%s", HOUSE, BOOK, files[pass]); FILE *f = fopen(p, "r"); if (!f) continue; char b[P];
        while (fgets(b, sizeof b, f)) { if (strncmp(b, "TUTORIAL | ", 11)) continue; char *fl[6]; int k = 0; char *q = b + 11; while (k < 5) { fl[k++] = q; char *e = strstr(q, " | "); if (!e) break; *e = 0; q = e + 3; }
            if (k >= 4 && !strcmp(trim(fl[0]), lesson)) { snprintf(out, n, "%s", trim(fl[3])); fclose(f); return 1; } }
        fclose(f); }
    return 0;
}
static int render_host(char *out, size_t n) {
    char p[P]; snprintf(p, sizeof p, "%s/#.desktop/render_host.txt", HOUSE); if (!read_kv(p, "RENDER_HOST", out, n)) return 0; return host_ok(out);
}

static int do_start(void) {
    char host[120], les[P], tmp[P];
    if (!strcmp(BOOK, "-") || !strcmp(VID, "-")) { ui_status("This lesson has no film yet."); printf("WATCH-NO-FILM\n"); return 3; }
    paths(); mkdir(WDIR, 0755);
    if (job_running()) { ui_status("A film is already being made. Wait for it to finish."); printf("WATCH-BUSY\n"); return 4; }
    if (!lesson_file(les, sizeof les)) { ui_status("This lesson has no film recipe (VIDEO row)."); printf("WATCH-NO-RECIPE\n"); return 3; }
    if (!render_host(host, sizeof host)) { ui_status("No render machine is set. Put RENDER_HOST=user@host in #.desktop/render_host.txt."); printf("WATCH-NO-HOST\n"); return 3; }
    put_status("queued", 0, "starting");
    char self[P]; ssize_t sl = readlink("/proc/self/exe", self, sizeof self - 1); if (sl <= 0) return 6; self[sl] = 0;
    char gate[P], spawn[P]; snprintf(gate, sizeof gate, "%s/&.widgits/_shared-lib/ops/+x/cpu_gate.+x", HOUSE); snprintf(spawn, sizeof spawn, "%s/&.widgits/_shared-lib/kh_spawn.sh", HOUSE);
    snprintf(tmp, sizeof tmp, "%s.%s", BOOK, VID);
    pid_t c = fork(); if (c < 0) return 6;
    if (!c) { int nul = open("/dev/null", O_RDWR); if (nul >= 0) { dup2(nul, 0); dup2(nul, 1); dup2(nul, 2); } setenv("KH_ROLE", "worker", 1); setenv("KH_APP", "tutorial-hq", 1); setenv("KH_LIFETIME", "house", 1);
        execl("/bin/sh", "sh", spawn, HOUSE, "0", "tutorial-watch", "--", gate, HOUSE, "run", "watch", "--wait", "900", "--", self, "run", HOUSE, BOOK, VID, (char *)NULL); _exit(127); }
    int st = 0; waitpid(c, &st, 0); printf("WATCH-STARTED %s %s\n", BOOK, VID); return 0;
}

static int stage(const char *name, int base, int weight, const char *msg, char *const av[]) {
    char m[200]; snprintf(m, sizeof m, "%s", msg); put_status(name, base, m);
    int r = exe_run(av, 1);
    if (r) { char f[260]; snprintf(f, sizeof f, "%s failed (exit %d), see %s.%s.log", name, r, BOOK, VID); put_status("failed", base, f); return r; }
    (void)weight; return 0;
}
static void clear_dir_files(const char *d) {
    DIR *dir = opendir(d); if (!dir) return; struct dirent *e;
    while ((e = readdir(dir))) { if (e->d_name[0] == '.') continue; char p[P]; snprintf(p, sizeof p, "%s/%s", d, e->d_name); struct stat s; if (!lstat(p, &s) && S_ISREG(s.st_mode) && (strstr(e->d_name, ".mp4") || strstr(e->d_name, ".mp3") || strstr(e->d_name, ".srt") || strstr(e->d_name, ".script.md"))) remove(p); }
    closedir(dir);
}
static int do_run(void) {
    paths(); mkdir(WDIR, 0755); remove(LOG);
    char host[120], les[P], ops[P], work[P], shots[P], dd[P];
    if (!render_host(host, sizeof host)) { put_status("failed", 0, "no render machine is set"); return 3; }
    if (!lesson_file(les, sizeof les)) { put_status("failed", 0, "no film recipe"); return 3; }
    mkdir(OUTD, 0755);
    snprintf(ops, sizeof ops, "%s/&.widgits/_shared-lib/ops/+x", HOUSE); snprintf(work, sizeof work, "/tmp/tutorial_watch_work_%s.%s", BOOK, VID); snprintf(shots, sizeof shots, "%s/shots", work);
    { char cmd[P * 2]; snprintf(cmd, sizeof cmd, "rm -rf '%s'", work); if (system(cmd)) {} } mkdir(work, 0755); mkdir(shots, 0755);
    char film[P], shoot[P], tvo[P]; snprintf(film, sizeof film, "%s/tutorial_film_op.+x", ops); snprintf(shoot, sizeof shoot, "%s/tutorial_shoot_op.+x", ops); snprintf(tvo, sizeof tvo, "%s/tutorial_video_op.+x", ops);
    int r = 0; (void)tvo;
    /* 1 photographs, when the recipe has a scenes file (<lesson>.scenes.pdl: APP row + SCENE rows) */
    char sc[P], base[P]; snprintf(base, sizeof base, "%s", les); char *dot = strstr(base, ".pdl"); if (dot) *dot = 0; snprintf(sc, sizeof sc, "%s/@.apps/%s/%s.scenes.pdl", HOUSE, BOOK, base);
    int have_scenes = !access(sc, R_OK), fallback = 0;
    if (have_scenes) {
        char app[P] = ""; FILE *f = fopen(sc, "r"); char b[P]; while (f && fgets(b, sizeof b, f)) if (!strncmp(b, "APP | ", 6)) snprintf(app, sizeof app, "%s/%s", HOUSE, trim(b + 6)); if (f) fclose(f);
        if (!app[0]) snprintf(app, sizeof app, "%s/@.apps/rpg-edit-hq", HOUSE);
        char *av[] = { shoot, "scene", HOUSE, sc, shots, app, NULL };
        if ((r = stage("shoot", 0, 25, "photographing the real board", av))) return 6;
        fallback = 1;
    }
    snprintf(dd, sizeof dd, "%s/out", work); mkdir(dd, 0755);
    { char *av[12]; int a = 0; av[a++] = film; av[a++] = HOUSE; av[a++] = "frames"; av[a++] = BOOK; av[a++] = VID; av[a++] = dd; if (fallback) { av[a++] = "--shots"; av[a++] = shots; av[a++] = "--fallback"; av[a++] = "slides"; } av[a] = NULL;
      if ((r = stage("frames", 25, 5, "drawing the pictures", av))) return 6; }
    { char *av[] = { film, HOUSE, "narrate", BOOK, VID, dd, "--host", host, NULL }; if ((r = stage("narrate", 30, 45, "the voice is made on the render machine", av))) return 6; }
    { char *av[] = { film, HOUSE, "assemble", BOOK, VID, dd, NULL }; if ((r = stage("assemble", 75, 20, "putting the film together", av))) return 6; }
    clear_dir_files(OUTD);
    { char *av[] = { film, HOUSE, "deliver", BOOK, VID, dd, "--out", OUTD, "--date", "2000-01-01", NULL }; if ((r = stage("deliver", 95, 5, "saving the one temporary copy", av))) return 6; }
    /* the export the recipe asks for (VIDEO row out: XO = the owner's XO folder of the day, the default): a second deliver WITHOUT --out. It never overwrites (exit 5 = this film is already there, fine); out = - means no export. */
    char xo_note[160] = ""; { char *av[] = { film, HOUSE, "deliver", BOOK, VID, dd, NULL }; int xr = exe_run(av, 1); snprintf(xo_note, sizeof xo_note, "%s", xr == 0 ? " and exported to the XO folder" : xr == 5 ? " (XO already has a film with this name: NOT overwritten)" : " (not exported: see the log)"); }
    /* the delivered film: the newest .mp4 in the folder; hand it to the in-house player (open the player when it is not running) */
    char mp4[P] = ""; DIR *dir = opendir(OUTD); struct dirent *e; time_t best = 0;
    while (dir && (e = readdir(dir))) { size_t l = strlen(e->d_name); if (l > 4 && !strcmp(e->d_name + l - 4, ".mp4")) { char p[P]; snprintf(p, sizeof p, "%s/%s", OUTD, e->d_name); struct stat s; if (!stat(p, &s) && s.st_mtime >= best) { best = s.st_mtime; snprintf(mp4, sizeof mp4, "%s", p); } } }
    if (dir) closedir(dir);
    if (!mp4[0]) { put_status("failed", 95, "no film file after deliver"); return 6; }
    { char pdir[P], vp[P], opener[P]; snprintf(pdir, sizeof pdir, "%s/&.hq-apps/video-player-hq", HOUSE); snprintf(vp, sizeof vp, "%s/ops/+x/video_player_op.+x", pdir); snprintf(opener, sizeof opener, "%s/open_video_player_hq.sh", pdir);
      /* open the player first when it is not running (the bracket keeps pgrep from matching its own sh -c line), then: clear the queue, add this film, play item 0 */
      if (system("pgrep -f '[v]ideo_player_manager' >/dev/null 2>&1")) { char *ao[] = { "sh", opener, HOUSE, NULL }; (void)exe_run(ao, 1); usleep(2500000); }
      { char *a1[] = { vp, pdir, "clear", NULL }; (void)exe_run(a1, 1); char *a2[] = { vp, pdir, "add", mp4, NULL }; (void)exe_run(a2, 1); char *a3[] = { vp, pdir, "play", "0", NULL }; (void)exe_run(a3, 1); } }
    { char cmd[P * 2]; snprintf(cmd, sizeof cmd, "rm -rf '%s'", work); if (system(cmd)) {} }
    char done[P + 40]; snprintf(done, sizeof done, "ready: %s%s", strrchr(mp4, '/') + 1, xo_note); put_status("done", 100, done); return 0;
}

int main(int argc, char **argv) {
    if (argc < 3) { fputs("usage: tutorial_watch_op start <book> <video-id> [<pkg> <house>] | run <house> <book> <video-id> | status <house> <book> <video-id>\n", stderr); return 2; }
    if (!strcmp(argv[1], "start")) {
        if (argc < 4) return 2; const char *h = argc >= 6 ? argv[argc - 1] : getenv("HOUSE"); if (!h || !*h || strlen(h) > P - 200) return 2;
        snprintf(HOUSE, sizeof HOUSE, "%s", h); if (strcmp(argv[2], "-") && !word_ok(argv[2])) return 2; if (strcmp(argv[3], "-") && !word_ok(argv[3])) return 2;
        snprintf(BOOK, sizeof BOOK, "%s", argv[2]); snprintf(VID, sizeof VID, "%s", argv[3]); return do_start();
    }
    if ((!strcmp(argv[1], "run") || !strcmp(argv[1], "status")) && argc == 5) {
        if (strlen(argv[2]) > P - 200 || !word_ok(argv[3]) || !word_ok(argv[4])) return 2;
        snprintf(HOUSE, sizeof HOUSE, "%s", argv[2]); snprintf(BOOK, sizeof BOOK, "%s", argv[3]); snprintf(VID, sizeof VID, "%s", argv[4]); paths();
        if (!strcmp(argv[1], "status")) { FILE *f = fopen(STAT, "r"); if (!f) { puts("stage=none"); return 3; } char b[P]; while (fgets(b, sizeof b, f)) fputs(b, stdout); fclose(f); return 0; }
        return do_run();
    }
    fputs("usage: see header\n", stderr); return 2;
}
