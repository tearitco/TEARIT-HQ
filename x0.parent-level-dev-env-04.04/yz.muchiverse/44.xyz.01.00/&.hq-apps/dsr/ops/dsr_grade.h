/* dsr_grade.h - credit ratings by debt against net worth, in games under rule 9 (new games since 2026-12-30; companies.pdl PRICES | 9). Older games replay as before:
 * there a rating goes by price against net worth, a company pays nothing for the loan it began with, and its earnings pile up as cash.
 * SEEN in the reference (its rating routine, and the ratings stored in 11 saved games of 900 to 1000 companies):
 *   eleven grades. An ordinary company by its debts over its net worth: AAA up to 0.05, AA 0.2, A 0.5, BBB 1, BB 1.5, B 2, CCC 3, CC 5, C above; D when nothing is left.
 *   Its cash is taken off its debts only when it has bonds out. An AAA with a losing year among the last five is AA.
 *   A bank or insurer by its own money and reserves over what it owes, in percent: above 15 AAA, 10 AA, 8 A, 6 BBB, 4 BB, 3 B, 1.5 CCC, below that CC.
 *   The loan rate goes up half a point a grade from AAA (nothing) to C (4), and is 5 for D.
 *   In most saves 4% are AAA, 6 AA, 15 A, 42 BBB, 15 BB, 7 B, 4 CCC, 3 CC, 2 C, 1 D; the middle company owes its bank about 0.6 of its net worth and holds 5 to 12% in cash.
 * OURS: how a company moves towards its usual debt (a twelfth of the gap a month) and puts spare cash back into the business (a sixth a month); that the interest on its
 *   usual debt is already in its usual earnings, so only more or less debt than that, or another rate, changes them; the loan prices and bond spreads by grade.
 * NOT TAKEN OVER: the reference adds a little to the rate of the poorer grades in a bad economy and at higher levels. */
static const char *const cr_name[11] = {"D", "D", "C", "CC", "CCC", "B", "BB", "BBB", "A", "AA", "AAA"};
static const int cr_spr[11] = {500, 500, 400, 350, 300, 250, 200, 150, 100, 50, 0};      /* hundredths of a percent over prime */
static int cr_ratio(long long r) { static const int top[8] = {50, 200, 500, 1000, 1500, 2000, 3000, 5000}; int g = 10; for (int k = 0; k < 8 && r > top[k]; k++) g--; return g; }      /* r: debts in thousandths of net worth */
static int cr_grade(const DsrCo *c) {
    long long eq = c->book * c->shares; if (c->kind == 3 || !c->shares) return 10; if (c->book <= 1) return 1;
    if (c->kind) { static const int top[7] = {150, 300, 400, 600, 800, 1000, 1500}; long long owed = c->dep + c->bonds + c->drawn + (c->kind == 1 ? dsr_interbank(c) : 0); if (owed <= 0) return 10;
        long long p = (long long)((__int128)(eq + c->reserve) * 10000 / owed); int g = 3; for (int k = 0; k < 7 && p > top[k]; k++) g++; return g; }
    long long owed = c->lent + c->drawn + c->bonds + c->adv; if (c->bonds > 0 && c->cash > 0) owed -= c->cash; if (owed < 0) owed = 0;
    int g = cr_ratio((long long)((__int128)owed * 1000 / eq)); return g == 10 && c->lossn > 0 ? 9 : g; }
/* what it could repay its bank */
static long long cr_canrepay(const DsrCo *c) { return c->drawn + (c->g9 && !c->kind && c->lby >= 0 ? c->lent : 0); }
/* a month's interest beyond what its usual earnings already carry, a share */
static long long cr_cost(const Dsr *d, const DsrCo *c) {
    if (!c->g9 || c->kind || c->shares <= 0) return 0;
    __int128 now = (__int128)c->lent * (d->rate + cr_spr[cr_grade(c)]), usual = (__int128)c->ul * (d->rate + cr_spr[cr_ratio(c->uq + c->ub)]);
    return (long long)((now - usual) / 120000 / c->shares); }
static void cr_start(const Dsr *d, DsrCo *c) { c->g9 = d->rules >= 9; c->uq = c->ub = c->kq = c->lossn = 0; c->ul = 0; }
/* two companies become one: the usual debt of both */
static void cr_merge(DsrCo *a, const DsrCo *b) { __int128 x = (__int128)a->book * a->shares, y = (__int128)b->book * b->shares; a->ul += b->ul; if (a->g9 && x + y > 0) { a->uq = (int)((x * a->uq + y * b->uq) / (x + y)); a->ub = (int)((x * a->ub + y * b->ub) / (x + y)); } }
static unsigned long long er_mix(const Dsr *d, unsigned long long a, unsigned long long b);
static int cr_bank(const Dsr *d, int grow) {      /* the bank with most room for its size; when loans grow, not one that somebody at the desk runs */
    int best = -1; __int128 bl = 0, be = 1;
    for (int i = 0; i < d->n; i++) { const DsrCo *c = &d->co[i]; if (c->kind != 1 || !c->shares || c->book <= 1 || (grow && dsr_control(d, c))) continue; __int128 l = c->loan[0], e = (__int128)c->book * c->shares; if (best < 0 || l * be < bl * e) { best = i; bl = l; be = e; } }
    return best; }
