/* tmojio_gazette_op <gazette.pdl> <ledger.txt> <blue|orange> <rounds> [rules.pdl ...]
 * Prints the headlines of one FINISHED match: "HEAD | headline | small print", the win line first, then up to RULE events of them.
 * Facts come from the ledger rows (NEW seed, TMOJI, BOOP, HOP, SNACK, SEAT, FLAG); the winner and last round come from the caller (the engine's STATE), so no game rule is repeated here.
 * The rules.pdl files only give the SHOUT words (later files win). Same ledger + same rows = same paper (every pick is a hash of the match seed). Reads only.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o tmojio_gazette_op tmojio_gazette_op.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <ctype.h>

#define MAXR 256
#define MAXU 16
static struct { char when[24], head[120], small[160]; } R[MAXR];
static struct { char when[24]; int n; } K[64];
static int nr, nk;
static int r_events, r_boops, r_popular, r_snacks, r_hops, r_short, r_long;
static const char *ROLE[4] = { "flame", "leaf", "splash", "helper" };
static char SHOUT[4][4][16];
static struct { int team, idx, boops, booped, snacks, hops; } U[MAXU];
static int nu;
typedef struct { const char *kind, *word; int who, whom, n; } Ev;

static int split(char *s, char **f, int max) { int n = 0; s[strcspn(s, "\r\n")] = 0; while (n < max) { f[n++] = s; char *p = strstr(s, " | "); if (!p) break; *p = 0; s = p + 3; } return n; }
static uint64_t mix(uint64_t z) { z += 0x9e3779b97f4a7c15ULL; z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL; z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL; return z ^ (z >> 31); }
static uint64_t seed;
static unsigned pick(const char *key, int salt, int n) { uint64_t h = mix(seed + (uint64_t)salt); for (const char *c = key; *c; c++) h = mix(h ^ (unsigned char)*c); return n > 0 ? (unsigned)(h % (uint64_t)n) : 0; }
static int role_no(const char *s) { for (int i = 0; i < 4; i++) if (!strcmp(s, ROLE[i])) return i; return -1; }
static int unit(int i) { return i >= 0 && i < nu; }

static void read_words(const char *path) {
    FILE *f = fopen(path, "r"); if (!f) { fprintf(stderr, "tmojio_gazette_op: cannot read %s\n", path); exit(2); }
    char ln[400], *fl[4];
    while (fgets(ln, sizeof ln, f)) { if (ln[0] == '#') continue; int n = split(ln, fl, 4);
        if (n == 4 && !strcmp(fl[0], "HEAD") && nr < MAXR) { snprintf(R[nr].when, sizeof R[nr].when, "%s", fl[1]); snprintf(R[nr].head, sizeof R[nr].head, "%s", fl[2]); snprintf(R[nr].small, sizeof R[nr].small, "%s", fl[3]); nr++; }
        else if (n == 3 && !strcmp(fl[0], "RANK") && nk < 64) { snprintf(K[nk].when, sizeof K[nk].when, "%s", fl[1]); K[nk].n = atoi(fl[2]); nk++; }
        else if (n == 3 && !strcmp(fl[0], "RULE")) { int v = atoi(fl[2]); const char *k = fl[1];
            if (!strcmp(k, "events")) r_events = v; else if (!strcmp(k, "many_boops")) r_boops = v; else if (!strcmp(k, "popular")) r_popular = v; else if (!strcmp(k, "many_snacks")) r_snacks = v; else if (!strcmp(k, "many_hops")) r_hops = v; else if (!strcmp(k, "short")) r_short = v; else if (!strcmp(k, "long")) r_long = v; } }
    fclose(f);
}
static void read_shouts(const char *path) {
    FILE *f = fopen(path, "r"); if (!f) return; char ln[256], *fl[4];
    while (fgets(ln, sizeof ln, f)) { if (ln[0] == '#' || split(ln, fl, 4) != 4 || strcmp(fl[0], "SHOUT")) continue; int a = role_no(fl[1]), t = role_no(fl[2]); if (a >= 0 && t >= 0) snprintf(SHOUT[a][t], sizeof SHOUT[a][t], "%s", fl[3]); }
    fclose(f);
}
static void name(char *o, size_t cap, int i) { if (unit(i)) snprintf(o, cap, "%s %s", U[i].team ? "Buddy's" : "Your", ROLE[U[i].idx & 3]); else o[0] = 0; }
static void fill(const char *in, const Ev *e, int rounds, char *o, size_t cap) {
    size_t n = 0; o[0] = 0;
    while (*in && n + 1 < cap) { char v[48]; int used = 0;
        if (!strncmp(in, "{who}", 5)) { name(v, sizeof v, e->who); used = 5; } else if (!strncmp(in, "{whom}", 6)) { name(v, sizeof v, e->whom); used = 6; }
        else if (!strncmp(in, "{n}", 3)) { snprintf(v, sizeof v, "%d", e->n); used = 3; } else if (!strncmp(in, "{rounds}", 8)) { snprintf(v, sizeof v, "%d", rounds); used = 8; }
        else if (!strncmp(in, "{shout}", 7)) { snprintf(v, sizeof v, "%s", e->word ? e->word : ""); v[strcspn(v, "!")] = 0; used = 7; }
        if (used) { n += (size_t)snprintf(o + n, cap - n, "%s", v); if (n >= cap) n = cap - 1; in += used; } else { o[n++] = *in++; o[n] = 0; } }
}
/* one row for any of the `when`s, picked by the seed; 0 = no row has any of them */
static int say(const Ev *e, const char *also, int rounds) {
    int c[MAXR], n = 0; for (int i = 0; i < nr; i++) if (!strcmp(R[i].when, e->kind) || (also && !strcmp(R[i].when, also))) c[n++] = i;
    if (!n) return 0;
    int r = c[pick(e->kind, 1, n)]; char h[200], s[240]; fill(R[r].head, e, rounds, h, sizeof h); fill(R[r].small, e, rounds, s, sizeof s);
    for (char *p = h; *p; p++) *p = (char)toupper((unsigned char)*p);
    printf("HEAD | %s | %s\n", h, s); return 1;
}
static int rank_of(const char *k) { for (int i = 0; i < nk; i++) if (!strcmp(K[i].when, k)) return K[i].n; return -1; }

