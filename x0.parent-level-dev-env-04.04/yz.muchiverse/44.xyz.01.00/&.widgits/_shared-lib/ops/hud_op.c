/* hud_op.c - the survival HUD as small reusable parts (decision D275; owner 2026-12-23: health ABOVE the hotbar, hunger shown even where it is not used, the held gun's ammo near the right hand,
 * "use modular parts, reusable"). Two verbs, one pure function under both:
 *   hud_op meter <value> <max> <per> <full> <half> <empty>      one meter as a glyph row: slots = ceil(max / per) (1..20); a slot is FULL when the value covers 2 half-units, HALF when exactly 1,
 *                                                               else EMPTY; half-units = value * 2 / per (integer floor), value clamped to 0..max. Reusable for hearts, apples, armor, breath, XP.
 *   hud_op feed  <hud.pdl> <state.txt>                          reads a game's stat TABLE (data) and its state projection (key=value lines) and prints the feed variables the editor HUD rows read.
 * hud.pdl rows (` | ` separated, # comments):  STAT | id | kind | key | max | per | full | half | empty | label | placement | show
 *   kind: meter (glyph row), count (label x value: 22 ammo x50), number (compact: label plus value, a missing key reads as max) or text (label plus the number, missing = 0). key: the state.txt key that holds the value. max: a number, or a state key name. per: units per slot (meter only; - for text).
 *   full, half, empty: the glyphs (UTF-8; - for text). placement: above_hotbar or right_hand (the layout anchors of D275). show: always, or nonzero (hidden while the value is 0).
 *   A key missing from state.txt means FULL for a meter (a game that does not use hunger still shows the apples full) and 0 for text.
 * feed output (key=value, nothing else): hud_on=1, then for each placement P in {bar, hand}: hud_n_P=<count>, and per stat i: hud_P_i_text=<label> <glyphs or number>.  (placement above_hotbar -> bar, right_hand -> hand.)
 * Inputs are clamped, never trusted; max/per must be 1..1000 (else exit 2, nothing on stdout); at most 16 stats; a malformed row is exit 2 naming its line number on stderr.

 * BUTTON rows (D279, 2026-12-23): `BUTTON | id | label | action | key | value` is a clickable row shown ONLY while the state key equals the value (a missing key never shows it); {HOUSE} in the action is replaced by $HOUSE. Feed: hbtn_n=<count> (always written) and hbtn_<i>_label, hbtn_<i>_act for each shown button. Example: BUTTON | reset | RESET | `{HOUSE}/ops/doom_hangar_op player restart` | hp | 0
 * ICON rows: `ICON | <stat id> | <png path>` (a path not starting with / is relative to $HOUSE) give the hotbar slot a picture (hb_i_sprite).
 *   hud_op publish <hud.pdl> <state.txt> <feed_out> <bar_x> <bar_y> <hand_x> <hand_y>   the driver call: writes the feed file atomically (gm_on=1, the feed, the position vars)
 * Exit: 0 ok, 2 usage or bad data, 3 a file is missing or not writable. Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/hud_op.+x ops/hud_op.c */
