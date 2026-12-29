/* cal_op - the ONE writer of the company calendar ledger <calendar folder>/events.pdl (append only, flocked, capped) and of its reports.
 *   cal_op [--house DIR] init <folder>              name the calendar folder (absolute, outside the house)
 *   cal_op backfill <since-epoch>                   first fill: every SOURCE event since then, flagged backfilled, then close: it is Q1
 *   cal_op sync                                     append what the SOURCE rows show that is not there yet (the voice window calls this)
 *   cal_op record <kind> <ref> <text> [n [m]]       one event by hand, e.g. record delivered popup "the popup JB asked for"
 *   cal_op close <why>                              end the open quarter early
 *   cal_op status                                   YEAR 1  Q2  3/10
 *   cal_op report                                   write every report again from the ledger
 * Every write leaves <folder>/Y<y>-Q<q>/report.md (closed quarters), so-far.md (the open one) and <folder>/INDEX.md.
 * Exit: 0 done, 2 usage, 3 refused (ledger untouched), 4 ledger full, 1 I/O failed.
 * Build: gcc -std=gnu11 -Wall -Wextra -O2 -o +x/cal_op.+x cal_op.c */
#define _GNU_SOURCE
#include <ctype.h>
#include <dirent.h>
#include <fcntl.h>
#include <fnmatch.h>
#include <limits.h>
#include <sys/file.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "../../../&.widgits/_shared-lib/company_calendar.c"

#define MAXR 16000
static char g_house[PATH_MAX], g_dir[CC_PATH - 64];
static CcConf g_c;
static CcRow g_row[MAXR]; static int g_nr;                  /* the ledger */
static CcRow g_new[MAXR]; static int g_nn;                  /* candidates a source found */
static void keep(const CcRow *r, void *a) { (void)a; if (g_nr < MAXR) g_row[g_nr++] = *r; }
static int refuse(const char *why) { fprintf(stderr, "cal_op: refused: %s\n", why); return 3; }
static void clean(char *s) { for (; *s; s++) if (*s == '|' || (unsigned char)*s < 32) *s = ' '; }
static int have(const char *ref) {
    for (int i = 0; i < g_nr; i++) if (!strcmp(g_row[i].ref, ref)) return 1;
    for (int i = 0; i < g_nn; i++) if (!strcmp(g_new[i].ref, ref)) return 1;
    return 0;
}
static void add(long at, long since, const char *kind, const char *ref, long n, long m, const char *text) {
    if (at < since || g_nn >= MAXR) return;
    char rf[160]; snprintf(rf, sizeof rf, "%s", ref); clean(rf); if (have(rf)) return;
    CcRow *r = &g_new[g_nn++]; memset(r, 0, sizeof *r); r->at = at; r->n = n; r->m = m; r->flag = '-';
    snprintf(r->kind, sizeof r->kind, "%s", kind); snprintf(r->ref, sizeof r->ref, "%s", rf); snprintf(r->text, sizeof r->text, "%s", text); clean(r->text);
}

