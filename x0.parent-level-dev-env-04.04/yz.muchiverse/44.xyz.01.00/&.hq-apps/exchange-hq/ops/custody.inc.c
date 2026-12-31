/* custody.inc.c - part of exchange_manager.c (one program; split only so a person can read it). Test coins only.
 * On when exchange.pdl has `CUSTODY | enabled | 1`. See ../DESIGN.md.
 * Two places for coins: your chain wallet, and your account here (held by the vault wallet). Balances are never stored: they are
 * added up from the chain, ledger/trades.txt and ledger/lend.txt every time. Amounts inside are "parts" = 1/10000 millicone.
 *   ledger/lend.txt   OFFER|id|ts|lender|unit|amount|rate_bp|days|auto      UNOFFER|id|ts|who
 *                     REQ|id|ts|borrower|unit|amount|max_rate_bp|price_bp|coll_pct      UNREQ|id|ts|who
 *                     FILL|loan|ts|offer|req|amount|rate_bp|days|coll_mc|borrower|lender|unit|price_bp|day_seconds
 *                     REPAY|loan|ts|borrower|interest_parts|principal_parts      DEFAULT|loan|ts|to_lender_mc|back_mc|debt_parts
 */
typedef long long ll;
#define PARTS 10000LL
#define VAULT "xch_vault"
static const char *UN[2] = { "cones", "mined" };      /* custody coins: 0 = the preferred one */
static char CHAIN_ID[2][32] = { "xcones", "xmined" };
static int coin_of(const char *s) { for (int i = 0; i < 2; i++) if (!strcmp(s, UN[i])) return i; return -1; }

/* ---------------- running the house chain ops ---------------- */
static void chain_root(char *o, int c) { snprintf(o, PL, "%s/chain/chains/%s", book, CHAIN_ID[c]); }
static int run_op(const char *root, const char *name, char *out, size_t cap, const char *a1, const char *a2, const char *a3, const char *a4, const char *a5) {
    char exe[PL]; snprintf(exe, PL, "%s/041.pal-chain⛓️/ops/+x/%s.+x", house, name); int fd[2]; if (pipe(fd)) return 99;
    pid_t c = fork(); if (c == 0) { dup2(fd[1], 1); dup2(fd[1], 2); close(fd[0]); close(fd[1]); setenv("PRISC_PROJECT_ROOT", root, 1); execl(exe, exe, a1, a2, a3, a4, a5, (char *)NULL); _exit(97); }
    close(fd[1]); size_t n = 0; char buf[512]; ssize_t r; while ((r = read(fd[0], buf, sizeof buf)) > 0) if (out && n + r < cap) { memcpy(out + n, buf, r); n += r; }
    close(fd[0]); if (out && cap) out[n] = 0; int st = 0; if (c < 0 || waitpid(c, &st, 0) != c) return 99; return WIFEXITED(st) ? WEXITSTATUS(st) : 99; }
static int pending_nonempty(int c) { char p[PL], r[PL]; chain_root(r, c); snprintf(p, PL, "%.3900s/data/pending_tx.txt", r); struct stat sb; return !stat(p, &sb) && sb.st_size > 0; }
static void mine(int c) { if (!pending_nonempty(c)) return; char r[PL]; chain_root(r, c); run_op(r, "chain_miner", NULL, 0, "xch_miner", "--blocks", "1", NULL, NULL); }
static ll wallet_mc(const char *who, int c) { char r[PL], out[200] = ""; chain_root(r, c); if (run_op(r, "chain_balance", out, sizeof out, who, NULL, NULL, NULL, NULL)) return 0; return atoll(out); }

static void set_row(const char *path, const char *key, const char *val) {   /* rewrite one value in a chain.pdl we just made */
    FILE *f = fopen(path, "r"); if (!f) return; static char all[4000]; size_t n = 0; char line[300];
    while (fgets(line, sizeof line, f)) { char *a = strchr(line, '|'), *b = a ? strchr(a + 1, '|') : NULL; if (b && strstr(line, key) && strstr(line, key) < b) snprintf(line + (b - line) + 1, sizeof line - (b - line) - 1, " %s\n", val); n += snprintf(all + n, sizeof all - n, "%s", line); if (n >= sizeof all) break; }
    fclose(f); f = fopen(path, "w"); if (f) { fputs(all, f); fclose(f); } }