#include <ctype.h>
#include <stdio.h>
#include <sys/stat.h>
#include <stdlib.h>
#include <string.h>
#define MAXSTAT 16
static int num(const char *s, long *out) {
    char *e;
    if (!*s) return 0;
    long v = strtol(s, &e, 10);
    if (*e) return 0;
    *out = v;
    return 1;
}
static void meter(char *dst, size_t cap, long value, long max, long per, const char *full, const char *half, const char *empty) {
    long slots = (max + per - 1) / per;
    if (slots < 1) slots = 1;
    if (slots > 20) slots = 20;
    if (value < 0) value = 0;
    if (value > max) value = max;
    long halves = value * 2 / per;
    if (halves > slots * 2) halves = slots * 2;
    dst[0] = 0;
    for (long i = 0; i < slots; i++) {
        long here = halves - i * 2;
        const char *g = here >= 2 ? full : (here == 1 ? half : empty);
        if (strlen(dst) + strlen(g) + 1 < cap) strcat(dst, g);
    }
}
static char *trim(char *s) {
    while (*s && isspace((unsigned char)*s)) s++;
    char *e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1])) *--e = 0;
    return s;
}
typedef struct { char icon[400], id[32], kind[8], key[32], maxs[32], full[16], half[16], empty[16], label[32], place[16], show[12]; long per; } Stat;
static char skeys[64][32], svs[64][32]; static int nsk;   /* every key=value line as text (the `word` kind), numeric or not */
static int read_state(const char *path, char keys[][32], long *vals, int n0, int cap) {
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    char line[256];
    int n = n0;
    while (fgets(line, sizeof line, f) && n < cap) {
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        if (nsk < 64) { snprintf(skeys[nsk], 32, "%s", trim(line)); snprintf(svs[nsk], 32, "%s", trim(eq + 1)); nsk++; }
        long v;
        if (!num(trim(eq + 1), &v)) continue;
        snprintf(keys[n], 32, "%s", trim(line));
        vals[n++] = v;
    }
    fclose(f);
    return n;
}
static int lookup(char keys[][32], long *vals, int n, const char *k, long *out) {
    for (int i = 0; i < n; i++) if (!strcmp(keys[i], k)) { *out = vals[i]; return 1; }
    return 0;
}
static char setk[16][32], setv[16][64]; static int nset;   /* SET rows: per-window overrides */
static struct { char label[48], act[600], key[32]; long want; } btn[8]; static int nbtn;   /* BUTTON rows (D279, owner 2026-12-23: a RESET button above health when dead): shown only while the state key equals the value */
static int feed(const char *tabp, const char *statep, FILE *o) {
    static char keys[64][32];
    static long vals[64];
    int nk = 0; nsk = 0; nset = 0; nbtn = 0;
    { char sp[1100]; snprintf(sp, sizeof sp, "%s", statep); for (char *sv2, *fp = strtok_r(sp, ",", &sv2); fp; fp = strtok_r(NULL, ",", &sv2)) { int r2 = read_state(fp, keys, vals, nk, 64); if (r2 < 0) { nk = -1; break; } nk = r2; } }   /* the state arg may be several files joined by commas (a game keeps hp in one, the held item in another) */
    FILE *f = fopen(tabp, "r");
    if (nk < 0 || !f) { fprintf(stderr, "ERR missing file\n"); if (f) fclose(f); return 3; }
    static Stat st[MAXSTAT];
    int ns = 0, lineno = 0;
    char line[512];
    while (fgets(line, sizeof line, f)) {
        lineno++;
        char *t = trim(line);
        if (!*t || *t == '#') continue;
        char *p[12];
        int k = 0;
        for (char *c = t;;) {
            char *bar = strchr(c, '|');
            if (bar) *bar = 0;
            if (k < 12) p[k] = trim(c);
            k++;
            if (!bar) break;
            c = bar + 1;
        }
        if (k == 2 && !strcmp(p[0], "SOURCE")) continue;   /* read by the `page` hook, not a stat */
        if (k == 6 && !strcmp(p[0], "BUTTON")) {   /* BUTTON | id | label | action | key | value: a clickable row, shown only while the state key equals the value (a missing key never shows it); {HOUSE} in the action is the house path */
            long wv = 0;
            if (nbtn >= 8 || !num(p[5], &wv)) { fprintf(stderr, "ERR line %d: bad BUTTON row\n", lineno); fclose(f); return 2; }
            snprintf(btn[nbtn].label, sizeof btn[0].label, "%.47s", p[2]); snprintf(btn[nbtn].key, sizeof btn[0].key, "%.31s", p[4]); btn[nbtn].want = wv;
            { const char *hh = getenv("HOUSE"); char *at = strstr(p[3], "{HOUSE}"); if (at && hh) snprintf(btn[nbtn].act, sizeof btn[0].act, "%.*s%s%s", (int)(at - p[3]), p[3], hh, at + 7); else snprintf(btn[nbtn].act, sizeof btn[0].act, "%.599s", p[3]); }
            nbtn++;
            continue;
        }
        if (k == 3 && !strcmp(p[0], "SET")) {   /* SET | <var> | <value>: a variable this window sets for itself (the table's game owns the window: e.g. gmbar_on 0 hides another game's bar that the SHARED feed carries); the value may be empty */
            if (nset >= 16) { fprintf(stderr, "ERR line %d: too many SET rows\n", lineno); fclose(f); return 2; }
            snprintf(setk[nset], sizeof setk[0], "%.31s", p[1]); snprintf(setv[nset], sizeof setv[0], "%.63s", p[2]); nset++;
            continue;
        }
        if (k == 3 && !strcmp(p[0], "ICON")) {   /* ICON | <stat id> | <png path>: the picture of a hotbar slot (the engine/renderer shows it as the slot sprite); the stat row must come first */
            int hit = 0;
            for (int q = 0; q < ns; q++) if (!strcmp(st[q].id, p[1])) { { const char *hh = getenv("HOUSE"); if (p[2][0] != '/' && hh && hh[0]) snprintf(st[q].icon, sizeof st[q].icon, "%s/%.300s", hh, p[2]); else snprintf(st[q].icon, sizeof st[q].icon, "%.390s", p[2]); }   /* a relative icon path is relative to $HOUSE */ hit = 1; }
            if (!hit) { fprintf(stderr, "ERR line %d: ICON for an unknown stat %s\n", lineno, p[1]); fclose(f); return 2; }
            continue;
        }
        if (k != 12 || strcmp(p[0], "STAT") || ns >= MAXSTAT) { fprintf(stderr, "ERR line %d: bad STAT row\n", lineno); fclose(f); return 2; }
        Stat *s = &st[ns];
        snprintf(s->id, sizeof s->id, "%s", p[1]); snprintf(s->kind, sizeof s->kind, "%s", p[2]); snprintf(s->key, sizeof s->key, "%s", p[3]);
        snprintf(s->maxs, sizeof s->maxs, "%s", p[4]); snprintf(s->full, sizeof s->full, "%s", p[6]); snprintf(s->half, sizeof s->half, "%s", p[7]);
        snprintf(s->empty, sizeof s->empty, "%s", p[8]); snprintf(s->label, sizeof s->label, "%s", p[9]); snprintf(s->place, sizeof s->place, "%s", p[10]); snprintf(s->show, sizeof s->show, "%s", p[11]);
        int meterk = !strcmp(s->kind, "meter");
        if ((!meterk && strcmp(s->kind, "text") && strcmp(s->kind, "number") && strcmp(s->kind, "word") && strcmp(s->kind, "count")) || (strcmp(s->place, "above_hotbar") && strcmp(s->place, "right_hand") && strcmp(s->place, "hotbar")) || (strcmp(s->show, "always") && strcmp(s->show, "nonzero"))) {
            fprintf(stderr, "ERR line %d: bad kind, placement or show\n", lineno); fclose(f); return 2;
        }
        if (meterk && (!num(p[5], &s->per) || s->per < 1 || s->per > 1000)) { fprintf(stderr, "ERR line %d: bad per\n", lineno); fclose(f); return 2; }
        ns++;
    }
    fclose(f);
    fprintf(o, "hud_on=1\n");
    for (int q = 0; q < nset; q++) fprintf(o, "%s=%s\n", setk[q], setv[q]);
    const char *places[3] = { "above_hotbar", "right_hand", "hotbar" }, *tags[3] = { "bar", "hand", "hb" };
    for (int pl = 0; pl < 3; pl++) {
        int shown = 0;
        char out[MAXSTAT][600];
        char icons[MAXSTAT][400];
        for (int i = 0; i < ns; i++) {
            Stat *s = &st[i];
            if (strcmp(s->place, places[pl])) continue;
            snprintf(icons[shown], sizeof icons[0], "%s", s->icon);   /* the picture of the row this iteration may add (an iteration that adds none is overwritten by the next) */
            long v = 0, mx = 0;
            int have = lookup(keys, vals, nk, s->key, &v);
            if (!strcmp(s->kind, "word")) { const char *wv = ""; for (int q = 0; q < nsk; q++) if (!strcmp(skeys[q], s->key)) wv = svs[q]; if (!*wv) continue; if (!strcmp(s->label, "-")) snprintf(out[shown++], sizeof out[0], "%.31s", wv); else snprintf(out[shown++], sizeof out[0], "%.31s %.31s", s->label, wv); continue; }   /* kind word: the raw text of the key (the held item); label - = the value alone */
            if (!strcmp(s->kind, "meter")) {
                if (!num(s->maxs, &mx) && !lookup(keys, vals, nk, s->maxs, &mx)) { fprintf(stderr, "ERR stat %s: max is not a number or a state key\n", s->id); return 2; }
                if (mx < 1 || mx > 1000) { fprintf(stderr, "ERR stat %s: max range\n", s->id); return 2; }
                if (!have) v = mx;
                if (!strcmp(s->show, "nonzero") && v <= 0) continue;
                char row[512];
                meter(row, sizeof row, v, mx, s->per, s->full, s->half, s->empty);
                snprintf(out[shown++], sizeof out[0], "%s %s", s->label, row);
            } else {
                if ((!strcmp(s->kind, "number") || !strcmp(s->kind, "count")) && !have) { long m2 = 0; if (num(s->maxs, &m2) || lookup(keys, vals, nk, s->maxs, &m2)) v = m2; }   /* kind number: a missing key reads as its max (a game that does not use hunger shows FOOD full), like the meter */
                if (!strcmp(s->show, "nonzero") && v <= 0) continue;
                if (v < 0) v = 0;
                if (!strcmp(s->kind, "count")) snprintf(out[shown++], sizeof out[0], "%s x%ld", s->label, v);   /* kind count: "<label> x<value>" (22 ammo x50) */
                else snprintf(out[shown++], sizeof out[0], "%s %ld", s->label, v);
            }
        }
        if (pl == 2) {   /* placement hotbar: the entity INVENTORY as the editor hotbar slots (hb_*), only when the table has hotbar rows so every other game keeps its own bar; slots are labels (key none) */
            if (shown) { fprintf(o, "hb_n_slots=%d\nhb_title=inventory\n", shown); for (int i = 0; i < shown; i++) fprintf(o, "hb_%d_text=%s\nhb_%d_key=none\nhb_%d_sprite=%s\nhb_%d_cls=hb-wide\n", i, out[i], i, i, icons[i], i); }
            continue;
        }
        fprintf(o, "hud_n_%s=%d\n", tags[pl], shown);
        for (int i = 0; i < shown; i++) fprintf(o, "hud_%s_%d_text=%s\n", tags[pl], i, out[i]);
    }
    {   /* the BUTTON rows whose condition holds: hbtn_n and hbtn_<i>_label / _act (always written, so a stale button disappears) */
        int shownb = 0;
        for (int i = 0; i < nbtn; i++) { long bv = 0; if (lookup(keys, vals, nk, btn[i].key, &bv) && bv == btn[i].want) { fprintf(o, "hbtn_%d_label=%s\nhbtn_%d_act=%s\n", shownb, btn[i].label, shownb, btn[i].act); shownb++; } }
        fprintf(o, "hbtn_n=%d\n", shownb);
    }
    return 0;
}
/* publish: the one call a game driver makes. Writes <feed_out> ATOMICALLY (temp file then rename): gm_on=1, the feed variables of `feed`, then the four position vars of the at-a-point overlay rows
 * (hudb = the bar above the hotbar, hudh = the hand row) in canvas pixels. Position is a STOPGAP until the HUD layout slots exist (D275 addendum 1); a driver passes the numbers for its window. */