/* ---- sources ---- */
static int glob_any(const char *globs, const char *name) {
    char g[256]; snprintf(g, sizeof g, "%s", globs);
    for (char *s = strtok(g, ","); s; s = strtok(NULL, ",")) if (!fnmatch(s, name, 0)) return 1;
    return 0;
}
static int lines_of(const char *p) { FILE *f = fopen(p, "r"); if (!f) return 0; int n = 0, c; while ((c = fgetc(f)) != EOF) n += c == '\n'; fclose(f); return n; }
static void src_workers(const char *rel, const char *globs, int min, long quiet, long since) {
    char root[CC_PATH]; snprintf(root, sizeof root, "%s/%s", g_dir, rel);
    struct dirent **w; int nw = scandir(root, &w, NULL, alphasort);
    for (int i = 0; i < nw; i++) {
        const char *name = w[i]->d_name; char dir[CC_PATH + 300], p[CC_PATH + 600], title[200] = "", ref[300]; struct stat st;
        snprintf(dir, sizeof dir, "%s/%s", root, name);
        snprintf(p, sizeof p, "%s/TASK.md", dir);
        if (name[0] != '.' && !stat(p, &st)) {
            FILE *f = fopen(p, "r"); if (f) { if (!fgets(title, sizeof title, f)) title[0] = 0; fclose(f); }
            char *t = title + strspn(title, "# "); t[strcspn(t, "\r\n")] = 0;
            if (strlen(t) > 90) { int c = 90; while (c > 40 && t[c] != ' ') c--; strcpy(t + c, " ..."); }
            char text[512]; snprintf(text, sizeof text, "%s: %s", name, t);
            snprintf(ref, sizeof ref, "h:%s", name); add((long)st.st_mtime, since, "hire", ref, 1, 0, text);
            long newest = 0; int result = 0;
            DIR *d = opendir(dir);
            for (struct dirent *e; d && (e = readdir(d)); ) {
                if (!glob_any(globs, e->d_name)) continue;
                snprintf(p, sizeof p, "%s/%s", dir, e->d_name); if (stat(p, &st)) continue;
                if ((long)st.st_mtime > newest) newest = (long)st.st_mtime;
                if (lines_of(p) >= min) result = 1;
            }
            if (d) closedir(d);
            snprintf(ref, sizeof ref, "d:%s", name);
            if (result && time(NULL) - newest >= quiet) add(newest, since, "delivered", ref, 1, 0, text);
        }
        free(w[i]);
    }
    if (nw >= 0) free(w);
}
static void src_git(long since) {
    int fd[2]; if (pipe(fd)) return;
    char s[48]; snprintf(s, sizeof s, "--since=@%ld", since);
    pid_t k = fork();
    if (k == 0) { dup2(fd[1], 1); close(fd[0]); close(fd[1]); execlp("git", "git", "-C", g_house, "log", s, "--format=%H%x09%ct%x09%s", (char *)NULL); _exit(127); }
    close(fd[1]); FILE *f = fdopen(fd[0], "r"); char l[1024];
    while (f && fgets(l, sizeof l, f)) {
        char *a = strchr(l, '\t'), *b = a ? strchr(a + 1, '\t') : NULL; if (!b) continue;
        *a = 0; *b = 0; b[1 + strcspn(b + 1, "\n")] = 0; char *co = strstr(b + 1, " Co-Authored-By:"); if (co) *co = 0;
        char ref[64]; snprintf(ref, sizeof ref, "c:%.40s", l); add(atol(a + 1), since, "commit", ref, 1, 0, b + 1);
    }
    if (f) fclose(f);
    if (k > 0) waitpid(k, NULL, 0);
}
static void src_verdict(const char *rel, long since) {
    char root[CC_PATH]; snprintf(root, sizeof root, "%s/%s", g_house, rel);
    struct dirent **e; int n = scandir(root, &e, NULL, alphasort);
    for (int i = 0; i < n; i++) {
        char *x = strstr(e[i]->d_name, ".txt.verdict.txt"), p[CC_PATH + 300], l[256], ref[300]; struct stat st;
        if (x) {
            snprintf(p, sizeof p, "%s/%s", root, e[i]->d_name); FILE *f = fopen(p, "r");
            if (f && !stat(p, &st) && fgets(l, sizeof l, f)) {
                const char *a = strstr(l, "passed="), *b = strstr(l, "failed=");
                if (a && b) { *x = 0; snprintf(ref, sizeof ref, "v:%s:%ld", e[i]->d_name, (long)st.st_mtime); add((long)st.st_mtime, since, "test", ref, atol(a + 7), atol(b + 7), e[i]->d_name); }
            }
            if (f) fclose(f);
        }
        free(e[i]);
    }
    if (n >= 0) free(e);
}
static void src_guard(const char *rel, long since) {
    char p[CC_PATH], l[600]; snprintf(p, sizeof p, "%s/%s", g_house, rel);
    FILE *f = fopen(p, "r"); if (!f) return;
    while (fgets(l, sizeof l, f)) {
        struct tm t; memset(&t, 0, sizeof t); char *rest = strptime(l, "%Y-%m-%d %H:%M:%S", &t), *k = strstr(l, " | KILLED | ");
        if (!rest || !k) continue;
        t.tm_isdst = -1; long at = (long)mktime(&t); char ref[200], what[200];
        snprintf(what, sizeof what, "%.19s %.150s", l, k + 12); what[strcspn(what, "\n")] = 0;
        snprintf(ref, sizeof ref, "g:%.150s", what); add(at, since, "incident", ref, 1, 0, what);
    }
    fclose(f);
}
static void sources(long since) {
    char p[CC_PATH], l[512]; snprintf(p, sizeof p, "%s/@.apps/company-calendar/calendar.pdl", g_house);
    FILE *f = fopen(p, "r"); if (!f) return;
    while (fgets(l, sizeof l, f)) {
        char *v[6]; int k = 0; l[strcspn(l, "\r\n")] = 0;
        for (char *s = strtok(l, "|"); s && k < 6; s = strtok(NULL, "|")) { while (*s == ' ') s++; char *e = s + strlen(s); while (e > s && e[-1] == ' ') *--e = 0; v[k++] = s; }
        if (k < 3 || strcmp(v[0], "SOURCE")) continue;
        if (!strcmp(v[1], "workers") && k >= 6) { char g[256]; snprintf(g, sizeof g, "%s", v[3]); src_workers(v[2], g, atoi(v[4]), atol(v[5]), since); }
        else if (!strcmp(v[1], "git")) src_git(since);
        else if (!strcmp(v[1], "verdict")) src_verdict(v[2], since);
        else if (!strcmp(v[1], "guard")) src_guard(v[2], since);
    }
    fclose(f);
}