static int ensure_chains(void) {   /* make the two test chains once; returns 0 when the chain ops are missing */
    char root[PL], p[PL]; snprintf(root, PL, "%s/chain", book); mkdir(root, 0755); snprintf(p, PL, "%.3900s/ops", root); struct stat sb;
    if (lstat(p, &sb)) { char t[PL]; snprintf(t, PL, "%s/041.pal-chain⛓️/ops", house); if (symlink(t, p)) return 0; }
    for (int c = 0; c < 2; c++) { char r[PL]; chain_root(r, c); snprintf(p, PL, "%.3900s/chain.pdl", r); if (!stat(p, &sb)) continue;
        if (run_op(root, "chain_new", NULL, 0, CHAIN_ID[c], "--cap", "0", NULL, NULL)) return 0;
        set_row(p, "initial_millicones", "1"); set_row(p, "halving_blocks", "1000000000"); set_row(p, "amount_millicones ", "100000"); set_row(p, "cooldown_seconds", "60"); set_row(p, "daily_cap_millicones_per_wallet", "1000000");
        { unsigned char b[24] = {0}; char pw[49]; FILE *u = fopen("/dev/urandom", "r"); if (u) { if (fread(b, 1, sizeof b, u) != sizeof b) b[0] = 0; fclose(u); } for (int i = 0; i < 24; i++) snprintf(pw + 2 * i, 3, "%02x", b[i]);   /* nobody signs in as the vault */
          run_op(r, "chain_create_wallet", NULL, 0, VAULT, pw, NULL, NULL, NULL); } }
    return 1; }

/* ---------------- accounts ---------------- */
static int good_name(const char *s) { size_t n = strlen(s); if (n < 3 || n > 16) return 0; for (; *s; s++) if (!(islower((unsigned char)*s) || isdigit((unsigned char)*s) || *s == '_')) return 0; return 1; }
static int account_exists(const char *u) { if (!good_name(u)) return 0; char r[PL], p[PL]; chain_root(r, 0); snprintf(p, PL, "%.3900s/wallets/%s/wallet.txt", r, u); struct stat sb; return !stat(p, &sb); }
static int do_signup(const char *u, const char *pw) {
    if (!good_name(u)) { say("A name is 3 to 16 small letters, digits or _."); return 0; } if (!strncmp(u, "xch", 3)) { say("Names starting with xch belong to the exchange."); return 0; }
    if (!strcmp(u, desk_operator) && !getenv("XCH_OPERATOR")) { say("That name belongs to the person who runs the exchange."); return 0; }
    if (strlen(pw) < 4) { say("A password needs at least 4 characters."); return 0; } if (account_exists(u)) { say("The name %s is taken. Sign in, or pick another.", u); return 0; }
    for (int c = 0; c < 2; c++) { char r[PL]; chain_root(r, c); if (run_op(r, "chain_create_wallet", NULL, 0, u, pw, NULL, NULL, NULL)) { say("Could not make the wallet on chain %s.", CHAIN_ID[c]); return 0; } }
    say("Welcome, %s. Your two test wallets are ready. Press a Get test coins button to begin.", u); return 1; }
static int do_signin(const char *u, const char *pw) { char r[PL]; chain_root(r, 0);
    if (!account_exists(u) || run_op(r, "chain_login", NULL, 0, u, pw, NULL, NULL, NULL)) { say("Name or password is wrong. New here? Use the Create account line."); return 0; } say("Signed in as %s.", u); return 1; }

