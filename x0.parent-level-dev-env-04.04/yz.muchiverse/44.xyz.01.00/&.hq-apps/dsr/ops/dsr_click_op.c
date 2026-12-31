/* dsr_click_op - presses every button of an OPEN test desk once, with the mouse, and says what a person would SEE.
 *
 * Why (2026-12-28): the sweep ran every verb and passed while the owner clicked File and Companies and saw nothing. A verb that works
 * is not a button that works. This tool reads only what the window shows (the renderer's text mirror) and sends only mouse clicks.
 *
 *   dsr_click_op <house> <desk folder> <tests/opens.pdl> <out.pdl> [only this desk button, or @first-last by place, for parts at once]
 *
 * opens.pdl says how each desk button opens in the reference game: OPENS | label start | dropdown, popup or change | how known.
 * A label start of # stands for every price button (its label is the price). A button that opens a list has each line of the list clicked too.
 * Rows out: CLICK | where | label | what was seen | OK, NOTHING, WRONG (opens another way than the reference game) or UNLISTED.
 * Exit 1 if any row is not OK. Use a test copy of the house: it buys, sells and starts games. */
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <signal.h>
#endif
#include "dsr_window.h"
static void report_off(void) { char p[PB * 2]; snprintf(p, sizeof p, "%s/state/ledger.txt", pkg); FILE *f = fopen(p, "ab"); if (f) { fputs("REPORT|off\n", f); fclose(f); } }
static int drops(int id) { static Item t[MAXI]; int n = items(id, t), k = 0; for (int i = 0; i < n; i++) k += strstr(t[i].cls, "dropdown-child") != NULL; return k; }
/* the first line of b that is not in a: what a person would notice */
static void first_new(const char *a, const char *b, char *o, size_t sz) {
    char l[400]; o[0] = 0;
    for (const char *q = b; *q;) { size_t n = strcspn(q, "\n"); if (n && n < sizeof l) { memcpy(l, q, n); l[n] = 0; if (!strstr(a, l)) { char *t = l + strspn(l, " []^>0123456789."); snprintf(o, sz, "%.90s", t); o[strcspn(o, "\r|")] = 0; return; } } q += n; if (*q) q++; }
}
static long ledger_len(void) { char p[PB * 2]; snprintf(p, sizeof p, "%s/state/ledger.txt", pkg); FILE *f = fopen(p, "rb"); if (!f) return 0; fseek(f, 0, SEEK_END); long n = ftell(f); fclose(f); return n; }
/* put a test desk back to how it was before this tool clicked: only rows the tool itself caused are cut (never run this on a desk in play) */
static void ledger_cut(long n) {
    char p[PB * 2]; snprintf(p, sizeof p, "%s/state/ledger.txt", pkg); FILE *f = fopen(p, "rb"); char *b = n > 0 ? malloc((size_t)n) : NULL; if (!f || !b) { if (f) fclose(f); free(b); return; }
    size_t got = fread(b, 1, (size_t)n, f); fclose(f); if ((f = fopen(p, "wb"))) { fwrite(b, 1, got, f); fclose(f); } free(b);
}
/* A popup can be on the screen before its text is: wait for its title and for two equal readings, up to 6 s, or its buttons are read too
 * early and left out of the test without a word (seen 2026-12-30: two buttons missing from a round that said all OK). */
static void filled(int pop, const char *old, char *seen, size_t sz) {
    char *a = words(pop);
    for (int i = 0; i < 30; i++) { ms(200); char *b = words(pop), *q = strchr(b, '\n'); int same = !strcmp(a, b), len = q ? (int)strcspn(q + 1, "\r\n") : 0; free(a); a = b; if (len) snprintf(seen, sz, "%.*s", len, q + 1); if (len && same && (i > 11 || strcmp(b, old))) break; }      /* the text of the window that was open before stays readable for a while: the same words count only after 2.4 s */
    free(a);
}
/* Click once and wait up to about 3 seconds. A change on the desk is only provisional: the popup needs about half a second, so keep
 * looking 1.6 s more before calling it a change (the first version of this tool called every popup a change). */
