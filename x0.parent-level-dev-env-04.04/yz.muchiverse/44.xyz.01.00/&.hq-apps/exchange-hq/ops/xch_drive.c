/* xch_drive - drive the REAL Exchange window like a person, one named command per action: it finds the element by id in the renderer's
 * own object list, clicks its middle with a real X click (XTest), types with real keys, presses Enter, then prints what the window says.
 * Usage (DISPLAY must be the screen the window is on):
 *   xch_drive <house_root> <action> [words...]
 *   signup NAME PASS | signin NAME PASS | signout | faucet cones,mined | deposit COIN AMT | withdraw COIN AMT
 *   buy AMT [PRICE] | sell AMT [PRICE] | cancel N | lend COIN AMT RATE DAYS [renew] | borrow COIN AMT [MAXRATE] | repay N AMT|all
 *   unlend N | unborrow N | ticket lost,locked,hacked | stuck N | say N text... | confirm | back | tab wallet,trade,lend,help,chart | read
 * Money actions stop at the window's CONFIRM question: run `confirm` (or `back`) next, as a person would.
 * Exit 0 done, 1 usage, 2 no window, 3 the element is not on screen.
 * Build: gcc -O2 -o +x/xch_drive.+x xch_drive.c -lX11 /usr/lib/x86_64-linux-gnu/libXtst.so.6 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dirent.h>
#include <signal.h>
#include <sys/stat.h>
#include <X11/Xlib.h>
#include <X11/keysym.h>
#include <X11/XKBlib.h>
/* the XTest header is not installed on every machine; these two are its whole use here */
extern int XTestFakeKeyEvent(Display *, unsigned int, Bool, unsigned long);
extern int XTestFakeButtonEvent(Display *, unsigned int, Bool, unsigned long);
extern int XTestFakeMotionEvent(Display *, int, int, int, unsigned long);
#define PL 4096
static Display *D; static char house[PL]; static int pid; static Window win; static int wx, wy;
static void nap(int ms) { XFlush(D); usleep(ms * 1000); }
static int find_pid(void) { char dir[PL], p[PL], line[300]; snprintf(dir, PL, "%s/#.desktop/ascii_frames", house); DIR *d = opendir(dir); struct dirent *e; int best = 0; time_t bt = 0; if (!d) return 0;
    while ((e = readdir(d))) { int n = atoi(e->d_name); char *s = strstr(e->d_name, ".frame.txt"); if (n <= 0 || !s || s[10] || kill(n, 0)) continue; snprintf(p, PL, "%.3900s/%s", dir, e->d_name); FILE *f = fopen(p, "r"); if (!f) continue; int ours = fgets(line, sizeof line, f) && strstr(line, "exchange-hq.xhtpm"); fclose(f); struct stat sb; if (ours && !stat(p, &sb) && sb.st_mtime >= bt) { bt = sb.st_mtime; best = n; } }
    closedir(d); return best; }
static int find_window(void) { Window r, par, *kids = NULL; unsigned n = 0; if (!XQueryTree(D, DefaultRootWindow(D), &r, &par, &kids, &n)) return 0; Atom a = XInternAtom(D, "_NET_WM_PID", False); Window found = 0, bysize = 0;
    for (unsigned i = 0; i < n; i++) { XWindowAttributes wa; if (!XGetWindowAttributes(D, kids[i], &wa) || wa.map_state != IsViewable) continue; Atom t; int fm; unsigned long ni, left; unsigned char *v = NULL; if (XGetWindowProperty(D, kids[i], a, 0, 1, False, AnyPropertyType, &t, &fm, &ni, &left, &v) == Success && v && ni && (int)*(unsigned long *)v == pid) found = kids[i]; if (v) XFree(v); if (wa.width >= 900 && wa.height >= 600) bysize = kids[i]; }
    XFree(kids); win = found ? found : bysize; if (!win) return 0; Window c; XTranslateCoordinates(D, win, DefaultRootWindow(D), 0, 0, &wx, &wy, &c); XRaiseWindow(D, win); return 1; }
static void objects_path(char *p) { char r[PL], line[600]; snprintf(r, PL, "%.3900s/#.desktop/ascii_frames/%d.receipt.pdl", house, pid); p[0] = 0; FILE *f = fopen(r, "r"); while (f && fgets(line, sizeof line, f)) if (!strncmp(line, "objects_pdl=", 12)) { line[strcspn(line, "\r\n")] = 0; snprintf(p, PL, "%.3900s/#.desktop/%.150s", house, line + 12); } if (f) fclose(f); }
static int element(const char *id, int *x, int *y) { char p[PL], line[600], want[80]; objects_path(p); snprintf(want, sizeof want, " id=%s ", id);
    FILE *f = fopen(p, "r"); if (!f) return 0; int ok = 0; while (!ok && fgets(line, sizeof line, f)) { char *h = strstr(line, want), *g; int w, hh; if (!h || !(g = strstr(line, " x=")) || sscanf(g, " x=%d y=%d w=%d h=%d", x, y, &w, &hh) != 4) continue; if (w <= 0 || hh <= 0) continue; *x += w / 2; *y += hh / 2; ok = *y < 640; } fclose(f); return ok; }
