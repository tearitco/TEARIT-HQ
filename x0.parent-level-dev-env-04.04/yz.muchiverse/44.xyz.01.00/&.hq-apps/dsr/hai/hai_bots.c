/* hai_bots - hai's words for the computer players of a custom game. It only reads and prints: it runs nothing and writes nothing.
 * The words come on stdin (one line). The plain words are data: packs/botwords.pdl and packs/lessons.pdl.
 *   hai_bots why    <botwords.pdl> <desk>/state/botwhy.txt <weights text | ->     rows: month|bot-N|move|score|feature=value ; feature=value
 *   hai_bots lesson <lessons.pdl>  <weights text | ->                             prints what it understood, then TEACH|feature|delta
 * <weights text> is what `dsr_op weights` printed. exit 0 said something | 3 nothing to say or not understood | 2 usage */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ROWS 512
#define BOTS 64
#define KEEP 4
static char *row[ROWS][5]; static int nrow;
static struct { char f[24]; long v; } wt[128]; static int nwt;

static void load(const char *path) {
    FILE *f = fopen(path, "r"); char ln[600];
    if (!f) { printf("I cannot read %s.\n", path); exit(2); }
    while (nrow < ROWS && fgets(ln, sizeof ln, f)) {
        ln[strcspn(ln, "\r\n")] = 0; if (!ln[0] || ln[0] == '#') continue;
        char *p = strdup(ln); for (int i = 0; i < 5; i++) { row[nrow][i] = p ? p : ""; if (p && (p = strchr(p, '|'))) *p++ = 0; }
        nrow++;
    }
    fclose(f);
}
static int find(const char *kind, const char *key) { for (int i = 0; i < nrow; i++) if (!strcmp(row[i][0], kind) && !strcmp(row[i][1], key)) return i; return -1; }
/* lower case words; apostrophes dropped, so don't = dont */
static int words(const char *s, char w[][32], int max) {
    int n = 0, k = 0;
    for (;; s++) {
        if (*s == '\'') continue;
        if (isalnum((unsigned char)*s)) { if (k < 31) w[n][k++] = (char)tolower((unsigned char)*s); continue; }
        if (k) { w[n][k] = 0; k = 0; if (++n == max) break; }
        if (!*s) break;
    }
    return n;
}
static int said(char w[][32], int n, const char *x) {      /* the word, or its plural */
    size_t l = strlen(x);
    for (int i = 0; i < n; i++) if (!strncmp(w[i], x, l) && (!w[i][l] || !strcmp(w[i] + l, "s"))) return 1;
    return 0;
}
/* the weights, from whatever shape `weights` prints: a known feature name followed on its line by a number */
static int known(const char *f) { for (int i = 0; i < nrow; i++) if ((!strcmp(row[i][0], "FEATURE") && !strcmp(row[i][1], f)) || (!strcmp(row[i][0], "LESSON") && !strcmp(row[i][2], f))) return 1; return 0; }
static void weights(const char *path) {
    FILE *f = strcmp(path, "-") ? fopen(path, "r") : NULL; char ln[300];
    while (f && fgets(ln, sizeof ln, f)) {
        char name[24] = "";
        for (char *t = strtok(ln, " |=:\t\r\n"); t; t = strtok(NULL, " |=:\t\r\n")) {
            char *end; long v = strtol(t, &end, 10);
            if (name[0] && end != t && !*end) { int k = 0; while (k < nwt && strcmp(wt[k].f, name)) k++; if (k < 128) { snprintf(wt[k].f, 24, "%s", name); wt[k].v = v; if (k == nwt) nwt++; } break; }
            if (known(t)) snprintf(name, sizeof name, "%s", t);
        }
    }
    if (f) fclose(f);
}
static int weight(const char *f, long *v) { for (int k = 0; k < nwt; k++) if (!strcmp(wt[k].f, f)) { *v = wt[k].v; return 1; } return 0; }

/* fill {1} {2} {v} {s} */
static void fill(const char *t, char a[][32], int na, long v, char *out, size_t cap) {
    size_t o = 0;
    while (*t && o + 1 < cap) {
        const char *e = *t == '{' ? strchr(t, '}') : NULL; char k[8];
        if (!e || e - t > 6) { out[o++] = *t++; continue; }
        snprintf(k, sizeof k, "%.*s", (int)(e - t - 1), t + 1); t = e + 1;
        if (!strcmp(k, "v")) o += (size_t)snprintf(out + o, cap - o, "%ld", labs(v));
        else if (!strcmp(k, "s")) o += (size_t)snprintf(out + o, cap - o, "%+ld", v);
        else { int i = atoi(k); o += (size_t)snprintf(out + o, cap - o, "%s", i > 0 && i < na ? a[i] : "?"); }
        if (o >= cap) o = cap - 1;
    }
    out[o] = 0;
}

