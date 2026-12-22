/* win_layout_op.c - remember where the open book windows are, and bring them back.
 * Written 2026-12-21 (owner: "restart all my windows. they should be saved and auto restart").
 *
 *   win_layout_op save    <house> <out.pdl> [--desk D] [--proc P] [--xgeom]
 *   win_layout_op plan    <house> <layout.pdl> [--desk D] [--proc P]
 *   win_layout_op restore <house> <layout.pdl> [--desk D] [--proc P] [--wait SEC] [--dry]
 *
 * A book window is a khtpm_core_render process whose first file argument is <app>/.../board/pchq-board.xhtpm.
 * Its registry row is <D>/livedesk_hq_windows_<pid>.txt (D = <house>/#.desktop, P = /proc, both overridable for a test).
 * Which book and page it shows is NOT in the registry: it is map_id / desk_id in that window's own package
 * (<app>/<app>-pchq for the first window, <app>/instances/<id> for an extra one), file pieces/world_01/state.txt.
 *
 * save    writes one row per live book window (main first, then by pid):
 *           LAYOUT | <app> | <slot> | <book> | <page> | <x> | <y> | <w> | <h> | <minimized>      (slot = main or the instance id)
 * plan    prints OPEN <app> <book> <page> <x> <y> for each saved row with no live window on the same app+book+page, then
 *         the line  plan open=<n> have=<m>.
 * restore does the plan: for each OPEN row it writes book= and page= into <app>/state/last_book.txt (the editor's own "open
 *         where I was" file), runs  sh <app>/button.sh run  (the editor's own launcher; it takes the extra-window path by
 *         itself when the first window is alive), waits up to --wait seconds (default 150) for a NEW registry row, moves that
 *         window to x,y with one XMoveWindow (the id is in the row), and puts last_book.txt back BYTE FOR BYTE. Rows are
 *         done one at a time. --dry prints the same OPEN lines and does nothing else.
 * save with no open book window leaves the old file alone (after a crash the desktop may be empty for a moment; an empty save would erase the memory).
 * Never kills anything, never writes any file but the out.pdl and (put back) last_book.txt. Judge: jobs/win_layout_judge.txt.
* Also (2026-12-22): TOOL rows for tool windows in TOOLS[] (co-lab); see load_tools.
 * Build: gcc -std=gnu11 -O2 -Wall -Wextra -o ops/+x/win_layout_op.+x ops/win_layout_op.c -lX11 */
#define _GNU_SOURCE
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <X11/Xlib.h>

#define PB 4352
#define MAXW 64
typedef struct { int pid; unsigned long win; int x, y, w, h, min; char app[128], slot[64], book[96], page[96]; } Win;

/* TOOL windows (2026-12-22, owner: the co-lab window was not restored after a desk restart): a window that is not a book board but has its own launcher.
 * Matched by the registry row title; launched by `bash <house>/<launcher> <house>` (the launcher takes the house root); saved as  TOOL | <name> | x | y | w | h | minimized. */
