/* world_balance.c - supply and demand for a world's goods, one game month at a time.
 * Text-included by whoever needs it (DSR today; meant for WSR preferred too). Integer only, so a
 * replay gives the same numbers on Windows and Linux. No files are written here.
 *
 * A universe file (universe.pdl) gives the planet: people, then for each good what is made and used in
 * a year, months of stock, years of reserves, how slowly capacity is built and how much demand answers
 * price. UNI rows are whole universes: people, reserves, discovery and harvest swing, in permille.
 * A game copies the chosen universe into its own ledger as WORLD and WGOOD rows, so editing the file
 * later does not change a game already started.
 *
 * The rules (ours, not from any reference):
 *   demand  = use x people x (1 - response x (price - usual) / usual)
 *   supply  = capacity, times this year's harvest for crops, or a rare outage for mined goods
 *   stock  += supply - demand, never below nothing (what is missing is the shortage)
 *   price   heads for usual x (1 + 1.2 x (normal stock - stock) / normal stock), between 0.3x and 3x
 *   capacity moves toward what people use, more when price is high, over "delay" months
 *   reserves fall by what is mined and rise by discoveries, which follow price; under half of the
 *           starting reserves, mines can only be built in proportion to what is left
 * Permille of the good's use in the first month is the unit for demand, supply, capacity and stock. */
#define WB_GOODS 5

typedef struct { long long out0, use0, cap, stock, res, res0, dem, sup, short_now, fair; int months10, years10, delay, elast; } WbGood;      /* out0, use0: a year, in the good's own unit */
typedef struct { int on; char name[16]; long long people_data, people_k, growth, flat, disc, swing; WbGood g[WB_GOODS]; } WbWorld;      /* people_data in millions, people_k in thousands, growth in hundredths of a percent a year, flat: years until growth stops */

static unsigned long long wb_mix(unsigned long long x) { x += 0x9E3779B97F4A7C15ULL; x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL; x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL; return x ^ (x >> 31); }
static long long wb_clamp(long long v, long long lo, long long hi) { return v < lo ? lo : v > hi ? hi : v; }

/* one WORLD or WGOOD ledger row; 1 if it was one of ours */
static int wb_row(WbWorld *w, const char *ln) {
    char name[16]; long long people, scale, growth, resv, disc, swing, out, use; int k, m10, y10, delay, elast;
    if (sscanf(ln, "WORLD|%15[^|]|%lld|%lld|%lld|%lld|%lld|%lld", name, &people, &scale, &growth, &resv, &disc, &swing) == 7) {
        if (people <= 0 || scale <= 0) return 1;
        memset(w, 0, sizeof(*w)); snprintf(w->name, sizeof(w->name), "%s", name); w->on = 1; w->people_data = people; w->people_k = people * scale; w->growth = growth; w->disc = disc; w->swing = swing;
        for (k = 0; k < WB_GOODS; k++) w->g[k].res = resv;      /* held here until the good's own row arrives */
        return 1; }
    if (sscanf(ln, "WFLAT|%lld", &growth) == 1) { if (w->on && growth > 0) w->flat = growth; return 1; }
    if (sscanf(ln, "WGOOD|%d|%lld|%lld|%d|%d|%d|%d", &k, &out, &use, &m10, &y10, &delay, &elast) == 7) {
        if (!w->on || k < 0 || k >= WB_GOODS || out <= 0 || use <= 0 || m10 <= 0 || delay <= 0) return 1;
        WbGood *g = &w->g[k]; long long resv_pm = g->res;
        g->out0 = out; g->use0 = use; g->months10 = m10; g->years10 = y10; g->delay = delay; g->elast = elast;
        g->cap = out * 1000 / use; g->stock = m10 * 100; g->res0 = g->res = (long long)y10 * 12 * g->cap / 10 * resv_pm / 1000; g->fair = 1000; g->dem = 1000; g->sup = g->cap; g->short_now = 0;
        return 1; }
    return 0;
}