/* ---------------- what an account holds ---------------- */
typedef struct { ll bal[2], locked[2]; } Acct;
static ll avail(const Acct *a, int c) { return a->bal[c] - a->locked[c]; }
/* chain transfers in and out of the vault. Coins count as IN once mined, as OUT as soon as they are queued. */
static void chain_flows(const char *u, int c, Acct *a) { char r[PL], p[PL]; chain_root(r, c); static char line[1 << 14];
    for (int pend = 0; pend < 2; pend++) { snprintf(p, PL, "%.3900s/data/%s", r, pend ? "pending_tx.txt" : "blockchain.txt"); FILE *f = fopen(p, "r"); if (!f) continue;
        while (fgets(line, sizeof line, f)) { char *sp = NULL; for (char *tx = strtok_r(line, ";\n", &sp); tx; tx = strtok_r(NULL, ";\n", &sp)) {
                char *t = tx; for (; *t; t++) if (!strncmp(t, "TX|", 3) && (t == tx || t[-1] == '|')) break; if (!*t) continue; char from[48], to[48]; ll amt; if (sscanf(t, "TX|%47[^|]|%47[^|]|%lld", from, to, &amt) != 3) continue;
                if (!pend && !strcmp(from, u) && !strcmp(to, VAULT)) a->bal[c] += amt * PARTS; if (!strcmp(from, VAULT) && !strcmp(to, u)) a->bal[c] -= amt * PARTS; } }
        fclose(f); } }

/* ---------------- the lending ledger ---------------- */
typedef struct { ll id, ts, amount, filled, rate, days; char who[48]; int unit, autor, off; } LOffer;
typedef struct { ll id, ts, amount, filled, max_rate, price, pct; char who[48]; int unit, off; } LReq;
typedef struct { ll id, ts, offer, req, amount, rate, days, day, coll, price, principal, carry, last, paid_int; char borrower[48], lender[48]; int unit, closed, defaulted; ll to_lender, back; } LLoan;
#define MAXLB 4000
static LOffer LO[MAXLB]; static LReq LR[MAXLB]; static LLoan LL_[MAXLB]; static int nLO, nLR, nLL; static ll next_lend = 1;
static ll loan_due(const LLoan *l) { return l->ts + l->days * l->day; }
static ll loan_accrued(const LLoan *l, ll t) { if (t > loan_due(l)) t = loan_due(l); if (t <= l->last) return 0; return (ll)((long double)l->principal * l->rate / 10000.0L * (t - l->last) / l->day); }
static ll loan_interest_due(const LLoan *l, ll t) { return l->carry + loan_accrued(l, t); }
static ll loan_debt(const LLoan *l, ll t) { return l->closed ? 0 : l->principal + loan_interest_due(l, t); }
static void lend_load(void) { char p[PL], line[500]; book_path(p, "ledger/lend.txt"); nLO = nLR = nLL = 0; next_lend = 1; FILE *f = fopen(p, "r"); if (!f) return;
    while (fgets(line, sizeof line, f)) { char *v[16]; int n = split(line, v, 16); if (n < 4) continue; ll id = atoll(v[1]), ts = atoll(v[2]); if (id >= next_lend) next_lend = id + 1;
        if (!strcmp(v[0], "OFFER") && n >= 9 && nLO < MAXLB) { LOffer *o = &LO[nLO++]; memset(o, 0, sizeof *o); o->id = id; o->ts = ts; snprintf(o->who, 48, "%s", v[3]); o->unit = coin_of(v[4]); o->amount = atoll(v[5]); o->rate = atoll(v[6]); o->days = atoll(v[7]); o->autor = atoi(v[8]); }
        else if (!strcmp(v[0], "REQ") && n >= 9 && nLR < MAXLB) { LReq *q = &LR[nLR++]; memset(q, 0, sizeof *q); q->id = id; q->ts = ts; snprintf(q->who, 48, "%s", v[3]); q->unit = coin_of(v[4]); q->amount = atoll(v[5]); q->max_rate = atoll(v[6]); q->price = atoll(v[7]); q->pct = atoll(v[8]); }
        else if (!strcmp(v[0], "UNOFFER")) { for (int i = 0; i < nLO; i++) if (LO[i].id == id) LO[i].off = 1; }
        else if (!strcmp(v[0], "UNREQ")) { for (int i = 0; i < nLR; i++) if (LR[i].id == id) LR[i].off = 1; }
        else if (!strcmp(v[0], "FILL") && n >= 13 && nLL < MAXLB) { LLoan *l = &LL_[nLL++]; memset(l, 0, sizeof *l); l->id = id; l->ts = l->last = ts; l->offer = atoll(v[3]); l->req = atoll(v[4]); l->amount = atoll(v[5]); l->rate = atoll(v[6]); l->days = atoll(v[7]); l->coll = atoll(v[8]); snprintf(l->borrower, 48, "%s", v[9]); snprintf(l->lender, 48, "%s", v[10]); l->unit = coin_of(v[11]); l->price = atoll(v[12]); l->day = n >= 14 ? atoll(v[13]) : day_s; if (l->day < 1) l->day = 1; l->principal = l->amount * PARTS;
            for (int i = 0; i < nLO; i++) if (LO[i].id == l->offer) LO[i].filled += l->amount; for (int i = 0; i < nLR; i++) if (LR[i].id == l->req) LR[i].filled += l->amount; }
        else if (!strcmp(v[0], "REPAY") && n >= 6) { for (int i = 0; i < nLL; i++) if (LL_[i].id == id) { LLoan *l = &LL_[i]; ll ip = atoll(v[4]), pp = atoll(v[5]); l->carry += loan_accrued(l, ts) - ip; l->paid_int += ip; l->principal -= pp; l->last = ts < loan_due(l) ? ts : loan_due(l); if (l->principal <= 0 && l->carry <= 0) l->closed = 1; } }
        else if (!strcmp(v[0], "DEFAULT") && n >= 6) { for (int i = 0; i < nLL; i++) if (LL_[i].id == id) { LL_[i].closed = LL_[i].defaulted = 1; LL_[i].to_lender = atoll(v[3]); LL_[i].back = atoll(v[4]); } } }
    fclose(f); }