static int publish(const char *tabp, const char *statep, const char *out, const char *bx, const char *by, const char *hx, const char *hy) {
    long t;
    if (!num(bx, &t) || !num(by, &t) || !num(hx, &t) || !num(hy, &t)) { fprintf(stderr, "ERR position is not an integer\n"); return 2; }
    char tmp[1100];
    snprintf(tmp, sizeof tmp, "%s.hud.tmp", out);
    FILE *f = fopen(tmp, "w");
    if (!f) { fprintf(stderr, "ERR cannot write %s\n", tmp); return 3; }
    fprintf(f, "gm_on=1\n");
    int rc = feed(tabp, statep, f);
    if (rc == 0) fprintf(f, "hudb_x=%s\nhudb_y=%s\nhudh_x=%s\nhudh_y=%s\n", bx, by, hx, hy);
    fclose(f);
    if (rc != 0) { remove(tmp); return rc; }
    if (rename(tmp, out) != 0) { remove(tmp); fprintf(stderr, "ERR rename\n"); return 3; }
    return 0;
}
/* lines: the engine-drawn stat lines. Runs the same table logic as `feed`, keeps the `bar` rows and writes them ATOMICALLY as l0=<text> l1=<text> ... to <out> (the engine file <root>/pieces/display/hud_lines.txt,
 * drawn bottom-right on black like the other HUD lines). No bar rows = an empty file (nothing drawn). */
