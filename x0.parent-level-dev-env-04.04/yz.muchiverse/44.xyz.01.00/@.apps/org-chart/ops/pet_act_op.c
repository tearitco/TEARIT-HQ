/* pet_act_op (2026-12-30): a Terumon makes one move (FSM motivator picks the goal, past wins pick the move and the combo); report prints moves since the last report. All learning is replayed from the ledger.
 * Drafted by Haiku through oc_job_op after three free workers wrote nothing; reviewed. Data: ../pets/actions.pdl */
#include <ctype.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MAXLINE 1024
#define MAXPET 24
#define MAXID 128
static const char *goals[4] = {"food", "tidy", "play", "train"};
struct act { char *id, *phrase; int goal; long base; };
struct row { char pet[MAXPET + 1], id[MAXID]; int win; long chain; size_t pos; };

/* NULL on error; *missing is set when the file does not exist. */
static char *slurp(const char *path, size_t *len, int *missing) {
    FILE *f = fopen(path, "rb");
    long sz = 0;
    char *b;
    *missing = !f && errno == ENOENT;
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) || (sz = ftell(f)) < 0 || fseek(f, 0, SEEK_SET)) { fclose(f); return NULL; }
    b = malloc((size_t)sz + 1);
    if (b && fread(b, 1, (size_t)sz, f) != (size_t)sz) { free(b); b = NULL; }
    fclose(f);
    if (b) { b[sz] = 0; *len = (size_t)sz; }
    return b;
}

static void trim(char *s) {
    char *b = s, *e;
    while (isspace((unsigned char)*b)) b++;
    for (e = b + strlen(b); e > b && isspace((unsigned char)e[-1]); e--) ;
    memmove(s, b, (size_t)(e - b));
    s[e - b] = 0;
}

static int goal_code(const char *s) {
    for (int i = 0; i < 4; i++) if (!strcmp(s, goals[i])) return i;
    return -1;
}

/* Splits s on '|' into at most max fields; the last field keeps any further '|'. */
static int split(char *s, char **f, int max) {
    int n = 1;
    char *bar;
    f[0] = s;
    while (n < max && (bar = strchr(f[n - 1], '|'))) { *bar = 0; f[n++] = bar + 1; }
    return n;
}

/* -1 if the table is unreadable or has no valid ACTION rows. */
static int load_actions(const char *path, struct act **out, size_t *cnt) {
    size_t len = 0, n = 0, cap = 0, p = 0, ll = 0;
    int missing;
    char *buf, line[MAXLINE], *s, *f[5], *e = NULL;
    struct act *a = NULL;
    if (!(buf = slurp(path, &len, &missing))) return -1;
    for (; p < len; p += ll + 1) {
        ll = strcspn(buf + p, "\n");
        if (ll >= MAXLINE) continue;
        memcpy(line, buf + p, ll);
        line[ll] = 0;
        s = line;
        while (isspace((unsigned char)*s)) s++;
        if (!*s || *s == '#' || split(s, f, 5) != 5) continue;
        for (int i = 0; i < 5; i++) trim(f[i]);
        long base = strtol(f[3], &e, 10);
        int g = goal_code(f[2]);
        if (g < 0 || e == f[3] || *e || base < 0 || !*f[1] || strlen(f[1]) >= MAXID) continue;
        if (n == cap) {
            size_t nc = cap ? 2 * cap : 16;
            struct act *t = realloc(a, nc * sizeof *a);
            if (!t) { free(buf); return -1; }
            a = t; cap = nc;
        }
        a[n].id = strdup(f[1]);
        a[n].phrase = strdup(f[4]);
        a[n].goal = g;
        a[n++].base = base;
    }
    free(buf);
    if (!n) { free(a); return -1; }
    *out = a; *cnt = n;
    return 0;
}

/* Loads complete ledger rows; *end is the offset just past the last complete line. */
static int load_ledger(const char *path, struct row **out, size_t *cnt, size_t *end, size_t *size) {
    size_t len = 0, n = 0, cap = 0, p = 0, ll = 0;
    int missing;
    char *buf, line[MAXLINE], *f[6], *e = NULL;
    struct row *r = NULL;
    *out = NULL; *cnt = *end = *size = 0;
    if (!(buf = slurp(path, &len, &missing))) return missing ? 0 : -1;
    for (; p < len && (ll = strcspn(buf + p, "\n")) + p < len; p += ll + 1, *end = p) {
        long ch;
        if (ll >= MAXLINE) continue;
        memcpy(line, buf + p, ll);
        line[ll] = 0;
        if (split(line, f, 6) != 6 || strchr(f[5], '|') || !*f[0] || !*f[1] || strlen(f[1]) > MAXPET) continue;
        if (!*f[3] || strlen(f[3]) >= MAXID || goal_code(f[2]) < 0) continue;
        if (strcmp(f[4], "win") && strcmp(f[4], "fail")) continue;
        ch = strtol(f[5], &e, 10);
        if (e == f[5] || *e || ch < 0) continue;
        if (n == cap) {
            size_t nc = cap ? 2 * cap : 64;
            struct row *t = realloc(r, nc * sizeof *r);
            if (!t) { free(buf); return -1; }
            r = t; cap = nc;
        }
        strcpy(r[n].pet, f[1]);
        strcpy(r[n].id, f[3]);
        r[n].win = f[4][0] == 'w';
        r[n].chain = ch;
        r[n].pos = p;
        n++;
    }
    free(buf);
    *size = len; *out = r; *cnt = n;
    return 0;
}

