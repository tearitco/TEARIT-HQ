/* bench_op - the benchmark scoreboard: one row per benchmark run, so "are the agents learning?" is answered from rows, not from memory.
 *
 *   bench_op add <ledger> --date YYYY-MM-DD --learner ID --bench ID --version vN --set <held-out file> --n N --correct C
 *                         --baseline NAME --baseline-correct B --judge WHO --prov backfill|live --source TEXT [--note TEXT]
 *   bench_op list  <ledger> [bench-id]     the rows
 *   bench_op trend <ledger>                one line per (benchmark, version, learner); different versions are never joined
 *   bench_op md    <ledger> <out.md>       writes the plain SCOREBOARD.md from the rows
 *
 * A row:  BENCH|date|learner|bench|version|set_sha256|n|correct|baseline|baseline_correct|judge|prov|source|note|chain
 * The set hash is computed here from the file, never typed. n must equal the file's lines that are not blank and do not start with '#'.
 * (bench, version) is tied to one set hash and one n: a changed test needs a new version.
 * chain = SHA-256(previous chain + this row without it). Every command re-checks the chain, so an edited, removed or reordered row is refused.
 * Dropping rows off the END is NOT detected (keep the ledger in git for that). Capped at 2000 rows; a full ledger refuses, it never rotates.
 * BENCH_CAP in the environment can LOWER the cap (for the harness), never raise it.
 * "prov" says how the row got here: backfill = copied from files of a past run, live = written by the run itself. Neither means anyone reran it.
 * Exit: 0 ok | 1 row refused | 2 usage | 3 ledger full | 4 ledger damaged or unreadable.
 * Build: gcc -std=gnu11 -Wall -Wextra -O2 -o +x/bench_op.+x bench_op.c -lcrypto */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/file.h>
#include <openssl/evp.h>

#define CAP 2000
#define NF 15
#define LL 2048

typedef struct { char line[LL]; char *f[NF]; int n, correct, base; } Row;
enum { F_TAG, F_DATE, F_LEARNER, F_BENCH, F_VER, F_HASH, F_N, F_CORRECT, F_BASE, F_BASEC, F_JUDGE, F_PROV, F_SOURCE, F_NOTE, F_CHAIN };
static Row R[CAP];
static int NR_;

static void hex(const unsigned char *d, unsigned n, char *out) { for (unsigned i = 0; i < n; i++) sprintf(out + 2 * i, "%02x", d[i]); }

static void chain_of(const char *prev, const char *body, char *out) {
    unsigned char d[EVP_MAX_MD_SIZE]; unsigned dl = 0; EVP_MD_CTX *c = EVP_MD_CTX_new();
    if (!c || !EVP_DigestInit_ex(c, EVP_sha256(), NULL)) { fprintf(stderr, "bench_op: no sha256\n"); exit(4); }
    EVP_DigestUpdate(c, prev, strlen(prev)); EVP_DigestUpdate(c, body, strlen(body));
    EVP_DigestFinal_ex(c, d, &dl); EVP_MD_CTX_free(c); hex(d, dl, out);
}

/* hash of the whole file; *items = lines that are not blank and not a '#' comment */
static int hash_set(const char *path, char *out, int *items) {
    FILE *f = fopen(path, "rb"); if (!f) return 0;
    EVP_MD_CTX *c = EVP_MD_CTX_new(); EVP_DigestInit_ex(c, EVP_sha256(), NULL);
    int ch, first = 0, count = 0; unsigned char b;
    while ((ch = fgetc(f)) != EOF) {
        b = (unsigned char)ch; EVP_DigestUpdate(c, &b, 1);
        if (ch == '\n') { if (first && first != '#') count++; first = 0; }
        else if (!first && !isspace(ch)) first = ch;
    }
    if (first && first != '#') count++;
    int bad = ferror(f); fclose(f);
    unsigned char d[EVP_MAX_MD_SIZE]; unsigned dl = 0; EVP_DigestFinal_ex(c, d, &dl); EVP_MD_CTX_free(c);
    hex(d, dl, out); *items = count;
    return !bad;
}

static int num(const char *s, int *out) {
    if (!s || !*s || strlen(s) > 7) return 0;
    for (const char *p = s; *p; p++) if (!isdigit((unsigned char)*p)) return 0;
    *out = atoi(s); return 1;
}