static void explain(char *line) {
    char *f[5] = {0}, *p = line; for (int i = 0; i < 5 && p; i++) { f[i] = p; if (i < 4 && (p = strchr(p, '|'))) *p++ = 0; }
    if (!f[4]) return;
    char a[5][32] = {{0}}, mv[200], what[200]; int na = 0; snprintf(mv, sizeof mv, "%s", f[2]);
    for (char *t = strtok(mv, " "); t && na < 5; t = strtok(NULL, " ")) snprintf(a[na++], 32, "%s", t);
    int m = na ? find("MOVE", a[0]) : -1; if (m >= 0) fill(row[m][2], a, na, 0, what, sizeof what); else snprintf(what, sizeof what, "%s", f[2]);
    long idle = 0; char vs[64] = ""; if (strcmp(a[0], "pass") && weight("pass", &idle)) snprintf(vs, sizeof vs, "; doing nothing scores %ld", idle);
    printf("In month %s, %s chose to %s (score %s%s). Why:\n", f[0], f[1], what, f[3], vs);

    struct { char name[24]; long v, pull; int has; char text[200]; } r[24]; int n = 0; long sum = 0; int all = 1;
    for (char *t = strtok(f[4], ";"); t && n < 24; t = strtok(NULL, ";")) {
        char name[24]; long v; if (sscanf(t, " %23[a-z_] = %ld", name, &v) != 2) continue;
        long w = 0; int has = weight(name, &w); if (has) sum += w * v; else if (v) all = 0;
        if (!v || (has && !w)) continue;
        int k = find("FEATURE", name);
        snprintf(r[n].name, 24, "%s", name); r[n].v = v; r[n].has = has; r[n].pull = w * v;
        if (k < 0) snprintf(r[n].text, sizeof r[n].text, "%s is %ld (I have no plain words for that one)", name, v);
        else fill(v < 0 && row[k][3][0] ? row[k][3] : row[k][2], a, na, v, r[n].text, sizeof r[n].text);
        n++;
    }
    for (int i = 1; i < n; i++) for (int j = i; j && labs(r[j].pull) > labs(r[j - 1].pull); j--) { char tmp[sizeof r[0]]; memcpy(tmp, &r[j], sizeof r[0]); memcpy(&r[j], &r[j - 1], sizeof r[0]); memcpy(&r[j - 1], tmp, sizeof r[0]); }
    for (int i = 0; i < n; i++)
        if (r[i].has) printf("  %s %s  (%s, %+ld)\n", r[i].pull > 0 ? "for:    " : "against:", r[i].text, r[i].name, r[i].pull);
        else printf("  - %s  (%s)\n", r[i].text, r[i].name);
    if (!n) printf("  nothing it looked at stood out.\n");
    if (!nwt) printf("  I could not read its weights, so I cannot say which of these counted for it and which against.\n");
    else if (all && sum != atol(f[3])) printf("  The weights have changed since that move, so the pluses and minuses are as it would judge now.\n");
}

