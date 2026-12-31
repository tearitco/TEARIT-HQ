/* dsr_player_op - robot players at this desk (2026-12-29): the house's player_core.c with this game's buttons, facts and rules.
 * They press the same verbs the buttons press, dsr_op's own code, on a copy of the game in a scratch folder. The owner's state/ is never touched.
 *   dsr_player_op league <dsr folder> <scratch> <log> <first seed> <games> <months> <cash in dollars> <robot,robot,...>
 *         1 robot = one person against the computer players; 2 to 5 = people at one desk who take turns. Each round every robot has one turn, then a month passes.
 *         After every press the rules are checked (dsr_rules_check.h); at the end of a game the whole ledger is read again and must give the same game.
 *   dsr_player_op market <dsr folder> <scratch> <log> <first seed> <games> <months> 0 nobody
 *         nobody plays; measures how prices move, to set beside the reference game (dsr_player_market.h);
 *   dsr_player_op tune <dsr folder> <scratch> <log> <first seed> <games> <months> <cash> <robot> <rounds>
 *         changes one weight at a time and keeps the change only if the robot does better over the same games AND over other games it was not tuned on;
 *         writes players/<robot>.new.pdl in the scratch folder. Nobody's robot is changed by it: copying it over is a person's or an agent's decision.
 *   dsr_player_op relay <dsr folder> <desk folder of a TEST house> <log> <first seed> 1 <months> <cash> <robot> <test house>
 *         the same game through the real window: lays the game out, prints READY, waits for the desk to be opened, then clicks and types through the house relay.
 *         The last line has the game's digest: `league` with the same seed and robot must print the same one. The month is stepped by the table, not by a button.
 * Log rows: MOVE|robot|move|score|ok or why    BREAK|seed|month|robot|move|the rule    GAME|seed|months|robot=worth in cents,...    CHAIN|name|tried|done|failed    WHY|name|times|words
 *         GAIN|move|times|mean percent of worth gained with no time passing|the most|where: a kind of move that always gains is a hole in the game
 * Exit 1 if a rule was broken. */
#include <dirent.h>
#include <time.h>      /* system headers first: the program text included below uses the names time and clock */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#define DSR_RESUME
const char *dsr_resume_pkg = "";
static int pl_quiet(void) { return 0; }
/* The ledger is opened once and kept open: a virus scanner reads a changed file again at every opening, 10 ms a press. Same file, same rows */
static FILE *pl_led; static char pl_ledpath[600];
static FILE *pl_open(const char *p, const char *m) { if (!pl_led || strcmp(p, pl_ledpath)) return fopen(p, m); fflush(pl_led); fseek(pl_led, 0, m[0] == 'a' ? SEEK_END : SEEK_SET); return pl_led; }
static int pl_close(FILE *f) { return f && f == pl_led ? fflush(f) : fclose(f); }
#define fopen pl_open
#define fclose pl_close
#define fprintf(f, ...) ((f) == stderr ? pl_quiet() : (fprintf)(f, __VA_ARGS__))      /* a refusal is read from the ledger, not from the screen */
#define main dsr_op_main
#include "dsr_op.c"
#undef main
#undef fprintf
#define PL_WORTH      /* dsr only: the seat's net worth, written beside each recorded choice */
static long long pl_worth(void);
#include "../../../&.widgits/_shared-lib/player_core.c"
#include "dsr_rules_check.h"
#include "dsr_player_legal.h"
#undef fopen
#undef fclose
#include "dsr_relay.h"
#define fopen pl_open
#define fclose pl_close

static Dsr G; static char pg[512], src[512], ledger[600]; static int pl_seatno, breaks, nrob; static long long seedno; static long presses;
static const char *pl_who = "";
static void pl_break(const char *what) { breaks++; if (pl_log) { fprintf(pl_log, "BREAK|%lld|%lld|%s|%s|%s\n", seedno, G.month, pl_who, pl_move, what); fflush(pl_log); } printf("BREAK seed %lld month %lld %s: %s: %s\n", seedno, G.month, pl_who, pl_move, what); }
static void pl_see(void) { char t[300]; if (!dsr_load(pg, &G)) { pl_break("#41 the game cannot be read"); return; } static int last; int now = dsr_check(&G, t, sizeof t); if (now && now != last) pl_break(t); last = now; }
static int hands, relay, rl_rc, presslog;      /* hands: 1 = the robot uses the real window */
/* what a press did to the presser's worth while no time passed: a kind of move that always gains is a hole in the game, not skill */
static struct { char name[24]; long n; double sum, max; char at[60]; } gk[80]; static int ngk;
static void pl_gain(long long was, long long now) {
    if (was <= 0) return; char nm[24]; snprintf(nm, sizeof nm, "%.*s", (int)strcspn(pl_move, " "), pl_move); int k = 0; while (k < ngk && strcmp(gk[k].name, nm)) k++; if (k == ngk) { if (ngk == 80) return; snprintf(gk[ngk++].name, 24, "%s", nm); }
    double pc = (double)(now - was) * 100 / (double)was; gk[k].n++; gk[k].sum += pc; if (pc > gk[k].max) { gk[k].max = pc; snprintf(gk[k].at, sizeof gk[k].at, "%s seed %lld month %lld", pl_who, seedno, G.month); } }