/* ---- reports: a projection of the ledger, safe to write again ---- */
static const char *kind_words(const char *kind, char *out, size_t cap) {
    char p[CC_PATH], l[512], k[32], w[100]; snprintf(out, cap, "%s", kind); snprintf(p, sizeof p, "%s/@.apps/company-calendar/calendar.pdl", g_house);
    FILE *f = fopen(p, "r"); if (!f) return out;
    while (fgets(l, sizeof l, f)) if (sscanf(l, "KIND | %31s | %99[^\n]", k, w) == 2 && !strcmp(k, kind)) { snprintf(out, cap, "%s", w); break; }
    fclose(f); return out;
}
typedef struct { long delivered, hires, commits, incidents, passed, failed, suites, back, rows, first, last; int closed; char why[200]; } Kpi;
static int later_run(int i) {      /* a newer run of the same test in the same quarter replaces this one */
    for (int j = i + 1; j < g_nr && g_row[j].q == g_row[i].q; j++) if (!strcmp(g_row[j].kind, "test") && !strcmp(g_row[j].text, g_row[i].text)) return 1;
    return 0;
}
static Kpi kpi(int q, int open_q) {
    Kpi k; memset(&k, 0, sizeof k); k.closed = q < open_q;
    for (int i = 0; i < g_nr; i++) {
        const CcRow *r = &g_row[i]; if (r->q != q || !strcmp(r->kind, "start")) continue;
        if (!strcmp(r->kind, "close")) { snprintf(k.why, sizeof k.why, "%s", r->text); continue; }
        k.rows++; if (r->flag == 'b') k.back++;
        if (!k.first || r->at < k.first) k.first = r->at;
        if (r->at > k.last) k.last = r->at;
        if (!strcmp(r->kind, "delivered")) k.delivered++;
        else if (!strcmp(r->kind, "hire")) k.hires++;
        else if (!strcmp(r->kind, "commit")) k.commits++;
        else if (!strcmp(r->kind, "incident")) k.incidents++;
        else if (!strcmp(r->kind, "test") && !later_run(i)) { k.passed += r->n; k.failed += r->m; k.suites++; }
    }
    return k;
}
static void when(char *out, size_t cap, long t) { time_t x = (time_t)t; struct tm m; if (!t || !localtime_r(&x, &m)) snprintf(out, cap, "-"); else strftime(out, cap, "%Y-%m-%d %H:%M", &m); }
static int publish(const char *tmp, const char *p, FILE *f) { int bad = ferror(f); if (fclose(f) || bad || rename(tmp, p)) { unlink(tmp); return 1; } return 0; }
static void listing(FILE *f, int q, const char *kind, const char *head, int max) {
    int n = 0; for (int i = 0; i < g_nr; i++) if (g_row[i].q == q && !strcmp(g_row[i].kind, kind)) n++;
    if (!n) return;
    fprintf(f, "\n## %s (%d)\n\n", head, n);
    int shown = 0; for (int i = 0; i < g_nr && shown < max; i++) if (g_row[i].q == q && !strcmp(g_row[i].kind, kind)) { fprintf(f, "- %s\n", g_row[i].text); shown++; }
    if (n > shown) fprintf(f, "- and %d more (see events.pdl)\n", n - shown);
}
static int report_one(int q, int open_q) {
    Kpi k = kpi(q, open_q); int y = q / g_c.per_year + 1, n = q % g_c.per_year + 1;
    char d[CC_PATH], p[CC_PATH + 64], tmp[CC_PATH + 96], a[32], b[32], w[100];
    snprintf(d, sizeof d, "%s/Y%d-Q%d", g_dir, y, n); if (mkdir(d, 0700) && access(d, W_OK)) return 1;
    snprintf(p, sizeof p, "%s/%s.md", d, k.closed ? "report" : "so-far"); snprintf(tmp, sizeof tmp, "%s.%d", p, (int)getpid());
    FILE *f = fopen(tmp, "w"); if (!f) return 1;
    when(a, sizeof a, k.first); when(b, sizeof b, k.last);
    fprintf(f, "# Year %d, Quarter %d%s\n\n%s%s\n\n", y, n, k.back && k.back == k.rows ? " (backfilled)" : "", k.closed ? "Closed." : "Still open (so far).", "");
    if (k.why[0]) fprintf(f, "%s\n\n", k.why);
    if (k.back) fprintf(f, "**Backfilled:** %ld of %ld events were read back from the records after the fact, not logged as they happened.\n\n", k.back, k.rows);
    fprintf(f, "In plain words: between %s and %s the company delivered %ld item%s, hired %ld worker%s, made %ld commit%s and had %ld incident%s. ",
            a, b, k.delivered, k.delivered == 1 ? "" : "s", k.hires, k.hires == 1 ? "" : "s", k.commits, k.commits == 1 ? "" : "s", k.incidents, k.incidents == 1 ? "" : "s");
    if (k.suites) fprintf(f, "%ld test suite%s ran: %ld checks passed, %ld failed.\n", k.suites, k.suites == 1 ? "" : "s", k.passed, k.failed); else fprintf(f, "No test results were recorded.\n");
    fprintf(f, "\n## KPIs\n\n| KPI | value |\n|---|---|\n");
    fprintf(f, "| %s | %ld |\n", kind_words("delivered", w, sizeof w), k.delivered);
    fprintf(f, "| Tests passed | %ld |\n| Tests failed | %ld |\n", k.passed, k.failed);
    fprintf(f, "| %s | %ld |\n", kind_words("hire", w, sizeof w), k.hires);
    fprintf(f, "| %s | %ld |\n", kind_words("incident", w, sizeof w), k.incidents);
    fprintf(f, "| %s | %ld |\n", kind_words("commit", w, sizeof w), k.commits);
    listing(f, q, "delivered", "Delivered", 200);
    listing(f, q, "incident", "Incidents", 40);
    fprintf(f, "\n## What the numbers mean\n\n- Delivered: a worker handed in notes or a report and stopped writing, or someone recorded it. It does not say JB accepted it.\n"
               "- Tests: the last saved verdict of each harness case that ran in this quarter, not every run.\n- Incidents: each KILLED row in the CPU guard's log.\n");
    return publish(tmp, p, f);
}
/* ---- INDEX.md also says in plain words what every file in the folder is ---- */
static void file_line(FILE *f, const char *sub, const char *name) {
    char rel[600], p[CC_PATH + 600], head[200] = "", what[300]; int y, q; struct stat st;
    snprintf(rel, sizeof rel, "%s%s%s", sub, *sub ? "/" : "", name); snprintf(p, sizeof p, "%s/%s", g_dir, rel);
    const char *dot = strrchr(name, '.');
    if (name[0] == '.' || (dot && dot[1] && !dot[1 + strspn(dot + 1, "0123456789")]) || stat(p, &st) || !S_ISREG(st.st_mode)) return;      /* hidden, or a half-written temp file */
    int in_q = sscanf(sub, "Y%d-Q%d", &y, &q) == 2;
    if (!*sub && !strcmp(name, "events.pdl")) snprintf(what, sizeof what, "the ledger: every recorded event, one line each, oldest first");
    else if (!*sub && !strcmp(name, "lock")) snprintf(what, sizeof what, "empty; it stops two writers from writing at the same time");
    else if (in_q && !strcmp(name, "report.md")) snprintf(what, sizeof what, "the report of Year %d, Quarter %d (closed): what got done and the numbers", y, q);
    else if (in_q && !strcmp(name, "so-far.md")) snprintf(what, sizeof what, "Year %d, Quarter %d so far (still open)", y, q);
    else {
        FILE *g = dot && !strcmp(dot, ".md") ? fopen(p, "r") : NULL;
        if (g) { if (!fgets(head, sizeof head, g) || head[0] != '#') head[0] = 0; fclose(g); head[strcspn(head, "\r\n")] = 0; }
        const char *h = head + strspn(head, "# "); snprintf(what, sizeof what, "%s", *h ? h : "not written by the calendar");
    }
    fprintf(f, "- [%s](%s): %s\n", rel, rel, what);
}
static void file_list(FILE *f) {
    fprintf(f, "\n## Files in this folder\n\n- INDEX.md: this page\n");
    struct dirent **e; int n = scandir(g_dir, &e, NULL, alphasort);
    for (int i = 0; i < n; i++) {
        if (strcmp(e[i]->d_name, "INDEX.md")) file_line(f, "", e[i]->d_name);
        if (e[i]->d_name[0] != '.') {
            char d[CC_PATH + 300]; snprintf(d, sizeof d, "%s/%s", g_dir, e[i]->d_name);
            struct dirent **s; int m = scandir(d, &s, NULL, alphasort);
            for (int j = 0; j < m; j++) { file_line(f, e[i]->d_name, s[j]->d_name); free(s[j]); }
            if (m >= 0) free(s);
        }
        free(e[i]);
    }
    if (n >= 0) free(e);
}
static int reports(void) {
    CcStatus s; g_nr = 0; if (!cc_walk(g_house, &s, keep, NULL)) return 1;
    char p[CC_PATH], tmp[CC_PATH + 32]; int bad = 0;
    for (int q = 0; q <= s.q; q++) bad |= report_one(q, s.q);
    for (int q = 0; q < s.q; q++) { snprintf(p, sizeof p, "%s/Y%d-Q%d/so-far.md", g_dir, q / g_c.per_year + 1, q % g_c.per_year + 1); unlink(p); }
    snprintf(p, sizeof p, "%s/INDEX.md", g_dir); snprintf(tmp, sizeof tmp, "%s.%d", p, (int)getpid());
    FILE *f = fopen(tmp, "w"); if (!f) return 1;
    fprintf(f, "# Company calendar\n\nNow: Year %d, Quarter %d, %d of %d delivered.\n\n| quarter | state | delivered | tests passed/failed | hired | incidents | commits |\n|---|---|---|---|---|---|---|\n", s.year, s.quarter, s.count, s.size);
    for (int q = 0; q <= s.q; q++) { Kpi k = kpi(q, s.q); int y = q / g_c.per_year + 1, n = q % g_c.per_year + 1;
        fprintf(f, "| [Y%d Q%d](Y%d-Q%d/%s.md) | %s%s | %ld | %ld/%ld | %ld | %ld | %ld |\n", y, n, y, n, k.closed ? "report" : "so-far", k.closed ? "closed" : "open", k.back && k.back == k.rows ? ", backfilled" : "", k.delivered, k.passed, k.failed, k.hires, k.incidents, k.commits); }
    file_list(f);
    return bad | publish(tmp, p, f);
}