int main(int argc, char **argv) {
    if (argc < 5 || (strcmp(argv[3], "blue") && strcmp(argv[3], "orange"))) { fprintf(stderr, "usage: tmojio_gazette_op <gazette.pdl> <ledger.txt> <blue|orange> <rounds> [rules.pdl ...]\n"); return 2; }
    read_words(argv[1]); for (int i = 5; i < argc; i++) read_shouts(argv[i]); int rounds = atoi(argv[4]), orange = argv[3][0] == 'o';
    FILE *f = fopen(argv[2], "r"); if (!f) { fprintf(stderr, "tmojio_gazette_op: no ledger\n"); return 2; }
    static struct { int a, t, d, left; } B[2048]; static int SN[2048]; int nb = 0, ns = 0, autoed = 0, flagged = 0, ended_on_nap = 0; char ln[256], *fl[12];
    while (fgets(ln, sizeof ln, f)) { if (ln[0] == '#') continue; int n = split(ln, fl, 12); if (n < 2) continue; const char *k = fl[0];
        if ((!strcmp(k, "NEW") || !strcmp(k, "NEWB")) && n > 2) seed = (uint64_t)atol(fl[2]);
        else if (!strcmp(k, "NUM") || !strcmp(k, "MAP")) continue;
        else if (!strcmp(k, "TMOJI") && n > 6 && nu < MAXU) { U[nu].team = atoi(fl[5]) != 0; U[nu].idx = atoi(fl[6]) & 3; nu++; continue; }
        if (!strcmp(k, "BOOP") && n > 5 && nb < 2048) { B[nb].a = atoi(fl[2]); B[nb].t = atoi(fl[3]); B[nb].d = atoi(fl[4]); B[nb].left = atoi(fl[5]); if (unit(B[nb].a) && unit(B[nb].t)) { U[B[nb].a].boops++; U[B[nb].t].booped++; nb++; } }
        else if (!strcmp(k, "SNACK") && n > 2 && ns < 2048) { int i = atoi(fl[2]); if (unit(i)) { U[i].snacks++; SN[ns++] = i; } }
        else if (!strcmp(k, "HOP") && n > 2) { int i = atoi(fl[2]); if (unit(i)) U[i].hops++; }
        else if (!strcmp(k, "SEAT") && n > 2 && atoi(fl[2])) autoed = 1;
        else if (!strcmp(k, "FLAG")) flagged = 1;
        ended_on_nap = !strcmp(k, "BOOP") && n > 5 && !atoi(fl[5]); }
    fclose(f);

    Ev win = { orange ? "win_orange" : "win_blue", NULL, -1, -1, 0 };
    say(&win, ended_on_nap ? (orange ? "win_orange_nap" : "win_blue_nap") : NULL, rounds);

    Ev ev[24]; int rk[24], ne = 0;
#define ADD(kind_, rankas, word_, who_, whom_, n_) do { int q = rank_of(rankas); if (q >= 0 && ne < 24) { ev[ne] = (Ev){ kind_, word_, who_, whom_, n_ }; rk[ne++] = q; } } while (0)
    int c[2048], n;
#define AMONG(count, cond) do { n = 0; for (int i = 0; i < (count); i++) if (cond) c[n++] = i; } while (0)
#define ONE(key) c[pick(key, 2, n)]
    if (flagged) ADD("flag", "flag", NULL, -1, -1, 0);
    if (autoed) ADD("auto", "auto", NULL, -1, -1, 0);
    if (rounds <= r_short) ADD("short", "short", NULL, -1, -1, 0);
    if (rounds >= r_long) ADD("long", "long", NULL, -1, -1, 0);
    if (nu) {
        if (nb) ADD("first_boop", "first_boop", NULL, B[0].a, B[0].t, 0);
        AMONG(nb, !B[i].left); if (n) { int i = ONE("nap"); ADD("nap", "nap", NULL, B[i].a, B[i].t, 0); }
        AMONG(nb, !B[i].left && U[B[i].a].idx == 3); if (n) { int i = ONE("helper_nap"); ADD("helper_nap", "helper_nap", NULL, B[i].a, B[i].t, 0); }
        AMONG(nb, B[i].d > 1 && *SHOUT[U[B[i].a].idx][U[B[i].t].idx]); if (n) { int i = ONE("shout"); const char *w = SHOUT[U[B[i].a].idx][U[B[i].t].idx]; ADD("shout", "shout", w, B[i].a, B[i].t, 0); }
        AMONG(nb, B[i].d > 1); if (!n) ADD("quiet", "quiet", NULL, -1, -1, 0);
        AMONG(nu, U[i].boops >= r_boops); if (n) { int i = ONE("many_boops"); ADD("many_boops", "many_boops", NULL, i, -1, U[i].boops); }
        AMONG(nu, U[i].booped >= r_popular); if (n) { int i = ONE("popular"); ADD("popular", "popular", NULL, -1, i, U[i].booped); }
        AMONG(nu, !U[i].booped); if (n) { int i = ONE("untouched"); ADD("untouched", "untouched", NULL, i, -1, 0); }
        AMONG(nu, U[i].snacks >= r_snacks); if (n) { int i = ONE("many_snacks"); ADD("many_snacks", "many_snacks", NULL, i, -1, U[i].snacks); }
        else if (ns) ADD("snack", "snack", NULL, SN[pick("snack", 2, ns)], -1, 0);
        AMONG(nu, !U[i].hops); if (n) { int i = ONE("never_moved"); ADD("never_moved", "never_moved", NULL, i, -1, 0); }
        AMONG(nu, U[i].hops >= r_hops); if (n) { int i = ONE("many_hops"); ADD("many_hops", "many_hops", NULL, i, -1, U[i].hops); }
    }
    int printed = 0, used[24] = { 0 };
    while (printed < r_events) { int best = -1; for (int i = 0; i < ne; i++) if (!used[i] && (best < 0 || rk[i] < rk[best] || (rk[i] == rk[best] && pick(ev[i].kind, 3, 1000000) < pick(ev[best].kind, 3, 1000000)))) best = i;
        if (best < 0) break;
        used[best] = 1; printed += say(&ev[best], !strcmp(ev[best].kind, "shout") ? ev[best].word : NULL, rounds); }
    if (!printed && r_events > 0) { Ev fl_ = { "filler", NULL, -1, -1, 0 }; say(&fl_, NULL, rounds); }
    return 0;
}
