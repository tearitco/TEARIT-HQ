/* board_rec_op - F9 on a board window: start or stop a video recording of its editor window (owner 2026-12-28: "if held can it dump mp4? ... F8? F9?").
 *   board_rec_op toggle <project_root>    no recording running: start one; one running: stop it and keep the file
 *   board_rec_op status <project_root>    prints REC <out> <seconds> while one runs, else IDLE
 * Why a toggle and not a hold: the board only receives key PRESSES (the renderer forwards no key release), so a hold cannot be seen; a held key would just repeat. Same shape as the cli-hq mic button (press to start, press to stop, 30 s cap).
 * How: finds the editor window the way dump_board_frame.sh does (project_root/pieces/system/real_project_root.txt names the host app, the registry row `title=<app> board` with minimized=0 gives the X window id), then runs
 *   nice -n 15 ffmpeg -f x11grab -window_id <id> -framerate 12 -t <cap> -c:v libx264 -preset ultrafast -crf 30 ... out.mp4
 * ffmpeg ends itself at the cap (BOARD_REC_MAX seconds, default 30), so a forgotten recording cannot run away; the stop key sends SIGINT so the mp4 is finalised. The process is registered in #.desktop/proc_registry.pdl (proc_reg_op, owner = the window's process, lifetime owner).
 * Output: $BOARD_DUMP_DIR or ~/Documents/temp if it exists, else /tmp: board-YYYYmmdd-HHMMSS.mp4. The path is also written to /tmp/board-rec-last.txt (BOARD_REC_LAST overrides) for agents. State: <house>/#.desktop/board_rec.txt (pid= out= win= start=), one small file, removed on stop.
 * Exit: 0 ok, 2 usage, 3 no editor window (a standalone board has no X window id), 4 ffmpeg did not start.
 * Cost (say it in the commit): ffmpeg encodes the window at 12 fps niced, measured in the case notes / commit message, only while recording.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/board_rec_op.+x ops/board_rec_op.c */
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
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

#define PB 4096