/* ---- writing ---- */
static int ledger_lock(void) {
    char p[CC_PATH]; snprintf(p, sizeof p, "%s/lock", g_dir);
    int fd = open(p, O_CREAT | O_RDWR | O_CLOEXEC, 0600); if (fd >= 0 && flock(fd, LOCK_EX)) { close(fd); return -1; }
    return fd;
}
static int append(const CcRow *r, long *size) {      /* the lock is held by the caller */
    char p[CC_PATH], buf[600]; snprintf(p, sizeof p, "%s/events.pdl", g_dir);
    int len = snprintf(buf, sizeof buf, "%ld|%s|%s|%c|%ld|%ld|%s\n", r->at, r->kind, r->ref, r->flag, r->n, r->m, r->text);
    if (len >= 511) { len = 511; buf[510] = '\n'; buf[511] = 0; }
    int fd = open(p, O_RDWR | O_APPEND | O_CREAT, 0600); if (fd < 0) return 1;
    char last = '\n'; off_t end = lseek(fd, 0, SEEK_END); if (end > 0 && pread(fd, &last, 1, end - 1) != 1) last = '\n';
    if (end + len + 1 > g_c.cap) { close(fd); fprintf(stderr, "cal_op: ledger full (cap %ld bytes)\n", g_c.cap); return 4; }
    int ok = (last == '\n' || write(fd, "\n", 1) == 1) && write(fd, buf, (size_t)len) == len;      /* a torn row is closed off, never joined */
    close(fd); if (size) *size = (long)end + len; return ok ? 0 : 1;
}
static void load(void) { CcStatus s; g_nr = 0; cc_walk(g_house, &s, keep, NULL); }
static long started(void) { for (int i = 0; i < g_nr; i++) if (!strcmp(g_row[i].kind, "start")) return g_row[i].at; return 0; }
static int by_time(const void *a, const void *b) { const CcRow *x = a, *y = b; return x->at < y->at ? -1 : x->at > y->at ? 1 : strcmp(x->ref, y->ref); }
static int take(long since, char flag) {      /* every new source event, oldest first */
    g_nn = 0; sources(since); qsort(g_new, (size_t)g_nn, sizeof g_new[0], by_time);
    int rc = 0; for (int i = 0; i < g_nn && !rc; i++) { g_new[i].flag = flag; rc = append(&g_new[i], NULL); }
    return rc;
}
static CcRow row(const char *kind, const char *ref, const char *text, long at) {
    CcRow r; memset(&r, 0, sizeof r); r.at = at; r.flag = '-'; r.n = 1; snprintf(r.kind, sizeof r.kind, "%s", kind); snprintf(r.ref, sizeof r.ref, "%s", ref);
    snprintf(r.text, sizeof r.text, "%s", text); clean(r.text); return r;
}