static int lines(const char *tabp, const char *statep, const char *out) {
    FILE *t = tmpfile();
    if (!t) { fprintf(stderr, "ERR tmpfile\n"); return 3; }
    int rc = feed(tabp, statep, t);
    if (rc != 0) { fclose(t); return rc; }
    rewind(t);
    char tmp[1100], ln[700];
    snprintf(tmp, sizeof tmp, "%s.lines.tmp", out);
    FILE *f = fopen(tmp, "w");
    if (!f) { fclose(t); fprintf(stderr, "ERR cannot write %s\n", tmp); return 3; }
    while (fgets(ln, sizeof ln, t)) {
        int i; char *eq = strchr(ln, '=');
        if (eq && sscanf(ln, "hud_bar_%d_text=", &i) == 1 && i >= 0 && i < 6) fprintf(f, "l%d=%s", i, eq + 1);
    }
    fclose(t);
    if (fclose(f) != 0 || rename(tmp, out) != 0) { remove(tmp); fprintf(stderr, "ERR write\n"); return 3; }
    return 0;
}
/* window: the feed variables of ONE window, written ATOMICALLY to <out> (a file only that window reads, listed last in its vars=). Unlike `publish` it writes no gm_on and no positions and is never the shared editor feed: owner 2026-12-23, "the hotbar inventory is appearing on other rpg-engine screens, it should be per session". */
static int window_feed(const char *tabp, const char *statep, const char *out) {
    char tmp[1100];
    snprintf(tmp, sizeof tmp, "%s.win.tmp", out);
    FILE *f = fopen(tmp, "w");
    if (!f) { fprintf(stderr, "ERR cannot write %s\n", tmp); return 3; }
    int rc = feed(tabp, statep, f);
    if (fclose(f) != 0 && rc == 0) rc = 3;
    if (rc != 0) { remove(tmp); return rc; }
    if (rename(tmp, out) != 0) { remove(tmp); fprintf(stderr, "ERR rename\n"); return 3; }
    return 0;
}
/* page: the PAGE-CHANGE HOOK for every game (owner 2026-12-23: health and food on screen for all engines while an entity is possessed). `hud_op page <house> <book> <page>`, run by the editor with the window's
 * PCHQ_PKG in the environment. A book opts in by shipping <house>/@.apps/<book>/hud.pdl; its `SOURCE | <path relative to the house>` rows name the state files (the entity stats, the held item) the table reads.
 * Writes THIS window's two files (never the shared feed): <window board folder>/state/hud_ui.txt (hotbar inventory, SET overrides) and <window root>/pieces/display/hud_lines.txt (the engine-drawn stat lines,
 * which the engine shows only while something is possessed). A book with no hud.pdl: exit 0, nothing written. Exit 0 ok, 2 usage / bad table, 3 a state file is missing. */
