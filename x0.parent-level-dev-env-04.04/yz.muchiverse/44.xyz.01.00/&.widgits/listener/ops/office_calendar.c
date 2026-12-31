#include <strings.h>
/* office_calendar.c - the company calendar strip above the office chart: "YEAR 1  Q2  3/10" and a bar of how full the quarter is.
 * Drawn INSIDE the board picture. The quarter is derived by _shared-lib/company_calendar.c; this file writes nothing. Once a minute it starts `cal_op sync`,
 * the one writer, so finished work shows up without anybody typing. A click on the strip opens the calendar folder. No calendar folder = no strip, the office as before. Included by office.c. */
#define OC_H 46
static void of_calendar_sync(void) {
    static double last = -1e9; if (now() - last < 60) return;
    last = now(); char bin[PL + 80], dir[PL]; if (!cc_dir(g_house, dir, sizeof dir)) return;
    snprintf(bin, sizeof bin, "%s/@.apps/company-calendar/ops/+x/cal_op.+x", g_house); if (access(bin, X_OK)) return;
    if (fork()) return;      /* not waited for: the ear's loop reaps it */
    int n = open("/dev/null", O_RDWR); if (n >= 0) { dup2(n, 0); dup2(n, 1); dup2(n, 2); }
    execlp("nice", "nice", "-n", "15", bin, "sync", (char *)NULL); _exit(127);
}
/* the ledger is read at most every 2 s: the ear asks several times a second */
static int of_calendar_status(CcStatus *c) {
    static double at = -1e9; static int have; static CcStatus last;
    if (now() - at >= 2) { at = now(); have = cc_walk(g_house, &last, NULL, NULL); }
    *c = last; return have;
}
static void of_calendar_draw(const CcStatus *c, const char *head) {
    of_rect(0, 0, of_w, OC_H, 0x141414); of_rect(0, OC_H - 2, of_w, 2, OF_LINE);
    int tw = (int)strlen(head) * 12 - 2, cx = of_w / 2;
    if (cx - tw / 2 < 240 && 240 + tw <= of_w) cx = 240 + tw / 2;      /* the window's own "_ ORG" button covers the left of the strip */
    of_text(head, cx, 9, of_w, 2, c->full ? 0xff6b6b : 0xffd866);
    int bw = tw, x = cx - bw / 2, done = c->count < c->size ? c->count : c->size;
    of_rect(x, 29, bw, 7, 0x3a3a3a); of_rect(x, 29, bw * done / c->size, 7, 0x7ee787);
}
/* A file viewer started for JB goes through the house spawn funnel, so it is registered (AGENTS.md); it stays open when the voice window closes. Not waited for: the ear's loop reaps it. */
static void of_view(const char *prog, const char *flag, const char *target) {
    if (fork()) return;
    for (int fd = 3; fd < 1024; fd++) close(fd);      /* nothing of the ear's goes with it, above all not its one-ear lock */
    char sh[PL + 80]; snprintf(sh, sizeof sh, "%s/&.widgits/_shared-lib/kh_spawn.sh", g_house);
    if (flag) execlp("sh", "sh", sh, g_house, "0", "file-view", "--", prog, flag, target, (char *)NULL); else execlp("sh", "sh", sh, g_house, "0", "file-view", "--", prog, target, (char *)NULL);
    _exit(127);
}
/* A click on the strip opens the calendar's folder (reports, reviews, the ledger) in the desktop's file viewer. */
static void of_calendar_open(const char *folder) { of_view("xdg-open", NULL, folder); }
/* The window writes every click on its picture to <ui folder>/pieces/display/canvas_click.txt as "x y w h". A press is the first write after half a quiet
 * second (the rest are a drag). The click found there when the ear starts is an old one. */
/* A file the house has an app for opens IN that app (JB 2026-12-30: "cat files should open in editor of house"), through the same op as the desktop's
 * "Open With". 0 = no house app for it (or the op is not built): the caller shows it in the file viewer as before. */
