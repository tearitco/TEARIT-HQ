/* office_calendar.c - the company calendar strip above the office chart: "YEAR 1  Q2  3/10" and a bar of how full the quarter is.
 * Drawn INSIDE the board picture. The quarter is derived by _shared-lib/company_calendar.c; this file writes nothing. Once a minute it starts `cal_op sync`,
 * the one writer, so finished work shows up without anybody typing. No calendar folder = no strip, the office as before. Included by office.c. */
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
