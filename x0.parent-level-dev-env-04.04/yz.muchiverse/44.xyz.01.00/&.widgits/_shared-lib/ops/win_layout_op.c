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
 * Build: gcc -std=gnu11 -O2 -Wall -Wextra -o ops/+x/win_layout_op.+x ops/win_layout_op.c -lX11      (Windows: build_khtpm_strip_win.ps1, no X11) */
#define _GNU_SOURCE
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#else
#include <sys/wait.h>
#include <X11/Xlib.h>
#endif

#define PB 4352
#define MAXW 64
typedef struct { int pid; unsigned long win; int x, y, w, h, min; char app[128], slot[64], book[96], page[96]; } Win;

/* TOOL windows (2026-12-22, owner: the co-lab window was not restored after a desk restart): a window that is not a book board but has its own launcher.
 * Matched by the registry row title; launched by `bash <house>/<launcher> <house>` (the launcher takes the house root); saved as  TOOL | <name> | x | y | w | h | minimized. */
static const struct { const char *title, *name, *launcher; } TOOLS[] = { { "Co-lab-h-ai", "co-lab-hai", "&.hq-apps/co-lab-hai/button.sh" } };
#define NTOOLS ((int)(sizeof TOOLS / sizeof TOOLS[0]))
typedef struct { int tool, pid; unsigned long win; int x, y, w, h, min; } ToolWin;

/* ---- the calls that differ per OS (Windows twins 2026-12-24) ----
 * proc_alive / proc_cmdline: with the default --proc (/proc) Windows asks the system; with --proc <folder> both read the folder, so the judge tests the same code.
 * win_geometry / win_move: on Windows the id in a registry row is an address inside the renderer, of no use to another program, so the window is found by its pid.
 * launch: the app's own launcher, button.sh here and button.ps1 on Windows; no window, no output, never waited for. */