static int page(const char *house, const char *book) {
    const char *pkg = getenv("PCHQ_PKG");
    if (!pkg || !*pkg) return 0;
    char tab[1100], bstate[1100], disp[1100], hui[1100], hln[1100], srcs[2200] = "";
    snprintf(tab, sizeof tab, "%.500s/@.apps/%.400s/hud.pdl", house, book);
    FILE *f = fopen(tab, "r");
    if (!f) return 0;
    char ln[512];
    while (fgets(ln, sizeof ln, f)) {
        if (strncmp(ln, "SOURCE", 6)) continue;
        char *b1 = strchr(ln, '|');
        if (!b1) continue;
        char *s = b1 + 1;
        while (*s == ' ') s++;
        size_t n = strlen(s);
        while (n && (s[n-1] == '\n' || s[n-1] == '\r' || s[n-1] == ' ')) s[--n] = 0;
        if (!n || strlen(srcs) + n + strlen(house) + 3 >= sizeof srcs) continue;
        if (srcs[0]) strcat(srcs, ",");
        strcat(srcs, s[0] == '/' ? "" : house);
        if (s[0] != '/') strcat(srcs, "/");
        strcat(srcs, s);
    }
    fclose(f);
    if (!srcs[0]) { fprintf(stderr, "ERR %s has no SOURCE row\n", tab); return 2; }
    if (strstr(pkg, "/instances/")) snprintf(bstate, sizeof bstate, "%.1000s/board/state", pkg);
    else { char up[1100]; snprintf(up, sizeof up, "%s", pkg); char *sl = strrchr(up, '/'); if (sl) *sl = 0; snprintf(bstate, sizeof bstate, "%.1000s/board/state", up); }
    snprintf(disp, sizeof disp, "%.1000s/pieces/display", pkg);
    mkdir(disp, 0755);
    snprintf(hui, sizeof hui, "%.1000s/hud_ui.txt", bstate);
    snprintf(hln, sizeof hln, "%.1000s/hud_lines.txt", disp);
    int r1 = window_feed(tab, srcs, hui);
    int r2 = lines(tab, srcs, hln);
    return r1 ? r1 : r2;
}
int main(int argc, char **argv) {
    if (argc == 5 && !strcmp(argv[1], "page")) return page(argv[2], argv[3]);
    if (argc == 5 && !strcmp(argv[1], "window")) return window_feed(argv[2], argv[3], argv[4]);
    if (argc == 5 && !strcmp(argv[1], "lines")) return lines(argv[2], argv[3], argv[4]);
    if (argc == 8 && !strcmp(argv[1], "meter")) {
        long v, mx, per;
        if (!num(argv[2], &v) || !num(argv[3], &mx) || !num(argv[4], &per)) { fprintf(stderr, "ERR not an integer\n"); return 2; }
        if (mx < 1 || mx > 1000 || per < 1 || per > 1000) { fprintf(stderr, "ERR range\n"); return 2; }
        char row[512];
        meter(row, sizeof row, v, mx, per, argv[5], argv[6], argv[7]);
        printf("%s\n", row);
        return 0;
    }
    if (argc == 4 && !strcmp(argv[1], "feed")) return feed(argv[2], argv[3], stdout);
    if (argc == 9 && !strcmp(argv[1], "publish")) return publish(argv[2], argv[3], argv[4], argv[5], argv[6], argv[7], argv[8]);
    fprintf(stderr, "ERR usage: hud_op meter <value> <max> <per> <full> <half> <empty> | hud_op feed <hud.pdl> <state.txt> | hud_op publish <hud.pdl> <state.txt> <feed_out> <bar_x> <bar_y> <hand_x> <hand_y> | hud_op lines <hud.pdl> <state.txt> <out>\n");
    return 2;
}
