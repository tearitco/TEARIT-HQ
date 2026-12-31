/* dsr_custom.h - CUSTOM mode (2026-12-30). CLASSIC is the default and plays and replays exactly as before. In a custom game the computer players
 * choose their trades with the house's one shared chooser, _shared-lib/ops/brain_op.c, instead of the fixed rules of dsr_bots and dsr_botco.
 * CUSTOM MODE IS NEVER DELETED (owner's rule, 2026-12-30, ../CUSTOM-MODE-NEVER-DELETE.md): not by a parity pass, not by a clean-up, not because
 * it looks unused. Only the owner can lift that.
 * The ledger is the only authority. A custom New Game writes CUSTOM|1 and the base weights of players/computer.pdl as CWEIGHT|fact|number rows;
 * TEACH|fact|delta rows change a weight from then on; SETMODE|1 or 0 is the choice on the setup page. No file is read when a game is replayed.
 * The facts are only what a person reads on the desk, the moves only presses a person has: pass, buy and sell a lot of stock, and for a computer
 * player's own holding company: found it, and have it buy or sell a lot. state/botwhy.txt says why each move was made: month|bot-N|move|score|facts.
 * A pass is not a move and has no row. The file is written again from the ledger and is never committed. */
#ifndef BRAIN_LIB
#define BRAIN_LIB
#endif
#include "../../../&.widgits/_shared-lib/ops/brain_op.c"
#define CU_WHO "computer"
static const char *const cu_feat[CU_NF] = {"pass", "buy", "sell", "cobuy", "cosell", "found", "under", "good", "roe", "mom", "owned", "spare", "over", "bad", "rise"};
static FILE *cu_why; static char cu_whypath[4200];      /* set only while dsr_op writes botwhy.txt */
static int cu_index(const char *f) { for (int k = 0; k < CU_NF; k++) if (!strcmp(f, cu_feat[k])) return k; return -1; }
static long long cu_clamp(long long v) { return v > 1000000000LL ? 1000000000LL : v < -1000000000LL ? -1000000000LL : v; }
/* the custom rows of the ledger; 1 = this row was one */
static int cu_row(Dsr *d, const char *ln) {
    char f[16]; long long v; int on;
    if (sscanf(ln, "SETMODE|%d", &on) == 1) { d->su_mode = on == 1; snprintf(d->last, sizeof(d->last), "Next new game: %s mode.", d->su_mode ? "custom" : "classic"); return 1; }
    if (sscanf(ln, "CUSTOM|%d", &on) == 1) { d->custom = on == 1; memset(d->cw, 0, sizeof d->cw); snprintf(d->last, sizeof(d->last), "New game started in custom mode."); return 1; }
    int base = sscanf(ln, "CWEIGHT|%15[a-z]|%lld", f, &v) == 2;
    if (base || sscanf(ln, "TEACH|%15[a-z]|%lld", f, &v) == 2) { int k = cu_index(f);
        if (d->custom && k >= 0) { d->cw[k] = cu_clamp(base ? v : d->cw[k] + cu_clamp(v)); if (!base) snprintf(d->last, sizeof(d->last), "The computer players are taught: %s %+lld.", f, v); }
        return 1; }
    return 0;
}

/* ---- one choice: the candidates are ACT lines, brain_op scores them by the game's weights */
typedef struct { char line[BR_LINE_MAX + 1]; int co; } CuAct;
static CuAct cu_acts[MAX_ACTS]; static int cu_n;
static long long cu_pc(long long a, long long b) { if (b <= 0) return 0; long long v = (long long)((__int128)a * 100 / b); return v > 300 ? 300 : v < -300 ? -300 : v; }
static void cu_add(int co, const char *fmt, ...) {
    if (cu_n >= MAX_ACTS) return;
    va_list a; va_start(a, fmt); int n = snprintf(cu_acts[cu_n].line, BR_LINE_MAX, "ACT "); vsnprintf(cu_acts[cu_n].line + n, (size_t)(BR_LINE_MAX - n), fmt, a); va_end(a); cu_acts[cu_n++].co = co; }
static void cu_start(void) { cu_n = 0; cu_add(-1, "pass ; pass=1"); }
/* the company of the move chosen; -1 = pass */
static int cu_choose(const Dsr *d, int b, int phase) {
    if (cu_n < 2) return -1;      /* nothing to choose from */
    static Weight kept[MAX_WEIGHTS]; int nkept = n_weights; memcpy(kept, weights, sizeof weights);      /* the robot testers use the same chooser */
    n_weights = CU_NF; for (int k = 0; k < CU_NF; k++) { snprintf(weights[k].pers, BR_NAME_MAX, "%s", CU_WHO); snprintf(weights[k].feat, BR_NAME_MAX, "%s", cu_feat[k]); weights[k].weight = d->cw[k]; }
    unsigned long long seed = (unsigned long long)d->seed * 1000003ULL + (unsigned long long)d->turns * 8191ULL + (unsigned long long)(d->month * 31 + d->day) * 64ULL + (unsigned long long)(b * 8 + phase);
    static int at[MAX_ACTS]; n_acts = 0;
    for (int i = 0; i < cu_n; i++) if (!parse_act_line(cu_acts[i].line, CU_WHO, seed, n_acts, &acts[n_acts])) at[n_acts++] = i;
    int best = choose_best(), i = at[best];
    if (cu_why && cu_acts[i].co >= 0) { const char *facts = strstr(cu_acts[i].line, " ; "); fprintf(cu_why, "%lld|bot-%d|%s|%lld|%s\n", d->month, b + 1, acts[best].text, acts[best].score, facts ? facts + 3 : ""); }
    n_weights = nkept; memcpy(weights, kept, sizeof weights);
    return cu_acts[i].co;
}