static int of_house_open(const char *file) {
    static const struct { const char *ext, *id; } t[] = { { "md", "editor" }, { "txt", "editor" }, { "pdl", "editor" }, { "json", "editor" }, { "csv", "editor" }, { "c", "editor" },
        { "xhtpm", "editor" }, { "css", "editor" }, { "log", "editor" }, { "patch", "editor" }, { "mp4", "video" }, { "mp3", "music" }, { "png", "image" }, { "jpg", "image" }, { "bmp", "image" } };
    const char *dot = strrchr(file, '.'), *id = NULL; if (!dot) return 0;
    for (size_t i = 0; i < sizeof t / sizeof t[0]; i++) if (!strcasecmp(dot + 1, t[i].ext)) id = t[i].id;
    char op[PL + 64]; snprintf(op, sizeof op, "%s/$.crypts/ops/+x/open_with_op.+x", g_house);
    if (!id || access(op, X_OK)) return 0;
    if (fork()) return 1;
    for (int fd = 3; fd < 1024; fd++) close(fd);
    execl(op, op, "open", g_house, id, file, (char *)NULL);
    _exit(127);
}
/* A click on Lloyd's desk opens the last file he named (<data>/cat-last.txt): in the house app for its kind, else selected in the file viewer; none yet = the Desktop's p folder. */
static OlRect of_cat_box;
static void of_cat_open(void) {
    char p[PL + 32], file[PL] = "", dir[PL];
    snprintf(p, sizeof p, "%s/cat-last.txt", g_data); FILE *f = fopen(p, "r");
    if (f) { if (fgets(file, sizeof file, f)) file[strcspn(file, "\n")] = 0; fclose(f); }
    if (file[0] != '/' || access(file, F_OK)) { snprintf(dir, sizeof dir, "%s/Documents/temp", getenv("HOME") ? getenv("HOME") : "."); of_calendar_open(dir); return; }
    if (of_house_open(file)) return;
    if (!access("/usr/bin/nautilus", X_OK)) { of_view("nautilus", "--select", file); return; }
    char *slash = strrchr(file, '/'); if (slash > file) *slash = 0;      /* no nautilus: open the folder */
    of_calendar_open(file);
}
static int of_menu_click(int px, int py, int button);
static void of_calendar_click(const char *ui_dir) {
    static struct timespec seen; static int ready; static double wrote = -1e9, opened = -1e9;
    char p[PL + 80], folder[PL]; struct stat st; int x, y, w, h; CcStatus c;
    int first = !ready; ready = 1;
    snprintf(p, sizeof p, "%s/pieces/display/canvas_click.txt", ui_dir);
    if (stat(p, &st) || (st.st_mtim.tv_sec == seen.tv_sec && st.st_mtim.tv_nsec == seen.tv_nsec)) return;
    if (first) { seen = st.st_mtim; return; }
    FILE *f = fopen(p, "r"); if (!f) return;
    int button = 1, got = fscanf(f, "%d %d %d %d %d", &x, &y, &w, &h, &button); fclose(f); if (got < 4 || h < 1) return;      /* caught half written: read it again next time */
    seen = st.st_mtim;
    double t = now(); int press = t - wrote >= 0.5; wrote = t;
    if (!press || of_h < 1 || w < 1) return;
    int px = (int)((long)x * of_w / w), py = (int)((long)y * of_h / h);
    { char lp[PL + 32]; snprintf(lp, sizeof lp, "%s/cat-click.txt", g_data); FILE *lf = fopen(lp, "w"); if (lf) { fprintf(lf, "click %d %d button %d cat %d %d %d %d\n", px, py, button, of_cat_box.x, of_cat_box.y, of_cat_box.w, of_cat_box.h); fclose(lf); } }   /* last click only: why did Lloyd not answer */
    if (of_menu_click(px, py, button) || button != 1 || t - opened < 2) return;
    if (px >= of_cat_box.x && px < of_cat_box.x + of_cat_box.w && py >= of_cat_box.y && py < of_cat_box.y + of_cat_box.h) { opened = t; of_cat_open(); return; }
    if (py >= OC_H) return;
    if (!of_calendar_status(&c) || !cc_dir(g_house, folder, sizeof folder)) return;      /* no calendar, no strip */
    opened = t; of_calendar_open(folder);
}