/* the performance reviews are another projection of the same ledger (review_op.c): written again after the reports; not built = skipped */
static void reviews(void) {
    char bin[CC_PATH]; snprintf(bin, sizeof bin, "%s/@.apps/company-calendar/ops/+x/review_op.+x", g_house); if (access(bin, X_OK)) return;
    pid_t k = fork(); if (k == 0) { execl(bin, bin, "--house", g_house, (char *)NULL); _exit(127); }
    if (k > 0) waitpid(k, NULL, 0);
}

int main(int argc, char **argv) {
    int i = 1;
    if (argc > 2 && !strcmp(argv[1], "--house")) { snprintf(g_house, sizeof g_house, "%s", argv[2]); i = 3; }
    else {      /* <house>/@.apps/company-calendar/ops/+x/cal_op.+x */
        ssize_t n = readlink("/proc/self/exe", g_house, sizeof g_house - 1); if (n < 0) return 1;
        g_house[n] = 0; for (int k = 0; k < 5; k++) { char *q = strrchr(g_house, '/'); if (q) *q = 0; }
    }
    if (i >= argc) goto usage;
    const char *v = argv[i++]; char **a = argv + i; int na = argc - i; cc_conf(g_house, &g_c);
    if (!strcmp(v, "init")) {
        if (na != 1 || a[0][0] != '/') goto usage;
        if (mkdir(a[0], 0700) && access(a[0], W_OK)) return 1;
        char p[CC_PATH], tmp[CC_PATH + 32]; snprintf(p, sizeof p, "%s/#.desktop/company_calendar_dir.txt", g_house); snprintf(tmp, sizeof tmp, "%s.%d", p, (int)getpid());
        FILE *f = fopen(tmp, "w"); if (!f) return 1;
        fprintf(f, "%s\n", a[0]); return publish(tmp, p, f);
    }
    if (!cc_dir(g_house, g_dir, sizeof g_dir)) return refuse("no calendar folder: run init <folder> first");
    if (!strcmp(v, "status")) {
        CcStatus s; if (!cc_walk(g_house, &s, NULL, NULL)) return refuse("no ledger yet: run backfill <since> first");
        printf("YEAR %d  Q%d  %d/%d%s\n", s.year, s.quarter, s.count, s.size, s.full ? "  LEDGER FULL" : ""); return 0;
    }
    int lk = ledger_lock(); if (lk < 0) return 1;
    load(); int rc = 0;
    if (!strcmp(v, "backfill")) {
        if (na != 1 || atol(a[0]) <= 0) goto usage;
        if (g_nr) return refuse("the ledger already has rows");
        CcRow s = row("start", "start", "the calendar starts here", atol(a[0])); s.flag = 'b'; rc = append(&s, NULL);
        if (!rc) rc = take(atol(a[0]), 'b');
        if (!rc) { CcRow c = row("close", "close:backfill", "Everything from the first day was read back from the records and counted as one quarter.", (long)time(NULL)); c.flag = 'b'; rc = append(&c, NULL); }
    } else if (!strcmp(v, "sync")) {
        if (!started()) return refuse("no ledger yet: run backfill <since> first");
        rc = take(started(), '-'); if (!rc && !g_nn) return 0;
    } else if (!strcmp(v, "record")) {
        if (na < 3 || na > 5 || strlen(a[0]) > 23 || strlen(a[1]) > 150) goto usage;
        for (const char *c = a[0]; *c; c++) if (!islower((unsigned char)*c) && *c != '_') return refuse("a kind is a-z and _");
        if (!strcmp(a[0], "close") || !strcmp(a[0], "start")) return refuse("use close or backfill");
        if (!a[1][0] || strchr(a[1], '|') || strchr(a[1], '\n')) return refuse("bad ref");
        if (have(a[1])) return refuse("that ref is already in the ledger");
        CcRow r = row(a[0], a[1], a[2], (long)time(NULL)); if (na > 3) r.n = atol(a[3]);
        if (na > 4) r.m = atol(a[4]);
        rc = append(&r, NULL);
    } else if (!strcmp(v, "close")) {
        if (na != 1) goto usage;
        CcStatus s; if (!cc_walk(g_house, &s, NULL, NULL)) return refuse("no ledger yet");
        char ref[64]; snprintf(ref, sizeof ref, "close:%d", s.q); CcRow r = row("close", ref, a[0], (long)time(NULL)); rc = append(&r, NULL);
    } else if (strcmp(v, "report")) goto usage;
    if (reports() && !rc) rc = 1;      /* still under the lock: two writers never publish an older picture over a newer one */
    reviews();
    return rc;
usage:
    fprintf(stderr, "usage: cal_op [--house DIR] init <folder> | backfill <since> | sync | record <kind> <ref> <text> [n [m]] | close <why> | status | report\n");
    return 2;
}
