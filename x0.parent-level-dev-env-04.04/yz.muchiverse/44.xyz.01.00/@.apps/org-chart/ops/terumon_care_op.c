/* terumon_care_op <care.pdl> <terumon.pdl> <ledger> status|step|feed|clean|train|reuse [actor]
 * reuse = a script the pet composted ran again (the best XP, reuse_xp). Old rows are kept in <ledger>.archive before the ledger is shortened.
 * The ledger is the only state: rows "epoch|actor|verb" (and one "carry|h|w|xp" row after compaction); everything else is derived by replay.
 * step = one autonomous turn: needs grow, then the keeper's WHEN/ELSE state machine does ONE action. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef struct { long h, w, xp; } S;
typedef struct { char need[12]; long at; char act[8]; } W;
static long hps, wps, fd, cd, txp, th, neg, xpl, maxr, tkx, rxp;
static W when[16]; static int nwhen; static char elseact[8] = "train";

static long cap(long v, long hi) { return v < 0 ? 0 : v > hi ? hi : v; }

static int apply(S *s, const char *verb) {
    if (!strcmp(verb, "tick")) { s->h = cap(s->h + hps, neg); s->w = cap(s->w + wps, neg); }
    else if (!strcmp(verb, "feed")) s->h = cap(s->h - fd, neg);
    else if (!strcmp(verb, "clean")) s->w = cap(s->w - cd, neg);
    else if (!strcmp(verb, "pass")) s->xp += tkx;
    else if (!strcmp(verb, "reuse")) s->xp += rxp;
    else if (!strcmp(verb, "train")) { if (s->h < neg && s->w < neg) { s->xp += txp; s->h = cap(s->h + th, neg); } }
    else return 0;
    return 1;
}

static int rules(const char *path) {
    FILE *f = fopen(path, "r"); char l[256], k[32], a[8]; long v; int got = 0;
    if (!f) return 0;
    while (fgets(l, sizeof l, f)) {
        if (sscanf(l, "RULE | %31s | %ld", k, &v) == 2) {
            long *d = !strcmp(k, "hunger_per_step") ? &hps : !strcmp(k, "waste_per_step") ? &wps : !strcmp(k, "feed_drop") ? &fd : !strcmp(k, "clean_drop") ? &cd :
                      !strcmp(k, "train_xp") ? &txp : !strcmp(k, "train_hunger") ? &th : !strcmp(k, "neglect_at") ? &neg : !strcmp(k, "xp_per_level") ? &xpl : !strcmp(k, "max_rows") ? &maxr : !strcmp(k, "task_xp") ? &tkx : !strcmp(k, "reuse_xp") ? &rxp : NULL;
            if (d) { *d = v; got++; }
        } else if (nwhen < 16 && sscanf(l, "WHEN | %11s | %ld | %7s", when[nwhen].need, &when[nwhen].at, when[nwhen].act) == 3) nwhen++;
        else if (sscanf(l, "ELSE | %7s", a) == 1) snprintf(elseact, sizeof elseact, "%s", a);
    }
    fclose(f);
    return got == 11 && xpl > 0 && neg > 0 && maxr > 1;
}

static const char *choose(const S *s) {
    for (int i = 0; i < nwhen; i++) if ((!strcmp(when[i].need, "waste") ? s->w : s->h) >= when[i].at) return when[i].act;
    return elseact;
}

static void stage(const char *path, long level, char *out, size_t n) {
    FILE *f = fopen(path, "r"); char l[256], id[16], name[32]; long min, pct, best = 0;
    snprintf(out, n, "?");
    if (!f) return;
    while (fgets(l, sizeof l, f))
        if (sscanf(l, "STAGE | %15s | %ld | %ld | %31s", id, &min, &pct, name) == 4 && level >= min && min >= best) { best = min; snprintf(out, n, "%s", name); }
    fclose(f);
}

int main(int argc, char **argv) {
    if (argc < 5) { fprintf(stderr, "usage: terumon_care_op <care.pdl> <terumon.pdl> <ledger> status|step|feed|clean|train [actor]\n"); return 2; }
    const char *verb = argv[4], *actor = argc > 5 ? argv[5] : "keeper";
    int step = !strcmp(verb, "step"), act = !strcmp(verb, "feed") || !strcmp(verb, "clean") || !strcmp(verb, "train") || !strcmp(verb, "reuse");
    if (!step && !act && strcmp(verb, "status")) return 2;
    if (strpbrk(actor, "|\n")) return 2;
    if (!rules(argv[1])) { fprintf(stderr, "terumon_care_op: bad rules\n"); return 3; }
    S s = {0, 0, 0}; long rows = 0; char l[160], who[64], v[16];
    FILE *f = fopen(argv[3], "r");
    if (f) {
        while (fgets(l, sizeof l, f)) {
            long e, h, w, x;
            if (sscanf(l, "carry|%ld|%ld|%ld", &h, &w, &x) == 3) { s.h = h; s.w = w; s.xp = x; }
            else if (sscanf(l, "%ld|%63[^|]|%15s", &e, who, v) == 3) apply(&s, v);
            rows++;
        }
        fclose(f);
    }
    const char *did = "-";
    if (step || act) {
        f = fopen(argv[3], "a");
        if (!f) return 4;
        long now = (long)time(NULL);
        if (step) { apply(&s, "tick"); fprintf(f, "%ld|world|tick\n", now); rows++; did = choose(&s); actor = argc > 5 ? argv[5] : "keeper"; }
        else did = verb;
        if (!apply(&s, did)) { fclose(f); return 3; }
        fprintf(f, "%ld|%s|%s\n", now, actor, did); rows++;
        fclose(f);
        if (rows > maxr) {
            char ar[1100], row[160]; snprintf(ar, sizeof ar, "%s.archive", argv[3]);   /* golden rule: never just trim */
            FILE *in = fopen(argv[3], "r"), *k = fopen(ar, "a"); int kept = in && k;
            while (kept && fgets(row, sizeof row, in)) if (strncmp(row, "carry|", 6)) fputs(row, k);
            if (in) fclose(in);
            if (k && fclose(k)) kept = 0;
            char tmp[1100]; snprintf(tmp, sizeof tmp, "%s.tmp", argv[3]);
            f = kept ? fopen(tmp, "w") : NULL;
            if (f) { fprintf(f, "carry|%ld|%ld|%ld\n", s.h, s.w, s.xp); fclose(f); rename(tmp, argv[3]); }
        }
    }
    long level = 1 + s.xp / xpl; char st[32]; stage(argv[2], level, st, sizeof st);
    printf("level=%ld stage=%s xp=%ld hunger=%ld waste=%ld did=%s wants=%s\n", level, st, s.xp, s.h, s.w, did, choose(&s));
    return 0;
}