static int pl_press(const char *verb, const char *typed) { const char *a[6] = {"dsr_op", verb, pg, "house", typed ? typed : "", 0}; long long was = dsr_worth(&G), t = G.month * 30 + G.day; int seat = G.seat; presses++; int rc = rl_rc = hands ? rl_press(verb, typed) : dsr_op_main(5, (char **)a); pl_see(); if (pl_log && presslog) fprintf(pl_log, "PRESS|%s|%s|%d\n", verb, typed ? typed : "", rc), fflush(pl_log); if (G.month * 30 + G.day == t && G.seat == seat && dsr_worth(&G) != was) pl_gain(was, dsr_worth(&G)); return rc; }
static void pl_why(char *out, size_t n) { snprintf(out, n, "%s", hands && rl_rc ? rl_no : G.why); }
static int pl_mine(void) { return !dsr_gameover(&G) && G.seat == pl_seatno && (!G.out || nrob > 1); }
static long long pl_worth(void) { return nrob > 1 ? dsr_worthof(&G, pl_seatno) : dsr_worth(&G); }
/* what a person at the desk can see about the market and their own position, the same for every move of a turn */
static void dsr_position(const Dsr *d) {
    static Dsr t; t = *d; long long worth = dsr_worth(d), base = worth > 100 ? worth : 100, due = dsr_incometax(&t) - d->prepaid;      /* a copy: the tax sum writes to what it reads */
    snprintf(pl_facts, sizeof pl_facts, " ; s_month=%lld ; s_mood=%lld ; s_growth=%lld ; s_rate=%lld ; s_yield=%lld ; s_cash=%lld ; s_debt=%lld ; s_held=%d ; s_worth=%d ; s_tax=%lld",
             (long long)d->month, (long long)(d->mkmood - 1000) / 10, (long long)d->growth / 100, (long long)d->rate / 10, (long long)dsr_longy(d) / 10, (long long)(100 * d->cash / base), (long long)(100 * d->debt / base),
             dsr_nstocks(d, -1), (int)(10 * log2((double)base / 1000000.0)), (long long)(due > 0 ? 100 * due / base : 0)); }
static int pl_legal(void) { if (G.out) return 0; dsr_position(&G); return dsr_legal_moves(&G); }
static int pl_must(char *out, size_t n) {
    if (G.hold || G.report[0]) { snprintf(out, n, "notice"); return 1; }
    if (G.out) return 0;
    if (G.mcall == 1) { snprintf(out, n, "margin"); return 1; }
    if (G.bid_co && !G.bid_vote) { snprintf(out, n, "voteno"); return 1; }
    return 0; }
static long pl_mark(void) { FILE *f = fopen(ledger, "rb"); if (!f) return 0; fseek(f, 0, SEEK_END); long n = ftell(f); fclose(f); return n; }
static int pl_wrote(long mark, const char *start) { FILE *f = fopen(ledger, "rb"); char ln[512]; int hit = 0; if (!f) return 0; fseek(f, mark, SEEK_SET); while (!hit && fgets(ln, sizeof ln, f)) hit = !strncmp(ln, start, strlen(start)); fclose(f); return hit; }