static int first_line(const char *path, char *out, size_t cap) {
    FILE *f = fopen(path, "r"); if (!f) return 0;
    if (!fgets(out, (int)cap, f)) { fclose(f); return 0; }
    fclose(f); out[strcspn(out, "\r\n")] = 0; return 1;
}
static int kv_get(const char *path, const char *key, char *out, size_t cap) {
    FILE *f = fopen(path, "r"); if (!f) return 0; char ln[PB]; size_t kl = strlen(key);
    while (fgets(ln, sizeof ln, f)) if (!strncmp(ln, key, kl) && ln[kl] == '=') { snprintf(out, cap, "%s", ln + kl + 1); out[strcspn(out, "\r\n")] = 0; fclose(f); return 1; }
    fclose(f); return 0;
}
/* <project_root>/pieces/system/real_project_root.txt = <house>/@.apps/<app>/<something>; same split as dump_board_frame.sh */
static int host_of(const char *root, char *house, char *app, size_t cap) {
    char p[PB], host[PB]; snprintf(p, sizeof p, "%s/pieces/system/real_project_root.txt", root);
    if (!first_line(p, host, sizeof host)) return 0;
    char *at = strstr(host, "/@.apps/"); if (!at) return 0;
    snprintf(house, cap, "%.*s", (int)(at - host), host);
    const char *a = at + 8; const char *e = strchr(a, '/'); if (!e || e == a) return 0;
    snprintf(app, cap, "%.*s", (int)(e - a), a); return 1;
}
/* the live editor window of <app>: registry row with title=<app> board and minimized=0 */
static int find_window(const char *house, const char *app, unsigned long *win, long *wpid) {
    char dir[PB + 32], want[PB + 16]; snprintf(dir, sizeof dir, "%s/#.desktop", house); snprintf(want, sizeof want, "title=%s board", app);
    DIR *d = opendir(dir); if (!d) return 0; struct dirent *e; int hit = 0;
    while (!hit && (e = readdir(d))) {
        if (strncmp(e->d_name, "livedesk_hq_windows_", 20)) continue;
        char p[PB * 2], row[2048]; snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
        if (!first_line(p, row, sizeof row) || !strstr(row, want) || !strstr(row, "|minimized=0|")) continue;
        char *w = strstr(row, "win="); char *q = strstr(row, "|pid="); if (!w || !q) continue;
        *win = strtoul(w + 4, NULL, 0); *wpid = atol(q + 5); if (*win) hit = 1;
    }
    closedir(d); return hit;
}
static int ffmpeg_alive(long pid) {
    if (pid <= 1 || kill((pid_t)pid, 0) != 0) return 0;
    char p[64], c[64] = ""; snprintf(p, sizeof p, "/proc/%ld/comm", pid); return first_line(p, c, sizeof c) && !strcmp(c, "ffmpeg");
}
static void reg(const char *house, const char *verb, long pid, long owner, const char *app) {
    char bin[PB], ps[32], os[32]; snprintf(bin, sizeof bin, "%s/&.widgits/_shared-lib/ops/+x/proc_reg_op.+x", house);
    if (access(bin, X_OK) != 0) return;
    snprintf(ps, sizeof ps, "%ld", pid); snprintf(os, sizeof os, "%ld", owner);
    pid_t c = fork(); if (c < 0) return;
    if (c == 0) { int nul = open("/dev/null", O_RDWR); if (nul >= 0) { dup2(nul, 1); dup2(nul, 2); }
        if (!strcmp(verb, "register")) execl(bin, bin, house, "register", ps, "owner", os, "board-rec", app, "ffmpeg", (char *)NULL); else execl(bin, bin, house, "unregister", ps, (char *)NULL); _exit(127); }
    int st; waitpid(c, &st, 0);
}
/* redraw nudge (relay code 126): the 2D view paints its REC marker from board_rec.txt, so it must repaint when a recording starts or stops; the engine consumes the file, it does not grow */
/* the 3D view has no 2D marker: its HUD shows <session>/pieces/display/banner.txt (line 1 text, line 2 unix time) as `>> text` for 300 s (banner_op, bv_render_3d.c STATUS BANNER). Posted at start, removed at stop; a recording that ends at its cap leaves it until the 300 s run out. */
static void banner(const char *root, const char *text) { char p[PB * 2]; snprintf(p, sizeof p, "%s/pieces/display/banner.txt", root); if (!text) { unlink(p); return; } FILE *f = fopen(p, "w"); if (f) { fprintf(f, "%s\n%ld\n", text, (long)time(NULL)); fclose(f); } }
static void nudge(const char *root) { char p[PB * 2]; snprintf(p, sizeof p, "%s/pieces/apps/player_app/interact_relay.txt", root); FILE *f = fopen(p, "a"); if (f) { fputs("126\n", f); fclose(f); } }
static void ts_name(char *out, size_t cap, const char *dir) { time_t t = time(NULL); struct tm tm; localtime_r(&t, &tm); char s[64]; strftime(s, sizeof s, "board-%Y%m%d-%H%M%S.mp4", &tm); snprintf(out, cap, "%s/%s", dir, s); }

