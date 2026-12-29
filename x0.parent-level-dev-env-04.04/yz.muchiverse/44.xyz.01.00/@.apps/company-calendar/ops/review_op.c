/* review_op - performance reviews, one per employee per quarter, from RECORDED facts only. Reads the calendar ledger (never writes it) and the workers' own run lines.
 *   review_op [--house DIR] [quarter-number]     all quarters, or one (1 = the first)
 * Writes <calendar folder>/Y<y>-Q<q>/reviews.md (to read) and reviews.pdl (the board picture reads it).
 * Weights, pay and the fixed people: @.apps/company-calendar/reviews.pdl. cal_op runs this after writing its reports.
 * Facts: handed-in work and by:<id>: rows from the ledger; runs from "<date> <time> start|started|end|ended|round done" lines in <workers>/<folder>/NOTES.md
 * (written by the worker scripts). Idle time is recorded nowhere: "no data".
 * Exit: 0 done, 2 usage, 3 no calendar, 1 I/O failed.
 * Build: gcc -std=gnu11 -Wall -Wextra -O2 -o +x/review_op.+x review_op.c */
#define _GNU_SOURCE
#include <dirent.h>
#include <limits.h>
#include <time.h>
#include <unistd.h>
#include "../../../&.widgits/_shared-lib/company_calendar.c"

#define MAXR 16000
#define MAXE 600
typedef struct { char id[64], name[64], title[32], style[32], folder[64], under[32];
                 int fixed; long done, tp, tf, inc, runs, bad, minutes; int present; long score; int scored; } Emp;
static char g_house[PATH_MAX], g_dir[CC_PATH - 64], g_workers[CC_PATH];
static CcRow g_row[MAXR]; static int g_nr;
static Emp g_e[MAXE]; static int g_ne;
static struct { long delivered, tp, tf, failed_run, incident, base, per; int rows; char unit[32]; } W = { 10, 1, -3, -5, -5, 100, 5, 22, "play coins" };
static void keep(const CcRow *r, void *a) { (void)a; if (g_nr < MAXR) g_row[g_nr++] = *r; }

static char *trim(char *s) { while (*s == ' ') s++; char *e = s + strlen(s); while (e > s && (e[-1] == ' ' || e[-1] == '\n' || e[-1] == '\r')) *--e = 0; return s; }
static int fields(char *l, char **v, int max) { int k = 0; for (char *s = strtok(l, "|"); s && k < max; s = strtok(NULL, "|")) v[k++] = trim(s); return k; }
static Emp *emp(const char *id) { for (int i = 0; i < g_ne; i++) if (!strcmp(g_e[i].id, id)) return &g_e[i]; return NULL; }
static Emp *by_folder(const char *f) { for (int i = 0; i < g_ne; i++) if (!strcmp(g_e[i].folder, f)) return &g_e[i]; return NULL; }

