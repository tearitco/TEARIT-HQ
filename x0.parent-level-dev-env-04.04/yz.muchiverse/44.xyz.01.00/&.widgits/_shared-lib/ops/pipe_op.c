/* pipe_op - an INDEXED HARNESS PIPELINE: numbered stages in a data file, state DERIVED from an append-only hash-chained run ledger (design: BOOK 17.ai/INDEXED-HARNESS-FSM-PIPELINES-DESIGN-AND-GAPS-2026-12-09.md, decision D241; step 1: derivation and ledger, nothing is RUN by this op yet).
 *
 *   pipe_op <pipe.pdl> <ledger> show              one line per stage: `<n> <name> <state>`   (states: proven, never, blocked, running, failed, checks-pending, look-pending, look-stale, stale)
 *   pipe_op <pipe.pdl> <ledger> why <n>           every reason the stage is not proven, one per line (`ok` when it is)
 *   pipe_op <pipe.pdl> <ledger> verify            `ok rows=N` when the hash chain is whole, exit 40 when a row was edited or removed
 *   pipe_op <pipe.pdl> <ledger> add run <n> <actor> <inputs|auto>          RUN row (auto = hash of the artifacts of the stages this one needs, from their last EXIT)
 *   pipe_op <pipe.pdl> <ledger> add exit <n> <code> <artifacts|file:PATH|->   EXIT row (file:PATH = FNV of that file's bytes, 3 when it is missing)
 *   pipe_op <pipe.pdl> <ledger> add check <n> <check id> <PASS|FAIL> <evidence>   CHECK row (the id must be listed in the stage's check= field, else 2)
 *   pipe_op <pipe.pdl> <ledger> add look <n> <png> <who> <what I see...>   LOOK row bound to the PNG's content hash (3 when the file is missing: nobody can look at nothing)
 * Pipe file rows (pipe-separated, '#' comments):  PIPE | id | title    STAGE | n | name | needs=1,2 | check=case:a;case:b | look=1 | makes=text
 * State rules, in this order for a stage whose needed stages are all proven: no RUN = never; a RUN with no later EXIT = running; EXIT code not 0 = failed; a FAIL check row after the last EXIT = failed; a listed check with no PASS after the last EXIT = checks-pending;
 *   look=1 and no LOOK row after the last EXIT = look-pending, a LOOK row whose PNG now has another hash = look-stale; the inputs hash recorded at the RUN differing from the needed stages' CURRENT artifacts = stale; else proven. A needed stage that is not proven = blocked.
 * Rows: PIPE_ROW | n | VERB | args | ts | h=<hex>   (ts = env PIPE_TS or now). Exit 0 ok, 2 usage / unknown stage or check, 3 missing file, 40 ledger tampered. No network, no process is started, no file but the ledger is written.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/pipe_op.+x ops/pipe_op.c */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
typedef unsigned long long u64;
#define MS 16
#define MR 2048
static u64 fnv(u64 h, const char *s) { for (; *s; s++) { h ^= (unsigned char)*s; h *= 1099511628211ULL; } return h; }
static int file_hash(const char *p, char *out, size_t on) {
    FILE *f = fopen(p, "rb"); if (!f) return 0; u64 h = 1469598103934665603ULL; int c; while ((c = fgetc(f)) != EOF) { h ^= (unsigned)c; h *= 1099511628211ULL; } fclose(f); snprintf(out, on, "%016llx", h); return 1; }
typedef struct { int n; char name[40]; int needs[MS], nn; char chk[8][40]; int nc; int look; } Stage;
typedef struct { char verb[8]; int st; char a[5][400]; int na; } Row;
static Stage S[MS]; static int ns; static Row R[MR]; static int nr; static u64 chain;
static void trim(char *s) { char *e = s + strlen(s); while (e > s && (e[-1] == ' ' || e[-1] == '\n' || e[-1] == '\r' || e[-1] == '\t')) *--e = 0; char *b = s; while (*b == ' ' || *b == '\t') b++; if (b != s) memmove(s, b, strlen(b) + 1); }
static int load_pipe(const char *p) {
    FILE *f = fopen(p, "r"); char ln[600]; if (!f) return 0;
    while (fgets(ln, sizeof ln, f) && ns < MS) {
        if (strncmp(ln, "STAGE", 5)) continue;
        char *f1[12]; int k = 0; char *c = ln; while (k < 12) { f1[k++] = c; char *b = strstr(c, " | "); if (!b) break; *b = 0; c = b + 3; }
        for (int i = 0; i < k; i++) trim(f1[i]);
        if (k < 4) continue;
        Stage *s = &S[ns]; memset(s, 0, sizeof *s); s->n = atoi(f1[1]); snprintf(s->name, sizeof s->name, "%s", f1[2]);
        for (int i = 3; i < k; i++) {
            if (!strncmp(f1[i], "needs=", 6)) { char *t = f1[i] + 6; while (*t && s->nn < MS) { s->needs[s->nn++] = atoi(t); t = strchr(t, ','); if (!t) break; t++; } }
            else if (!strncmp(f1[i], "check=", 6)) { char *t = f1[i] + 6; while (*t && s->nc < 8) { char *e = strchr(t, ';'); size_t L = e ? (size_t)(e - t) : strlen(t); if (L >= sizeof s->chk[0]) L = sizeof s->chk[0] - 1; memcpy(s->chk[s->nc], t, L); s->chk[s->nc][L] = 0; s->nc++; if (!e) break; t = e + 1; } }
            else if (!strcmp(f1[i], "look=1")) s->look = 1; }
        ns++; }
    fclose(f); return ns > 0; }