static void cr_open(Dsr *d) {
    for (int i = 0; i < DSR_MAX; i++) cr_start(d, &d->co[i]);
    if (d->rules < 9) return;
    static const int part[9] = {40, 100, 250, 670, 820, 890, 930, 965, 1000}, from[10] = {0, 50, 200, 500, 1000, 1500, 2000, 3000, 5000, 8000};      /* thousandths of the companies, and their debts */
    static int rk[DSR_MAX], who[DSR_MAX]; static long long key[DSR_MAX]; int m = 0;      /* who owes much: by chance, but the small ones more than the big ones, as in the saves (1.5 times net worth in the smallest tenth, 0.2 in the biggest) */
    for (int i = 0; i < d->n; i++) { const DsrCo *c = &d->co[i]; if (!c->kind && c->shares && c->book > 1) { int j = m++; long long e = c->book * c->shares; while (j > 0 && key[j - 1] > e) { key[j] = key[j - 1]; who[j] = who[j - 1]; j--; } key[j] = e; who[j] = i; } }
    for (int j = 0; j < m; j++) { long long at = j * 1000LL / m; key[j] = (long long)(er_mix(d, (unsigned long long)who[j], 910001ULL) % 1000) - at / 2 - (at >= 850 ? 350 : 0) + (at < 100 ? 250 : 0); }
    for (int j = 0; j < m; j++) { int n = 0; for (int k = 0; k < m; k++) n += key[k] < key[j] || (key[k] == key[j] && k < j); rk[who[j]] = (n * 1000 + 500) / m; }
    int banks = 0; for (int i = 0; i < d->n; i++) if (d->co[i].kind == 1) { banks++; d->co[i].loan[0] = 0; for (int k = 1; k < 4; k++) d->co[i].loan[k] /= 3; }      /* its other loans begin smaller, now that companies owe it what they do in the saves */
    for (int i = 0; i < d->n; i++) { DsrCo *c = &d->co[i]; if (c->kind || !c->shares || c->book <= 1) continue; long long eq = c->book * c->shares;
        c->kq = (int)dsr_clamp(eq > 0 ? c->cash * 1000 / eq : 0, 5, 300); if (c->eref < 0) c->lossn = 60; if (!banks) { c->lent = 0; c->lby = -1; continue; }
        int r = rk[i], k = 0; while (r >= part[k]) k++; int lo = k ? part[k - 1] : 0, all = from[k] + (from[k + 1] - from[k]) * (r - lo) / (part[k] - lo);
        long long other = c->bonds > 0 ? c->bonds - c->cash : 0; if (other < 0) other = 0; c->ub = (int)(other * 1000 / eq); c->uq = all > c->ub ? all - c->ub : 0;
        int b = cr_bank(d, 0); c->lby = b; c->ul = c->lent = eq * c->uq / 1000; if (b >= 0) d->co[b].loan[0] += c->lent; } }
/* once a month: companies nobody at the desk runs keep their usual debt and put spare cash into the business */
static void cr_month(Dsr *d) {
    if (d->rules < 9) return;
    for (int i = 0; i < d->n; i++) { DsrCo *c = &d->co[i]; if (!c->shares || c->kind == 3) continue; c->g9 = 1;
        if (c->lossn > 0) c->lossn--;
        if (c->eref < 0) c->lossn = 60;
        if (c->kind || c->born >= 0 || c->book <= 1 || dsr_isholdco(c) || (d->hum > 1 ? dsr_whose(d, c) >= 0 : dsr_control(d, c))) continue;
        long long eq = c->book * c->shares, step = (eq * c->uq / 1000 - c->lent) / 12, keep = eq * c->kq / 1000; DsrCo *b = c->lby >= 0 ? &d->co[c->lby] : 0;
        if (step > 0 && b && (c->frozen || !b->shares || dsr_control(d, b) || dsr_loans(b) + step > 10 * b->book * b->shares)) step = 0;
        if (step < 0 && -step > c->cash) step = -c->cash;
        if (b) { c->lent += step; b->loan[0] += step; c->cash += step; }
        c->ul = c->lent;      /* left to itself, a company's earnings have settled to the debt it carries */
        if (c->cash > keep) c->cash -= (c->cash - keep) / 6; } }