#ifdef _WIN32
typedef LONG (WINAPI *QueryProc)(HANDLE, int, PVOID, ULONG, PULONG);
typedef struct { USHORT len, max; WCHAR *text; } UniText;
static HANDLE proc_open(int pid) {
    HANDLE h = pid > 0 ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, (DWORD)pid) : NULL;
    if (h && WaitForSingleObject(h, 0) != WAIT_TIMEOUT) { CloseHandle(h); return NULL; }      /* it ended; somebody still holds a handle */
    return h;
}
static int proc_alive(const char *proc, int pid) {
    if (strcmp(proc, "/proc")) { char p[PB]; struct stat st; snprintf(p, sizeof p, "%s/%d", proc, pid); return !stat(p, &st); }
    HANDLE h = proc_open(pid); if (!h) return 0;
    CloseHandle(h); return 1;
}
/* the arguments, each ended by a NUL and with / in place of \, like /proc/<pid>/cmdline */
static size_t proc_cmdline(const char *proc, int pid, char *buf, size_t cap) {
    if (strcmp(proc, "/proc")) { char p[PB]; snprintf(p, sizeof p, "%s/%d/cmdline", proc, pid); FILE *f = fopen(p, "rb"); if (!f) return 0; size_t n = fread(buf, 1, cap, f); fclose(f); return n; }
    static union { UniText u; BYTE b[70000]; } raw; static QueryProc query; size_t n = 0; int argc = 0; ULONG got = 0;
    if (!query) { FARPROC a = GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtQueryInformationProcess"); memcpy(&query, &a, sizeof query); }
    HANDLE h = proc_open(pid); if (!h) return 0;
    LONG rc = query ? query(h, 60 /* ProcessCommandLineInformation */, &raw, sizeof raw - sizeof(WCHAR), &got) : -1; CloseHandle(h);
    if (rc < 0 || !raw.u.text || !raw.u.len) return 0;
    raw.u.text[raw.u.len / sizeof(WCHAR)] = 0;
    WCHAR **av = CommandLineToArgvW(raw.u.text, &argc); if (!av) return 0;
    for (int i = 0; i < argc && n < cap; i++) { int l = WideCharToMultiByte(CP_ACP, 0, av[i], -1, buf + n, (int)(cap - n), NULL, NULL); if (l <= 0) break; for (int k = 0; k < l; k++) if (buf[n + (size_t)k] == '\\') buf[n + (size_t)k] = '/'; n += (size_t)l; }
    LocalFree(av); return n;
}
typedef struct { DWORD pid; HWND best; long area; } FindWin;
static BOOL CALLBACK find_cb(HWND h, LPARAM lp) {
    FindWin *f = (FindWin *)lp; DWORD pid = 0; WINDOWPLACEMENT wp = { .length = sizeof wp };
    GetWindowThreadProcessId(h, &pid);
    if (pid != f->pid || !IsWindowVisible(h) || !GetWindowPlacement(h, &wp)) return TRUE;
    long a = (wp.rcNormalPosition.right - wp.rcNormalPosition.left) * (wp.rcNormalPosition.bottom - wp.rcNormalPosition.top);
    if (a > f->area) { f->area = a; f->best = h; }      /* the main window is the largest; popups and tips are smaller */
    return TRUE;
}
static HWND win_of(int pid) { FindWin f = { (DWORD)pid, NULL, 0 }; EnumWindows(find_cb, (LPARAM)&f); return f.best; }
static int win_geometry(Win *w, int n) {
    SetProcessDPIAware();      /* the renderer works in real pixels */
    for (int i = 0; i < n; i++) {
        RECT r; HWND h = win_of(w[i].pid); WINDOWPLACEMENT wp = { .length = sizeof wp }; MONITORINFO mi = { .cbSize = sizeof mi };
        if (!h || !GetWindowRect(h, &r)) continue;
        if (IsIconic(h)) {      /* where it goes when it is opened again; that rectangle is counted from the work area, not from the screen */
            if (!GetWindowPlacement(h, &wp) || !GetMonitorInfoA(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &mi)) continue;
            r = wp.rcNormalPosition; OffsetRect(&r, mi.rcWork.left - mi.rcMonitor.left, mi.rcWork.top - mi.rcMonitor.top); w[i].min = 1;
        }
        w[i].x = r.left; w[i].y = r.top; w[i].w = r.right - r.left; w[i].h = r.bottom - r.top;
    }
    return 0;
}
static int win_move(unsigned long id, int pid, int x, int y) {
    (void)id; SetProcessDPIAware(); sleep(2);
    HWND h = win_of(pid); return h && SetWindowPos(h, NULL, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}
static int launcher_path(char *btn) { size_t l = strlen(btn); if (l > 3 && !strcmp(btn + l - 3, ".sh")) strcpy(btn + l - 3, ".ps1"); return !access(btn, R_OK); }      /* btn has PB bytes and room for one more */
static void launch(const char *house, const char *btn, const char *shell, const char *arg) {
    char cl[PB * 2 + 128]; STARTUPINFOA si = { .cb = sizeof si }; PROCESS_INFORMATION pi; (void)shell;
    snprintf(cl, sizeof cl, "powershell -NoProfile -ExecutionPolicy Bypass -File \"%s\" \"%s\"", btn, arg);
    if (CreateProcessA(NULL, cl, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, house, &si, &pi)) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
}
#ifdef rename      /* the Linux-call layer is under this build: its rename replaces the target and knows Git sh paths */
static int move_over(const char *a, const char *b) { return rename(a, b); }
#else
static int move_over(const char *a, const char *b) { return !MoveFileExA(a, b, MOVEFILE_REPLACE_EXISTING); }
#endif
/* the Windows launcher keeps ONE window per app and stops the old one, so a second page of an app that is open must not be started */
static int proc_ok(const char *proc) { struct stat s; return !strcmp(proc, "/proc") || (!stat(proc, &s) && S_ISDIR(s.st_mode)); }
static int one_window_only(const Win *w, int n, const char *app) { for (int i = 0; i < n; i++) if (!strcmp(w[i].app, app)) return 1; return 0; }
static int launcher_alive(const char *proc, const char *app) { (void)proc; (void)app; return 0; }
#else
static int proc_alive(const char *proc, int pid) { char p[PB]; struct stat st; snprintf(p, sizeof p, "%s/%d", proc, pid); return !stat(p, &st); }
static size_t proc_cmdline(const char *proc, int pid, char *buf, size_t cap) { char p[PB]; snprintf(p, sizeof p, "%s/%d/cmdline", proc, pid); FILE *f = fopen(p, "r"); if (!f) return 0; size_t n = fread(buf, 1, cap, f); fclose(f); return n; }
/* is the app's own launcher (sh <app>/button.sh run) alive in <proc>? Then its window is probably on the way: the autostart LAUNCH row starts the editor and the layout restore runs at once, BEFORE the window has a registry row, so the restore opened a second window (2026-12-28: two boards on one package after a crash). Linux only; the Windows build keeps the old behaviour. */
static int launcher_alive(const char *proc, const char *app) {
    DIR *d = opendir(proc); if (!d) return 0;
    struct dirent *e; char want[256]; snprintf(want, sizeof want, "/@.apps/%s/button.sh", app); int hit = 0; static char buf[8192];
    while (!hit && (e = readdir(d))) { int pid = atoi(e->d_name); if (pid <= 0) continue; size_t n = proc_cmdline(proc, pid, buf, sizeof buf - 1); buf[n] = 0;
        for (size_t i = 0; i < n; i += strlen(buf + i) + 1) if (strstr(buf + i, want)) { hit = 1; break; } }
    closedir(d); return hit;
}
static int xerr(Display *d, XErrorEvent *e) {
    (void)d;
    (void)e;
    return 0;
}
static int win_geometry(Win *w, int n) {
    Display *d = XOpenDisplay(NULL);
    if (!d) {
        return -1;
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
    return 0;
}
static int win_move(unsigned long id, int pid, int x, int y) { (void)pid; Display *d = XOpenDisplay(NULL); if (d) { sleep(2); XMoveWindow(d, id, x, y); XFlush(d); XCloseDisplay(d); } return 1; }
static int launcher_path(char *btn) { return !access(btn, R_OK); }
static void launch(const char *house, const char *btn, const char *shell, const char *arg) {
    pid_t c = fork();
    if (c == 0) {
        if (chdir(house) != 0 || !freopen("/dev/null", "w", stdout) || !freopen("/dev/null", "w", stderr)) {
            _exit(126);
        }
        execlp(shell, shell, btn, arg, (char *)NULL); _exit(127); }
}
static int move_over(const char *a, const char *b) { return rename(a, b); }
static int proc_ok(const char *proc) { struct stat s; return !stat(proc, &s) && S_ISDIR(s.st_mode); }
static int one_window_only(const Win *w, int n, const char *app) { (void)w; (void)n; (void)app; return 0; }
#endif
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
    static char buf[32768]; size_t n = proc_cmdline(proc, pid, buf, sizeof buf - 1); buf[n] = 0;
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
        int pid = atoi(pv); if (pid <= 0 || !proc_alive(proc, pid)) continue;   /* a stale row of a dead process */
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
#ifndef WL_KEEP_DUP_ROWS   /* the negative-test build of case win_layout_dup keeps duplicate rows */
        { int dup = 0; for (int q = 0; q < n; q++) if (!strcmp(r[q].app, fl[0]) && !strcmp(r[q].slot, fl[1])) dup = 1; if (dup) continue; }   /* one row per (app, slot): a layout with two `main` rows (a duplicate window saved twice, 2026-12-28) opened two windows at every boot, and the second boot saved them again */
#endif
        Row *o = &r[n++]; memset(o, 0, sizeof *o);
        snprintf(o->app, sizeof o->app, "%s", fl[0]); snprintf(o->slot, sizeof o->slot, "%s", fl[1]); snprintf(o->book, sizeof o->book, "%s", fl[2]); snprintf(o->page, sizeof o->page, "%s", fl[3]);
        o->x = atoi(fl[4]); o->y = atoi(fl[5]); o->w = atoi(fl[6]); o->h = atoi(fl[7]); o->min = k > 8 ? atoi(fl[8]) : 0;
    }
    fclose(f); return n;
}
static int idok(const char *s) { if (!*s) return 0; for (; *s; s++) if (!isalnum((unsigned char)*s) && *s != '_' && *s != '-') return 0; return 1; }
/* --xgeom: replace the registry x,y,w,h of each window by what X reports now (the registry holds the renderer's own last idea, which can be a stale initial value, e.g. x=80 while the window stands at 140). A window X does not know keeps its registry numbers. */
static void real_geometry(Win *w, int n) { win_geometry(w, n); }
static int isdir(const char *p) { struct stat s; return !stat(p, &s) && S_ISDIR(s.st_mode); }

int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "usage: win_layout_op save|plan|restore <house> <file> [--desk D] [--proc P] [--wait SEC] [--dry] [--xgeom]\n"); return 2; }
    const char *verb = argv[1], *house = argv[2], *file = argv[3], *proc = "/proc"; int wait_s = 150, dry = 0, xgeom = 0, settle_s = 15;
    char desk[PB]; snprintf(desk, sizeof desk, "%s/#.desktop", house);
    for (int i = 4; i < argc; i++) {
        if (!strcmp(argv[i], "--desk") && i + 1 < argc) snprintf(desk, sizeof desk, "%s", argv[++i]);
        else if (!strcmp(argv[i], "--proc") && i + 1 < argc) proc = argv[++i];
        else if (!strcmp(argv[i], "--wait") && i + 1 < argc) wait_s = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--settle") && i + 1 < argc) settle_s = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--dry")) dry = 1;
        else if (!strcmp(argv[i], "--xgeom")) {
            xgeom = 1;
        }
        else { fprintf(stderr, "win_layout_op: unknown argument %s\n", argv[i]); return 2; }
    }
    if (!isdir(desk) || !proc_ok(proc)) { fprintf(stderr, "win_layout_op: not a directory\n"); return 2; }
    static Win w[MAXW]; int n = load(desk, proc, w, MAXW); if (n < 0) return 2;