static void read_status(const char *path, long *hunger, long *waste) {
    size_t len = 0;
    int missing;
    char *b, *p, *eol, *eq, *e = NULL;
    long v = 0;
    *hunger = *waste = 0;
    if (!(b = slurp(path, &len, &missing))) return;
    for (p = b; *p; p = eol + 1) {
        eol = strchr(p, '\n');
        if (eol) *eol = 0; else eol = p + strlen(p) - 1;
        if (!(eq = strchr(p, '='))) continue;
        *eq = 0;
        trim(p);
        trim(eq + 1);
        v = strtol(eq + 1, &e, 10);
        if (e == eq + 1 || *e) continue;
        if (!strcmp(p, "hunger")) *hunger = v;
        else if (!strcmp(p, "waste")) *waste = v;
    }
    free(b);
}

static uint32_t fnv1a(const char *s) {
    uint32_t h = 2166136261u;
    for (; *s; s++) { h ^= (unsigned char)*s; h *= 16777619u; }
    return h;
}

static int valid_pet(const char *s) {
    size_t n = strlen(s);
    if (n < 1 || n > MAXPET) return 0;
    for (size_t i = 0; i < n; i++)
        if (!((s[i] >= 'a' && s[i] <= 'z') || isdigit((unsigned char)s[i]) || s[i] == '-')) return 0;
    return 1;
}

static int valid_epoch(const char *s) {
    if (!*s) return 0;
    for (; *s; s++) if (!isdigit((unsigned char)*s)) return 0;
    return 1;
}

/* For this pet: if a is NULL, counts rows with action b; otherwise counts consecutive pairs (a, b). */
static void count(const struct row *r, size_t n, const char *pet, const char *a, const char *b, size_t *t, size_t *w) {
    const struct row *prev = NULL;
    *t = *w = 0;
    for (size_t i = 0; i < n; i++) {
        if (strcmp(r[i].pet, pet)) continue;
        if (a ? (prev && !strcmp(prev->id, a) && !strcmp(r[i].id, b)) : !strcmp(r[i].id, b)) {
            (*t)++;
            *w += (size_t)r[i].win;
        }
        prev = &r[i];
    }
}

static int do_step(const char *pdl, const char *ledger, const char *pet, const char *epoch, const char *status) {
    struct act *acts;
    struct row *rows;
    const struct row *last = NULL;
    const struct act *a;
    size_t na, nr, end, size, npet = 0, nc = 0, best = 0, bt = 0, t, w, pt, pw, kl, i, k, *cand;
    long hunger, waste, p, cap, chain;
    double bs = 0.0, s;
    int goal, have = 0, win, prev_win;
    char *key;
    FILE *f;

    if (!valid_pet(pet) || !valid_epoch(epoch)) return 2;
    if (load_actions(pdl, &acts, &na)) return 3;
    if (load_ledger(ledger, &rows, &nr, &end, &size)) return 1;
    read_status(status, &hunger, &waste);
    for (i = 0; i < nr; i++) if (!strcmp(rows[i].pet, pet)) { npet++; last = &rows[i]; }

    /* MOTIVATOR */
    goal = hunger >= 50 ? 0 : waste >= 20 ? 1 : (npet % 2) ? 2 : 3;
    if (!(cand = malloc(na * sizeof *cand))) return 1;
    for (i = 0; i < na; i++) if (acts[i].goal == goal) cand[nc++] = i;
    if (!nc) for (i = 0; i < na; i++) cand[nc++] = i;

    /* CHOICE */
    prev_win = last && last->win;
    for (k = 0; k < nc; k++) {
        a = &acts[cand[k]];
        count(rows, nr, pet, NULL, a->id, &t, &w);
        if (npet % 4 == 3) { if (!have || t < bt) { best = k; bt = t; have = 1; } continue; }
        s = (w + 1.0) / (t + 2.0);
        if (prev_win) { count(rows, nr, pet, last->id, a->id, &pt, &pw); s += (pw + 1.0) / (pt + 2.0); }
        if (!have || s > bs) { best = k; bs = s; have = 1; }
    }

    /* OUTCOME */
    a = &acts[cand[best]];
    count(rows, nr, pet, NULL, a->id, &t, &w);
    p = a->base + 5 * (long)w;
    cap = a->base > 95 ? a->base : 95;
    if (p > cap) p = cap;
    kl = strlen(epoch) + strlen(pet) + 32;
    if (!(key = malloc(kl))) return 1;
    snprintf(key, kl, "%s|%s|%zu", epoch, pet, npet);
    win = (long)(fnv1a(key) % 100) < p;
    free(key);
    chain = win ? (last ? last->chain : 0) + 1 : 0;

    /* APPEND */
    if (!(f = fopen(ledger, "a"))) return 1;
    if (end < size) fputc('\n', f);
    fprintf(f, "%s|%s|%s|%s|%s|%ld\n", epoch, pet, goals[goal], a->id, win ? "win" : "fail", chain);
    if (fclose(f)) return 1;
    printf("%s %s %s %s %ld\n", pet, goals[goal], a->id, win ? "win" : "fail", chain);
    return 0;
}

