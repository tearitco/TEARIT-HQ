/* gutter_judge_op - reads the PIXELS of the renderer's window on the X server in $DISPLAY (a private Xvfb in the harness) and says whether
 * every text row has its line number beside it. The case colours the numbers pure green and the box's text pure red (CSS in the scratch copy).
 *
 *   gutter_judge_op judge [shot.ppm]     prints  rows=N nums=M pattern=1101..   one mark per text row, top to bottom:
 *                                          1 = a number with the same top and bottom (1 px), 0 = no number at that height, X = a number that overlaps but is off
 *   gutter_judge_op click <row> <key>    left two clicks just inside the first glyph of text row <row> (0 = top), then type <key> (one ASCII char)
 *   gutter_judge_op tab <x> <y>          two clicks at window point x,y (used for the + zoom tab)
 * Exit 2 = no window / no such row. Build: gcc -O2 gutter_judge_op.c -lX11 */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define MAXB 256
typedef struct { int top, bot, left; } Band;

static Window find_window(Display *d) {
    Window root, parent, *kids = NULL, best = 0; unsigned n = 0; long area = 0;
    if (!XQueryTree(d, DefaultRootWindow(d), &root, &parent, &kids, &n)) return 0;
    for (unsigned i = 0; i < n; i++) {
        XWindowAttributes a;
        if (!XGetWindowAttributes(d, kids[i], &a) || a.map_state != IsViewable || a.width < 200 || a.height < 200) continue;
        if ((long)a.width * a.height > area) { area = (long)a.width * a.height; best = kids[i]; }
    }
    if (kids) XFree(kids);
    return best;
}

static int is_green(int r, int g, int b) { return g > 80 && r * 2 < g && b * 2 < g; }
static int is_red(int r, int g, int b)   { return r > 80 && g * 5 < r * 2 && b * 5 < r * 2; }

static int bands(XImage *im, int (*want)(int, int, int), Band *out) {
    int n = 0, open = 0;
    for (int y = 0; y < im->height; y++) {
        int first = -1;
        for (int x = 0; x < im->width && first < 0; x++) {
            unsigned long p = XGetPixel(im, x, y);
            if (want((p >> 16) & 255, (p >> 8) & 255, p & 255)) first = x;
        }
        if (first < 0) { open = 0; continue; }
        if (!open) { if (n == MAXB) break; out[n].top = y; out[n].left = first; n++; open = 1; }
        out[n - 1].bot = y;
        if (first < out[n - 1].left) out[n - 1].left = first;
    }
    return n;
}

static void press(Display *d, Window w, int x, int y) {
    XEvent e; memset(&e, 0, sizeof e);
    e.xbutton.type = ButtonPress; e.xbutton.display = d; e.xbutton.window = w; e.xbutton.root = DefaultRootWindow(d);
    e.xbutton.x = x; e.xbutton.y = y; e.xbutton.button = Button1; e.xbutton.same_screen = True; e.xbutton.time = CurrentTime;
    XWindowAttributes a; Window c; int rx = x, ry = y;
    if (XGetWindowAttributes(d, w, &a)) XTranslateCoordinates(d, w, a.root, x, y, &rx, &ry, &c);
    e.xbutton.x_root = rx; e.xbutton.y_root = ry;
    XSendEvent(d, w, True, ButtonPressMask, &e); XFlush(d); usleep(80000);
    e.xbutton.type = ButtonRelease; e.xbutton.state = Button1Mask;
    XSendEvent(d, w, True, ButtonReleaseMask, &e); XFlush(d); usleep(400000);
}

static void type_key(Display *d, Window w, char ch) {
    XEvent e; memset(&e, 0, sizeof e);
    char name[2] = { ch, 0 };
    e.xkey.type = KeyPress; e.xkey.display = d; e.xkey.window = w; e.xkey.root = DefaultRootWindow(d);
    e.xkey.keycode = XKeysymToKeycode(d, XStringToKeysym(name)); e.xkey.same_screen = True; e.xkey.time = CurrentTime;
    XSendEvent(d, w, True, KeyPressMask, &e); XFlush(d); usleep(80000);
    e.xkey.type = KeyRelease;
    XSendEvent(d, w, True, KeyReleaseMask, &e); XFlush(d); usleep(400000);
}

int main(int argc, char **argv) {
    if (argc < 2) return 2;
    Display *d = XOpenDisplay(NULL);
    if (!d) { fprintf(stderr, "no display\n"); return 2; }
    Window w = find_window(d);
    if (!w) { fprintf(stderr, "no window\n"); return 2; }
    if (!strcmp(argv[1], "tab") && argc == 4) { press(d, w, atoi(argv[2]), atoi(argv[3])); press(d, w, atoi(argv[2]), atoi(argv[3])); return 0; }
    XWindowAttributes a; XGetWindowAttributes(d, w, &a);
    XImage *im = XGetImage(d, w, 0, 0, a.width, a.height, AllPlanes, ZPixmap);
    if (!im) return 2;
    static Band red[MAXB], green[MAXB];
    int nr = bands(im, is_red, red), ng = bands(im, is_green, green);
    if (!strcmp(argv[1], "click") && argc == 4) {
        int row = atoi(argv[2]);
        if (row < 0 || row >= nr) { fprintf(stderr, "no row %d of %d\n", row, nr); return 2; }
        int x = red[row].left + 1, y = (red[row].top + red[row].bot) / 2;
        press(d, w, x, y); press(d, w, x, y);              /* first press focuses, the second arms the box and places the cursor */
        type_key(d, w, argv[3][0]);
        return 0;
    }
    if (argc > 2) {
        FILE *f = fopen(argv[2], "wb");
        if (f) {
            fprintf(f, "P6\n%d %d\n255\n", im->width, im->height);
            for (int y = 0; y < im->height; y++)
                for (int x = 0; x < im->width; x++) {
                    unsigned long p = XGetPixel(im, x, y);
                    fputc((p >> 16) & 255, f); fputc((p >> 8) & 255, f); fputc(p & 255, f);
                }
            fclose(f);
        }
    }
    char pat[MAXB + 1];
    for (int i = 0; i < nr; i++) {
        pat[i] = '0';
        for (int j = 0; j < ng; j++) {
            if (green[j].bot < red[i].top || green[j].top > red[i].bot) continue;
            if (abs(green[j].top - red[i].top) <= 1 && abs(green[j].bot - red[i].bot) <= 1) { pat[i] = '1'; break; }
            pat[i] = 'X';
        }
    }
    pat[nr] = 0;
    printf("rows=%d nums=%d pattern=%s \n", nr, ng, pat);
    return 0;
}