static void lend_row(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void lend_row(const char *fmt, ...) { char line[500]; va_list ap; va_start(ap, fmt); vsnprintf(line, sizeof line, fmt, ap); va_end(ap); book_append("ledger/lend.txt", line); }
/* collateral in the other coin for `amount` of coin `c` at `price` (cones per mined, bp), rounded up */
static ll coll_need(int c, ll amount, ll price, ll pct) { if (amount <= 0) return 0; __int128 n, d; if (c == 1) { n = (__int128)amount * price * pct; d = 10000 * 100; } else { n = (__int128)amount * 10000 * pct; d = (__int128)price * 100; } return (ll)((n + d - 1) / d); }

static void acct_of(const char *u, Acct *a) {
    memset(a, 0, sizeof *a); for (int c = 0; c < 2; c++) chain_flows(u, c, a);
    for (int i = 0; i < nT; i++) { Trade *t = &T[i]; if (strcmp(t->unit, "mined")) continue; int tk = !strcmp(t->taker, u), mk = !strcmp(t->maker, u); if (!tk && !mk) continue; ll v = (ll)t->amount * t->price; int tbuy = !strcmp(t->side, "buy");
        if (tk) { if (tbuy) { a->bal[1] += t->amount * PARTS; a->bal[0] -= v + t->tfee_parts; } else { a->bal[1] -= t->amount * PARTS; a->bal[0] += v - t->tfee_parts; } }
        if (mk) { if (tbuy) { a->bal[1] -= t->amount * PARTS; a->bal[0] += v - t->mfee_parts; } else { a->bal[1] += t->amount * PARTS; a->bal[0] -= v + t->mfee_parts; } } }
    for (int i = 0; i < nO; i++) { Order *o = &O[i]; ll rem = o->amount - o->filled; if (o->canceled || rem <= 0 || strcmp(o->actor, u) || o->price <= 0) continue; if (!strcmp(o->side, "sell")) a->locked[1] += rem * PARTS; else a->locked[0] += (ll)((__int128)rem * o->price * (100 + (ll)(fee_pct > maker_pct ? fee_pct : maker_pct)) / 100); }
    for (int i = 0; i < nLO; i++) if (!LO[i].off && !strcmp(LO[i].who, u)) a->locked[LO[i].unit] += (LO[i].amount - LO[i].filled) * PARTS;
    for (int i = 0; i < nLR; i++) if (!LR[i].off && !strcmp(LR[i].who, u)) a->locked[1 - LR[i].unit] += coll_need(LR[i].unit, LR[i].amount - LR[i].filled, LR[i].price, LR[i].pct) * PARTS;
    for (int i = 0; i < nLL; i++) { LLoan *l = &LL_[i]; int u_b = !strcmp(l->borrower, u), u_l = !strcmp(l->lender, u); if (!u_b && !u_l) continue;
        if (u_b) a->bal[l->unit] += l->amount * PARTS; if (u_l) a->bal[l->unit] -= l->amount * PARTS;
        if (u_b && !l->closed) { a->locked[1 - l->unit] += l->coll * PARTS; }
        if (l->defaulted) { if (u_b) a->bal[1 - l->unit] -= l->to_lender * PARTS; if (u_l) a->bal[1 - l->unit] += l->to_lender * PARTS; } }
    /* repayments move coins borrower -> lender */
    { char p[PL], line[500]; book_path(p, "ledger/lend.txt"); FILE *f = fopen(p, "r"); if (!f) return;
      while (fgets(line, sizeof line, f)) { if (strncmp(line, "REPAY|", 6)) continue; char *v[7]; if (split(line, v, 7) < 6) continue; ll id = atoll(v[1]), amt = atoll(v[4]) + atoll(v[5]);
          for (int i = 0; i < nLL; i++) if (LL_[i].id == id) { if (!strcmp(LL_[i].borrower, u)) a->bal[LL_[i].unit] -= amt; if (!strcmp(LL_[i].lender, u)) a->bal[LL_[i].unit] += amt; } }
      fclose(f); } }
static void state_load(void) { load_all(); lend_load(); }
static void acct_now(const char *u, Acct *a) { state_load(); acct_of(u, a); }

/* ---------------- plain numbers ---------------- */
static const char *coins(char *o, ll parts) { ll a = parts < 0 ? -parts : parts; snprintf(o, 32, "%s%lld.%03lld", parts < 0 ? "-" : "", a / (1000 * PARTS), a / PARTS % 1000); return o; }
/* "1.5" -> 1500 (places 3). Refuses signs, commas, too many decimals and huge numbers. */
static ll num(const char *s, int places) { ll v = 0; int digits = 0, dec = -1; for (; *s; s++) { if (*s == '.' && dec < 0) { dec = 0; continue; } if (!isdigit((unsigned char)*s)) return -1; if (dec >= 0 && ++dec > places) return -1; v = v * 10 + (*s - '0'); if (++digits > 12) return -1; } if (!digits) return -1; for (int i = dec < 0 ? 0 : dec; i < places; i++) v *= 10; return v > 10000000000000LL ? -1 : v; }   /* so that amount * PARTS cannot overflow */

/* ---------------- deposit, withdraw, test coins ---------------- */
static int do_move(const char *u, int in, const char *coin, const char *amt, int dry) {
    int c = coin_of(coin); ll mc = num(amt, 3); if (c < 0) { say("Coin must be cones or mined."); return 0; } if (mc <= 0) { say("Type an amount above 0, with at most 3 decimals, like 1.5"); return 0; }
    char h1[32], h2[32]; mine(c);
    if (in) { ll w = wallet_mc(u, c); if (mc > w) { say("Your wallet holds %s %s. You cannot deposit %s.", coins(h1, w * PARTS), coin, coins(h2, mc * PARTS)); return 0; } }
    else { Acct a; acct_now(u, &a); if (mc * PARTS > avail(&a, c)) { say("You can withdraw at most %s %s (the rest is locked or not yours).", coins(h1, avail(&a, c) / PARTS * PARTS), coin); return 0; } }
    if (dry) { say(in ? "Move %s %s from YOUR WALLET to the EXCHANGE?" : "Move %s %s from the EXCHANGE back to YOUR WALLET?", coins(h1, mc * PARTS), coin); return 1; }
    char r[PL], n[24], out[300] = ""; chain_root(r, c); snprintf(n, 24, "%lld", mc);
    if (run_op(r, "chain_send", out, sizeof out, in ? u : VAULT, in ? VAULT : u, n, NULL, NULL)) { out[strcspn(out, "\n")] = 0; say("The chain refused: %s", out); return 0; }
    mine(c); say(in ? "Deposited %s %s. It is now on the exchange." : "Withdrew %s %s. It is now in your wallet.", coins(h1, mc * PARTS), coin); return 1; }
static int do_faucet(const char *u, const char *coin) { int c = coin_of(coin); if (c < 0) { say("Coin must be cones or mined."); return 0; } char r[PL], out[300] = ""; chain_root(r, c); int rc = run_op(r, "chain_faucet", out, sizeof out, u, NULL, NULL, NULL, NULL);
    if (rc) { say(rc == 3 ? "Please wait a minute before asking for more test %s." : "The test coin tap refused (%s).", coin); return 0; } mine(c); say("Test %s added to your wallet. Deposit them to use them here.", coin); return 1; }

/* ---------------- orders ---------------- */
static int check_order(const char *u, const char *side, const char *unit, ll amount, ll price) {
    if (strcmp(unit, "mined")) { say("You trade mined for cones. Coin must be mined."); return 0; } if (amount <= 0) { say("Type an amount above 0, like 1.5"); return 0; }
    if (amount > 1000000000000LL || price > 1000000000LL) { say("That number is too large."); return 0; }
    if (nO >= MAXO - 1 || nT >= MAXT - 2000) { say("The order book is full. Tell the person who runs the exchange."); return 0; }
    Acct a; acct_now(u, &a); char h1[32], h2[32]; int buy = !strcmp(side, "buy");
    if (price > 0 && amount * price < PARTS) { say("That order is worth less than 0.001 cones. Make it bigger."); return 0; }
    if (!buy && amount * PARTS > avail(&a, 1)) { say("Not enough mined on the exchange: you have %s free. Deposit first, or sell less.", coins(h1, avail(&a, 1))); return 0; }
    if (buy) { ll need = price > 0 ? (ll)((__int128)amount * price * (100 + (ll)(fee_pct > maker_pct ? fee_pct : maker_pct)) / 100) : 1; if (need > avail(&a, 0)) { say("Not enough cones on the exchange: you need %s (fee included) and have %s free.", coins(h2, need), coins(h1, avail(&a, 0))); return 0; } }
    return 1; }

/* ---------------- lending ---------------- */
static void match_lending(int c) {
    for (;;) { state_load(); LReq *q = NULL; LOffer *best = NULL;
        for (int i = 0; i < nLR && !best; i++) { if (LR[i].off || LR[i].unit != c || LR[i].filled >= LR[i].amount) continue;          /* oldest waiting request first */
            for (int j = 0; j < nLO; j++) { LOffer *o = &LO[j]; if (o->off || o->unit != c || o->filled >= o->amount || !strcmp(o->who, LR[i].who) || (LR[i].max_rate && o->rate > LR[i].max_rate)) continue; if (!best || o->rate < best->rate || (o->rate == best->rate && o->id < best->id)) { best = o; q = &LR[i]; } } }
        if (!best || nLL >= MAXLB - 1) return;
        ll rem = q->amount - q->filled, take = best->amount - best->filled; if (take > rem) take = rem; ll coll = coll_need(c, rem, q->price, q->pct) - coll_need(c, rem - take, q->price, q->pct);
        lend_row("FILL|%lld|%ld|%lld|%lld|%lld|%lld|%lld|%lld|%s|%s|%s|%lld|%ld\n", next_lend, (long)time(NULL), best->id, q->id, take, best->rate, best->days, coll, q->who, best->who, UN[c], q->price, day_s); } }
/* make the chain's escrow agree with the lending ledger (safe to run again after a crash) */
static int escrow_state(const char *id, int c, int *refunded) { char r[PL], p[PL], k1[80], k2[80]; chain_root(r, c); int locked = 0; *refunded = 0; snprintf(k1, 80, "LOCK|%s|", id); snprintf(k2, 80, "REFUND|%s|", id); static char line[1 << 14];
    for (int i = 0; i < 2; i++) { snprintf(p, PL, "%.3900s/data/%s", r, i ? "pending_tx.txt" : "blockchain.txt"); FILE *f = fopen(p, "r"); if (!f) continue; while (fgets(line, sizeof line, f)) { char *h; if ((h = strstr(line, k1)) && (h == line || h[-1] == '|' || h[-1] == ';')) locked = 1; if (strstr(line, k2)) *refunded = 1; } fclose(f); }
    return locked; }
static void escrow_sync(void) { static int done[MAXLB];
    for (int i = 0; i < nLL; i++) { LLoan *l = &LL_[i]; if (done[i] == 2) continue; int c = 1 - l->unit, ref; char id[40], n[24], r[PL]; snprintf(id, 40, "loan%lld", l->id); snprintf(n, 24, "%lld", l->coll); chain_root(r, c);
        if (l->coll <= 0) continue; int lk = escrow_state(id, c, &ref);
        if (!lk) { run_op(r, "chain_escrow", NULL, 0, "lock", id, VAULT, n, "xch"); mine(c); lk = escrow_state(id, c, &ref); }
        if (l->closed && lk && !ref) { run_op(r, "chain_escrow", NULL, 0, "refund", id, "xch", VAULT, n); mine(c); escrow_state(id, c, &ref); }
        if (l->closed && ref) done[i] = 2; } }
static void post_offer(const char *u, int c, ll mc, ll rate, ll days, int autor) { lend_row("OFFER|%lld|%ld|%s|%s|%lld|%lld|%lld|%d\n", next_lend, (long)time(NULL), u, UN[c], mc, rate, days, autor); }
/* loans past their term and not repaid */
static void settle_due(void) { ll now = time(NULL); state_load();
    for (int i = 0; i < nLL; i++) { LLoan *l = &LL_[i]; if (l->closed || now <= loan_due(l)) continue; ll debt = loan_debt(l, now); int ui = unit_index("mined"); ll price = ui >= 0 ? U[ui].avg : l->price; if (price <= 0) price = l->price;
        ll mc = (debt + PARTS - 1) / PARTS, take = coll_need(l->unit, mc, price, 100 + penalty_pct); if (take > l->coll) take = l->coll;
        lend_row("DEFAULT|%lld|%ld|%lld|%lld|%lld\n", l->id, (long)now, take, l->coll - take, debt); l->closed = 1; } }
static int do_offer(const char *u, const char *coin, const char *amt, const char *rate_s, const char *days_s, int autor, int dry) {
    int c = coin_of(coin); ll mc = num(amt, 3), rate = num(rate_s, 2), days = num(days_s, 0); char h1[32], h2[32];
    if (c < 0 || mc <= 0) { say("To lend, type: coin amount percent-per-day days, like: cones 5 1 2"); return 0; } if (rate < 1 || rate > max_rate) { say("The daily rate must be from 0.01 to %.2f percent.", max_rate / 100.0); return 0; } if (days < 1 || days > max_days) { say("The term must be from 1 to %ld days.", max_days); return 0; }
    Acct a; acct_now(u, &a); if (mc * PARTS > avail(&a, c)) { say("You have %s %s free on the exchange. You cannot lend %s.", coins(h1, avail(&a, c)), coin, coins(h2, mc * PARTS)); return 0; } if (nLO >= MAXLB - 1) { say("The lending book is full."); return 0; }
    if (dry) { say("Offer to lend %s %s at %.2f%% a day for %lld days%s? It stays locked until taken or withdrawn.", coins(h1, mc * PARTS), coin, rate / 100.0, days, autor ? ", offered again after repayment" : ""); return 1; }
    ll id = next_lend; post_offer(u, c, mc, rate, days, autor); match_lending(c); escrow_sync(); state_load(); ll got = 0; for (int i = 0; i < nLO; i++) if (LO[i].id == id) got = LO[i].filled;
    say("Offer #%lld posted: %s %s at %.2f%% a day. %s", id, coins(h1, mc * PARTS), coin, rate / 100.0, got ? "A waiting borrower took some or all of it." : "Waiting for a borrower."); return 1; }
static int do_request(const char *u, const char *coin, const char *amt, const char *max_s, int dry) {
    int c = coin_of(coin); ll mc = num(amt, 3), mr = max_s && *max_s ? num(max_s, 2) : 0; char h1[32], h2[32], h3[32];
    if (c < 0 || mc <= 0 || mr < 0) { say("To borrow, type: coin amount [highest percent per day], like: cones 5 2"); return 0; }
    state_load(); int ui = unit_index("mined"); ll price = ui >= 0 ? U[ui].avg : 0; if (price <= 0) { say("There is no price yet to size the collateral."); return 0; } ll need = coll_need(c, mc, price, coll_pct);
    Acct a; acct_of(u, &a); if (need * PARTS > avail(&a, 1 - c)) { say("To borrow %s %s you must lock %s %s as collateral. You have %s free.", coins(h1, mc * PARTS), coin, coins(h2, need * PARTS), UN[1 - c], coins(h3, avail(&a, 1 - c))); return 0; }
    if (nLR >= MAXLB - 1) { say("The lending book is full."); return 0; }
    if (dry) { say("Borrow %s %s? %s %s of yours is locked as collateral until you repay. Cheapest offers are used first.", coins(h1, mc * PARTS), coin, coins(h2, need * PARTS), UN[1 - c]); return 1; }
    ll id = next_lend; lend_row("REQ|%lld|%ld|%s|%s|%lld|%lld|%lld|%ld\n", id, (long)time(NULL), u, coin, mc, mr, price, coll_pct); match_lending(c); escrow_sync(); state_load(); ll got = 0; for (int i = 0; i < nLR; i++) if (LR[i].id == id) got = LR[i].filled;
    if (got >= mc) say("Request #%lld filled: you borrowed %s %s.", id, coins(h1, got * PARTS), coin); else say("Request #%lld: borrowed %s of %s %s so far. The rest is waiting for an offer.", id, coins(h1, got * PARTS), coins(h2, mc * PARTS), coin); return 1; }
static int do_unlend(const char *u, ll id, int offer) { state_load();
    if (offer) { for (int i = 0; i < nLO; i++) if (LO[i].id == id && !strcmp(LO[i].who, u) && !LO[i].off && LO[i].filled < LO[i].amount) { lend_row("UNOFFER|%lld|%ld|%s\n", id, (long)time(NULL), u); say("Offer #%lld withdrawn. Its unused coins are free again.", id); return 1; } }
    else for (int i = 0; i < nLR; i++) if (LR[i].id == id && !strcmp(LR[i].who, u) && !LR[i].off && LR[i].filled < LR[i].amount) { lend_row("UNREQ|%lld|%ld|%s\n", id, (long)time(NULL), u); say("Request #%lld withdrawn. Its collateral is free again.", id); return 1; }
    say("You have no open %s #%lld.", offer ? "offer" : "request", id); return 0; }
static int do_repay_loan(const char *u, ll id, const char *amt, int dry) { state_load(); ll now = time(NULL); LLoan *l = NULL; for (int i = 0; i < nLL; i++) if (LL_[i].id == id) l = &LL_[i];
    if (!l || strcmp(l->borrower, u)) { say("You have no loan #%lld to repay.", id); return 0; } if (l->closed) { say("Loan #%lld is already closed.", id); return 0; }
    ll debt = loan_debt(l, now), pay = !strcmp(amt, "all") ? debt : num(amt, 3) * PARTS; if (pay <= 0) { say("Type an amount like 1.5, or the word all."); return 0; } if (pay > debt) pay = debt;
    Acct a; acct_of(u, &a); char h1[32], h2[32]; int c = l->unit; if (pay > avail(&a, c)) { say("You owe %s %s and have %s free on the exchange. Deposit or buy more first.", coins(h1, debt + PARTS - 1), UN[c], coins(h2, avail(&a, c))); return 0; }
    if (dry) { say("Pay %s %s on loan #%lld to %s?%s", coins(h1, pay + PARTS - 1), UN[c], id, l->lender, pay >= debt ? " That closes it and frees your collateral." : ""); return 1; }
    ll ip = loan_interest_due(l, now); if (ip > pay) ip = pay; ll pp = pay - ip; if (pp > l->principal) pp = l->principal;
    lend_row("REPAY|%lld|%ld|%s|%lld|%lld\n", id, (long)now, u, ip, pp); ll offer = l->offer, mc = l->amount; char lender[48]; snprintf(lender, 48, "%s", l->lender); state_load();
    int closed = 0; for (int i = 0; i < nLL; i++) if (LL_[i].id == id) closed = LL_[i].closed; escrow_sync();
    if (closed) { LOffer *o = NULL; for (int i = 0; i < nLO; i++) if (LO[i].id == offer) o = &LO[i]; if (o && o->autor && !o->off) { Acct la; acct_of(lender, &la); if (mc * PARTS <= avail(&la, c)) { post_offer(lender, c, mc, o->rate, o->days, 1); match_lending(c); escrow_sync(); } } }
    state_load(); say(closed ? "Loan #%lld is repaid and closed. Your collateral is free." : "Paid. Loan #%lld still has a balance.", id); return 1; }

#include "desk.inc.c"
