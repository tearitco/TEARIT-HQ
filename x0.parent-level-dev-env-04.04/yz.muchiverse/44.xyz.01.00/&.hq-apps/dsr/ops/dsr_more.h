/* dsr_more.h - the news wire, the fifteen quote slots, the published stock index and a company's own bank loan (2026-12-29).
 * Included once by dsr_core.h, before dsr_load(). Old ledgers hold none of the rows read here, so they replay as they did. */

/* THE WIRE: the headlines alone. d->last also carries answers to presses ("Looking at ...", refusals), which are not news. */
static int dsr_isyou(const char *s) {      /* our own messages say "you" only of the player */
    static const char *const first[] = {"Margin call", "Year-end ", "Quarterly estimated", "Emergency refund", 0};
    for (int k = 0; first[k]; k++) if (!strncmp(s, first[k], strlen(first[k]))) return 1;
    if (strstr(s, "units of stored")) return 1;
    for (const char *p = s; *p; p++) if ((p == s || p[-1] == ' ') && (*p == 'Y' || *p == 'y') && !strncmp(p + 1, "ou", 2)) { const char *q = p + 3; if (*q == 'r') q++; if (!((*q >= 'a' && *q <= 'z') || (*q >= 'A' && *q <= 'Z'))) return 1; }
    return 0;
}
static void dsr_wire(Dsr *d, const char *msg) {
    if (!msg[0] || (d->n_wire && !strcmp(d->wire[0], msg))) return;
    memmove(d->wire[1], d->wire[0], sizeof(d->wire[0]) * (DSR_NWIRE - 1)); memmove(d->wyou + 1, d->wyou, DSR_NWIRE - 1);
    snprintf(d->wire[0], sizeof(d->wire[0]), "%s", msg); d->wyou[0] = (unsigned char)(d->you_row || dsr_isyou(msg)); if (d->n_wire < DSR_NWIRE) d->n_wire++;
    if (!d->guest && !d->wyou[0]) dsr_tellall(d, msg);
}
/* rows whose answer belongs in the message line: choices of the desk itself, and the passing of time */
static int dsr_quietrow(const char *ln) {
    static const char *const q[] = {"NEW", "REFUSED|", "SET|", "SIZE|", "LOOK|", "SWEEP|", "VIEW|", "CUR|", "REPORT|", "SAVED|", "PRINTED|", "LOADED|", "PICK|", "INDG", "WHO|", "SPEED|", "CLOCK|", "ECON|", "SETUP|", "GAME|", "AMT|", "PILOT|", "WATCH|", "UNWATCH|", "WFILL|", "QFILL|", "TURN|", "TICK|", 0};
    for (int k = 0; q[k]; k++) if (!strncmp(ln, q[k], strlen(q[k]))) return 1;
    return 0;
}
/* the row before this one is done: its result is news when it said something and was not a choice of the desk */
static void dsr_wirerow(Dsr *d) {
    d->said = d->last[0] && strcmp(d->last, d->lastwas) != 0; d->you_row = 0;
    if (d->said && !d->quiet) { d->you_row = d->own_row; dsr_wire(d, d->last); d->you_row = 0; }
}
static void dsr_rowstart(Dsr *d, const char *ln) {
    d->quiet = dsr_quietrow(ln); d->own_row = strncmp(ln, "DAY|", 4) != 0; memcpy(d->lastwas, d->last, sizeof(d->lastwas));
}

/* THE QUOTE LIST in games from rule 3 on: fifteen stocks, and AutoAdd leaves alone the last two taken off by hand (the reference help) */
#define DSR_QMAX 15
static int dsr_qcount(const Dsr *d) { int n = 0; for (int i = 0; i < d->n; i++) n += d->co[i].watched != 0; return n; }
static int dsr_qadd(const Dsr *d, int i) { return d->rules < 3 || (dsr_qcount(d) < DSR_QMAX && d->qdel[0] != i + 1 && d->qdel[1] != i + 1); }
static void dsr_qfill(Dsr *d) {      /* what you hold or are short in first, then what you control, the largest first */
    int had = 0, add = 0, n = dsr_qcount(d);
    for (int i = 0; i < d->n; i++) if (d->co[i].held > 0 || d->co[i].shorted > 0) { had++; if (!d->co[i].watched && n < DSR_QMAX) { d->co[i].watched = 1; add++; n++; } }
    for (;;) { int best = -1; for (int i = 0; i < d->n; i++) { const DsrCo *c = &d->co[i]; if (c->watched || c->held || c->shorted || !c->shares || !dsr_control(d, c)) continue; if (best < 0 || c->price * c->shares > d->co[best].price * d->co[best].shares) best = i; }
        if (best < 0) break; had++; if (n >= DSR_QMAX) break; d->co[best].watched = 1; add++; n++; }
    if (add) snprintf(d->last, sizeof(d->last), "%d of your stocks added to the quotes list.", add);
    else snprintf(d->last, sizeof(d->last), "%s", !had ? "You do not own any stocks." : n >= DSR_QMAX ? "The quotes list is full." : "All your stocks were already on the list.");
}