static void conf(void) {
    char p[CC_PATH], l[512]; snprintf(p, sizeof p, "%s/@.apps/company-calendar/reviews.pdl", g_house);
    FILE *f = fopen(p, "r"); if (!f) return;
    while (fgets(l, sizeof l, f)) {
        char *v[6]; if (l[0] == '#') continue;
        int k = fields(l, v, 6); if (k < 3) continue;
        if (!strcmp(v[0], "WEIGHT")) {
            long n = atol(v[2]);
            if (!strcmp(v[1], "delivered")) W.delivered = n; else if (!strcmp(v[1], "test_passed")) W.tp = n; else if (!strcmp(v[1], "test_failed")) W.tf = n;
            else if (!strcmp(v[1], "failed_run")) W.failed_run = n; else if (!strcmp(v[1], "incident")) W.incident = n;
        } else if (!strcmp(v[0], "PAY")) {
            if (!strcmp(v[1], "base")) W.base = atol(v[2]); else if (!strcmp(v[1], "per_point")) W.per = atol(v[2]); else if (!strcmp(v[1], "unit")) snprintf(W.unit, sizeof W.unit, "%s", v[2]);
        } else if (!strcmp(v[0], "VIEW") && !strcmp(v[1], "rows") && atoi(v[2]) > 0) W.rows = atoi(v[2]);
        else if (!strcmp(v[0], "PERSON") && k >= 6 && g_ne < MAXE) {
            Emp *e = &g_e[g_ne++]; memset(e, 0, sizeof *e); e->fixed = 1;
            snprintf(e->id, sizeof e->id, "%s", v[1]); snprintf(e->name, sizeof e->name, "%s", v[2]); snprintf(e->title, sizeof e->title, "%s", v[3]);
            snprintf(e->style, sizeof e->style, "%s", v[4]); if (strcmp(v[5], "-")) snprintf(e->folder, sizeof e->folder, "%s", v[5]);
        }
    }
    fclose(f);
}
/* the folder the calendar's own SOURCE row names */
static void workers_root(void) {
    char p[CC_PATH], l[512]; snprintf(g_workers, sizeof g_workers, "%s/../workers", g_dir);
    snprintf(p, sizeof p, "%s/@.apps/company-calendar/calendar.pdl", g_house);
    FILE *f = fopen(p, "r"); if (!f) return;
    while (fgets(l, sizeof l, f)) { char *v[4]; if (l[0] != '#' && fields(l, v, 4) >= 3 && !strcmp(v[0], "SOURCE") && !strcmp(v[1], "workers")) { snprintf(g_workers, sizeof g_workers, "%s/%s", g_dir, v[2]); break; } }
    fclose(f);
}
static void roster(void) {
    struct dirent **w; int nw = scandir(g_workers, &w, NULL, alphasort);
    for (int i = 0; i < nw; i++) {
        const char *n = w[i]->d_name; char p[CC_PATH + 320], l[512];
        snprintf(p, sizeof p, "%s/%s/TASK.md", g_workers, n);
        if (n[0] != '.' && strlen(n) < 60 && !access(p, R_OK)) {
            Emp *e = by_folder(n);
            if (!e && g_ne < MAXE) {
                char under[32] = "";
                snprintf(p, sizeof p, "%s/%s/NOTES.md", g_workers, n); FILE *f = fopen(p, "r");
                while (f && fgets(l, sizeof l, f)) { char *u = strstr(l, " start under="); if (u) { snprintf(under, sizeof under, "%.*s", (int)strcspn(u + 13, " \n"), u + 13); break; } }
                if (f) fclose(f);
                if (!under[0] && !strncmp(n, "luna", 4)) strcpy(under, "luna");
                int clone = !strcmp(under, "game-lead") || !strcmp(n, "clone");
                e = &g_e[g_ne++]; memset(e, 0, sizeof *e);
                snprintf(e->id, sizeof e->id, "%s", n); snprintf(e->folder, sizeof e->folder, "%s", n); snprintf(e->under, sizeof e->under, "%s", under);
                snprintf(e->name, sizeof e->name, "%s %.50s", clone ? "Clone" : "Emma", n); snprintf(e->title, sizeof e->title, "%s", clone ? "clone" : "worker");
                strcpy(e->style, clone ? "clone" : !strcmp(under, "luna") ? "emma-white" : "emma");
            }
        }
        free(w[i]);
    }
    if (nw >= 0) free(w);
}
/* runs that ENDED inside (from, to]; a run still going is not counted */
static void runs(Emp *e, long from, long to) {
    char p[CC_PATH + 320], l[512]; if (!e->folder[0]) return;
    snprintf(p, sizeof p, "%s/%s/NOTES.md", g_workers, e->folder); FILE *f = fopen(p, "r"); if (!f) return;
    long started = 0;
    while (fgets(l, sizeof l, f)) {
        struct tm t; memset(&t, 0, sizeof t); char *r = strptime(l, "%Y-%m-%d %H:%M:%S ", &t); if (!r) continue;
        t.tm_isdst = -1; long at = (long)mktime(&t);
        if (!strncmp(r, "start under=", 12) || !strncmp(r, "started on ", 11)) { started = at; continue; }
        if (strncmp(r, "end rc=", 7) && strncmp(r, "ended rc=", 9) && strncmp(r, "round done rc=", 14)) continue;
        char *rc = strstr(r, "rc=") + 3;
        if (at > from && at <= to) { e->runs++; e->present = 1; if (strcmp(trim(rc), "0")) e->bad++; if (started && at >= started) e->minutes += (at - started + 30) / 60; }
        started = 0;
    }
    fclose(f);
}
static void facts(int q, long from, long to) {
    for (int i = 0; i < g_ne; i++) { Emp *e = &g_e[i]; e->done = e->tp = e->tf = e->inc = e->runs = e->bad = e->minutes = e->score = 0; e->present = e->fixed; e->scored = 0; }
    for (int i = 0; i < g_nr; i++) {
        const CcRow *r = &g_row[i]; if (r->q != q) continue;
        Emp *e = NULL; char id[64];
        if (!strncmp(r->ref, "d:", 2) || !strncmp(r->ref, "h:", 2)) e = by_folder(r->ref + 2);
        else if (!strncmp(r->ref, "by:", 3)) { snprintf(id, sizeof id, "%.*s", (int)strcspn(r->ref + 3, ":"), r->ref + 3); e = emp(id); }
        if (!e) continue;
        e->present = 1;
        if (!strcmp(r->kind, "delivered")) e->done++;
        else if (!strcmp(r->kind, "test")) { e->tp += r->n; e->tf += r->m; }
        else if (!strcmp(r->kind, "incident")) e->inc++;
    }
    for (int i = 0; i < g_ne; i++) {
        Emp *e = &g_e[i]; runs(e, from, to);
        e->scored = e->done || e->tp || e->tf || e->inc || e->bad;      /* a clean run alone earns nothing and proves nothing */
        e->score = e->done * W.delivered + e->tp * W.tp + e->tf * W.tf + e->bad * W.failed_run + e->inc * W.incident;
    }
}
static long pay(const Emp *e) { long p = W.base + W.per * e->score; return p < 0 ? 0 : p; }
static int order(const void *a, const void *b) {
    const Emp *x = *(Emp *const *)a, *y = *(Emp *const *)b;
    if (x->scored != y->scored) return y->scored - x->scored;
    if (x->scored && x->score != y->score) return x->score < y->score ? 1 : -1;
    if (x->fixed != y->fixed) return y->fixed - x->fixed;
    return strcmp(x->name, y->name);
}
static const char *num(char *b, long v, int have) { if (have) sprintf(b, "%ld", v); else strcpy(b, "no data"); return b; }
static void term(FILE *f, int *first, long n, long w, const char *what) { if (!n) return; fprintf(f, "%s%ld %s x %ld", *first ? "" : " + ", n, what, w); *first = 0; }
static int publish(const char *tmp, const char *p, FILE *f) { int bad = ferror(f); if (fclose(f) || bad || rename(tmp, p)) { unlink(tmp); return 1; } return 0; }