static const struct { const char *title, *name, *launcher; } TOOLS[] = { { "Co-lab-h-ai", "co-lab-hai", "&.hq-apps/co-lab-hai/button.sh" } };
#define NTOOLS ((int)(sizeof TOOLS / sizeof TOOLS[0]))
typedef struct { int tool, pid; unsigned long win; int x, y, w, h, min; } ToolWin;
static int kv(const char *file, const char *key, char *out, size_t cap) {
    out[0] = 0; FILE *f = fopen(file, "r"); if (!f) return 0;
    char ln[512]; size_t kl = strlen(key);
    while (fgets(ln, sizeof ln, f)) if (!strncmp(ln, key, kl) && ln[kl] == '=') { snprintf(out, cap, "%s", ln + kl + 1); out[strcspn(out, "\r\n")] = 0; fclose(f); return 1; }
    fclose(f); return 0;
}
static const char *field(const char *line, const char *key, char *out, size_t cap) {
    size_t kl = strlen(key); const char *p = line; out[0] = 0;
    while (p && *p) {
        if (!strncmp(p, key, kl) && p[kl] == '=') { const char *v = p + kl + 1, *e = strchr(v, '|'); size_t l = e ? (size_t)(e - v) : strlen(v); if (l >= cap) l = cap - 1; memcpy(out, v, l); out[l] = 0; return out; }
        p = strchr(p, '|'); if (p) p++;
    }
    return NULL;
}
static int cmpw(const void *a, const void *b) {
    const Win *x = a, *y = b; int mx = !strcmp(x->slot, "main"), my = !strcmp(y->slot, "main");
    if (mx != my) {
        return my - mx;
    }
    return x->pid - y->pid;
}
/* the xhtpm argument of a process: the first cmdline argument that ends in /board/pchq-board.xhtpm */
static int board_arg(const char *proc, int pid, char *out, size_t cap) {
    char p[PB]; snprintf(p, sizeof p, "%s/%d/cmdline", proc, pid);
    FILE *f = fopen(p, "r"); if (!f) return 0;
    static char buf[32768]; size_t n = fread(buf, 1, sizeof buf - 1, f); fclose(f); buf[n] = 0;
    const char *suf = "/board/pchq-board.xhtpm";
    for (size_t i = 0; i < n; i += strlen(buf + i) + 1) { size_t l = strlen(buf + i); if (l > strlen(suf) && !strcmp(buf + i + l - strlen(suf), suf)) { snprintf(out, cap, "%.*s", (int)(l - strlen(suf)), buf + i); return 1; } }
    return 0;
}
static int load(const char *desk, const char *proc, Win *w, int cap) {
    DIR *d = opendir(desk); if (!d) return -1;
    int n = 0; struct dirent *e;
    while ((e = readdir(d)) && n < cap) {
        const char *pre = "livedesk_hq_windows_"; if (strncmp(e->d_name, pre, strlen(pre))) continue;
        char path[PB]; snprintf(path, sizeof path, "%s/%s", desk, e->d_name);
        FILE *f = fopen(path, "r"); if (!f) continue;
        char line[2048], t[64]; if (!fgets(line, sizeof line, f)) { fclose(f); continue; } fclose(f);
        Win *c = &w[n]; memset(c, 0, sizeof *c);
        if (!field(line, "pid", t, sizeof t)) {
            continue;
        }
        c->pid = atoi(t);
        if (field(line, "win", t, sizeof t)) c->win = strtoul(t, NULL, 0);
        c->x = field(line, "x", t, sizeof t) ? atoi(t) : 0; c->y = field(line, "y", t, sizeof t) ? atoi(t) : 0;
        c->w = field(line, "w", t, sizeof t) ? atoi(t) : 0; c->h = field(line, "h", t, sizeof t) ? atoi(t) : 0;
        c->min = field(line, "minimized", t, sizeof t) ? atoi(t) : 0;
        char bd[PB]; if (c->pid <= 0 || !board_arg(proc, c->pid, bd, sizeof bd)) continue;   /* not a book window, or not alive */
        /* bd = <...>/<app> or <...>/<app>/instances/<id> (the folder above /board) */
        char *ins = strstr(bd, "/instances/"); char pkg[PB], appdir[PB];
        if (ins) { snprintf(c->slot, sizeof c->slot, "%s", ins + 11); snprintf(appdir, sizeof appdir, "%.*s", (int)(ins - bd), bd); snprintf(pkg, sizeof pkg, "%s/instances/%s", appdir, c->slot); }
        else { snprintf(c->slot, sizeof c->slot, "main"); snprintf(appdir, sizeof appdir, "%s", bd); const char *b = strrchr(appdir, '/'); snprintf(pkg, sizeof pkg, "%s/%s-pchq", appdir, b ? b + 1 : appdir); }
        const char *an = strrchr(appdir, '/'); snprintf(c->app, sizeof c->app, "%s", an ? an + 1 : appdir);
        char sf[PB]; snprintf(sf, sizeof sf, "%s/pieces/world_01/state.txt", pkg);
        if (!kv(sf, "map_id", c->book, sizeof c->book) || !kv(sf, "desk_id", c->page, sizeof c->page)) continue;
        n++;
    }
    closedir(d); qsort(w, (size_t)n, sizeof *w, cmpw); return n;
}
/* live tool windows: a registry row whose title is in TOOLS and whose process is alive */
static int load_tools(const char *desk, const char *proc, ToolWin *t, int cap) {
    DIR *d = opendir(desk); if (!d) return -1;
    int n = 0; struct dirent *e;
    while ((e = readdir(d)) && n < cap) {
        const char *pre = "livedesk_hq_windows_"; if (strncmp(e->d_name, pre, strlen(pre))) continue;
        char path[PB]; snprintf(path, sizeof path, "%s/%s", desk, e->d_name);
        FILE *f = fopen(path, "r"); if (!f) continue;
        char line[2048], v[128]; if (!fgets(line, sizeof line, f)) { fclose(f); continue; } fclose(f);
        if (!field(line, "title", v, sizeof v)) continue;
        int k = -1; for (int i = 0; i < NTOOLS; i++) if (!strcmp(v, TOOLS[i].title)) k = i;
        if (k < 0) continue;
        char pv[32]; if (!field(line, "pid", pv, sizeof pv)) continue;
        int pid = atoi(pv); char pp[PB]; snprintf(pp, sizeof pp, "%s/%d", proc, pid); struct stat st; if (pid <= 0 || stat(pp, &st)) continue;   /* a stale row of a dead process */
        ToolWin *o = &t[n++]; memset(o, 0, sizeof *o); o->tool = k; o->pid = pid;
        o->win = field(line, "win", v, sizeof v) ? strtoul(v, NULL, 0) : 0;
        o->x = field(line, "x", v, sizeof v) ? atoi(v) : 0; o->y = field(line, "y", v, sizeof v) ? atoi(v) : 0;
        o->w = field(line, "w", v, sizeof v) ? atoi(v) : 0; o->h = field(line, "h", v, sizeof v) ? atoi(v) : 0;
        o->min = field(line, "minimized", v, sizeof v) ? atoi(v) : 0;
    }
    closedir(d); return n;
}
static int have(const Win *w, int n, const char *app, const char *book, const char *page) {
    for (int i = 0; i < n; i++) if (!strcmp(w[i].app, app) && !strcmp(w[i].book, book) && !strcmp(w[i].page, page)) return 1;
    return 0;
}
static int rd_all(const char *path, char *buf, size_t cap) { FILE *f = fopen(path, "rb"); if (!f) return -1; size_t n = fread(buf, 1, cap - 1, f); fclose(f); buf[n] = 0; return (int)n; }
static int wr_all(const char *path, const char *buf, size_t n) { FILE *f = fopen(path, "wb"); if (!f) return -1; fwrite(buf, 1, n, f); return fclose(f); }