static void load(FILE *f) {
    char prev[129] = "", want[129], line[LL];
    NR_ = 0;
    while (fgets(line, sizeof line, f)) {
        size_t l = strlen(line);
        if (!l || line[l - 1] != '\n') { fprintf(stderr, "bench_op: DAMAGED row %d (too long or unfinished)\n", NR_ + 1); exit(4); }
        line[--l] = 0;
        if (NR_ >= CAP) { fprintf(stderr, "bench_op: DAMAGED, more than %d rows\n", CAP); exit(4); }
        char *bar = strrchr(line, '|');
        if (!bar) { fprintf(stderr, "bench_op: DAMAGED row %d\n", NR_ + 1); exit(4); }
        *bar = 0; chain_of(prev, line, want);
        if (strcmp(want, bar + 1)) { fprintf(stderr, "bench_op: DAMAGED row %d: chain does not match (edited, removed or reordered)\n", NR_ + 1); exit(4); }
        snprintf(prev, sizeof prev, "%s", want); *bar = '|';
        Row *r = &R[NR_]; memcpy(r->line, line, l + 1);
        int k = 0; char *p = r->line;
        while (k < NF) { r->f[k++] = p; char *q = strchr(p, '|'); if (!q) break; *q = 0; p = q + 1; }
        if (k != NF || strcmp(r->f[F_TAG], "BENCH") || !num(r->f[F_N], &r->n) || !num(r->f[F_CORRECT], &r->correct) || !num(r->f[F_BASEC], &r->base) || r->n < 1) {
            fprintf(stderr, "bench_op: DAMAGED row %d: bad fields\n", NR_ + 1); exit(4);
        }
        NR_++;
    }
    if (ferror(f)) exit(4);
}

static void load_path(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) { fprintf(stderr, "bench_op: cannot read %s\n", path); exit(4); }
    flock(fileno(f), LOCK_SH); load(f); fclose(f);
}

static int refuse(const char *why) { fprintf(stderr, "bench_op: REFUSED: %s\n", why); return 1; }

static int clean(const char *s, size_t max) {
    if (!s || !*s || strlen(s) > max) return 0;
    for (; *s; s++) if (*s == '|' || (unsigned char)*s < 32) return 0;
    return 1;
}

static int date_ok(const char *s) {
    if (!s || strlen(s) != 10 || s[4] != '-' || s[7] != '-') return 0;
    for (int i = 0; i < 10; i++) if (i != 4 && i != 7 && !isdigit((unsigned char)s[i])) return 0;
    int m = atoi(s + 5), d = atoi(s + 8);
    return m >= 1 && m <= 12 && d >= 1 && d <= 31;
}