static const char *press(int desk, int win, const Item *t, char *seen, size_t sz) {
    int pop = find_pid("popup.xhtpm"), was = shown(pop); char *a = words(desk), *b = words(pop); const char *kind = "NOTHING"; seen[0] = 0; long rows = ledger_len();
    int had = drops(desk) > 0; click(win, t);
    int left = 40, spent = 0;      /* 3 s is normal; up to 8 s so a busy computer is reported as SLOW, not as a dead button */
    while (left-- > 0 && (!strcmp(kind, "NOTHING") || !strcmp(kind, "change"))) {
        ms(200); spent++; int up = shown(pop); char *c = words(desk), *d = words(pop);
        if (win == desk && drops(desk) && !had) { kind = "dropdown"; snprintf(seen, sz, "%d items", drops(desk)); }
        else if (up && (!was || strcmp(b, d))) { kind = "popup"; char *q = strchr(d, '\n'); if (q) snprintf(seen, sz, "%.*s", (int)strcspn(q + 1, "\r\n"), q + 1); }
        else if (was && !up) kind = "closed";
        else if (strcmp(kind, "change") && strcmp(a, c)) { kind = "change"; first_new(a, c, seen, sz); if (left > 8) left = 8; }
        free(c); free(d);
    }
    if (!strcmp(kind, "popup")) filled(pop, b, seen, sz);
    if (spent > 23 && strcmp(kind, "NOTHING")) { size_t k = strlen(seen); snprintf(seen + k, sz - k, " (SLOW: %d.%d s)", spent / 5, spent % 5 * 2); }
    if (!strcmp(kind, "NOTHING") && ledger_len() > rows) snprintf(seen, sz, "(the game did take the click; the window's text did not follow in 8 s)");      /* a late picture, not a dead button */
    free(a); free(b); return kind;
}
static void settle(int desk) {      /* back to a desk with nothing open */
    static Item t[MAXI]; for (int i = 0; i < 25 && drops(desk); i++) ms(200);      /* the text of the window follows the picture late; a list that is already closing must not be clicked open again */
    if (drops(desk)) { int n = items(desk, t); for (int i = 0; i < n; i++) if (strstr(t[i].cls, "dropdown-child")) { for (int k = 0; k < i; k++) if (t[k].x == t[i].x && t[k].y + t[k].h == t[i].y) click(desk, &t[k]); break; } ms(700); }
    if (shown(find_pid("popup.xhtpm"))) { report_off(); for (int i = 0; i < 20 && shown(find_pid("popup.xhtpm")); i++) ms(150); }
    ms(300);
}
int main(int argc, char **argv) {
    if (argc < 5) { fprintf(stderr, "usage: dsr_click_op <house> <desk folder> <opens.pdl> <out.pdl> [only this desk button]\n"); return 2; }
    snprintf(house, sizeof house, "%s", argv[1]); snprintf(pkg, sizeof pkg, "%s", argv[2]);
    char *opens = slurp(argv[3]); FILE *out = fopen(argv[4], "wb"); int desk = find_pid("dsr.xhtpm"), bad = 0, n = 0;
    if (!opens || !out || !desk || !shown(desk)) { fprintf(stderr, "dsr_click_op: need opens.pdl, an out file and an open desk\n"); return 2; }
    static Item list[MAXI], in[MAXI]; settle(desk); int m = items(desk, list); char seen[200];
    char *w1 = words(desk); ms(2500); char *w2 = words(desk); if (strcmp(w1, w2)) { fprintf(stderr, "dsr_click_op: the desk moves by itself (ticker on?), so a click could not be told from it\n"); return 2; } free(w1); free(w2);
    int lo = 0, hi = m - 1, part = argc > 5 && sscanf(argv[5], "@%d-%d", &lo, &hi) == 2;
    for (int i = lo; i < m && i <= hi; i++) {
        Item t = list[i]; if (strstr(t.cls, "dropdown-child") || strstr(t.cls, "chrome") || (argc > 5 && !part && strncmp(t.label, argv[5], strlen(argv[5])))) continue;
        long mark = ledger_len(); const char *kind = press(desk, desk, &t, seen, sizeof seen), *res = "UNLISTED"; char want[24] = "";
        for (char *l = opens; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) {
            char lab[120], w[24]; if (sscanf(l, "OPENS | %119[^|]| %23[a-z]", lab, w) != 2) continue;
            for (size_t k = strlen(lab); k && lab[k - 1] == ' ';) lab[--k] = 0;
            if (!strncmp(t.label, lab, strlen(lab)) || (!strcmp(lab, "#") && (t.label[0] == '-' || (t.label[0] >= '0' && t.label[0] <= '9')))) { snprintf(want, sizeof want, "%s", w); break; }
        }
        if (!strcmp(kind, "NOTHING")) res = "NOTHING"; else if (want[0]) res = !strcmp(kind, want) ? "OK" : "WRONG";
        fprintf(out, "CLICK | desk | %s | %s %s | %s%s%s\n", t.label, kind, seen, res, !strcmp(res, "WRONG") ? ", reference game: " : "", !strcmp(res, "WRONG") ? want : ""); n++; bad += strcmp(res, "OK") != 0; fflush(out);
        if (!strcmp(kind, "dropdown")) {      /* each line of the list, the list opened anew every time */
            static Item kid[MAXI]; int kn = items(desk, kid);
            for (int j = 0; j < kn; j++) {
                if (!strstr(kid[j].cls, "dropdown-child")) continue;
                static Item now[MAXI]; Item q = kid[j]; settle(desk); press(desk, desk, &t, seen, sizeof seen); ms(300); int z = items(desk, now), ok = 0;
                for (int len = 119; len > 0 && !ok; len -= 111) for (int k = 0; k < z; k++) if (strstr(now[k].cls, "dropdown-child") && !strncmp(now[k].label, q.label, (size_t)len)) { q = now[k]; ok = 1; break; }      /* the whole label, or its start: a switch shows its new state */
                if (!ok) continue;
                long rows = ledger_len(); const char *k2 = press(desk, desk, &q, seen, sizeof seen); for (int w = 0; w < 10 && ledger_len() == rows; w++) ms(200);
                ms(2600);      /* the list closes a moment after the pick; closing it again too early would open it */
                int no = ledger_len() == rows; if (!strcmp(k2, "dropdown")) k2 = no ? "NOTHING" : "taken";
                fprintf(out, "CLICK | %s | %s | %s %s | %s\n", t.label, q.label, k2, seen, no ? "NOTHING" : "OK"); n++; bad += no; fflush(out);
            }
        }
        if (!strcmp(kind, "popup")) {      /* then each button inside it, the popup opened anew every time */
            ms(300); int pop = find_pid("popup.xhtpm"), pn = items(pop, in);
            for (int j = 0; j < pn; j++) {
                static Item now[MAXI]; Item q = in[j]; if (!strncmp(q.label, "Yes, quit", 9)) continue;
                settle(desk); press(desk, desk, &t, seen, sizeof seen); ms(300); pop = find_pid("popup.xhtpm"); int z = items(pop, now), ok = 0;
                for (int w = 0; w < 10 && !ok; w++) { if (w) { ms(300); z = items(pop, now); } for (int k = 0; k < z; k++) if (!strcmp(now[k].label, q.label)) { q = now[k]; ok = 1; break; } }
                if (!ok) {      /* an earlier button changed what this window opens on (a saved search opens its results): put the desk back and open it again */
                    ledger_cut(mark); ms(600); settle(desk); press(desk, desk, &t, seen, sizeof seen); ms(300); pop = find_pid("popup.xhtpm"); z = items(pop, now);
                    for (int w = 0; w < 10 && !ok; w++) { if (w) { ms(300); z = items(pop, now); } for (int k = 0; k < z; k++) if (!strcmp(now[k].label, q.label)) { q = now[k]; ok = 1; break; } }
                }
                if (!ok) { fprintf(out, "# not clicked: %s, %s (not in the window the second time, which showed %d buttons, the first \"%s\": its words change with the game, or the window opened on another page)\n", t.label, q.label, z, z ? now[0].label : ""); fflush(out); continue; }
                const char *k2 = press(desk, pop, &q, seen, sizeof seen); int no = !strcmp(k2, "NOTHING");
                fprintf(out, "CLICK | %s | %s | %s %s | %s\n", t.label, q.label, k2, seen, no ? "NOTHING" : "OK"); n++; bad += no; fflush(out);
            }
        }
        if (!strncmp(t.label, "Bigger", 6) || !strncmp(t.label, "Smaller", 7)) {      /* back to the first size, or every place noted at the start is wrong */
            static Item now[MAXI]; ms(3000); int z = items(desk, now); for (int k = 0; k < z; k++) if (!strncmp(now[k].label, "Smaller", 7) || !strncmp(now[k].label, "Bigger", 6)) { click(desk, &now[k]); break; }
            ms(3500);
        }
        if (!strncmp(t.label, "TICKER", 6)) { click(desk, &t); ms(1500); }      /* off again, or everything after it looks like a change */
        settle(desk);
    }
    fprintf(out, "TOTAL | clicks=%d | not ok=%d\n", n, bad); printf("clicks=%d not ok=%d\n", n, bad); fclose(out); return bad != 0;
}