static void dir(const char *p) {
#ifdef _WIN32
    _mkdir(p);
#else
    mkdir(p, 0755);
#endif
}
/* a copy of the game's data; the world is the seed's, so a game can be played again */
static void lay_table(long long seed) {
    char a[1200], b[1200], ln[512]; snprintf(b, sizeof b, "%s/state", pg); dir(pg); dir(b); snprintf(ledger, sizeof ledger, "%s/ledger.txt", b); if (pl_led) { FILE *was = pl_led; pl_led = 0; fclose(was); } remove(ledger); snprintf(pl_ledpath, sizeof pl_ledpath, "%s", ledger); pl_led = (fopen)(ledger, "w+b"); snprintf(b, sizeof b, "%s/state/saves/current", pg); remove(b); dsr_keptat = 0;
    static int copied; if (!copied++) { const char *const f[] = {"events.pdl", "universe.pdl", "help.pdl"}; for (int i = 0; i < 3; i++) { snprintf(a, sizeof a, "%s/%s", src, f[i]); snprintf(b, sizeof b, "%s/%s", pg, f[i]); copy_file(a, b); }
        snprintf(b, sizeof b, "%s/companies", pg); dir(b); snprintf(a, sizeof a, "%s/companies", src); DIR *d = opendir(a); struct dirent *e; while (d && (e = readdir(d))) if (e->d_name[0] != '.') { snprintf(b, sizeof b, "%s/companies/%.200s", pg, e->d_name); dir(b); snprintf(a, sizeof a, "%s/companies/%.200s/state.txt", src, e->d_name); snprintf(b, sizeof b, "%s/companies/%.200s/state.txt", pg, e->d_name); copy_file(a, b); } if (d) closedir(d); }
    snprintf(a, sizeof a, "%s/companies.pdl", src); snprintf(b, sizeof b, "%s/companies.pdl", pg); FILE *i = fopen(a, "r"), *o = fopen(b, "w");
    while (i && o && fgets(ln, sizeof ln, i)) if (!strncmp(ln, "SEED |", 6)) fprintf(o, "SEED | %lld\n", seed * 7919 + 13); else if (!strncmp(ln, "RANDOM |", 8)) fputs("RANDOM | 0\n", o); else fputs(ln, o);
    if (i) fclose(i); if (o) fclose(o); }
/* one game; worth[] gets each robot's end, -1 = broke */
static void play(long long seed, int months, long long cash, PlMind *mind, int n, long long *worth, const char *pers) {
    char v[40]; seedno = seed; lay_table(seed); pl_who = "setup"; snprintf(pl_move, sizeof pl_move, "setup"); pl_seatno = 0; dsr_load(pg, &G);
    snprintf(v, sizeof v, "%lld", cash); if (cash) pl_press("tsucash", v);
    if (n > 1) { for (int k = 1; k < n; k++) pl_press("setup-people", 0); for (int k = 0; k < n; k++) { snprintf(v, sizeof v, "tname%d", k + 1); pl_press(v, mind[k].name); } snprintf(v, sizeof v, "%d", n < 5 ? 1 : 0); if (n < 5) pl_press("tsubots", v); }
    pl_press("new", 0); pl_press("report-off", 0);
    if (relay) { printf("READY\n"); fflush(stdout); time_t t0 = time(0); while (time(0) - t0 < 60 && !(shown(find_pid("dsr.xhtpm")))) ms(300); ms(4000); if (!shown(find_pid("dsr.xhtpm"))) { printf("no desk window came\n"); exit(2); } hands = 1; }      /* the desk is opened on the game that was just laid out */
    for (int m = 0; m < months && !dsr_gameover(&G); m++) {
        for (int k = 0; k < n && !dsr_gameover(&G); k++) {
            if (n > 1 && G.seat != k) { if (dsr_outof(&G, k)) continue; pl_who = "table"; snprintf(pl_move, sizeof pl_move, "seat %d expected, %d sits", k + 1, G.seat + 1); int alive = 0; for (int j = 0; j < n; j++) alive += !dsr_outof(&G, j); if (alive > 1 && k < G.seat) continue; if (alive > 0 && G.seat != k) { continue; } }
            char f[900]; snprintf(f, sizeof f, "%s/%s.pdl", pers, mind[k].name); pl_netload(pers, mind[k].name); if (load_weights(f) || !pers_known(mind[k].name)) { printf("no robot %s\n", mind[k].name); exit(2); }
            pl_seatno = k; pl_who = mind[k].name; pl_turn(&mind[k], mind[k].name, (unsigned long long)(seed * 1000003 + m * 101 + k)); }
        int was = hands; hands = 0; pl_who = "table"; snprintf(pl_move, sizeof pl_move, "month"); if (G.hold || G.report[0]) pl_press("report-off", 0); if (!dsr_gameover(&G)) pl_press("month", 0); hands = was; }
    static Dsr full; dsr_resume_off = 1; dsr_load(pg, &full); dsr_resume_off = 0; if (dsr_digest(&full) != dsr_digest(&G)) pl_break("#70 the ledger read from the start gives another game");
    for (int k = 0; k < n; k++) worth[k] = n > 1 ? (dsr_outof(&G, k) ? -1 : dsr_worthof(&G, k)) : G.out ? -1 : dsr_worth(&G);
    if (pl_log) { fprintf(pl_log, "GAME|%lld|%lld|", seed, G.month); for (int k = 0; k < n; k++) fprintf(pl_log, "%s%s=%lld", k ? "," : "", mind[k].name, worth[k]); fprintf(pl_log, "\n"); fflush(pl_log); } }
