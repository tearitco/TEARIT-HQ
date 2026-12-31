/* clip_own_op - be "another program" that owns the X clipboard, for harnesses (no xclip on the box). Usage: clip_own_op <textfile> [--string]
 * --string = an old program: offers STRING only and refuses UTF8_STRING.
 * Owns CLIPBOARD with the file's bytes as UTF8_STRING / STRING / TARGETS until another client takes it or it is killed. Prints "owner" once it really owns it.
 * Refuses files over 60000 bytes (no INCR). Build: gcc -O2 clip_own_op.c -lX11. Never point it at a real screen. */
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv) {
    static unsigned char text[60001];
    int old = argc > 2 && !strcmp(argv[2], "--string");
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!f) { fprintf(stderr, "usage: clip_own_op <textfile> [--string]\n"); return 2; }
    size_t n = fread(text, 1, sizeof(text), f); fclose(f);
    if (n > 60000) { fprintf(stderr, "file too long\n"); return 2; }
    Display *d = XOpenDisplay(NULL);
    if (!d) { fprintf(stderr, "no display\n"); return 1; }
    Window w = XCreateSimpleWindow(d, DefaultRootWindow(d), 0, 0, 1, 1, 0, 0, 0);
    Atom clip = XInternAtom(d, "CLIPBOARD", False), utf8 = XInternAtom(d, "UTF8_STRING", False), targets = XInternAtom(d, "TARGETS", False);
    XSetSelectionOwner(d, clip, w, CurrentTime);
    if (XGetSelectionOwner(d, clip) != w) return 1;
    printf("owner\n"); fflush(stdout);
    for (;;) {
        XEvent e; XNextEvent(d, &e);
        if (e.type == SelectionClear) break;
        if (e.type != SelectionRequest) continue;
        XSelectionRequestEvent *r = &e.xselectionrequest;
        XSelectionEvent a = { .type = SelectionNotify, .display = r->display, .requestor = r->requestor, .selection = r->selection, .target = r->target, .property = None, .time = r->time };
        if (r->target == targets) {
            Atom offer[] = { targets, utf8, XA_STRING };
            XChangeProperty(d, r->requestor, r->property, XA_ATOM, 32, PropModeReplace, (unsigned char *)offer, old ? 1 : 3);
            if (old) XChangeProperty(d, r->requestor, r->property, XA_ATOM, 32, PropModeAppend, (unsigned char *)&offer[2], 1);
            a.property = r->property;
        } else if ((r->target == utf8 && !old) || r->target == XA_STRING) {
            XChangeProperty(d, r->requestor, r->property, r->target, 8, PropModeReplace, text, (int)n);
            a.property = r->property;
        }
        XSendEvent(d, r->requestor, False, NoEventMask, (XEvent *)&a);
        XFlush(d);
    }
    XCloseDisplay(d);
    return 0;
}
