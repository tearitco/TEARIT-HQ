/* dsr_relay.h - a robot's hands on the REAL window (2026-12-29). Given a verb, find the button that runs it on the page that is open (.xhtpm + the page's
 * values), read its words, find those words on the screen, click there. A verb whose button is not on the screen is refused with NOT ON SCREEN:
 * a person could not have done it either, so the chain in players.pdl needs the step that opens its window, or the desk lacks a button. */
#include <dirent.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <signal.h>
#endif
#include "dsr_window.h"
static char rl_page[2][400000], rl_vars[2][200000], rl_no[200]; static int page_looks = 70; static long rl_clicks, rl_wait_ms;
static void rl_read(const char *p, char *b, size_t n) { FILE *f = fopen(p, "rb"); size_t g = f ? fread(b, 1, n - 1, f) : 0; b[g] = 0; if (f) fclose(f); }
static int rl_val(const char *vars, const char *key, char *out, size_t n) {
    char k[120]; snprintf(k, sizeof k, "\n%s=", key); const char *q = strstr(vars, k); if (!q) return 0; q += strlen(k); snprintf(out, n, "%.*s", (int)strcspn(q, "\r\n"), q); return 1; }
/* put the page's values in; i = which line of a repeated block. 0 = a value is missing (that line is not there) */
static int rl_sub(const char *t, size_t len, const char *vars, int i, char *out, size_t n) {
    size_t k = 0; const char *e = t + len; while (t < e && k + 1 < n) {
        if (t[0] == '$' && t[1] == '{') { const char *z = memchr(t, '}', (size_t)(e - t)); if (!z) return 0; char key[80], full[100], v[200]; snprintf(key, sizeof key, "%.*s", (int)(z - t - 2), t + 2); char *dot = strchr(key, '.');
            if (dot) { *dot = 0; snprintf(full, sizeof full, "%s_%d_%s", key, i, dot + 1); } else snprintf(full, sizeof full, "%s", key); if (!rl_val(vars, full, v, sizeof v)) return 0; k += (size_t)snprintf(out + k, n - k, "%s", v); if (k >= n) k = n - 1; t = z + 1; }
        else if (!strncmp(t, "&amp;", 5)) { out[k++] = '&'; t += 5; } else out[k++] = *t++; }
    out[k] = 0; return 1; }
static void rl_trim(char *s) { size_t n = strlen(s); while (n && (s[n - 1] == ' ' || s[n - 1] == '\r')) s[--n] = 0; }
static int rl_attr(const char *tag, const char *end, const char *name, const char **v, size_t *n) {
    char k[24]; snprintf(k, sizeof k, " %s=\"", name); const char *q = strstr(tag, k); if (!q || q >= end) return 0; q += strlen(k); const char *z = strchr(q, '"'); if (!z || z > end) return 0; *v = q; *n = (size_t)(z - q); return 1; }
/* the button of <verb> on page w that can be seen now */
static int rl_find(int w, int id, const char *verb, Item *hit) {
    static Item it[MAXI]; win_boxes = 1; int n = items(id, it), box = 0;
    for (const char *t = rl_page[w]; (t = strchr(t, '<')); t++) {
        if (strncmp(t, "<item ", 6) && strncmp(t, "<cli_io ", 8)) continue; box = t[1] == 'c'; const char *end = strstr(t, "/>"), *a, *l; size_t an, ln; if (!end || !rl_attr(t, end, "action", &a, &an) || !rl_attr(t, end, "label", &l, &ln)) continue;
        const char *v = 0; for (const char *q = a; q + 3 < a + an; q++) if (q[0] == '\'' && q[1] == ' ' && q[2] == '\'') { v = q + 3; break; } if (!v) continue; size_t vn = strcspn(v, "'");
        int many = memchr(v, '.', vn) || memchr(l, '.', ln), top = many ? 400 : 1; char got[120], lab[200];
        for (int i = 0; i < top; i++) { if (!rl_sub(v, vn, rl_vars[w], i, got, sizeof got)) break; if (strcmp(got, verb) || !rl_sub(l, ln, rl_vars[w], i, lab, sizeof lab)) continue; rl_trim(lab); snprintf(rl_no, sizeof rl_no, "NOT ON SCREEN: %.60s [%.60s]", verb, lab);
            for (int k = 0; k < n; k++) { if (it[k].box != box) continue; char s[120]; snprintf(s, sizeof s, "%s", it[k].label); rl_trim(s); if (!strcmp(s, lab) || (box && !strncmp(s, lab, strlen(lab)))) { *hit = it[k]; return 1; } } } }
    return 0; }