static const char *phrase_of(const struct act *a, size_t n, const char *id) {
    for (size_t i = 0; i < n; i++) if (!strcmp(a[i].id, id)) return a[i].phrase;
    return id;
}

/* Prints the combo line for row j using its pet's last three actions (oldest first). */
static void mini_adventure(const struct row *rows, size_t j) {
    const char *m[3];
    int got = 1;
    m[2] = rows[j].id;
    for (size_t k = j; k > 0 && got < 3; k--) {
        if (strcmp(rows[k - 1].pet, rows[j].pet)) continue;
        m[2 - got] = rows[k - 1].id;
        got++;
    }
    if (got == 3) printf("  MINI ADVENTURE (combo of 3): %s > %s > %s\n", m[0], m[1], m[2]);
}

static int do_report(const char *pdl, const char *ledger, const char *cf) {
    struct act *acts;
    struct row *rows;
    size_t na, nr, end, size, cur = 0, lo = 0, len = 0, n, w, i, j, k;
    int missing, seen;
    char *cb, *tmp;
    FILE *f;

    if (load_actions(pdl, &acts, &na)) return 3;
    if (load_ledger(ledger, &rows, &nr, &end, &size)) return 1;
    if ((cb = slurp(cf, &len, &missing))) {
        if (isdigit((unsigned char)cb[0])) cur = (size_t)strtoull(cb, NULL, 10);
        free(cb);
    }
    if (cur > size) cur = 0;
    while (lo < nr && rows[lo].pos < cur) lo++;
    if (lo == nr) puts("nothing new");
    for (i = lo; i < nr; i++) {
        for (seen = 0, k = lo; k < i && !seen; k++) seen = !strcmp(rows[k].pet, rows[i].pet);
        if (seen) continue;
        for (n = w = 0, k = lo; k < nr; k++)
            if (!strcmp(rows[k].pet, rows[i].pet)) { n++; w += (size_t)rows[k].win; }
        printf("%s: %zu moves, %zu landed\n", rows[i].pet, n, w);
        for (j = lo; j < nr; j++) {
            if (strcmp(rows[j].pet, rows[i].pet)) continue;
            printf("  %s%s\n", phrase_of(acts, na, rows[j].id), rows[j].win ? "" : " (missed)");
            if (rows[j].chain == 3) mini_adventure(rows, j);
        }
    }

    /* Save the new offset: write a temp file, then rename it over the cursor file. */
    if (!(tmp = malloc(strlen(cf) + 5))) return 1;
    strcpy(tmp, cf);
    strcat(tmp, ".tmp");
    if (!(f = fopen(tmp, "w"))) { free(tmp); return 1; }
    fprintf(f, "%zu\n", end);
    if (fclose(f) || rename(tmp, cf)) { free(tmp); return 1; }
    free(tmp);
    return 0;
}

int main(int argc, char **argv) {
    if (argc == 7 && !strcmp(argv[3], "step")) return do_step(argv[1], argv[2], argv[4], argv[5], argv[6]);
    if (argc == 5 && !strcmp(argv[3], "report")) return do_report(argv[1], argv[2], argv[4]);
    fputs("usage: pet_act_op <actions.pdl> <ledger> step <pet> <epoch> <statusfile>\n"
          "       pet_act_op <actions.pdl> <ledger> report <cursorfile>\n", stderr);
    return 2;
}