#ifdef WL_NO_SETTLE   /* the negative-test build of case win_layout_settle: the old restore, no wait for a launcher */
    settle_s = 0;
#endif
    if (!strcmp(verb, "save")) {
        if (xgeom) {
            real_geometry(w, n);
        }
        if (n == 0) {
            printf("save windows=0 (kept the old file)\n");
            return 0;
        }
        char tmp[PB]; snprintf(tmp, sizeof tmp, "%s.tmp", file); FILE *o = fopen(tmp, "wb"); if (!o) { fprintf(stderr, "win_layout_op: cannot write %s\n", file); return 2; }
        fprintf(o, "# win_layout_op save (generated): one LAYOUT row per open book window; restored by win_layout_op restore\n");
        for (int i = 0; i < n; i++) { int dup = 0; for (int q = 0; q < i; q++) if (!strcmp(w[q].app, w[i].app) && !strcmp(w[q].slot, w[i].slot)) dup = 1; if (dup) continue;   /* one row per (app, slot), as rows() reads them */
            fprintf(o, "LAYOUT | %s | %s | %s | %s | %d | %d | %d | %d | %d\n", w[i].app, w[i].slot, w[i].book, w[i].page, w[i].x, w[i].y, w[i].w, w[i].h, w[i].min);
        }
        if (fclose(o) || move_over(tmp, file)) { remove(tmp); return 2; }
        { static ToolWin tw[8]; int nt = load_tools(desk, proc, tw, 8); if (nt > 0) {
            if (xgeom) { static Win tmp[8]; for (int i = 0; i < nt; i++) { memset(&tmp[i], 0, sizeof tmp[i]); tmp[i].win = tw[i].win; tmp[i].pid = tw[i].pid; tmp[i].x = tw[i].x; tmp[i].y = tw[i].y; tmp[i].w = tw[i].w; tmp[i].h = tw[i].h; } real_geometry(tmp, nt); for (int i = 0; i < nt; i++) { tw[i].x = tmp[i].x; tw[i].y = tmp[i].y; tw[i].w = tmp[i].w; tw[i].h = tmp[i].h; } }
            FILE *ap = fopen(file, "ab"); if (ap) { for (int i = 0; i < nt; i++) fprintf(ap, "TOOL | %s | %d | %d | %d | %d | %d\n", TOOLS[tw[i].tool].name, tw[i].x, tw[i].y, tw[i].w, tw[i].h, tw[i].min); fclose(ap); } } }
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
        if (settle_s > 0 && launcher_alive(proc, r[i].app)) {   /* the app's own launcher is running: give its window up to --settle seconds to register before opening a second one */
            int seen = 0; for (int t = 0; t <= settle_s && !seen; t++) { int m = load(desk, proc, w, MAXW); if (m >= 0) n = m; if (have(w, n, r[i].app, r[i].book, r[i].page)) seen = 1; else if (t < settle_s) sleep(1); }
            if (seen) { printf("ADOPT %s %s %s (the app's own launcher brought the window up)\n", r[i].app, r[i].book, r[i].page); got++; continue; }
        }
        if (one_window_only(w, n, r[i].app)) { printf("SKIP %s %s %s (this system keeps one window per app, and one is open)\n", r[i].app, r[i].book, r[i].page); continue; }
        char lb[PB], btn[PB], saved[1024]; snprintf(lb, sizeof lb, "%s/@.apps/%s/state/last_book.txt", house, r[i].app); snprintf(btn, sizeof btn, "%s/@.apps/%s/button.sh", house, r[i].app);
        int sl = rd_all(lb, saved, sizeof saved); char nb[256]; int nl = snprintf(nb, sizeof nb, "book=%s\npage=%s\n", r[i].book, r[i].page);
        if (!launcher_path(btn) || wr_all(lb, nb, (size_t)nl)) { fprintf(stderr, "win_layout_op: cannot prepare %s\n", r[i].app); continue; }
        int before[MAXW], nb0 = n; for (int k = 0; k < n; k++) before[k] = w[k].pid;
        launch(house, btn, "sh", "run");
        unsigned long newwin = 0; int newpid = 0; int moved = 0;
        for (int t = 0; t < wait_s && !moved; t++) {
            sleep(1); int m = load(desk, proc, w, MAXW); if (m < 0) break; n = m;
            for (int k = 0; k < n && !moved; k++) { int old = 0; for (int j = 0; j < nb0; j++) if (before[j] == w[k].pid) old = 1; if (!old && w[k].win) { newwin = w[k].win; newpid = w[k].pid; moved = 1; } }
        }
        if (moved) { win_move(newwin, newpid, r[i].x, r[i].y); printf("MOVED 0x%lx %d %d\n", newwin, r[i].x, r[i].y); }
        else printf("TIMEOUT %s %s %s\n", r[i].app, r[i].book, r[i].page);
        if (sl >= 0) wr_all(lb, saved, (size_t)sl); else remove(lb);   /* the editor's own file goes back byte for byte */
    }
    { FILE *tf = fopen(file, "r"); char ln[512]; static ToolWin live[8]; int nl2 = load_tools(desk, proc, live, 8);
      while (tf && fgets(ln, sizeof ln, tf)) { if (strncmp(ln, "TOOL | ", 7)) continue; char nm[64]; int x, y, ww, hh, mn;
        if (sscanf(ln + 7, "%63[^ ] | %d | %d | %d | %d | %d", nm, &x, &y, &ww, &hh, &mn) < 5) continue;
        int k = -1; for (int i = 0; i < NTOOLS; i++) if (!strcmp(nm, TOOLS[i].name)) k = i; if (k < 0) continue;
        int alive = 0; for (int i = 0; i < nl2; i++) if (live[i].tool == k) alive = 1; if (alive) { got++; continue; }
        printf("OPEN TOOL %s %d %d\n", nm, x, y); open++; if (strcmp(verb, "restore") || dry) continue;
        char btn[PB]; snprintf(btn, sizeof btn, "%s/%s", house, TOOLS[k].launcher); if (!launcher_path(btn)) { fprintf(stderr, "win_layout_op: no launcher %s\n", btn); continue; }
        int before[8], nb0 = nl2; for (int i = 0; i < nl2; i++) before[i] = live[i].pid;
        launch(house, btn, "bash", house);
        unsigned long nw = 0; int npid = 0; for (int t2 = 0; t2 < wait_s && !nw; t2++) { sleep(1); int m = load_tools(desk, proc, live, 8); if (m < 0) break; nl2 = m; for (int i = 0; i < nl2 && !nw; i++) { int old = 0; for (int j = 0; j < nb0; j++) if (before[j] == live[i].pid) old = 1; if (!old && live[i].tool == k && live[i].win) { nw = live[i].win; npid = live[i].pid; } } }
        if (nw) { win_move(nw, npid, x, y); printf("MOVED 0x%lx %d %d\n", nw, x, y); } else printf("TIMEOUT TOOL %s\n", nm);
      }
      if (tf) fclose(tf); }
    printf("plan open=%d have=%d\n", open, got); return 0;
}