typedef struct { char app[128], slot[64], book[96], page[96]; int x, y, w, h, min; } Row;
static int rows(const char *file, Row *r, int cap) {
    FILE *f = fopen(file, "r"); if (!f) return -1; int n = 0; char ln[1024];
    while (fgets(ln, sizeof ln, f) && n < cap) {
        if (strncmp(ln, "LAYOUT | ", 9)) {
            continue;
        }
        ln[strcspn(ln, "\r\n")] = 0;
        char *fl[10]; int k = 0; char *p = ln + 9; fl[k++] = p; while (k < 10 && (p = strstr(p, " | "))) { *p = 0; p += 3; fl[k++] = p; }
        if (k < 9) continue;
        Row *o = &r[n++]; memset(o, 0, sizeof *o);
        snprintf(o->app, sizeof o->app, "%s", fl[0]); snprintf(o->slot, sizeof o->slot, "%s", fl[1]); snprintf(o->book, sizeof o->book, "%s", fl[2]); snprintf(o->page, sizeof o->page, "%s", fl[3]);
        o->x = atoi(fl[4]); o->y = atoi(fl[5]); o->w = atoi(fl[6]); o->h = atoi(fl[7]); o->min = k > 8 ? atoi(fl[8]) : 0;
    }
    fclose(f); return n;
}
static int idok(const char *s) { if (!*s) return 0; for (; *s; s++) if (!isalnum((unsigned char)*s) && *s != '_' && *s != '-') return 0; return 1; }
static int xerr(Display *d, XErrorEvent *e) {
    (void)d;
    (void)e;
    return 0;
}
/* --xgeom: replace the registry x,y,w,h of each window by what X reports now (the registry holds the renderer's own last idea, which can be a stale initial value, e.g. x=80 while the window stands at 140). A window X does not know keeps its registry numbers. */
static void real_geometry(Win *w, int n) {
    Display *d = XOpenDisplay(NULL);
    if (!d) {
        return;
    }
    XSetErrorHandler(xerr);
    for (int i = 0; i < n; i++) {
        Window root, child;
        int gx, gy, rx, ry;
        unsigned gw, gh, bw, dp;
        if (!w[i].win || !XGetGeometry(d, w[i].win, &root, &gx, &gy, &gw, &gh, &bw, &dp)) {
            continue;
        }
        if (XTranslateCoordinates(d, w[i].win, root, 0, 0, &rx, &ry, &child)) {
            w[i].x = rx;
            w[i].y = ry;
            w[i].w = (int)gw;
            w[i].h = (int)gh;
        }
    }
    XCloseDisplay(d);
}
static int isdir(const char *p) { struct stat s; return !stat(p, &s) && S_ISDIR(s.st_mode); }