static Stage *stage(int n) { for (int i = 0; i < ns; i++) if (S[i].n == n) return &S[i]; return NULL; }
static int load_ledger(const char *p) {
    FILE *f = fopen(p, "r"); char ln[2000]; chain = 1469598103934665603ULL; nr = 0; if (!f) return 0;
    while (fgets(ln, sizeof ln, f)) { char *hp = strstr(ln, " | h="); if (!hp) { fclose(f); return 40; } *hp = 0; u64 want = strtoull(hp + 5, NULL, 16); u64 h = fnv(chain, ln); if (h != want) { fclose(f); return 40; } chain = h;
        if (nr >= MR) break;
        Row *r = &R[nr]; memset(r, 0, sizeof *r); char *c = ln, *fl[9]; int k = 0; while (k < 9) { fl[k++] = c; char *b = strstr(c, " | "); if (!b) break; *b = 0; c = b + 3; }
        if (k < 4) { fclose(f); return 40; } snprintf(r->verb, sizeof r->verb, "%s", fl[2]); r->st = atoi(fl[3]); for (int i = 4; i < k && r->na < 5; i++) snprintf(r->a[r->na++], 400, "%s", fl[i]); nr++; }
    fclose(f); return 0; }
static int last_row(const char *verb, int st, int before) { int best = -1; for (int i = 0; i < nr && i < before; i++) if (!strcmp(R[i].verb, verb) && R[i].st == st) best = i; return best; }
static void cur_inputs(Stage *s, char *out, size_t on) { u64 h = 1469598103934665603ULL; for (int i = 0; i < s->nn; i++) { int e = last_row("EXIT", s->needs[i], nr + 1); h = fnv(h, e >= 0 ? R[e].a[1] : "-"); h = fnv(h, "|"); } snprintf(out, on, "%016llx", h); }
/* derive: returns the state name; fills `why` (lines) when not NULL */
static const char *derive(Stage *s, char *why, size_t wn) {
    const char *state = "proven"; char *w = why; if (why) why[0] = 0;
#define WHY(...) do { if (w) { size_t L = strlen(w); snprintf(w + L, wn - L, __VA_ARGS__); } } while (0)
    for (int i = 0; i < s->nn; i++) { Stage *u = stage(s->needs[i]); if (!u) continue; char sub[2000]; const char *us = derive(u, sub, sizeof sub); if (strcmp(us, "proven")) { WHY("needs stage %d (%s) which is %s\n", u->n, u->name, us); state = "blocked"; } }
    if (!strcmp(state, "blocked")) return state;
    int run = last_row("RUN", s->n, nr + 1), ex = last_row("EXIT", s->n, nr + 1);
    if (run < 0) { WHY("no RUN row\n"); return "never"; }
    if (ex < run) { WHY("a RUN row at ledger row %d has no EXIT after it\n", run + 1); return "running"; }
    if (atoi(R[ex].a[0]) != 0) { WHY("the last EXIT code is %s\n", R[ex].a[0]); return "failed"; }
    for (int c = 0; c < s->nc; c++) { int pass = 0, fail = 0; for (int i = ex + 1; i < nr; i++) if (!strcmp(R[i].verb, "CHECK") && R[i].st == s->n && !strcmp(R[i].a[0], s->chk[c])) { if (!strcmp(R[i].a[1], "PASS")) { pass = 1; fail = 0; } else { fail = 1; pass = 0; } }
        if (fail) { WHY("check %s FAILED after the last EXIT\n", s->chk[c]); state = "failed"; } else if (!pass && !strcmp(state, "proven")) { WHY("check %s has no PASS row after the last EXIT\n", s->chk[c]); state = "checks-pending"; } else if (!pass) WHY("check %s has no PASS row after the last EXIT\n", s->chk[c]); }
    if (strcmp(state, "proven")) return state;
    if (s->look) { int seen = 0, ok = 0; for (int i = ex + 1; i < nr; i++) if (!strcmp(R[i].verb, "LOOK") && R[i].st == s->n) { seen = 1; char hh[32]; if (file_hash(R[i].a[0], hh, sizeof hh) && !strcmp(hh, R[i].a[1])) ok = 1; else WHY("the picture %s changed or is gone since it was looked at\n", R[i].a[0]); }
        if (!seen) { WHY("no LOOK row: nobody has opened the picture and said what is on it\n"); return "look-pending"; } if (!ok) return "look-stale"; }
    char cur[32]; cur_inputs(s, cur, sizeof cur); if (s->nn && strcmp(cur, R[run].a[1]) != 0 && strcmp(R[run].a[1], "-")) { WHY("an input stage was re-run after this stage ran (inputs %s then, %s now)\n", R[run].a[1], cur); return "stale"; }
    return "proven"; }