/* growth a year in tenths of a percent; broke counts as -1000 */
static double growth(long long end, long long begun, int months) { return end <= 0 || begun <= 0 ? -1000 : (pow((double)end / (double)begun, 12.0 / months) - 1) * 1000; }

static int by_growth(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return x < y ? -1 : x > y; }
static double median(double *v, int n) { if (!n) return 0; qsort(v, (size_t)n, sizeof *v, by_growth); return n % 2 ? v[n / 2] : (v[n / 2 - 1] + v[n / 2]) / 2; }
#include "dsr_player_market.h"
int main(int argc, char **argv) {
    if (argc < 10) { printf("usage: see the top of dsr_player_op.c\n"); return 2; }
    if (!strcmp(argv[1], "market")) { snprintf(src, sizeof src, "%s", argv[2]); snprintf(pg, sizeof pg, "%s", argv[3]); dir(pg); dsr_resume_pkg = pg; pl_log = fopen(argv[4], "w"); return market(atoi(argv[5]), atoi(argv[6]), atoi(argv[7])); }
    int tune = !strcmp(argv[1], "tune"); if (!strcmp(argv[1], "relay")) { relay = 1; snprintf(house, sizeof house, "%s", argv[10]); snprintf(pkg, sizeof pkg, "%s", argv[3]); } presslog = relay || getenv("PL_PRESSES") != 0; snprintf(src, sizeof src, "%s", argv[2]); snprintf(pg, sizeof pg, "%s", argv[3]); dsr_resume_pkg = pg; long long s0 = atoll(argv[5]), cash = atoll(argv[8]); int games = atoi(argv[6]), months = atoi(argv[7]);
    char f[900], pers[700]; snprintf(f, sizeof f, "%s/players.pdl", src); snprintf(pers, sizeof pers, "%s/players", src); if (!pl_load(f) || months < 1 || games < 1) return 2;
    static PlMind mind[DSR_SEATS]; long long worth[DSR_SEATS], begun = cash ? cash * 100 : 1000000; clock_t t0 = clock();
    if (!tune) {
        char list[200]; snprintf(list, sizeof list, "%s", argv[9]); for (char *p = strtok(list, ","); p && nrob < DSR_SEATS; p = strtok(0, ",")) snprintf(mind[nrob++].name, 24, "%s", p);
        pl_log = fopen(argv[4], "w"); static double g[DSR_SEATS][4096]; static int broke[DSR_SEATS], won[DSR_SEATS]; if (games > 4096) games = 4096;
        for (int i = 0; i < games; i++) { static PlMind seat[DSR_SEATS]; int at[DSR_SEATS]; for (int k = 0; k < nrob; k++) { at[k] = (k + i) % nrob; memset(&seat[k], 0, sizeof seat[k]); snprintf(seat[k].name, 24, "%s", mind[at[k]].name); }      /* everybody sits first in turn */
            play(s0 + i, months, cash, seat, nrob, worth, pers); int top = 0; for (int k = 0; k < nrob; k++) { g[at[k]][i] = growth(worth[k], begun, months); broke[at[k]] += worth[k] < 0; mind[at[k]].moves += seat[k].moves; mind[at[k]].fails += seat[k].fails; if (worth[k] > worth[top]) top = k; } won[at[top]]++; }
        printf("%-9s %9s %5s %6s %7s %7s   (%d games of %d months, %ld presses, %ld s)\n", "robot", "median/yr", "won", "broke", "moves", "refused", games, months, presses, (long)((clock() - t0) / CLOCKS_PER_SEC));
        for (int k = 0; k < nrob; k++) { double m = median(g[k], games) / 10; printf("%-9s %8.1f%% %5d %6d %7ld %7ld\n", mind[k].name, m, won[k], broke[k], mind[k].moves, mind[k].fails); if (pl_log) fprintf(pl_log, "ROBOT|%s|%.1f|%d|%d|%ld|%ld\n", mind[k].name, m, won[k], broke[k], mind[k].moves, mind[k].fails); }
        for (int c = 0; c < pl_nchain; c++) if (pl_chain[c].tried && pl_log) { fprintf(pl_log, "CHAIN|%s|%ld|%ld|%ld\n", pl_chain[c].name, pl_chain[c].tried, pl_chain[c].done, pl_chain[c].failed); for (int k = 0; k < 4; k++) if (pl_chain[c].whyn[k]) fprintf(pl_log, "WHY|%s|%ld|%s\n", pl_chain[c].name, pl_chain[c].whyn[k], pl_chain[c].why[k]); }
        for (int k = 0; k < ngk; k++) if (pl_log) fprintf(pl_log, "GAIN|%s|%ld|%.2f|%.1f|%s\n", gk[k].name, gk[k].n, gk[k].sum / gk[k].n, gk[k].max, gk[k].at);
        printf("digest %016llx  clicks %ld  waited %ld s\n", dsr_digest(&G), rl_clicks, rl_wait_ms / 1000);
        printf("rules broken: %d\n", breaks); if (pl_log) fclose(pl_log); return breaks != 0; }
    /* tune: one weight at a time, on games nobody else sees, and checked on others */
    static struct { char f[40]; long long w; } wt[MAX_WEIGHTS]; int nw = 0, rounds = argc > 10 ? atoi(argv[10]) : 20, kept = 0; char ln[300], who[24], own[700]; snprintf(who, sizeof who, "%s", argv[9]);
    snprintf(f, sizeof f, "%s/%s.pdl", pers, who); FILE *i = fopen(f, "r"); char head[300] = ""; if (!i) { printf("no robot %s\n", who); return 2; }
    while (fgets(ln, sizeof ln, i)) { char p[40], w[40]; long long v; if (ln[0] == '#' && !head[0]) snprintf(head, sizeof head, "%s", ln); if (nw < MAX_WEIGHTS && sscanf(ln, "WEIGHT | %39[^ |] | %39[^ |] | %lld", p, w, &v) == 3) { snprintf(wt[nw].f, 40, "%s", w); wt[nw++].w = v; } } fclose(i);
    dir(pg); snprintf(own, sizeof own, "%s/robots", pg); dir(own); pl_log = fopen(argv[4], "w"); double best[2] = {0, 0}; unsigned long long r = 88172645463325252ULL + (unsigned long long)s0;
    for (int t = 0; t <= rounds && nw; t++) {
        int k = 0; long long was = 0; if (t) { r = dsr_mix(r + (unsigned long long)t); k = (int)(r % (unsigned long long)nw); was = wt[k].w; int up = (int)(r >> 20 & 1); long long by = llabs(was) / 2 > 1 ? llabs(was) / 2 : 1; if (r >> 24 & 1) by = by / 2 > 1 ? by / 2 : 1; wt[k].w += up ? by : -by; }
        snprintf(f, sizeof f, "%s/%s.pdl", own, who); FILE *o = fopen(f, "w"); if (!o) return 2; fputs(head, o); for (int j = 0; j < nw; j++) fprintf(o, "WEIGHT | %s | %s | %lld\n", who, wt[j].f, wt[j].w); fclose(o);
        double got[2] = {0, 0}; for (int half = 0; half < 2; half++) { if (half && t && got[0] <= best[0]) break;
            for (int j = 0; j < games; j++) { memset(&mind[0], 0, sizeof mind[0]); snprintf(mind[0].name, 24, "%s", who); play(s0 + half * 50000 + j, months, cash, mind, 1, worth, own); got[half] += growth(worth[0], begun, months) / 10 / games; } }
        int ok = !t || (got[0] > best[0] && got[1] >= best[1]); if (ok) { best[0] = got[0]; best[1] = got[1]; if (t) kept++; }
        if (pl_log) { fprintf(pl_log, "TUNE|%s|%d|%s|%lld|%lld|%.1f|%.1f|%s\n", who, t, t ? wt[k].f : "start", was, t ? wt[k].w : 0, got[0], got[1], ok ? "kept" : "back"); fflush(pl_log); }
        if (!t) printf("%-9s start  %.1f%% a year, %.1f%% on the other games\n", who, best[0], best[1]);
        if (!ok) wt[k].w = was; }
    snprintf(f, sizeof f, "%s/%s.new.pdl", pg, who); FILE *o = fopen(f, "w"); if (o) { fputs(head, o); for (int j = 0; j < nw; j++) fprintf(o, "WEIGHT | %s | %s | %lld\n", who, wt[j].f, wt[j].w); fclose(o); }
    printf("%-9s tuned  %.1f%% a year, %.1f%% on the other games, %d of %d changes kept, rules broken %d, %ld s\n", who, best[0], best[1], kept, rounds, breaks, (long)((clock() - t0) / CLOCKS_PER_SEC)); if (pl_log) fclose(pl_log); return breaks != 0;
}
