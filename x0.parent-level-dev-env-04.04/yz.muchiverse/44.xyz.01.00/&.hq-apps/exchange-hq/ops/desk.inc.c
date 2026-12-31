/* desk.inc.c - part of exchange_manager.c: customer service, the books check, one command line, and the window rows.
 * The bot reads ledgers and writes ledger/tickets.txt. It never calls anything that moves coins.
 *   ledger/tickets.txt   OPEN|id|ts|user|topic|ref     SAY|id|ts|who|text     STATE|id|ts|answered,person,closed
 * Rules are rows in ../desk.pdl:  RULE | topic | fact | gt,eq,any | n | next state | reply with {placeholders}   (first true row wins) */
#define MAXTK 400
typedef struct { ll id, ts, ref; char who[48], topic[16], state[12]; } Tk;
static Tk TK[MAXTK]; static int nTK; static ll next_tk = 1;
static void tk_load(void) { char p[PL], line[900]; book_path(p, "ledger/tickets.txt"); nTK = 0; next_tk = 1; FILE *f = fopen(p, "r"); if (!f) return;
    while (fgets(line, sizeof line, f)) { char *v[8]; int n = split(line, v, 8); if (n < 4) continue; ll id = atoll(v[1]); if (id >= next_tk) next_tk = id + 1;
        if (!strcmp(v[0], "OPEN") && n >= 6 && nTK < MAXTK) { Tk *t = &TK[nTK++]; memset(t, 0, sizeof *t); t->id = id; t->ts = atoll(v[2]); snprintf(t->who, 48, "%s", v[3]); snprintf(t->topic, 16, "%s", v[4]); t->ref = atoll(v[5]); strcpy(t->state, "open"); }
        else if (!strcmp(v[0], "STATE")) for (int i = 0; i < nTK; i++) if (TK[i].id == id) snprintf(TK[i].state, 12, "%s", v[3]); }
    fclose(f); }