/* THE PUBLISHED STOCK INDEX: split by 5 above 90,000 (seen in the reference). It also splits the other way under 1,000; ours starts at 1,000, so
 * OURS: only once the level has been above 2,000, or when it falls below 200. The raw level, which futures settle on, never changes. */
static long long dsr_ixpub(const Dsr *d, long long v) { for (int k = 0; k < d->ixf; k++) v /= 5; for (int k = 0; k > d->ixf; k--) v *= 5; return v; }
static void dsr_ixsplit(Dsr *d) {
    for (int k = 0; k < 5; k++) { long long p = dsr_ixpub(d, dsr_econ(d, 0)); if (p <= 0) return; if (p > d->ixhi) d->ixhi = p;
        if (p > 9000000) { d->ixf++; dsr_wire(d, "The stock index is split 5 for 1."); }
        else if (p < 20000 || (p < 100000 && d->ixhi > 200000)) { d->ixf--; dsr_wire(d, "The stock index is reverse split 1 for 5."); }
        else return;
        d->ixhi = dsr_ixpub(d, dsr_econ(d, 0)); }
}

/* A COMPANY'S BANK LOAN you ask for (known difference 16): COBOR|T|cents, COREP|T|cents. Kept apart from the loans the game opened with (lent), which cost
 * the company nothing here. OURS: it pays the bank's own rate for its credit rating each month; interest it cannot pay is added to the loan. */
static int dsr_cobank(const Dsr *d, const DsrCo *c) {      /* its lender, else yours, else any bank */
    if (c->drawn > 0 && c->drby > 0 && d->co[c->drby - 1].shares) return c->drby - 1;
    if (c->lby >= 0 && d->co[c->lby].shares) return c->lby;
    if (d->lender >= 0 && d->co[d->lender].shares) return d->lender;
    for (int i = 0; i < d->n; i++) if (d->co[i].kind == 1 && d->co[i].shares) return i;
    return -1; }
static long long dsr_corate(const Dsr *d, const DsrCo *c) { return d->rate + dsr_spread(c); }
/* the help: 2% for paying early at levels 3 and 4, unless you control the lender */
static long long dsr_cofee(const Dsr *d, const DsrCo *c, long long v) { int b = dsr_cobank(d, c); return d->level >= 3 && (b < 0 || !dsr_control(d, &d->co[b])) ? v / 50 : 0; }
static const char *dsr_coborwhy(const Dsr *d, const DsrCo *c, long long v) {
    if (!dsr_control(d, c)) return "You need control: 20% and more than anyone.";
    if (c->kind == 1) return "A bank borrows from other banks by itself.";
    if (c->frozen) return "Its bank has frozen its credit.";
    if (dsr_cobank(d, c) < 0) return "There is no bank to lend.";
    if (v <= 0 || dsr_coroom(d, c) <= 0) return "Its bank will not lend it any more.";
    return v > dsr_coroom(d, c) ? "That is more than its unused line of credit." : 0; }
static const char *dsr_corepwhy(const Dsr *d, const DsrCo *c, long long v) {
    if (!dsr_control(d, c)) return "You need control: 20% and more than anyone.";
    if (cr_canrepay(c) <= 0) return c->g9 ? "It owes its bank nothing." : "It has drawn no loan to repay.";
    if (v > cr_canrepay(c)) return "That is more than it owes.";
    return v <= 0 || v + dsr_cofee(d, c, v) > c->cash ? "The company has not the cash for that." : 0; }
static void dsr_cobook(DsrCo *c, long long loss) {      /* a cost goes into net worth a whole cent a share at a time */
    c->crest += loss; long long step = c->shares ? c->crest / c->shares : 0; c->crest -= step * c->shares; c->book -= step; if (c->book < 1) c->book = 1; }
static void dsr_drawmove(Dsr *d, int a, int b) {      /* company a takes over company b, and its loan */
    DsrCo *A = &d->co[a], *B = &d->co[b]; if (B->drawn <= 0) return;
    int to = dsr_cobank(d, A); if (to < 0) to = B->drby - 1;
    d->co[B->drby - 1].loan[0] -= B->drawn; d->co[to].loan[0] += B->drawn; A->drby = to + 1; A->drawn += B->drawn; B->drawn = 0; B->drby = 0; }
static void dsr_drawmonth(Dsr *d) {
    for (int i = 0; i < d->n; i++) { DsrCo *c = &d->co[i]; if (c->drawn <= 0 || c->drby < 1) continue; DsrCo *b = &d->co[c->drby - 1];
        if (!c->shares) { b->loan[0] -= c->drawn; c->drawn = 0; c->drby = 0; continue; }      /* closed: the bank was paid out of what was left */
        if (!b->shares) { int to = dsr_cobank(d, c); if (to < 0) continue; b->loan[0] -= c->drawn; b = &d->co[to]; b->loan[0] += c->drawn; c->drby = to + 1; }      /* its bank is gone: another takes the loan over */
        long long due = c->drawn * dsr_corate(d, c) / 120000, pay = due < c->cash ? due : c->cash; if (pay < 0) pay = 0;
        c->cash -= pay; c->drawn += due - pay; b->loan[0] += due - pay; dsr_cobook(c, dsr_after_tax(d, due)); } }

