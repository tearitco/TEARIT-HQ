/* dsr_howmany.h - "how much?" windows with a box to type in (jb, 2026-12-29: buying and selling is done by typing a number). Shared by dsr_op.c and
 * dsr_manager.c. Report hmq<k> asks, hmc<k>q<n> asks "sure?". k: 0 buy bonds, 1 sell bonds, 2 advance, 3 recall (n in cents), 4 offer stock (shares),
 * 5 sell business assets now, 6 offer them (cents), 7 the fund advisor fee (tenths of a percent, no "sure?") */
static const char *const hm_name[8] = {"BUY CORPORATE BONDS", "SELL CORPORATE BONDS", "ADVANCE TO CORP.", "RECALL ADVANCE", "OFFER TO SELL STOCK", "SELL CORPORATE ASSETS", "OFFER TO SELL ASSETS", "SET FUND ADVISOR FEE"};
static int hm_actor(const Dsr *d) { return dsr_control(d, &d->co[d->pick]) ? d->pick : dsr_actor(d); }      /* whose assets are sold: the company on the desk, or the one that acts */
static long long hm_assets(const DsrCo *c) { return c->book * c->shares - c->cash; }
/* why nothing at all can be done, or 0 */
static const char *hm_why(const Dsr *d, int k) {
    const DsrCo *c = &d->co[d->pick];
    if (k < 2 && !c->bonds) return "This company has no bonds.";
    if (k == 0 && c->bonds - c->mybonds - cb_all(d, d->pick) <= 0) return "None of its bonds are on the market.";
    if (k == 1 && !c->mybonds) return "You hold none of these bonds.";
    if (k == 2 && !dsr_control(d, c)) return "You can lend only to a company you control.";
    if (k == 3 && !c->adv) return "That company owes you no advance.";
    if (k == 4 && c->held - c->ofq <= 0) return c->held ? "All your shares are already offered." : "You hold no shares to offer.";
    if (k == 5) { int a = hm_actor(d); if (a < 0) return "Pick a company you control."; c = &d->co[a]; if (c->kind) return "Banks and insurers have no business assets to sell."; if (hm_assets(c) < 10) return "No business assets to sell."; if (c->asset_month == d->month) return "That company has dealt in assets this month."; }
    if (k == 6) { if (!dsr_control(d, c)) return "You need control: 20% and more than anyone."; if (c->kind) return "Banks and insurers have no business assets to sell."; if (c->aof) return "Its assets are already offered."; if (hm_assets(c) < 10) return "It has no business assets to sell."; }
    if (k == 7 && (!dsr_control(d, c) || !dsr_advises(d, c))) return "You need control of a company that advises a fund.";
    return 0; }
static long long hm_most(const Dsr *d, int k) {
    const DsrCo *c = &d->co[d->pick]; long long px = dsr_bondpx(d, c), v = 0, x;
    if (k == 0) { v = c->bonds - c->mybonds - cb_all(d, d->pick); x = px > 0 ? d->cash * 100 / (px + px * d->fee / 1000 + 1) : 0; if (x < v) v = x; }
    if (k == 1) v = c->mybonds;
    if (k == 2) v = d->cash;
    if (k == 3) v = c->adv < c->cash ? c->adv : c->cash;
    if (k == 4) v = c->held - c->ofq;
    if (k == 5 || k == 6) { int a = k == 5 ? hm_actor(d) : d->pick; v = a < 0 ? 0 : hm_assets(&d->co[a]); v = v / 10 * 9 + v % 10 * 9 / 10; }      /* OURS: nine tenths, so it stays a business */
    if (k == 7) v = 10;
    return v > 0 ? v : 0; }
/* one step is the least, except that all there is may always go */
static long long hm_least(const Dsr *d, int k) { if (k > 4) return k == 7 ? 2 : 1; long long m = hm_most(d, k), s = k == 4 ? 1 : d->step; return m < s && (k == 1 || k == 3) ? m : s; }
/* a percent button: of the most that can be done; for assets, of all it has */
static long long hm_pct(const Dsr *d, int k, int p) { long long m = hm_most(d, k); int a = k == 5 ? hm_actor(d) : d->pick; if ((k == 5 || k == 6) && a >= 0 && p < 100) { long long v = hm_assets(&d->co[a]) / 100 * p; return v < m ? v : m; } return m / 100 * p + m % 100 * p / 100; }