static void tk_row(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void tk_row(const char *fmt, ...) { char line[900]; va_list ap; va_start(ap, fmt); vsnprintf(line, sizeof line, fmt, ap); va_end(ap); book_append("ledger/tickets.txt", line); }
static void clean(char *s) { for (; *s; s++) if (*s == '|' || *s == '\n' || *s == '\r' || (unsigned char)*s < 32) *s = ' '; }

typedef struct { const char *name; ll value; char text[300]; } Fact;
/* count this user's vault transfers: mined deposits, queued deposits, withdrawals */
static void transfers(const char *u, ll *dep, ll *pend, ll *wd, char *deptx, size_t dn, char *wdtx, size_t wn) { *dep = *pend = *wd = 0; deptx[0] = wdtx[0] = 0; static char line[1 << 14];
    for (int c = 0; c < 2; c++) { char r[PL], p[PL]; chain_root(r, c); for (int q = 0; q < 2; q++) { snprintf(p, PL, "%.3900s/data/%s", r, q ? "pending_tx.txt" : "blockchain.txt"); FILE *f = fopen(p, "r"); if (!f) continue;
            while (fgets(line, sizeof line, f)) { char *sp = NULL; for (char *tx = strtok_r(line, ";\n", &sp); tx; tx = strtok_r(NULL, ";\n", &sp)) { char *t = tx; for (; *t; t++) if (!strncmp(t, "TX|", 3) && (t == tx || t[-1] == '|')) break; char from[48], to[48]; ll amt; if (!*t || sscanf(t, "TX|%47[^|]|%47[^|]|%lld", from, to, &amt) != 3) continue;
                        char h[32]; coins(h, amt * PARTS);
                        if (!strcmp(from, u) && !strcmp(to, VAULT)) { if (q) (*pend)++; else (*dep)++; snprintf(deptx + strlen(deptx), dn - strlen(deptx), "%s %s; ", h, UN[c]); }
                        if (!strcmp(from, VAULT) && !strcmp(to, u)) { (*wd)++; snprintf(wdtx + strlen(wdtx), wn - strlen(wdtx), "%s %s; ", h, UN[c]); } } }
            fclose(f); } } }
static int facts(const Tk *t, Fact *F) { int n = 0; state_load(); Acct a; acct_of(t->who, &a); char h1[32], h2[32];
    ll dep, pend, wd; char dl[2000], wl[2000]; transfers(t->who, &dep, &pend, &wd, dl, sizeof dl, wl, sizeof wl);
    #define FACT(nm, v, ...) do { F[n].name = nm; F[n].value = v; snprintf(F[n].text, sizeof F[n].text, __VA_ARGS__); n++; } while (0)
    FACT("pending_in", pend, "%lld", pend); FACT("deposits", dep, "%lld", dep); FACT("dep_list", dep, "%.250s", dl[0] ? dl : "none"); FACT("withdrawals", wd, "%.250s", wl[0] ? wl : "none");
    FACT("balance", 0, "%s cones and %s mined", coins(h1, a.bal[0]), coins(h2, a.bal[1]));
    Order *o = find_order(t->ref); if (o && strcmp(o->actor, t->who)) o = NULL; ll left = o && !o->canceled ? o->amount - o->filled : 0;
    FACT("order_found", o != NULL, "%lld", t->ref); FACT("order_left", left, "%s", coins(h1, left * PARTS));
    if (o) { FACT("order_done", o->filled, "%s", coins(h1, o->filled * PARTS)); FACT("order_price", o->price, "%.4f", o->price / 10000.0); }
    int no = 0, nof = 0, nrq = 0, nln = 0; for (int i = 0; i < nO; i++) if (!strcmp(O[i].actor, t->who) && !O[i].canceled && O[i].amount > O[i].filled && O[i].price > 0) no++;
    for (int i = 0; i < nLO; i++) if (!LO[i].off && !strcmp(LO[i].who, t->who) && LO[i].filled < LO[i].amount) nof++; for (int i = 0; i < nLR; i++) if (!LR[i].off && !strcmp(LR[i].who, t->who) && LR[i].filled < LR[i].amount) nrq++; for (int i = 0; i < nLL; i++) if (!LL_[i].closed && !strcmp(LL_[i].borrower, t->who)) nln++;
    FACT("locked", a.locked[0] + a.locked[1], "%s cones and %s mined", coins(h1, a.locked[0]), coins(h2, a.locked[1]));
    FACT("reasons", no + nof + nrq + nln, "%d open order(s), %d lending offer(s), %d waiting borrow request(s), %d running loan(s)", no, nof, nrq, nln);
    return n; }
static void bot(const Tk *t) { Fact F[16]; int nf = facts(t, F); char p[PL], line[900]; path_of(p, "desk.pdl"); FILE *f = fopen(p, "r");
    while (f && fgets(line, sizeof line, f)) { if (line[0] == '#') continue; char *v[8]; if (split(line, v, 8) < 7 || strcmp(v[0], "RULE") || strcmp(v[1], t->topic)) continue;
        Fact *x = NULL; for (int i = 0; i < nf; i++) if (!strcmp(F[i].name, v[2])) x = &F[i];
        ll want = atoll(v[4]); int hit = !strcmp(v[3], "any") || (x && !strcmp(v[3], "gt") && x->value > want) || (x && !strcmp(v[3], "eq") && x->value == want); if (!hit) continue;
        char out[700]; size_t k = 0; for (const char *s = v[6]; *s && k < sizeof out - 1;) { const char *e; if (*s == '{' && (e = strchr(s, '}'))) { for (int i = 0; i < nf; i++) if (strlen(F[i].name) == (size_t)(e - s - 1) && !strncmp(F[i].name, s + 1, e - s - 1)) { k += snprintf(out + k, sizeof out - k, "%s", F[i].text); if (k > sizeof out - 1) k = sizeof out - 1; break; } s = e + 1; } else out[k++] = *s++; }
        out[k] = 0; tk_row("SAY|%lld|%ld|bot|%s\n", t->id, (long)time(NULL), out); tk_row("STATE|%lld|%ld|%s\n", t->id, (long)time(NULL), v[5]); fclose(f); return; }
    if (f) fclose(f); tk_row("SAY|%lld|%ld|bot|I cannot answer this. A person will look at it.\n", t->id, (long)time(NULL)); tk_row("STATE|%lld|%ld|person\n", t->id, (long)time(NULL)); }
static int do_ticket(const char *u, const char *topic, ll ref) { if (strcmp(topic, "lost") && strcmp(topic, "stuck") && strcmp(topic, "locked") && strcmp(topic, "hacked")) { say("Topics: lost, stuck (with the order number), locked, hacked."); return 0; }
    tk_load(); if (nTK >= MAXTK - 1) { say("The ticket queue is full."); return 0; } ll id = next_tk; tk_row("OPEN|%lld|%ld|%s|%s|%lld\n", id, (long)time(NULL), u, topic, ref); tk_load(); for (int i = 0; i < nTK; i++) if (TK[i].id == id) bot(&TK[i]); say("Ticket #%lld opened. Read the answer below.", id); return 1; }
static int do_ticket_say(const char *u, ll id, const char *text, int close) { tk_load(); Tk *t = NULL; for (int i = 0; i < nTK; i++) if (TK[i].id == id) t = &TK[i]; int op = !strcmp(u, desk_operator);
    if (!t || (!op && strcmp(t->who, u))) { say("You have no ticket #%lld.", id); return 0; } if (!strcmp(t->state, "closed")) { say("Ticket #%lld is closed. Open a new one.", id); return 0; }
    if (close) { tk_row("STATE|%lld|%ld|closed\n", id, (long)time(NULL)); say("Ticket #%lld closed.", id); return 1; }
    char b[400]; snprintf(b, sizeof b, "%s", text); clean(b); if (!b[0]) { say("Type your message after the ticket number."); return 0; }
    tk_row("SAY|%lld|%ld|%s|%s\n", id, (long)time(NULL), u, b); tk_row("STATE|%lld|%ld|%s\n", id, (long)time(NULL), op ? "answered" : "person"); say(op ? "Reply sent." : "Sent. A person will read it."); return 1; }

/* ---------------- the books ---------------- */
static int do_books(void) { state_load(); ll have[2] = {0, 0}, owe[2] = {0, 0}; int neg = 0;
    for (int c = 0; c < 2; c++) { mine(c); have[c] = wallet_mc(VAULT, c) * PARTS; }
    for (int i = 0; i < nLL; i++) if (!LL_[i].closed) have[1 - LL_[i].unit] += LL_[i].coll * PARTS;     /* in escrow */
    char r[PL], d[PL]; chain_root(r, 0); snprintf(d, PL, "%.3900s/wallets", r); DIR *dr = opendir(d); struct dirent *e;
    while (dr && (e = readdir(dr))) { if (!account_exists(e->d_name)) continue; Acct a; acct_of(e->d_name, &a); for (int c = 0; c < 2; c++) { owe[c] += a.bal[c]; if (avail(&a, c) < 0) neg++; } } if (dr) closedir(dr);
    for (int i = 0; i < nT; i++) owe[0] += T[i].tfee_parts + T[i].mfee_parts;
    char h[4][32]; int ok = have[0] == owe[0] && have[1] == owe[1] && !neg;
    say("books %s: cones held %s owed %s; mined held %s owed %s; overdrawn %d", ok ? "BALANCE" : "DO NOT BALANCE", coins(h[0], have[0]), coins(h[1], owe[0]), coins(h[2], have[1]), coins(h[3], owe[1]), neg); return ok; }

/* ---------------- one command ---------------- */
static char pending[400] = "";      /* the command waiting for CONFIRM; in memory only, so closing the window does nothing */
static char pending_text[320] = "";
static void custody_line(const char *u, const char *line, int dry) {
    char w[8][200]; memset(w, 0, sizeof w); int n = sscanf(line, "%199s %199s %199s %199s %199s %199s", w[0], w[1], w[2], w[3], w[4], w[5]); const char *v = w[0];
    if (n < 1) return;
    if (!account_exists(u)) { say("Please sign in first."); return; }
    mine(0); mine(1); settle_due(); escrow_sync();
    if (!strcmp(v, "deposit") || !strcmp(v, "withdraw")) do_move(u, v[0] == 'd', w[1], w[2], dry);
    else if (!strcmp(v, "faucet")) do_faucet(u, w[1]);
    else if (!strcmp(v, "buy") || !strcmp(v, "sell")) { ll amt = num(w[2], 3), px = n > 3 ? num(w[3], 4) : 0; if (amt <= 0 || px < 0 || (n > 3 && px == 0)) { say("To %s, type: mined amount price, like: mined 2 0.05 (leave the price out to take what is offered)", v); return; }
        if (!check_order(u, v, w[1], amt, px)) return;
        if (dry) { char h1[32], h2[32]; if (px) say("%s %s mined at %.4f cones each (about %s cones, fee %.0f%% if it fills at once)?", v[0] == 'b' ? "BUY" : "SELL", coins(h1, amt * PARTS), px / 10000.0, coins(h2, amt * px), fee_pct); else say("%s %s mined NOW at whatever the book offers (fee %.0f%%)?", v[0] == 'b' ? "BUY" : "SELL", coins(h1, amt * PARTS), fee_pct); return; }
        state_load(); long long oid = next_oid; place_order(u, v, "mined", (long)amt, (long)px); state_load();
        Order *o = find_order((long)oid); if (!o || strcmp(o->actor, u)) return;                 /* refused: the message says why */
        ll value = 0; for (int i = 0; i < nT; i++) if (!strcmp(T[i].taker, u) && (T[i].buy_id == oid || T[i].sell_id == oid)) value += (ll)T[i].amount * T[i].price;
        char h1[32], h2[32]; const char *did = v[0] == 'b' ? "Bought" : "Sold";
        if (o->filled >= o->amount) say("%s %s mined at an average of %.4f cones (order #%lld, done).", did, coins(h1, o->filled * PARTS), (double)value / o->filled / 10000.0, oid);
        else if (px && o->filled) say("%s %s of %s mined. The rest waits in the book as order #%lld.", did, coins(h1, o->filled * PARTS), coins(h2, o->amount * PARTS), oid);
        else if (px) say("Order #%lld is waiting in the book: %s %s mined at %.4f.", oid, v, coins(h1, o->amount * PARTS), px / 10000.0);
        else if (o->filled) say("%s %s of %s mined. The rest was dropped: no more offers, or not enough coins.", did, coins(h1, o->filled * PARTS), coins(h2, o->amount * PARTS));
        else say("Nothing to %s right now. No order was left open.", v); }
    else if (!strcmp(v, "cancel")) cancel_order(u, (long)atoll(w[1]));
    else if (!strcmp(v, "lend")) do_offer(u, w[1], w[2], w[3], w[4], !strcmp(w[5], "renew"), dry);
    else if (!strcmp(v, "borrow")) do_request(u, w[1], w[2], w[3], dry);
    else if (!strcmp(v, "unlend") || !strcmp(v, "unborrow")) do_unlend(u, atoll(w[1]), v[2] == 'l');
    else if (!strcmp(v, "repay")) do_repay_loan(u, atoll(w[1]), w[2], dry);
    else if (!strcmp(v, "ticket")) do_ticket(u, w[1], atoll(w[2]));
    else if (!strcmp(v, "say") || !strcmp(v, "close")) { const char *rest = line + strlen(v); while (*rest == ' ') rest++; while (*rest && *rest != ' ') rest++; do_ticket_say(u, atoll(w[1]), rest, v[0] == 'c'); }
    else if (!strcmp(v, "books")) do_books();
    else say("Unknown command."); }
static int needs_confirm(const char *line) { static const char *K[] = { "deposit ", "withdraw ", "buy ", "sell ", "lend ", "borrow ", "repay " }; for (int i = 0; i < 7; i++) if (!strncmp(line, K[i], strlen(K[i]))) return 1; return 0; }
/* from the window: the name is the signed-in one, never typed; money waits for CONFIRM */
static void window_line(const char *arg) { char b[400]; snprintf(b, sizeof b, "%s", arg); trim(b); char verb[16] = "", a1[64] = "", a2[64] = ""; sscanf(b, "%15s %63s %63s", verb, a1, a2);
    if (!strcmp(verb, "confirm")) { if (!pending[0]) { say("Nothing is waiting to be confirmed."); return; } char p[400]; snprintf(p, sizeof p, "%s", pending); pending[0] = pending_text[0] = 0; custody_line(me_user, p, 0); return; }
    pending[0] = pending_text[0] = 0;
    if (!strcmp(verb, "back")) { say("Cancelled. Nothing was moved."); return; }
    if (!strcmp(verb, "signup") || !strcmp(verb, "signin")) { if (!a1[0] || !a2[0]) { say("Type your name, a space, then your password."); return; } if (verb[4] == 'u' ? do_signup(a1, a2) : do_signin(a1, a2)) { snprintf(me_user, sizeof me_user, "%s", a1); snprintf(cur_tab, sizeof cur_tab, "wallet"); } return; }
    if (!strcmp(verb, "signout")) { me_user[0] = 0; say("Signed out."); return; }
    if (needs_confirm(b)) { msg[0] = 0; custody_line(me_user, b, 1); if (strchr(msg, '?')) { snprintf(pending, sizeof pending, "%s", b); snprintf(pending_text, sizeof pending_text, "%.319s", msg); say("Check it, then press CONFIRM or BACK."); } return; }
    custody_line(me_user, b, 0); }

/* ---------------- window rows ---------------- */
#define ROW(pre, i, ...) do { fprintf(f, "%s_%d_text=", pre, i); fprintf(f, __VA_ARGS__); fputc('\n', f); } while (0)
/* long sentences are cut into rows of about 92 letters */
static int wrap(FILE *f, const char *pre, int k, int max, const char *lead, const char *s) { char ln[200]; int first = 1; while (*s && k < max) { int len = (int)strlen(s), cut = len > 84 ? 84 : len; if (cut < len) { while (cut > 40 && s[cut] != ' ') cut--; } snprintf(ln, sizeof ln, "%s%.*s", first ? lead : "      ", cut, s); ROW(pre, k, "%s", ln); k++; s += cut; while (*s == ' ') s++; first = 0; } return k; }
static void custody_ui(FILE *f) {
    int in = me_user[0] != 0; fprintf(f, "custody=1\nclassic=\nsigned_in=%s\nsigned_out=%s\nme=%s\n", in ? "1" : "", in ? "" : "1", me_user);
    fprintf(f, "has_confirm=%s\nconfirm_text_0=", pending[0] ? "1" : ""); { const char *s = pending_text; int cut = (int)strlen(s) > 84 ? 84 : (int)strlen(s); if (s[cut]) while (cut > 40 && s[cut] != ' ') cut--; fprintf(f, "%.*s\nconfirm_text_1=%.110s\n", cut, s, s + cut + (s[cut] == ' ')); }
    int tw = in && !strcmp(cur_tab, "wallet"), tc = in && !strcmp(cur_tab, "chart"), tt = in && !strcmp(cur_tab, "market"), tl = in && !strcmp(cur_tab, "loans"), th = in && !strcmp(cur_tab, "help");
    fprintf(f, "sec_chart=%s\n", tc ? "1" : ""); fprintf(f, "sec_wallet=%s\nsec_trade=%s\nsec_lend=%s\nsec_help=%s\ncls_wallet=%s\ncls_help=%s\n", tw ? "1" : "", tt ? "1" : "", tl ? "1" : "", th ? "1" : "", tw ? "active" : "", th ? "active" : "");
    int nw = 0, nm = 0, nl = 0, nh = 0; char h[4][32];
    if (in) { Acct a; state_load(); acct_of(me_user, &a);
        ROW("w", nw, "%-7s %15s %17s %12s %12s", "COIN", "IN YOUR WALLET", "ON THE EXCHANGE", "LOCKED", "FREE"); nw++;
        for (int c = 0; c < 2; c++) { ROW("w", nw, "%-7s %15s %17s %12s %12s", UN[c], coins(h[0], wallet_mc(me_user, c) * PARTS), coins(h[1], a.bal[c]), coins(h[2], a.locked[c]), coins(h[3], avail(&a, c))); nw++; }
        /* my orders */
        for (int i = nO - 1; i >= 0 && nm < 5; i--) { Order *o = &O[i]; if (o->canceled || o->amount <= o->filled || strcmp(o->actor, me_user)) continue; ROW("m", nm, "Order #%ld  %s %s of %s mined left at %.4f", o->id, o->side, coins(h[0], (o->amount - o->filled) * PARTS), coins(h[1], o->amount * PARTS), o->price / 10000.0); nm++; }
        if (!nm) { ROW("m", nm, "You have no open orders."); nm++; }
        /* lending */
        ll last_rate[2] = {0, 0}; for (int i = 0; i < nLL; i++) last_rate[LL_[i].unit] = LL_[i].rate;
        for (int c = 0; c < 2; c++) { ll lo = 0, amt = 0, want = 0; for (int i = 0; i < nLO; i++) { LOffer *o = &LO[i]; if (o->off || o->unit != c || o->filled >= o->amount) continue; amt += o->amount - o->filled; if (!lo || o->rate < lo) lo = o->rate; } for (int i = 0; i < nLR; i++) if (!LR[i].off && LR[i].unit == c) want += LR[i].amount - LR[i].filled;
            char now_rate[40] = "none yet", best[40] = "none"; if (last_rate[c]) snprintf(now_rate, 40, "%.2f%% a day", last_rate[c] / 100.0); if (lo) snprintf(best, 40, "%.2f%%", lo / 100.0);
            ROW("ld", nl, "%s: last loan %s | cheapest offer %s | on offer %s | wanted %s", UN[c], now_rate, best, coins(h[0], amt * PARTS), coins(h[1], want * PARTS)); nl++; }
        for (int c = 0; c < 2; c++) { ll done = -1; for (int k = 0; k < 4; k++) { ll r = 0, sum = 0; for (int i = 0; i < nLO; i++) if (!LO[i].off && LO[i].unit == c && LO[i].filled < LO[i].amount && LO[i].rate > done && (!r || LO[i].rate < r)) r = LO[i].rate; if (!r) break; for (int i = 0; i < nLO; i++) if (!LO[i].off && LO[i].unit == c && LO[i].rate == r) sum += LO[i].amount - LO[i].filled; ROW("ld", nl, "  book %s: %s at %.2f%% a day", UN[c], coins(h[0], sum * PARTS), r / 100.0); nl++; done = r; } }
        for (int i = nLO - 1; i >= 0 && nl < 14; i--) { LOffer *o = &LO[i]; if (o->off || strcmp(o->who, me_user) || o->filled >= o->amount) continue; ROW("ld", nl, "Your offer #%lld: %s %s at %.2f%% for %lld days%s", o->id, coins(h[0], (o->amount - o->filled) * PARTS), UN[o->unit], o->rate / 100.0, o->days, o->autor ? " (renews)" : ""); nl++; }
        for (int i = nLR - 1; i >= 0 && nl < 16; i--) { LReq *q = &LR[i]; if (q->off || strcmp(q->who, me_user) || q->filled >= q->amount) continue; ROW("ld", nl, "Your request #%lld: still waiting for %s %s", q->id, coins(h[0], (q->amount - q->filled) * PARTS), UN[q->unit]); nl++; }
        for (int i = nLL - 1; i >= 0 && nl < 24; i--) { LLoan *l = &LL_[i]; int b = !strcmp(l->borrower, me_user); if (!b && strcmp(l->lender, me_user)) continue; char st[60]; ll left = loan_due(l) - time(NULL); if (l->defaulted) snprintf(st, 60, "NOT REPAID, collateral paid out"); else if (l->closed) snprintf(st, 60, "repaid"); else { time_t due = loan_due(l); struct tm tm; localtime_r(&due, &tm); strftime(st, 60, "due %d %b %H:%M", &tm); (void)left; }
            ROW("ld", nl, "Loan #%lld: you %s %s %s %s %s | owed %s | %s", l->id, b ? (l->closed ? "borrowed" : "owe") : "lent", coins(h[0], l->amount * PARTS), UN[l->unit], b ? "to" : "to", b ? l->lender : l->borrower, coins(h[1], loan_debt(l, time(NULL)) + PARTS - 1), st); nl++; }
        /* tickets: the operator also sees those waiting for a person */
        tk_load(); int op = !strcmp(me_user, desk_operator), shown = 0; for (int i = nTK - 1; i >= 0 && shown < 3 && nh < 22; i--) { Tk *t = &TK[i]; if (strcmp(t->who, me_user) && !(op && !strcmp(t->state, "person"))) continue; shown++;
            ROW("h", nh, "Ticket #%lld  %s  (%s)  from %s", t->id, t->topic, !strcmp(t->state, "person") ? "waiting for a person" : t->state, t->who); nh++;
            char p[PL], line[900]; book_path(p, "ledger/tickets.txt"); FILE *tf = fopen(p, "r"); while (tf && fgets(line, sizeof line, tf)) { char *v[5]; if (split(line, v, 5) < 5 || strcmp(v[0], "SAY") || atoll(v[1]) != t->id) continue; char lead[60]; snprintf(lead, 60, "   %s: ", v[3]); nh = wrap(f, "h", nh, 24, lead, v[4]); } if (tf) fclose(tf); }
        if (!nh) { ROW("h", nh, "No tickets. Press a button above if something looks wrong."); nh++; } }
    fprintf(f, "n_w=%d\nn_m=%d\nn_ld=%d\nn_h=%d\n", nw, nm, nl, nh); }