static int append(const char *led, const char *verb, int st, const char *args) {
    char ts[32]; const char *e = getenv("PIPE_TS"); snprintf(ts, sizeof ts, "%ld", e ? atol(e) : (long)time(NULL));
    char row[1900]; snprintf(row, sizeof row, "PIPE_ROW | %d | %s | %d | %s | %s", nr + 1, verb, st, args, ts); u64 h = fnv(chain, row);
    FILE *f = fopen(led, "a"); if (!f) return 3; fprintf(f, "%s | h=%016llx\n", row, h); fclose(f); return 0; }
int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "usage: pipe_op <pipe.pdl> <ledger> show|why <n>|verify|add run|exit|check|look ...\n"); return 2; }
    if (!load_pipe(argv[1])) { fprintf(stderr, "pipe_op: no stages in %s\n", argv[1]); return 3; }
    int lr = load_ledger(argv[2]); if (lr) { fprintf(stderr, "pipe_op: ledger tampered\n"); return 40; }
    const char *vb = argv[3];
    if (!strcmp(vb, "verify")) { printf("ok rows=%d\n", nr); return 0; }
    if (!strcmp(vb, "show")) { for (int i = 0; i < ns; i++) printf("%d %s %s\n", S[i].n, S[i].name, derive(&S[i], NULL, 0)); return 0; }
    if (!strcmp(vb, "why") && argc == 5) { Stage *s = stage(atoi(argv[4])); if (!s) return 2; char w[3000]; const char *st = derive(s, w, sizeof w); if (!strcmp(st, "proven")) puts("ok"); else printf("%s\n%s", st, w); return 0; }
    if (!strcmp(vb, "add") && argc >= 6) {
        const char *av = argv[4]; Stage *s = stage(atoi(argv[5])); if (!s) return 2; char args[1700] = "";
        if (!strcmp(av, "run") && argc == 8) { char in[40]; if (!strcmp(argv[7], "auto")) cur_inputs(s, in, sizeof in); else snprintf(in, sizeof in, "%s", argv[7]); snprintf(args, sizeof args, "%s | %s", argv[6], in); return append(argv[2], "RUN", s->n, args); }
        if (!strcmp(av, "exit") && argc == 8) { char ah[40]; if (!strncmp(argv[7], "file:", 5)) { if (!file_hash(argv[7] + 5, ah, sizeof ah)) return 3; } else snprintf(ah, sizeof ah, "%s", argv[7]); snprintf(args, sizeof args, "%d | %s", atoi(argv[6]), ah); return append(argv[2], "EXIT", s->n, args); }
        if (!strcmp(av, "check") && argc == 9) { int ok = 0; for (int c = 0; c < s->nc; c++) if (!strcmp(s->chk[c], argv[6])) ok = 1; if (!ok || (strcmp(argv[7], "PASS") && strcmp(argv[7], "FAIL"))) return 2; snprintf(args, sizeof args, "%s | %s | %s", argv[6], argv[7], argv[8]); return append(argv[2], "CHECK", s->n, args); }
        if (!strcmp(av, "look") && argc >= 9) { char hh[40]; if (!file_hash(argv[6], hh, sizeof hh)) return 3; char what[900] = ""; for (int i = 8; i < argc; i++) { size_t L = strlen(what); snprintf(what + L, sizeof what - L, "%s%s", i > 8 ? " " : "", argv[i]); } for (char *c = what; *c; c++) if (*c == '|') *c = '/';
            snprintf(args, sizeof args, "%s | %s | %s | %s", argv[6], hh, argv[7], what); return append(argv[2], "LOOK", s->n, args); } }
    fprintf(stderr, "usage: pipe_op <pipe.pdl> <ledger> show|why <n>|verify|add run|exit|check|look ...\n"); return 2; }