int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "usage: win_layout_op save|plan|restore <house> <file> [--desk D] [--proc P] [--wait SEC] [--dry] [--xgeom]\n"); return 2; }
    const char *verb = argv[1], *house = argv[2], *file = argv[3], *proc = "/proc"; int wait_s = 150, dry = 0, xgeom = 0;
    char desk[PB]; snprintf(desk, sizeof desk, "%s/#.desktop", house);
    for (int i = 4; i < argc; i++) {
        if (!strcmp(argv[i], "--desk") && i + 1 < argc) snprintf(desk, sizeof desk, "%s", argv[++i]);
        else if (!strcmp(argv[i], "--proc") && i + 1 < argc) proc = argv[++i];
        else if (!strcmp(argv[i], "--wait") && i + 1 < argc) wait_s = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--dry")) dry = 1;
        else if (!strcmp(argv[i], "--xgeom")) {
            xgeom = 1;
        }
        else { fprintf(stderr, "win_layout_op: unknown argument %s\n", argv[i]); return 2; }
    }
    if (!isdir(desk) || !isdir(proc)) { fprintf(stderr, "win_layout_op: not a directory\n"); return 2; }
    static Win w[MAXW]; int n = load(desk, proc, w, MAXW); if (n < 0) return 2;
    if (!strcmp(verb, "save")) {
        if (xgeom) {
            real_geometry(w, n);
        }
        if (n == 0) {
            printf("save windows=0 (kept the old file)\n");
            return 0;
        }
        char tmp[PB]; snprintf(tmp, sizeof tmp, "%s.tmp", file); FILE *o = fopen(tmp, "w"); if (!o) { fprintf(stderr, "win_layout_op: cannot write %s\n", file); return 2; }
        fprintf(o, "# win_layout_op save (generated): one LAYOUT row per open book window; restored by win_layout_op restore\n");
        for (int i = 0; i < n; i++) fprintf(o, "LAYOUT | %s | %s | %s | %s | %d | %d | %d | %d | %d\n", w[i].app, w[i].slot, w[i].book, w[i].page, w[i].x, w[i].y, w[i].w, w[i].h, w[i].min);
        if (fclose(o) || rename(tmp, file)) { remove(tmp); return 2; }
        { static ToolWin tw[8]; int nt = load_tools(desk, proc, tw, 8); if (nt > 0) {
            if (xgeom) { static Win tmp[8]; for (int i = 0; i < nt; i++) { memset(&tmp[i], 0, sizeof tmp[i]); tmp[i].win = tw[i].win; tmp[i].x = tw[i].x; tmp[i].y = tw[i].y; tmp[i].w = tw[i].w; tmp[i].h = tw[i].h; } real_geometry(tmp, nt); for (int i = 0; i < nt; i++) { tw[i].x = tmp[i].x; tw[i].y = tmp[i].y; tw[i].w = tmp[i].w; tw[i].h = tmp[i].h; } }
            FILE *ap = fopen(file, "a"); if (ap) { for (int i = 0; i < nt; i++) fprintf(ap, "TOOL | %s | %d | %d | %d | %d | %d\n", TOOLS[tw[i].tool].name, tw[i].x, tw[i].y, tw[i].w, tw[i].h, tw[i].min); fclose(ap); } } }
        printf("save windows=%d\n", n); return 0;
    }
    if (strcmp(verb, "plan") && strcmp(verb, "restore")) { fprintf(stderr, "win_layout_op: unknown verb %s\n", verb); return 2; }
    static Row r[MAXW]; int nr = rows(file, r, MAXW); if (nr < 0) { fprintf(stderr, "win_layout_op: cannot read %s\n", file); return 2; }
    int open = 0, got = 0;
    for (int i = 0; i < nr; i++) {
        if (have(w, n, r[i].app, r[i].book, r[i].page)) { got++; continue; }
        if (!idok(r[i].app) || !idok(r[i].book) || !idok(r[i].page)) { fprintf(stderr, "win_layout_op: refusing row with an unsafe id: %s %s %s\n", r[i].app, r[i].book, r[i].page); continue; }
        printf("OPEN %s %s %s %d %d\n", r[i].app, r[i].book, r[i].page, r[i].x, r[i].y); open++;
        if (strcmp(verb, "restore") || dry) continue;
        char lb[PB], btn[PB], saved[1024]; snprintf(lb, sizeof lb, "%s/@.apps/%s/state/last_book.txt", house, r[i].app); snprintf(btn, sizeof btn, "%s/@.apps/%s/button.sh", house, r[i].app);
        int sl = rd_all(lb, saved, sizeof saved); char nb[256]; int nl = snprintf(nb, sizeof nb, "book=%s\npage=%s\n", r[i].book, r[i].page);
        if (access(btn, R_OK) || wr_all(lb, nb, (size_t)nl)) { fprintf(stderr, "win_layout_op: cannot prepare %s\n", r[i].app); continue; }
        int before[MAXW], nb0 = n; for (int k = 0; k < n; k++) before[k] = w[k].pid;
        pid_t c = fork();
        if (c == 0) {
            if (chdir(house) != 0 || !freopen("/dev/null", "w", stdout) || !freopen("/dev/null", "w", stderr)) {
                _exit(126);
            }
            execlp("sh", "sh", btn, "run", (char *)NULL); _exit(127); }
        unsigned long newwin = 0; int moved = 0;
        for (int t = 0; t < wait_s && !moved; t++) {
            sleep(1); int m = load(desk, proc, w, MAXW); if (m < 0) break; n = m;
            for (int k = 0; k < n && !moved; k++) { int old = 0; for (int j = 0; j < nb0; j++) if (before[j] == w[k].pid) old = 1; if (!old && w[k].win) { newwin = w[k].win; moved = 1; } }
        }
        if (moved) { Display *d = XOpenDisplay(NULL); if (d) { sleep(2); XMoveWindow(d, newwin, r[i].x, r[i].y); XFlush(d); XCloseDisplay(d); } printf("MOVED 0x%lx %d %d\n", newwin, r[i].x, r[i].y); }
        else printf("TIMEOUT %s %s %s\n", r[i].app, r[i].book, r[i].page);
        if (sl >= 0) wr_all(lb, saved, (size_t)sl); else remove(lb);   /* the editor's own file goes back byte for byte */
        if (c > 0) waitpid(c, NULL, WNOHANG);
    }
    { FILE *tf = fopen(file, "r"); char ln[512]; static ToolWin live[8]; int nl2 = load_tools(desk, proc, live, 8);
      while (tf && fgets(ln, sizeof ln, tf)) { if (strncmp(ln, "TOOL | ", 7)) continue; char nm[64]; int x, y, ww, hh, mn;
        if (sscanf(ln + 7, "%63[^ ] | %d | %d | %d | %d | %d", nm, &x, &y, &ww, &hh, &mn) < 5) continue;
        int k = -1; for (int i = 0; i < NTOOLS; i++) if (!strcmp(nm, TOOLS[i].name)) k = i; if (k < 0) continue;
        int alive = 0; for (int i = 0; i < nl2; i++) if (live[i].tool == k) alive = 1; if (alive) { got++; continue; }
        printf("OPEN TOOL %s %d %d\n", nm, x, y); open++; if (strcmp(verb, "restore") || dry) continue;
        char btn[PB]; snprintf(btn, sizeof btn, "%s/%s", house, TOOLS[k].launcher); if (access(btn, R_OK)) { fprintf(stderr, "win_layout_op: no launcher %s\n", btn); continue; }
        int before[8], nb0 = nl2; for (int i = 0; i < nl2; i++) before[i] = live[i].pid;
        pid_t c = fork(); if (c == 0) { if (chdir(house) != 0 || !freopen("/dev/null", "w", stdout) || !freopen("/dev/null", "w", stderr)) _exit(126); execlp("bash", "bash", btn, house, (char *)NULL); _exit(127); }
        unsigned long nw = 0; for (int t2 = 0; t2 < wait_s && !nw; t2++) { sleep(1); int m = load_tools(desk, proc, live, 8); if (m < 0) break; nl2 = m; for (int i = 0; i < nl2 && !nw; i++) { int old = 0; for (int j = 0; j < nb0; j++) if (before[j] == live[i].pid) old = 1; if (!old && live[i].tool == k && live[i].win) nw = live[i].win; } }
        if (nw) { Display *d = XOpenDisplay(NULL); if (d) { sleep(2); XMoveWindow(d, nw, x, y); XFlush(d); XCloseDisplay(d); } printf("MOVED 0x%lx %d %d\n", nw, x, y); } else printf("TIMEOUT TOOL %s\n", nm);
        if (c > 0) waitpid(c, NULL, WNOHANG); }
      if (tf) fclose(tf); }
    printf("plan open=%d have=%d\n", open, got); return 0;
}