/* what the letters of a name are, small, for the A to Z list: "J. K. Foods" is jkfoods */
static void dsr_letters(const char *s, char *out, size_t cap) { size_t n = 0; for (; *s && n + 1 < cap; s++) { char c = *s; if (c >= 'A' && c <= 'Z') c = (char)(c + 32); if (c >= 'a' && c <= 'z') out[n++] = c; } out[n] = 0; }
static long long dsr_loanpart(const Dsr *d, const DsrCo *c, int pay, int pct) {      /* 25, 50 or 100 percent of what it can borrow or repay, the fee kept back */
    long long most = dsr_coroom(d, c); if (pay) { most = cr_canrepay(c); while (most > 0 && most + dsr_cofee(d, c, most) > c->cash) most = c->cash - dsr_cofee(d, c, c->cash); }
    return most > 0 ? most * pct / 100 : 0;
}
/* the rows of this file; and what an old kind of row means for the new fields (then 0: the row still does its own work) */
static int dsr_rowmore(Dsr *d, char *ln) {
    char tick[12]; long long v;
    if (!strncmp(ln, "NEW|", 4) || !strcmp(ln, "NEW\n")) { d->n_wire = d->iq_seen = d->hasprev = d->played = 0; d->qdel[0] = d->qdel[1] = 0; d->ixf = 0; d->ixhi = 0; for (int i = 0; i < d->all; i++) d->co[i].drawn = d->co[i].crest = d->co[i].drby = 0;
        int m, rule; if (sscanf(ln, "NEW|%d|%d", &m, &rule) == 2 && rule >= 3) for (int i = 0, n = 0; i < d->all; i++) if (d->co[i].watched && ++n > DSR_QMAX) d->co[i].watched = 0;
        return 0; }
    if (!strncmp(ln, "LOADED|", 7) || !dsr_stays(ln)) d->played = 1;
    if (!strncmp(ln, "REPORT|iq", 9) && (d->out || dsr_gameover(d))) d->iq_seen = 1;      /* the assessment ends the standings, or its OK would bring them back */
    if (!strncmp(ln, "QFILL|", 6)) { dsr_qfill(d); return 1; }
    if (!strncmp(ln, "INDGX|", 6)) { d->indg[0] = 0; return 1; }      /* SELECT INDUSTRY: back to the picked company's own */
    if (sscanf(ln, "PICK|%11s", tick) == 1) { int i = dsr_find(d, tick); if (i >= 0 && i != d->pick) d->hasprev = 1; return 0; }
    if (sscanf(ln, "WATCH|%11s", tick) == 1) { int i = dsr_find(d, tick); if (i < 0) return 0; if (d->co[i].watched) { d->qdel[1] = d->qdel[0]; d->qdel[0] = i + 1; } else for (int k = 0; k < 2; k++) if (d->qdel[k] == i + 1) d->qdel[k] = 0; return 0; }
    if (!strncmp(ln, "STARTUP|", 8)) { d->hasprev = 1; return 0; }
    if (sscanf(ln, "COBOR|%11[^|]|%lld", tick, &v) == 2) { int i = dsr_find(d, tick); if (i < 0 || d->out || dsr_gameover(d) || dsr_coborwhy(d, &d->co[i], v)) return 1;
        DsrCo *c = &d->co[i]; int b = dsr_cobank(d, c); c->drby = b + 1; c->drawn += v; c->cash += v; d->co[b].loan[0] += v; snprintf(d->last, sizeof(d->last), "%s borrows %lld.%02lld from %s.", tick, v / 100, v % 100, d->co[b].tick); return 1; }
    if (sscanf(ln, "COREP|%11[^|]|%lld", tick, &v) == 2) { int i = dsr_find(d, tick); if (i < 0 || d->out || dsr_gameover(d) || dsr_corepwhy(d, &d->co[i], v)) return 1;
        DsrCo *c = &d->co[i]; long long fee = dsr_cofee(d, c, v); DsrCo *b = &d->co[c->drawn > 0 ? c->drby - 1 : c->lby]; long long dr = v < c->drawn ? v : c->drawn; c->cash -= v + fee; c->drawn -= dr; b->loan[0] -= dr; if (v > dr) dsr_repayloan(d, i, v - dr); if (fee) { dsr_cobook(c, fee); if (b->shares) b->book += fee / b->shares; } if (!c->drawn) c->drby = 0;
        snprintf(d->last, sizeof(d->last), "%s repays %lld.%02lld to %s.", tick, v / 100, v % 100, b->tick); return 1; }
    return 0;
}