int main(int argc, char **argv) {
    if (argc < 3 || (strcmp(argv[1], "toggle") && strcmp(argv[1], "status"))) { fputs("usage: board_rec_op toggle|status <project_root>\n", stderr); return 2; }
    const char *root = argv[2]; char house[PB], app[PB];
    if (!host_of(root, house, app, sizeof house)) { fputs("board_rec_op: no editor host for this board (a standalone board has no window to record)\n", stderr); return 3; }
    char sp[PB + 40], pidv[32] = "", out[PB * 2] = "", startv[32] = ""; snprintf(sp, sizeof sp, "%s/#.desktop/board_rec.txt", house);
    long rpid = 0; if (kv_get(sp, "pid", pidv, sizeof pidv)) rpid = atol(pidv);
    kv_get(sp, "out", out, sizeof out); kv_get(sp, "start", startv, sizeof startv);
    int running = ffmpeg_alive(rpid);
    if (!strcmp(argv[1], "status")) { if (running) printf("REC %s %ld\n", out, (long)time(NULL) - atol(startv)); else puts("IDLE"); return 0; }
    if (running) {                                                    /* STOP: SIGINT so ffmpeg writes the mp4's index, then wait for it */
        kill((pid_t)rpid, SIGINT);
        for (int i = 0; i < 80 && ffmpeg_alive(rpid); i++) usleep(100000);
        if (ffmpeg_alive(rpid)) { kill((pid_t)rpid, SIGTERM); for (int i = 0; i < 20 && ffmpeg_alive(rpid); i++) usleep(100000); }
        unlink(sp); reg(house, "unregister", rpid, 0, app);
        banner(root, NULL); nudge(root);   /* repaint without the REC marker */
        struct stat st; long sz = stat(out, &st) == 0 ? (long)st.st_size : -1;
        printf("REC stopped %s (%ld bytes)\n", out, sz); return 0;
    }
    if (rpid > 0) { unlink(sp); reg(house, "unregister", rpid, 0, app); } /* a stale state: the recording ended itself at the cap */
    unsigned long win = 0; long wpid = 0;
    if (!find_window(house, app, &win, &wpid)) { fprintf(stderr, "board_rec_op: no open (not minimized) '%s board' window\n", app); return 3; }
    const char *d = getenv("BOARD_DUMP_DIR"); char dir[PB]; struct stat ds;
    if (d && *d && stat(d, &ds) == 0 && S_ISDIR(ds.st_mode)) snprintf(dir, sizeof dir, "%s", d);
    else { const char *h = getenv("HOME"); char pd[PB]; snprintf(pd, sizeof pd, "%s/Documents/temp", h ? h : ""); if (h && stat(pd, &ds) == 0 && S_ISDIR(ds.st_mode)) snprintf(dir, sizeof dir, "%s", pd); else snprintf(dir, sizeof dir, "/tmp"); }
    ts_name(out, sizeof out, dir);
    const char *mx = getenv("BOARD_REC_MAX"); int cap = mx && atoi(mx) > 0 && atoi(mx) <= 120 ? atoi(mx) : 30;
    const char *disp = getenv("DISPLAY"); if (!disp || !*disp) disp = ":0";
    char winv[32], capv[16]; snprintf(winv, sizeof winv, "%lu", win); snprintf(capv, sizeof capv, "%d", cap);
    pid_t c = fork(); if (c < 0) { perror("fork"); return 4; }
    if (c == 0) {
        setsid(); int nul = open("/dev/null", O_RDONLY); if (nul >= 0) dup2(nul, 0);
        int lg = open("/tmp/board-rec.log", O_WRONLY | O_CREAT | O_TRUNC, 0644); if (lg >= 0) { dup2(lg, 1); dup2(lg, 2); }
        execlp("nice", "nice", "-n", "15", "ffmpeg", "-nostdin", "-loglevel", "error", "-y", "-f", "x11grab", "-draw_mouse", "0", "-framerate", "12", "-window_id", winv, "-i", disp,
               "-t", capv, "-vf", "scale=trunc(iw/2)*2:trunc(ih/2)*2", "-c:v", "libx264", "-preset", "ultrafast", "-crf", "30", "-pix_fmt", "yuv420p", "-threads", "2", out, (char *)NULL);
        _exit(127);
    }
    int st = 0; usleep(700000);
    if (waitpid(c, &st, WNOHANG) == c) { fputs("board_rec_op: ffmpeg did not start (see /tmp/board-rec.log)\n", stderr); return 4; }
    FILE *f = fopen(sp, "w"); if (f) { fprintf(f, "pid=%ld\nout=%s\nwin=%lu\nstart=%ld\n", (long)c, out, win, (long)time(NULL)); fclose(f); }
    reg(house, "register", (long)c, wpid, app);
    banner(root, "REC - press F9 to stop"); nudge(root);   /* repaint with the REC marker */
    const char *lp = getenv("BOARD_REC_LAST"); FILE *lf = fopen(lp && *lp ? lp : "/tmp/board-rec-last.txt", "w"); if (lf) { fprintf(lf, "%s\n", out); fclose(lf); }
    printf("REC started %s (max %d s, stop with F9)\n", out, cap); return 0;
}