/* one month; price[k] is today's price in permille of the good's usual price */
static void wb_month(WbWorld *w, long long month, unsigned long long seed, const long long *price) {
    if (!w->on) return;
    { long long g = w->growth; if (w->flat) g = g * wb_clamp(w->flat * 12 - month, 0, w->flat * 12) / (w->flat * 12); w->people_k += w->people_k * g / 120000; }      /* growth slows to nothing */
    long long pr = w->people_k / w->people_data;      /* permille of the people the figures were taken for */
    for (int k = 0; k < WB_GOODS; k++) {
        WbGood *g = &w->g[k]; if (!g->use0) continue;
        long long p = price[k], shock = 1000;
        if (!g->years10) { long long sw = w->swing; shock = 1000 - sw + (long long)(wb_mix(seed * 131ULL + (unsigned long long)((month - 1) / 12) * 977ULL + (unsigned long long)k) % (unsigned long long)(2 * sw + 1)); }
        else if (wb_mix(seed * 733ULL + (unsigned long long)month * 71ULL + (unsigned long long)k) % 48 == 0) shock = 850;
        g->dem = pr * wb_clamp(1000 - g->elast * (p - 1000) / 1000, 500, 1500) / 1000; if (g->dem < 1) g->dem = 1;
        g->sup = g->cap * shock / 1000;
        if (g->years10 && g->sup > g->res) g->sup = g->res;
        g->stock += g->sup - g->dem; g->short_now = 0;
        if (g->stock < 0) { g->short_now = -g->stock; g->stock = 0; }
        long long normal = g->months10 * 100, cover = g->stock * 1000 / g->dem;
        g->fair = wb_clamp(1000 + 1200 * (normal - cover) / normal, 300, 3000);
        long long want = pr * wb_clamp(1000 + (p - 1000) / 2, 600, 1600) / 1000;
        if (g->years10) {
            g->res += g->sup * w->disc / 1000 * p / 1000 - g->sup; if (g->res < 0) g->res = 0;
            if (g->res0 > 0 && g->res * 2 < g->res0) want = want * (g->res * 2) / g->res0;
        }
        g->cap += (want - g->cap) / g->delay;
        if (g->cap < 1) g->cap = 1;
    }
}

/* ---- the universe file ---- */
/* the name of the universe after cur (the first when cur is unknown or empty); 0 if the file has none */
static int wb_next_universe(const char *path, const char *cur, char *out, size_t n) {
    FILE *f = fopen(path, "r"); if (!f) return 0;
    char ln[256], name[16], first[16] = ""; int take = 0;
    while (fgets(ln, sizeof(ln), f)) {
        if (sscanf(ln, "UNI | %15[^ |\r\n]", name) != 1) continue;
        if (!first[0]) snprintf(first, sizeof(first), "%s", name);
        if (take) { snprintf(out, n, "%s", name); fclose(f); return 1; }
        if (!strcmp(name, cur)) take = 1;
    }
    fclose(f); if (!first[0]) return 0;
    snprintf(out, n, "%s", first); return 1;
}
/* the ledger rows that start a game in that universe (an unknown name takes the first one); 0 if the file is missing a part.
   people and resources, in percent, replace the universe's own figures when not 0. */
static int wb_universe_rows(const char *path, const char *uni, int people_pct, int resources_pct, char *out, size_t n) {
    FILE *f = fopen(path, "r"); if (!f) return 0;
    char ln[256], name[16] = "", t[16], goods[WB_GOODS * 96] = ""; long long people = 0, growth = 0, flat = 0, sc = 0, rv = 0, ds = 0, sw = 0, a, b, c, d; int ng = 0;
    while (fgets(ln, sizeof(ln), f)) {
        long long out_y, use_y; int k, m10, y10, delay, elast;
        if (sscanf(ln, "PEOPLE | %lld | %lld | %lld", &a, &b, &c) == 3) { people = a; growth = b; flat = c; }
        else if (sscanf(ln, "GOOD | %d | %*[^|]| %lld | %lld | %d | %d | %d | %d", &k, &out_y, &use_y, &m10, &y10, &delay, &elast) == 7 && k >= 0 && k < WB_GOODS) { size_t l = strlen(goods); snprintf(goods + l, sizeof(goods) - l, "\nWGOOD|%d|%lld|%lld|%d|%d|%d|%d", k, out_y, use_y, m10, y10, delay, elast); ng++; }
        else if (sscanf(ln, "UNI | %15[^ |] | %lld | %lld | %lld | %lld", t, &a, &b, &c, &d) == 5 && (!name[0] || !strcmp(t, uni))) { snprintf(name, sizeof(name), "%s", t); sc = a; rv = b; ds = c; sw = d; }
    }
    fclose(f);
    if (!people || !name[0] || ng < WB_GOODS) return 0;
    if (people_pct) sc = people_pct * 10;
    if (resources_pct) rv = resources_pct * 10;
    return snprintf(out, n, "WORLD|%s|%lld|%lld|%lld|%lld|%lld|%lld\nWFLAT|%lld%s", name, people, sc, growth, rv, ds, sw, flat, goods) < (int)n;
}