static int cmd_add(int argc, char **argv) {
    static const char *names[] = { "--date", "--learner", "--bench", "--version", "--set", "--n", "--correct", "--baseline", "--baseline-correct", "--judge", "--prov", "--source", "--note" };
    enum { A_DATE, A_LEARNER, A_BENCH, A_VER, A_SET, A_N, A_CORRECT, A_BASE, A_BASEC, A_JUDGE, A_PROV, A_SOURCE, A_NOTE, A_COUNT };
    const char *v[A_COUNT] = { 0 };
    for (int i = 3; i < argc; i += 2) {
        int k = 0; while (k < A_COUNT && strcmp(argv[i], names[k])) k++;
        if (k == A_COUNT || i + 1 >= argc || v[k]) { fprintf(stderr, "bench_op: bad, repeated or valueless option %s\n", argv[i]); return 2; }
        v[k] = argv[i + 1];
    }
    if (!v[A_SET] || !*v[A_SET]) return refuse("no held-out set (--set <file>)");
    if (!v[A_BASE] || !*v[A_BASE] || !v[A_BASEC]) return refuse("no baseline (--baseline NAME --baseline-correct B, measured on the same set)");
    if (!date_ok(v[A_DATE])) return refuse("--date must be YYYY-MM-DD");
    int which[] = { A_LEARNER, A_BENCH, A_VER, A_BASE, A_JUDGE };
    for (int i = 0; i < 5; i++) if (!clean(v[which[i]], 80)) return refuse("learner, bench, version, baseline and judge need 1 to 80 characters, no | or newline");
    if (!clean(v[A_SOURCE], 300)) return refuse("--source (the files that prove the numbers) needs 1 to 300 characters");
    if (v[A_NOTE] && *v[A_NOTE] && !clean(v[A_NOTE], 300)) return refuse("--note: at most 300 characters, no | or newline");
    if (!v[A_PROV] || (strcmp(v[A_PROV], "backfill") && strcmp(v[A_PROV], "live"))) return refuse("--prov must be backfill or live");
    int n, correct, base, items; char hash[129];
    if (!num(v[A_N], &n) || !num(v[A_CORRECT], &correct) || !num(v[A_BASEC], &base) || n < 1) return refuse("--n, --correct and --baseline-correct must be whole numbers, n at least 1");
    if (correct > n || base > n) return refuse("correct and baseline-correct cannot exceed n");
    if (!hash_set(v[A_SET], hash, &items)) return refuse("cannot read the held-out set file");
    if (items != n) { fprintf(stderr, "bench_op: REFUSED: --n %d but the held-out set has %d items\n", n, items); return 1; }

    int fd = open(argv[2], O_RDWR | O_APPEND | O_CREAT, 0644);
    if (fd < 0 || flock(fd, LOCK_EX)) { fprintf(stderr, "bench_op: cannot open %s\n", argv[2]); return 4; }
    FILE *f = fdopen(fd, "a+"); if (!f) return 4;
    rewind(f); load(f);
    int cap = CAP; const char *e = getenv("BENCH_CAP"); int ec;
    if (e && num(e, &ec) && ec < cap) cap = ec;
    if (NR_ >= cap) { fprintf(stderr, "bench_op: ledger full (%d rows)\n", cap); return 3; }
    for (int i = 0; i < NR_; i++) {
        Row *r = &R[i];
        if (strcmp(r->f[F_BENCH], v[A_BENCH]) || strcmp(r->f[F_VER], v[A_VER])) continue;
        if (strcmp(r->f[F_HASH], hash) || r->n != n) return refuse("this benchmark version already uses another held-out set: give the changed benchmark a new --version");
        if (!strcmp(r->f[F_LEARNER], v[A_LEARNER]) && !strcmp(r->f[F_SOURCE], v[A_SOURCE])) return refuse("this run (same learner, benchmark, version and source) is already a row");
    }
    char body[LL], chain[129];
    int len = snprintf(body, sizeof body, "BENCH|%s|%s|%s|%s|%s|%d|%d|%s|%d|%s|%s|%s|%s", v[A_DATE], v[A_LEARNER], v[A_BENCH], v[A_VER], hash, n, correct,
                       v[A_BASE], base, v[A_JUDGE], v[A_PROV], v[A_SOURCE], v[A_NOTE] ? v[A_NOTE] : "");
    if (len < 0 || len > LL - 80) return refuse("row too long");
    chain_of(NR_ ? R[NR_ - 1].f[F_CHAIN] : "", body, chain);
    char out[LL + 80];
    int ol = snprintf(out, sizeof out, "%s|%s\n", body, chain);
    if (write(fd, out, (size_t)ol) != ol) { fprintf(stderr, "bench_op: write failed\n"); return 4; }
    fclose(f);
    printf("added %s %s %s %s %d/%d (baseline %d/%d) set %.12s\n", v[A_DATE], v[A_LEARNER], v[A_BENCH], v[A_VER], correct, n, base, n, hash);
    return 0;
}

static int same_series(const Row *a, const Row *b) {
    return !strcmp(a->f[F_BENCH], b->f[F_BENCH]) && !strcmp(a->f[F_VER], b->f[F_VER]) && !strcmp(a->f[F_LEARNER], b->f[F_LEARNER]);
}

static int cmp_idx(const void *a, const void *b) {
    int i = *(const int *)a, j = *(const int *)b;
    static const int key[] = { F_BENCH, F_VER, F_LEARNER, F_DATE };
    for (int k = 0; k < 4; k++) { int c = strcmp(R[i].f[key[k]], R[j].f[key[k]]); if (c) return c; }
    return i - j;
}

