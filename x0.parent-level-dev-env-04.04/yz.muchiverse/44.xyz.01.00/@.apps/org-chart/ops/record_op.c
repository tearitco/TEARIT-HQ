/* record_op (2026-12-29, JB: "an employee record. ava can keep track of and on file when employees were hired promoted rewarded learned scolded etc ... sent as a file report").
 * One append-only ledger, <house>/#.desktop/employee_record.pdl:  utc|id|kind|what happened|source (who says so / which file). Nothing is ever rewritten or trimmed.
 *   record_op <house> add <id> <kind> "what" "source"     kind: hired promoted rewarded learned scolded complaint note left
 *   record_op <house> collect                             copy hire/leave rows from org_events.pdl that are not yet in the record
 *   record_op <house> report <out.md> [out.html] [team-tree-file]     the file JB reads
 * Exit 0, 2 usage or bad input. An entry without a source is refused: a record must say how it is known.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o @.apps/org-chart/ops/+x/record_op.+x @.apps/org-chart/ops/record_op.c */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/file.h>
#define MAXR 4000
typedef struct { long at; char id[48], kind[16], what[240], src[160]; } R;
static R r[MAXR]; static int nr; static char led[1200];
static const char *const KINDS[] = { "hired", "promoted", "rewarded", "learned", "scolded", "complaint", "note", "left" };
static const char *const MARK[] = { "🌱", "⬆️", "🏆", "📚", "⚠️", "🗯️", "📝", "👋" };
static int kind_no(const char *k) { for (int i = 0; i < 8; i++) if (!strcmp(k, KINDS[i])) return i; return -1; }
static void clean(char *o, size_t n, const char *s) { size_t l = 0; for (; *s && l + 1 < n; s++) o[l++] = (*s == '|' || *s == '\n' || *s == '\r' || *s == '<' || *s == '>') ? ' ' : *s; o[l] = 0; }
static void load(void) { FILE *f = fopen(led, "r"); char l[900]; while (f && nr < MAXR && fgets(l, sizeof l, f)) { char *p = l, *g[5]; int k = 0; l[strcspn(l, "\n")] = 0; for (; k < 5; k++) { g[k] = strsep(&p, "|"); if (!g[k]) break; }
        if (k < 5) continue;
        R *x = &r[nr++]; x->at = atol(g[0]); snprintf(x->id, 48, "%.47s", g[1]); snprintf(x->kind, 16, "%.15s", g[2]); snprintf(x->what, 240, "%.239s", g[3]); snprintf(x->src, 160, "%.159s", g[4]); }
    if (f) fclose(f); }
static int add(long at, const char *id, const char *kind, const char *what, const char *src) {
    char i[48], w[240], s[160]; clean(i, sizeof i, id); clean(w, sizeof w, what); clean(s, sizeof s, src);
    if (!i[0] || kind_no(kind) < 0 || !w[0] || !s[0]) return 2;
    FILE *f = fopen(led, "a"); if (!f) return 1; flock(fileno(f), LOCK_EX); fprintf(f, "%ld|%s|%s|%s|%s\n", at, i, kind, w, s); fclose(f); return 0; }