static int why(const char *ask, const char *path) {
    char w[40][32]; int n = words(ask, w, 40), bot = 0, month = -1;
    for (int i = 0; i < n; i++) {
        if (!strncmp(w[i], "bot", 3) && isdigit((unsigned char)w[i][3])) bot = atoi(w[i] + 3);
        else if (!strcmp(w[i], "bot") && i + 1 < n && isdigit((unsigned char)w[i + 1][0])) bot = atoi(w[i + 1]);
        else if (!strcmp(w[i], "month") && i + 1 < n && isdigit((unsigned char)w[i + 1][0])) month = atoi(w[i + 1]);
    }
    const char *moves = NULL; for (int i = 0; i < n && !moves; i++) { int k = find("ASK", w[i]); if (k >= 0) moves = row[k][2]; }
    FILE *f = fopen(path, "r");
    if (!f) { printf("No computer player has written down reasons at this desk (no state/botwhy.txt). Only custom games write them, once a computer player has moved.\n"); return 3; }
    static char last[BOTS][KEEP][700], any[BOTS][700]; static int kept[BOTS], count[BOTS]; char ln[700], list[200];
    while (fgets(ln, sizeof ln, f)) {
        int mo, b; char mv[32]; ln[strcspn(ln, "\r\n")] = 0;
        if (sscanf(ln, "%d|bot-%d|%31[^ |]", &mo, &b, mv) != 3 || b < 1 || b >= BOTS || (bot && b != bot) || (month >= 0 && mo != month)) continue;
        strcpy(any[b], ln);
        if (moves) { char key[40]; snprintf(list, sizeof list, ",%s,", moves); snprintf(key, sizeof key, ",%s,", mv); if (!strstr(list, key)) continue; }
        else if (!strcmp(mv, "pass")) continue;      /* asked about no particular move: what it did, not what it left alone */
        int k = 0; char had[32]; while (k < kept[b] && (sscanf(last[b][k], "%*d|bot-%*d|%31[^ |]", had) != 1 || strcmp(had, mv))) k++;      /* the latest of each kind of move: its own buy and its company's */
        if (k == KEEP) k = 0;
        if (k < kept[b]) { memmove(last[b][k], last[b][k + 1], sizeof last[b][0] * (size_t)(kept[b] - k - 1)); kept[b]--; }
        strcpy(last[b][kept[b]++], ln); count[b]++;
    }
    fclose(f);
    int told = 0;
    for (int b = 1; b < BOTS; b++) if (kept[b]) { for (int k = 0; k < kept[b]; k++) explain(last[b][k]); if (count[b] > kept[b]) printf("  (bot-%d has %d earlier such moves on record)\n", b, count[b] - kept[b]); told = 1; }
    if (told) return 0;
    for (int b = 1; b < BOTS; b++) if (any[b][0]) { printf("I find no such move by bot-%d. Its latest choice on record:\n", b); explain(any[b]); told = 1; }
    if (!told) printf("I have no record of that: nothing for %s%s in state/botwhy.txt.\n", bot ? "that player" : "any computer player", month >= 0 ? " in that month" : "");
    return told ? 0 : 3;
}

static int lesson(const char *text) {
    char w[40][32]; const char *c = strchr(text, ':'); int n = words(c ? c + 1 : text, w, 40), best = -1, most = 0, tie = -1;
    for (int i = 0; i < nrow; i++) {
        if (strcmp(row[i][0], "LESSON")) continue;
        char need[120]; snprintf(need, sizeof need, "%s", row[i][1]); int k = 0, ok = 1;
        for (char *t = strtok(need, ","); t; t = strtok(NULL, ",")) { k++; if (!said(w, n, t)) ok = 0; }
        if (!ok) continue;
        if (k > most) { best = i; most = k; tie = -1; } else if (k == most && strcmp(row[i][2], row[best][2])) tie = i;
    }
    if (best < 0) {
        printf("I do not know that lesson, so I will change nothing. Say it with words like these, then \"more\" or \"less\":\n ");
        for (int i = 0, col = 0; i < nrow; i++) if (!strcmp(row[i][0], "LESSON")) { char t[64]; snprintf(t, sizeof t, "%s", row[i][1]); for (char *p = t; *p; p++) if (*p == ',') *p = ' '; col += printf(" \"%s\"", t); if (col > 80) { printf("\n "); col = 0; } }
        printf("\n"); return 3;
    }
    if (tie >= 0) { printf("That could mean two things: %s, or %s. Teach me one at a time.\n", row[best][4], row[tie][4]); return 3; }
    int less = 0; for (int i = 0; i < nrow; i++) if (!strcmp(row[i][0], "LESS") && said(w, n, row[i][1])) less = 1;
    if (said(w, n, "less") && said(w, n, "more")) { printf("You said both more and less. Teach me one at a time.\n"); return 3; }
    long d = atol(row[best][3]) * (less ? -1 : 1), was = 0; const char *f = row[best][2];
    printf("I read that as %s: %s.\n", less ? "LESS" : "MORE", row[best][4]);
    if (weight(f, &was)) printf("  The weight \"%s\" would go from %ld to %ld (%+ld).\n", f, was, was + d, d);
    else printf("  The weight \"%s\" would change by %+ld. I could not read what it is now.\n", f, d);
    printf("TEACH|%s|%+ld\n", f, d);
    return 0;
}

int main(int argc, char **argv) {
    char in[400] = "";
    if (argc < 4 || (strcmp(argv[1], "why") && strcmp(argv[1], "lesson"))) { fprintf(stderr, "usage: see the top of hai_bots.c\n"); return 2; }
    if (!fgets(in, sizeof in, stdin)) return 3;
    load(argv[2]);
    if (!strcmp(argv[1], "why")) { if (argc < 5) return 2; weights(argv[4]); return why(in, argv[3]); }
    weights(argv[3]); return lesson(in);
}