static int write_quarter(int q, int open, int per_year) {
    Emp *list[MAXE]; int n = 0; for (int i = 0; i < g_ne; i++) if (g_e[i].present) list[n++] = &g_e[i];
    qsort(list, (size_t)n, sizeof list[0], order);
    int y = q / per_year + 1, k = q % per_year + 1;
    char d[CC_PATH], p[CC_PATH + 64], tmp[CC_PATH + 96], a[24], b[24], c[24], e_[24], f_[24];
    snprintf(d, sizeof d, "%s/Y%d-Q%d", g_dir, y, k); if (mkdir(d, 0700) && access(d, W_OK)) return 1;
    snprintf(p, sizeof p, "%s/reviews.md", d); snprintf(tmp, sizeof tmp, "%s.%d", p, (int)getpid());
    FILE *f = fopen(tmp, "w"); if (!f) return 1;
    long all_done = 0, all_tp = 0, all_tf = 0, all_inc = 0, scored = 0;
    for (int i = 0; i < g_nr; i++) if (g_row[i].q == q) {
        if (!strcmp(g_row[i].kind, "delivered")) all_done++;
        else if (!strcmp(g_row[i].kind, "incident")) all_inc++;
        else if (!strcmp(g_row[i].kind, "test")) { int later = 0; for (int j = i + 1; j < g_nr && !later; j++) later = g_row[j].q == q && !strcmp(g_row[j].kind, "test") && !strcmp(g_row[j].text, g_row[i].text); if (!later) { all_tp += g_row[i].n; all_tf += g_row[i].m; } }
    }
    for (int i = 0; i < n; i++) scored += list[i]->scored;
    fprintf(f, "# Performance reviews - Year %d, Quarter %d%s\n\n", y, k, open ? " (so far)" : "");
    fprintf(f, "%d employees, %ld with a score, %d with no data.\n\n", n, scored, n - (int)scored);
    fprintf(f, "Company totals: %ld delivered, %ld checks passed, %ld failed, %ld incidents. The records do not say **who** ran those tests or caused those incidents, so they are in nobody's review.\n\n", all_done, all_tp, all_tf, all_inc);
    fprintf(f, "## How the score and pay are computed\n\nScore = delivered x %ld + tests passed x %ld + tests failed x %ld + failed runs x %ld + incidents x %ld, over recorded facts only.\n", W.delivered, W.tp, W.tf, W.failed_run, W.incident);
    fprintf(f, "Pay = %ld + %ld x score (never below 0), in %s. No real money moves. No recorded fact = no score and no pay figure.\nThe numbers are rows in `@.apps/company-calendar/reviews.pdl`.\n\n", W.base, W.per, W.unit);
    fprintf(f, "## Everyone\n\n| employee | delivered | tests passed/failed | failed runs | incidents | score | pay |\n|---|---|---|---|---|---|---|\n");
    for (int i = 0; i < n; i++) {
        const Emp *e = list[i]; char t[64]; if (e->tp || e->tf) sprintf(t, "%ld/%ld", e->tp, e->tf); else strcpy(t, "no data");
        fprintf(f, "| %s | %s | %s | %s | %s | %s | %s |\n", e->name, num(a, e->done, e->done > 0), t, num(b, e->bad, e->runs > 0), num(c, e->inc, e->inc > 0), num(e_, e->score, e->scored), num(f_, pay(e), e->scored));
    }
    fprintf(f, "\n## Reviews\n");
    for (int i = 0; i < n; i++) {
        const Emp *e = list[i];
        fprintf(f, "\n### %s (%s%s%s)\n\n", e->name, e->title, e->under[0] ? ", under " : "", e->under);
        if (e->done) { fprintf(f, "- Delivered: %ld\n", e->done); for (int j = 0; j < g_nr; j++) { const CcRow *r = &g_row[j]; if (r->q != q || strcmp(r->kind, "delivered")) continue;
                           char id[72]; snprintf(id, sizeof id, "by:%s:", e->id); if ((!strncmp(r->ref, "d:", 2) && !strcmp(r->ref + 2, e->folder)) || !strncmp(r->ref, id, strlen(id))) fprintf(f, "  - %s\n", r->text); } }
        else fprintf(f, "- Delivered: no data\n");
        if (e->tp || e->tf) fprintf(f, "- Tests: %ld passed, %ld failed\n", e->tp, e->tf); else fprintf(f, "- Tests: no data\n");
        if (e->inc) fprintf(f, "- Incidents: %ld\n", e->inc); else fprintf(f, "- Incidents: no data\n");
        if (e->runs) fprintf(f, "- Runs finished: %ld (%ld failed), %ld minutes from start to end\n", e->runs, e->bad, e->minutes); else fprintf(f, "- Runs finished: no data\n");
        fprintf(f, "- Idle time: no data\n");
        if (e->scored) { int first = 1; fprintf(f, "- Score: "); term(f, &first, e->done, W.delivered, "delivered"); term(f, &first, e->tp, W.tp, "passed"); term(f, &first, e->tf, W.tf, "failed");
                         term(f, &first, e->bad, W.failed_run, "failed run"); term(f, &first, e->inc, W.incident, "incident");
                         fprintf(f, " = **%ld**\n- Pay: %ld + %ld x %ld = **%ld %s**\n", e->score, W.base, W.per, e->score, pay(e), W.unit); }
        else fprintf(f, "- Score: no data\n- Pay: no data\n");
    }
    int bad = publish(tmp, p, f);
    /* the same, one row each, for the picture: a value that was not recorded is "-" */
    snprintf(p, sizeof p, "%s/reviews.pdl", d); snprintf(tmp, sizeof tmp, "%s.%d", p, (int)getpid());
    f = fopen(tmp, "w"); if (!f) return 1;
    fprintf(f, "HEAD|%d|%d|%s|%d|%d|%s\n", y, k, open ? "open" : "closed", n, W.rows, W.unit);
    fprintf(f, "RULE|DONE %ld  TEST PASS %ld FAIL %ld  BAD RUN %ld  INCIDENT %ld|PAY %ld + %ld PER POINT\n", W.delivered, W.tp, W.tf, W.failed_run, W.incident, W.base, W.per);
    for (int i = 0; i < n; i++) {
        const Emp *e = list[i]; char t[64] = "-", done[24] = "-", runs_[24] = "-", sc[24] = "-", py[24] = "-";
        if (e->tp || e->tf) sprintf(t, "%ld/%ld", e->tp, e->tf);
        if (e->done) sprintf(done, "%ld", e->done);
        if (e->runs) sprintf(runs_, "%ld", e->bad);
        if (e->scored) { sprintf(sc, "%ld", e->score); sprintf(py, "%ld", pay(e)); }
        fprintf(f, "ROW|%s|%s|%s|%s|%s|%s|%s\n", e->style, e->name, done, t, runs_, sc, py);
    }
    return bad | publish(tmp, p, f);
}

