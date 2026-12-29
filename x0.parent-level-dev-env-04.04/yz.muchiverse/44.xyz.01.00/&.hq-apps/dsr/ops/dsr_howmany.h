/* dsr_howmany.h - "how much?" windows with a box to type in (jb, 2026-12-29: buying and selling is done by typing a number). Shared by dsr_op.c and
 * dsr_manager.c. Report hmq<k> asks, hmc<k>q<n> asks "sure?". k: 0 buy bonds, 1 sell bonds, 2 advance, 3 recall (n in cents), 4 offer stock (shares) */
static const char *const hm_name[5] = {"BUY CORPORATE BONDS", "SELL CORPORATE BONDS", "ADVANCE TO CORP.", "RECALL ADVANCE", "OFFER TO SELL STOCK"};
/* why nothing at all can be done, or 0 */
static const char *hm_why(const Dsr *d, int k) {
    const DsrCo *c = &d->co[d->pick];
    if (k < 2 && !c->bonds) return "This company has no bonds.";
    if (k == 0 && c->bonds - c->mybonds - cb_all(d, d->pick) <= 0) return "None of its bonds are on the market.";
    if (k == 1 && !c->mybonds) return "You hold none of these bonds.";
    if (k == 2 && !dsr_control(d, c)) return "You can lend only to a company you control.";
    if (k == 3 && !c->adv) return "That company owes you no advance.";
    if (k == 4 && c->held - c->ofq <= 0) return c->held ? "All your shares are already offered." : "You hold no shares to offer.";
    return 0; }
static long long hm_most(const Dsr *d, int k) {
    const DsrCo *c = &d->co[d->pick]; long long px = dsr_bondpx(d, c), v = 0, x;
    if (k == 0) { v = c->bonds - c->mybonds - cb_all(d, d->pick); x = px > 0 ? d->cash * 100 / (px + px * d->fee / 1000 + 1) : 0; if (x < v) v = x; }
    if (k == 1) v = c->mybonds;
    if (k == 2) v = d->cash;
    if (k == 3) v = c->adv < c->cash ? c->adv : c->cash;
    if (k == 4) v = c->held - c->ofq;
    return v > 0 ? v : 0; }
/* one step is the least, except that all there is may always go */
static long long hm_least(const Dsr *d, int k) { long long m = hm_most(d, k), s = k == 4 ? 1 : d->step; return m < s && (k == 1 || k == 3) ? m : s; }