static int by_id_time(const void *a, const void *b) { const R *x = a, *y = b; int c = strcmp(x->id, y->id); return c ? c : (x->at > y->at) - (x->at < y->at); }
int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: record_op <house> add <id> <kind> \"what\" \"source\" | collect | report <out.md> [out.html] [team-tree-file]\n"); return 2; }
    snprintf(led, sizeof led, "%.1000s/#.desktop/employee_record.pdl", argv[1]); const char *v = argv[2];
    if (!strcmp(v, "add") && argc == 7) return add((long)time(NULL), argv[3], argv[4], argv[5], argv[6]);
    load();
    if (!strcmp(v, "collect")) { char p[1200], l[900]; snprintf(p, sizeof p, "%.1000s/#.desktop/org_events.pdl", argv[1]); FILE *f = fopen(p, "r"); int n = 0;
        while (f && fgets(l, sizeof l, f)) { char *q = l, *g[5]; int k = 0; l[strcspn(l, "\n")] = 0; for (; k < 5; k++) { g[k] = strsep(&q, "|"); if (!g[k]) break; }
            if (k < 3) continue;
            const char *kind = !strcmp(g[1], "hire") ? "hired" : !strcmp(g[1], "leave") ? "left" : NULL; if (!kind) continue;
            long at = atol(g[0]); int seen = 0; for (int i = 0; i < nr; i++) if (!strcmp(r[i].id, g[2]) && !strcmp(r[i].kind, kind)) seen = 1;       /* the first hire is the hire date */
            if (seen) continue;
            char what[240]; int job = !strcmp(kind, "hired") && k >= 5 && strcmp(g[4], "-") && g[4][0]; snprintf(what, sizeof what, "%s%s%.150s", !strcmp(kind, "hired") ? "joined" : "left the chart", job ? " as " : "", job ? g[4] : "");
            if (add(at, g[2], kind, what, "org chart log") == 0 && nr < MAXR) { R *x = &r[nr++]; snprintf(x->id, 48, "%.47s", g[2]); snprintf(x->kind, 16, "%s", kind); n++; } }
        if (f) fclose(f);
        printf("collected %d\n", n); return 0; }
    if (!strcmp(v, "report") && argc > 3) { qsort(r, (size_t)nr, sizeof r[0], by_id_time); FILE *m = fopen(argv[3], "w"), *h = argc > 4 ? fopen(argv[4], "w") : NULL; const char *only = argc > 5 ? argv[5] : NULL; if (!m) return 1;
        long now = (long)time(NULL); char d[32]; struct tm tm; localtime_r(&(time_t){now}, &tm); strftime(d, sizeof d, "%Y-%m-%d %H:%M", &tm);
        fprintf(m, "# 🗂️ Employee record (kept by Ava)\n*made %s · every line names its source · an empty line means nothing was recorded, not that nothing happened*\n", d);
        if (h) fprintf(h, "<!DOCTYPE html>\n<meta charset=\"utf-8\"><title>Employee record</title><style>body{font:18px/1.5 system-ui;max-width:900px;margin:2em auto;background:#141620;color:#eee}h1{color:#ffd76a}h2{color:#8fd3ff;border-bottom:1px solid #333}small{color:#9aa}</style>\n<h1>🗂️ Employee record (kept by Ava)</h1><p>made %s · every line names its source</p>\n", d);
        /* argv[5] may name a team file (org_op tree): today's desks come first, everyone else after */
        char now_on[600][48]; int nn = 0; if (only) { FILE *t = fopen(only, "r"); char tl[900]; while (t && nn < 600 && fgets(tl, sizeof tl, t)) if (sscanf(tl, "NODE %47s", now_on[nn]) == 1) nn++; if (t) fclose(t); }
        for (int pass = 0; pass < 2; pass++) { const char *last = ""; if (pass && nn) { fprintf(m, "\n# 👥 In the log but not on the chart today\n"); if (h) fprintf(h, "<h1>👥 In the log but not on the chart today</h1>\n"); }
        for (int i = 0; i < nr; i++) { R *x = &r[i]; int k = kind_no(x->kind); int here = !nn; for (int j = 0; j < nn; j++) if (!strcmp(now_on[j], x->id)) here = 1; if (k < 0 || here != !pass) continue;
            if (strcmp(last, x->id)) { fprintf(m, "\n## %s\n", x->id); if (h) fprintf(h, "<h2>%s</h2>\n", x->id); last = x->id; }
            if (x->at <= 0) snprintf(d, sizeof d, "(date not recorded)"); else { localtime_r(&(time_t){x->at}, &tm); strftime(d, sizeof d, "%m-%d %H:%M", &tm); }
            fprintf(m, "- %s **%s** %s — %s *(%s)*\n", MARK[k], x->kind, d, x->what, x->src);
            if (h) fprintf(h, "<div>%s <b>%s</b> %s — %s <small>(%s)</small></div>\n", MARK[k], x->kind, d, x->what, x->src); } }
        fclose(m);
        if (h) fclose(h);
        return 0; }
    fprintf(stderr, "unknown verb\n"); return 2;
}