int main(int argc, char **argv) {
    int i = 1;
    if (argc > 2 && !strcmp(argv[1], "--house")) { snprintf(g_house, sizeof g_house, "%s", argv[2]); i = 3; }
    else {      /* <house>/@.apps/company-calendar/ops/+x/review_op.+x */
        ssize_t n = readlink("/proc/self/exe", g_house, sizeof g_house - 1); if (n < 0) return 1;
        g_house[n] = 0; for (int k = 0; k < 5; k++) { char *s = strrchr(g_house, '/'); if (s) *s = 0; }
    }
    int only = -1; if (i < argc) { only = atoi(argv[i]) - 1; if (only < 0 || i + 1 < argc) { fprintf(stderr, "usage: review_op [--house DIR] [quarter-number]\n"); return 2; } }
    CcConf c; cc_conf(g_house, &c);
    CcStatus s;
    if (!cc_dir(g_house, g_dir, sizeof g_dir) || !cc_walk(g_house, &s, keep, NULL)) { fprintf(stderr, "review_op: refused: no calendar ledger\n"); return 3; }
    conf(); workers_root(); roster();
    int bad = 0; long from = 0;
    for (int q = 0; q <= s.q; q++) {
        int open = q == s.q; long to = from;      /* a closed quarter ends at the row that closed it: the last one that fell in it */
        for (int k = 0; k < g_nr; k++) if (g_row[k].q == q) to = g_row[k].at;
        if (open) to = (long)time(NULL);
        if (only < 0 || only == q) { facts(q, from, to); bad |= write_quarter(q, open, c.per_year); }
        from = to;
    }
    return bad;
}