/* ---- what is on the screen about a company: price against net worth, the analyst, return on equity, the price a year ago */
static long long cu_roe(const DsrCo *c) { long long r = 0; return dsr_roe(c, &r) ? (r > 1000 ? 100 : r / 10) : 0; }
static long long cu_mom(const DsrCo *c) { if (c->nh < 4) return 0; int k = c->nh > 12 ? c->nh - 13 : 0; return cu_pc(c->price - c->hp[k], c->hp[k]); }
static int cu_good(const Dsr *d, const DsrCo *c) { int a = dsr_analyst(d, c); return a ? 3 - a : 0; }
static long long cu_spare(const Dsr *d, int b) { long long w = d->bcash[b]; for (int i = 0; i < d->n; i++) w += d->co[i].bot[b] * d->co[i].price; return cu_pc(d->bcash[b], w); }
static void cu_buyline(const Dsr *d, int i, const char *move, long long owned, long long spare) {
    const DsrCo *c = &d->co[i];
    cu_add(i, "%s %s %lld ; %s=1 ; under=%lld ; good=%d ; roe=%lld ; mom=%lld ; owned=%lld ; spare=%lld", move, c->tick, d->lot, move, cu_pc(c->book - c->price, c->book), cu_good(d, c), cu_roe(c), cu_mom(c), owned, spare); }
static void cu_sellline(const Dsr *d, int i, const char *move, long long q, long long owned) {
    const DsrCo *c = &d->co[i];
    cu_add(i, "%s %s %lld ; %s=1 ; over=%lld ; bad=%d ; rise=%lld ; owned=%lld", move, c->tick, q, move, cu_pc(c->price - c->book, c->book), -cu_good(d, c), cu_mom(c), owned); }

/* ---- a computer player's turn in a custom game: its company first (as in the classic rule), then its own book */
static void cu_company(Dsr *d, int b) {
    int a = dsr_botco_has(d, b);
    if (a < 0) { long long cents = d->bcash[b] * 4 / 5;
        if (!dsr_botcan(d, b, cents)) return;
        cu_start(); cu_add(0, "found BOT%d %lld ; found=1 ; spare=%lld", b + 1, cents / 100, cu_spare(d, b));
        if (cu_choose(d, b, 0) >= 0) dsr_botfound(d, b, cents);
        return; }
    cu_start();
    for (int i = 0; i < d->n; i++) { const DsrCo *c = &d->co[i]; long long own = d->co[a].own[i]; if (i != a && own > 0 && c->shares && !dsr_halted(d, i)) cu_sellline(d, i, "cosell", own < d->lot ? own : d->lot, cu_pc(own, c->shares)); }
    int s = cu_choose(d, b, 1); if (s >= 0) dsr_csell(d, a, s);
    const DsrCo *A = &d->co[a]; long long spare = cu_pc(A->cash, A->book * A->shares);
    cu_start();
    for (int i = 0; i < d->n; i++) { const DsrCo *c = &d->co[i];
        if (i == a || i == s || !c->shares || c->kind == 3 || dsr_isholdco(c) || dsr_halted(d, i) || c->held + dsr_botheld(c) + d->lot > c->shares || A->cash < or_cost(d, d->lot, or_open(d, c, d->lot)) || (!A->own[i] && dsr_nstocks(d, a) >= DSR_MAXSTOCKS)) continue;
        cu_buyline(d, i, "cobuy", cu_pc(A->own[i] + c->bot[b], c->shares), spare); }
    int q = cu_choose(d, b, 2); if (q >= 0) dsr_botcobuy(d, b, a, q);
}
static void cu_turn(Dsr *d, int b) {
    if (d->rules >= 13 && b < DSR_NPC) cu_company(d, b);
    cu_start();
    for (int i = 0; i < d->n; i++) { const DsrCo *c = &d->co[i]; if (!dsr_halted(d, i) && d->bco[b] != i + 1 && c->bot[b] >= d->lot) cu_sellline(d, i, "sell", d->lot, cu_pc(c->bot[b], c->shares)); }
    int s = cu_choose(d, b, 3); if (s >= 0) dsr_botsell(d, b, s);
    int held = 0; for (int i = 0; i < d->n; i++) held += d->co[i].shares > 0 && d->co[i].bot[b] > 0;
    long long spare = cu_spare(d, b);
    cu_start();
    for (int i = 0; i < d->n; i++) { const DsrCo *c = &d->co[i];
        if (i == s || !c->shares || dsr_halted(d, i) || c->held + dsr_botheld(c) + d->lot > c->shares || d->bcash[b] < or_cost(d, d->lot, d->rules >= 10 ? or_open(d, c, d->lot) : c->price) || (!c->bot[b] && held >= DSR_MAXSTOCKS)) continue;
        cu_buyline(d, i, "buy", cu_pc(c->bot[b], c->shares), spare); }
    int q = cu_choose(d, b, 4); if (q >= 0) dsr_botbuy(d, b, q);
}