static void rl_keys(int id, const char *s) {
    char p[PB * 2]; snprintf(p, sizeof p, "%s/#.desktop/entity_menu_history/%d.txt", house, id); FILE *f = fopen(p, "ab"); if (!f) return; for (; *s; s++) fprintf(f, "KEY_PRESSED: %d\n", (unsigned char)*s); fclose(f); }
static long rl_ledger(void) { char p[PB * 2]; snprintf(p, sizeof p, "%s/state/ledger.txt", pkg); FILE *f = fopen(p, "rb"); if (!f) return 0; fseek(f, 0, SEEK_END); long n = ftell(f); fclose(f); return n; }
/* a long list has pages: press its Next or More button, as a person does. 1 = one was pressed */
static int rl_press(const char *verb, const char *typed);
static int rl_next(void) {
    static Item it[MAXI]; int id = find_pid("popup.xhtpm"); if (!shown(id)) return 0; int n = items(id, it); for (int k = 0; k < n; k++) if (!it[k].box && (!strncmp(it[k].label, "Next", 4) || !strncmp(it[k].label, "More", 4))) { long rows = rl_ledger(); click(id, &it[k]); rl_clicks++; for (int j = 0; j < 40 && rl_ledger() == rows; j++) { ms(50); rl_wait_ms += 50; } ms(400); return rl_ledger() > rows; } return 0; }
/* 0 done, 3 refused by the game (its words are in the ledger), 4 no such button on the screen, 5 the click did nothing */
static int rl_press(const char *verb, const char *typed) {
    if (!strncmp(verb, "sel-", 4)) { typed = verb + 4; verb = "symbol"; }      /* a person types the symbol and presses Enter */
    char p[PB * 2]; Item t; int id = 0, found = 0; long rows = rl_ledger(); snprintf(rl_no, sizeof rl_no, "NOT ON SCREEN: %.60s", verb);
    Item was; memset(&was, 0, sizeof was); int wasid = 0;
    for (int turn = 0; turn < (pl_maybe ? 20 : page_looks) && found < 3; turn++) { if (turn) { ms(100); rl_wait_ms += 100; } int now = 0;
        for (int w = 0; w < 2 && !now; w++) { id = find_pid(w ? "dsr.xhtpm" : "popup.xhtpm"); if (!shown(id)) continue;
            if (!rl_page[w][0]) { snprintf(p, sizeof p, "%s/%s", pkg, w ? "dsr.xhtpm" : "popup.xhtpm"); rl_read(p, rl_page[w], sizeof rl_page[w]); }
            snprintf(p, sizeof p, "%s/state/%s", pkg, w ? "ui.txt" : "pop_ui.txt"); rl_vars[w][0] = '\n'; rl_read(p, rl_vars[w] + 1, sizeof rl_vars[w] - 1); now = rl_find(w, id, verb, &t); }
        /* the window is redrawn after every move: click only when the button has stood still for three looks */
        found = !now ? 0 : id == wasid && t.x == was.x && t.y == was.y && !strcmp(t.label, was.label) ? found + 1 : 1; was = t; wasid = id;
        if (!now && !strcmp(verb, "report-off") && turn > 8 && !shown(find_pid("popup.xhtpm"))) return 0; }      /* nothing is open: nothing to close */
    if (found < 3) { static int page; char no[200]; snprintf(no, sizeof no, "%s", rl_no); if (page < 9 && rl_next()) { page++; int rc = rl_press(verb, typed); page--; return rc; } snprintf(rl_no, sizeof rl_no, "%s", no); return 4; }
    click(id, &t); rl_clicks++; if (t.box) { ms(350); char s[80]; snprintf(s, sizeof s, "%s\r", typed ? typed : ""); rl_keys(id, s); }
    for (int k = 0; k < 60; k++) { ms(50); rl_wait_ms += 50; if (rl_ledger() > rows) break; if (k == 59) { snprintf(rl_no, sizeof rl_no, "THE CLICK DID NOTHING: %.60s", verb); return 5; } }
    ms(60); snprintf(p, sizeof p, "%s/state/ledger.txt", pkg); FILE *f = fopen(p, "rb"); char ln[600]; int no = 0; if (!f) return 5; fseek(f, rows, SEEK_SET); while (fgets(ln, sizeof ln, f)) if (!strncmp(ln, "REFUSED|", 8)) { no = 1; snprintf(rl_no, sizeof rl_no, "%.180s", ln + 8); rl_no[strcspn(rl_no, "\r\n")] = 0; } fclose(f);
    if (t.box) { rl_keys(id, "\x1b"); ms(150); }      /* a shared number box stays armed; keys would go on landing in it */
    return no ? 3 : 0; }