static int click(const char *id) { int x, y; for (int i = 0; i < 30; i++) { if (element(id, &x, &y)) { XTestFakeMotionEvent(D, -1, wx + x, wy + y, 0); nap(80); XTestFakeButtonEvent(D, 1, True, 0); nap(60); XTestFakeButtonEvent(D, 1, False, 0); nap(400); return 1; } nap(150); } return 0; }
static void key(KeySym s) { KeyCode k = XKeysymToKeycode(D, s); if (!k) return; int shift = XkbKeycodeToKeysym(D, k, 0, 0) != s; if (shift) XTestFakeKeyEvent(D, XKeysymToKeycode(D, XK_Shift_L), True, 0); XTestFakeKeyEvent(D, k, True, 0); XTestFakeKeyEvent(D, k, False, 0); if (shift) XTestFakeKeyEvent(D, XKeysymToKeycode(D, XK_Shift_L), False, 0); nap(25); }
static void ui_value(const char *key_, char *out, size_t n) { char p[PL], line[900]; size_t kl = strlen(key_); out[0] = 0; snprintf(p, PL, "%s/&.hq-apps/exchange-hq/exchange_ui.txt", house); FILE *f = fopen(p, "r"); if (!f) return; while (fgets(line, sizeof line, f)) if (!strncmp(line, key_, kl) && line[kl] == '=') { line[strcspn(line, "\n")] = 0; snprintf(out, n, "%s", line + kl + 1); } fclose(f); }
static void report(void) { static const char *K[] = { "status", "confirm_text_0", "confirm_text_1" }; char v[600]; for (int i = 0; i < 3; i++) { ui_value(K[i], v, sizeof v); if (v[0]) printf("%s: %s\n", i ? "asks" : "says", v); } }
static time_t ui_stamp(long *ns) { char p[PL]; struct stat sb; snprintf(p, PL, "%s/&.hq-apps/exchange-hq/exchange_ui.txt", house); if (stat(p, &sb)) { *ns = 0; return 0; } *ns = sb.st_mtim.tv_nsec; return sb.st_mtime; }
static void settle(time_t s0, long n0) { for (int i = 0; i < 80; i++) { long n; time_t s = ui_stamp(&n); if (s != s0 || n != n0) break; nap(100); } nap(900); }
/* one click selects a house button, Enter presses it; if the click alone already did it, Enter is not sent */
static int sent(void) { char p[PL]; int n = 0; snprintf(p, PL, "%.3900s/&.hq-apps/exchange-hq/exchange.seq", house); FILE *f = fopen(p, "r"); if (f) { if (fscanf(f, "%d", &n) != 1) n = 0; fclose(f); } return n; }   /* commands the window has sent */
static int press(const char *id) { long n0; time_t s0 = ui_stamp(&n0); int c0 = sent(); if (!click(id)) return 0; if (sent() == c0) key(XK_Return); settle(s0, n0); return 1; }
static int type_into(const char *id, const char *text) { if (!click(id)) return 0; key(XK_Return); nap(300);   /* a click selects the field; Enter starts typing in it */
    long n0; time_t s0 = ui_stamp(&n0); for (const char *p = text; *p; p++) if ((unsigned char)*p >= 32 && (unsigned char)*p < 127) key((KeySym)(unsigned char)*p); key(XK_Return); settle(s0, n0); key(XK_Escape); nap(300); return 1; }
int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "Usage: %s <house_root> <action> [words]   (actions are listed at the top of xch_drive.c)\n", argv[0]); return 1; }
    snprintf(house, PL, "%s", argv[1]); const char *a = argv[2]; char words[600] = ""; for (int i = 3; i < argc; i++) snprintf(words + strlen(words), sizeof words - strlen(words), "%s%s", i > 3 ? " " : "", argv[i]);
    D = XOpenDisplay(NULL); pid = find_pid(); if (!D || !pid || !find_window()) { fprintf(stderr, "no Exchange window on this screen\n"); return 2; }
    int ok = 1;
    static const struct { const char *action, *tab, *id; } TYPE[] = { {"signin",0,"signin"}, {"signup",0,"signup"}, {"deposit","tb-m","dep"}, {"withdraw","tb-m","wdr"}, {"buy","tb-l","buy"}, {"sell","tb-l","sell"}, {"cancel","tb-l","cancel"}, {"lend","tb-o","lend"}, {"borrow","tb-o","borrow"}, {"repay","tb-o","repay"}, {"unlend","tb-o","unlend"}, {"unborrow","tb-o","unborrow"}, {"stuck","tb-f","stuck"}, {"say","tb-f","say"} };
    int done = 0; for (int i = 0; i < (int)(sizeof TYPE / sizeof TYPE[0]); i++) if (!strcmp(a, TYPE[i].action)) { done = 1; if (TYPE[i].tab) ok = press(TYPE[i].tab); ok = ok && type_into(TYPE[i].id, words); }
    if (!done) {
        if (!strcmp(a, "confirm")) ok = press("cf-yes"); else if (!strcmp(a, "back")) ok = press("cf-no");
        else if (!strcmp(a, "signout")) ok = press("tb-m") && press("out");
        else if (!strcmp(a, "faucet")) ok = press("tb-m") && press(!strcmp(words, "mined") ? "fc-m" : "fc-c");
        else if (!strcmp(a, "ticket")) ok = press("tb-f") && press(!strcmp(words, "lost") ? "tk-lost" : !strcmp(words, "locked") ? "tk-lock" : "tk-hack");
        else if (!strcmp(a, "tab")) ok = press(!strcmp(words, "trade") ? "tb-l" : !strcmp(words, "lend") ? "tb-o" : !strcmp(words, "help") ? "tb-f" : !strcmp(words, "chart") ? "tb-s" : "tb-m");
        else if (!strcmp(a, "read")) { char p[PL], line[900]; snprintf(p, PL, "%s/#.desktop/ascii_frames/%d.frame.txt", house, pid); FILE *f = fopen(p, "r"); while (f && fgets(line, sizeof line, f)) fputs(line, stdout); if (f) fclose(f); }
        else { fprintf(stderr, "unknown action %s\n", a); return 1; } }
    if (!ok) { fprintf(stderr, "that element is not on screen (are you signed in? is there a question to answer?)\n"); return 3; }
    if (strcmp(a, "read")) report(); return 0; }