/* A change counts only if it is bigger than twice the chance scatter of n answers (a rough 95% bar, binomial, pooled rate). Squared to avoid sqrt. */
static const char *reading(const Row *first, const Row *last, int runs) {
    if (runs < 2) return "one run: no trend yet";
    double n = first->n, d = last->correct - first->correct, p = (first->correct + last->correct) / (2.0 * n);
    if (d * d <= 4.0 * 2.0 * n * p * (1 - p)) return "within noise: not shown to have changed";
    return d > 0 ? "up, more than noise" : "DOWN, more than noise";
}

static void trend(FILE *o, int md) {
    static int idx[CAP];
    for (int i = 0; i < NR_; i++) idx[i] = i;
    qsort(idx, (size_t)NR_, sizeof *idx, cmp_idx);
    if (md) fprintf(o, "| Benchmark | Version | Learner | Runs | First | Latest | Latest baseline | Reading |\n|---|---|---|---|---|---|---|---|\n");
    for (int i = 0; i < NR_; ) {
        int j = i + 1; while (j < NR_ && same_series(&R[idx[i]], &R[idx[j]])) j++;
        Row *a = &R[idx[i]], *z = &R[idx[j - 1]];
        if (md) fprintf(o, "| %s | %s | %s | %d | %d/%d | %d/%d | %d/%d (%s) | %s |\n", a->f[F_BENCH], a->f[F_VER], a->f[F_LEARNER], j - i, a->correct, a->n, z->correct, z->n, z->base, z->n, z->f[F_BASE], reading(a, z, j - i));
        else fprintf(o, "%s %s %s runs=%d first=%d/%d latest=%d/%d baseline=%d/%d(%s) %s\n", a->f[F_BENCH], a->f[F_VER], a->f[F_LEARNER], j - i, a->correct, a->n, z->correct, z->n, z->base, z->n, z->f[F_BASE], reading(a, z, j - i));
        i = j;
    }
}

int main(int argc, char **argv) {
    if (argc >= 3 && !strcmp(argv[1], "add")) return cmd_add(argc, argv);
    if ((argc == 3 || argc == 4) && !strcmp(argv[1], "list")) {
        load_path(argv[2]);
        for (int i = 0; i < NR_; i++) {
            Row *r = &R[i]; if (argc == 4 && strcmp(r->f[F_BENCH], argv[3])) continue;
            printf("%s %s %s %s %d/%d baseline=%d/%d(%s) judge=%s %s set=%.12s\n", r->f[F_DATE], r->f[F_LEARNER], r->f[F_BENCH], r->f[F_VER], r->correct, r->n, r->base, r->n, r->f[F_BASE], r->f[F_JUDGE], r->f[F_PROV], r->f[F_HASH]);
        }
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "trend")) { load_path(argv[2]); trend(stdout, 0); return 0; }
    if (argc == 4 && !strcmp(argv[1], "md")) {
        load_path(argv[2]);
        char tmp[4096]; snprintf(tmp, sizeof tmp, "%s.tmp", argv[3]);
        FILE *o = fopen(tmp, "w"); if (!o) { fprintf(stderr, "bench_op: cannot write %s\n", tmp); return 4; }
        fprintf(o, "# Scoreboard: are the agents learning?\n\nMade by `bench_op md` from %d row(s). Do not edit: add a row and make it again.\n\n", NR_);
        if (!NR_) fprintf(o, "No rows yet.\n");
        else {
            trend(o, 1);
            fprintf(o, "\n\"Backfill\" rows were copied from the files of a past run. Nobody reran them.\n\n## Every run\n\n| Date | Learner | Benchmark | Ver | Score | Baseline | Judge | How | Held-out set | Proof | Note |\n|---|---|---|---|---|---|---|---|---|---|---|\n");
            for (int i = 0; i < NR_; i++) {
                Row *r = &R[i];
                fprintf(o, "| %s | %s | %s | %s | %d/%d | %d/%d %s | %s | %s | %.12s | %s | %s |\n", r->f[F_DATE], r->f[F_LEARNER], r->f[F_BENCH], r->f[F_VER], r->correct, r->n, r->base, r->n, r->f[F_BASE], r->f[F_JUDGE], r->f[F_PROV], r->f[F_HASH], r->f[F_SOURCE], r->f[F_NOTE]);
            }
        }
        if (fclose(o) || rename(tmp, argv[3])) return 4;
        return 0;
    }
    fprintf(stderr, "usage: bench_op add|list|trend|md <ledger> ...  (see the header of bench_op.c)\n");
    return 2;
}
