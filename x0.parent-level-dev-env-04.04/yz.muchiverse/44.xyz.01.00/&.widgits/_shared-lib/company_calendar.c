/* company_calendar.c - WHAT QUARTER THE COMPANY IS IN. Pure text-include (cal_op, office.c). Derived, never stored.
 *   <house>/#.desktop/company_calendar_dir.txt   one line: the calendar folder (a session folder, never the house). CAL_DIR overrides it.
 *   <folder>/events.pdl                          the ledger, written only by cal_op: epoch|kind|ref|flag|n|m|text   flag b = backfilled, - = live
 *   <house>/@.apps/company-calendar/calendar.pdl numbers and sources (QUARTER, YEAR, CAP, COUNT, KIND, SOURCE rows)
 * Rule: a quarter closes when N live rows of the COUNT kind are in it, or at a `close` row. Backfilled rows never close one by themselves. Year = quarter / per-year. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#define CC_PATH 4400
typedef struct { int size, per_year; long cap; char count[24]; } CcConf;
typedef struct { long at; char kind[24], ref[160], flag; long n, m; char text[200]; int q /* 0-based quarter it falls in */; } CcRow;
typedef struct { int q, count, size, year, quarter, full; long bytes; } CcStatus;

static void cc_conf(const char *house, CcConf *c) {
    char p[CC_PATH], l[512], a[32], b[32], v[64]; c->size = 10; c->per_year = 4; c->cap = 2097152; strcpy(c->count, "delivered");
    snprintf(p, sizeof p, "%s/@.apps/company-calendar/calendar.pdl", house);
    FILE *f = fopen(p, "r"); if (!f) return;
    while (fgets(l, sizeof l, f)) {
        if (sscanf(l, " %31[A-Z] | %31s | %63s", a, b, v) < 2) continue;
        if (!strcmp(a, "QUARTER") && !strcmp(b, "size") && atoi(v) > 0) c->size = atoi(v);
        else if (!strcmp(a, "YEAR") && !strcmp(b, "quarters") && atoi(v) > 0) c->per_year = atoi(v);
        else if (!strcmp(a, "CAP") && !strcmp(b, "bytes") && atol(v) >= 512) c->cap = atol(v);
        else if (!strcmp(a, "COUNT")) snprintf(c->count, sizeof c->count, "%.23s", b);
    }
    fclose(f);
}
/* the calendar folder, or 0 when this house has none yet */
static int cc_dir(const char *house, char *out, size_t cap) {
    const char *e = getenv("CAL_DIR"); if (e && *e) { snprintf(out, cap, "%s", e); return 1; }
    char p[CC_PATH]; snprintf(p, sizeof p, "%s/#.desktop/company_calendar_dir.txt", house);
    FILE *f = fopen(p, "r"); if (!f) return 0;
    if (!fgets(out, (int)cap, f)) out[0] = 0;
    fclose(f); out[strcspn(out, "\r\n")] = 0; return out[0] == '/';
}
/* one whole ledger line -> a row; 0 = not a row */
static int cc_parse(char *l, CcRow *r) {
    char *f[7]; int k = 0; if (!strchr(l, '\n')) return 0;      /* a torn last row does not count */
    l[strcspn(l, "\r\n")] = 0;
    for (char *s = l; k < 7; ) { f[k++] = s; char *q = k < 7 ? strchr(s, '|') : NULL; if (!q) break; *q = 0; s = q + 1; }
    if (k < 7) return 0;
    r->at = atol(f[0]); snprintf(r->kind, sizeof r->kind, "%s", f[1]); snprintf(r->ref, sizeof r->ref, "%s", f[2]); r->flag = f[3][0] == 'b' ? 'b' : '-';
    r->n = atol(f[4]); r->m = atol(f[5]); snprintf(r->text, sizeof r->text, "%s", f[6]); return 1;
}
/* walk the ledger in order, giving every row its quarter; `each` may be NULL. 0 = no calendar here */
static int cc_walk(const char *house, CcStatus *s, void (*each)(const CcRow *, void *), void *arg) {
    CcConf c; char dir[CC_PATH - 64], p[CC_PATH], l[512]; cc_conf(house, &c); memset(s, 0, sizeof *s); s->size = c.size;
    if (!cc_dir(house, dir, sizeof dir)) return 0;
    snprintf(p, sizeof p, "%s/events.pdl", dir); FILE *f = fopen(p, "r"); if (!f) return 0;
    static CcRow r;
    while (fgets(l, sizeof l, f)) {
        s->bytes += (long)strlen(l);
        if (!cc_parse(l, &r)) continue;
        r.q = s->q; if (each) each(&r, arg);
        if (!strcmp(r.kind, "close")) { s->q++; s->count = 0; }
        else if (!strcmp(r.kind, c.count)) { s->count++; if (r.flag != 'b' && s->count >= c.size) { s->q++; s->count = 0; } }
    }
    fclose(f);
    s->year = s->q / c.per_year + 1; s->quarter = s->q % c.per_year + 1; s->full = s->bytes + 300 > c.cap;
    return 1;
}
