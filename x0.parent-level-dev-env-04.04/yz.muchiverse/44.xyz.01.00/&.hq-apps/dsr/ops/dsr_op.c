/* dsr_op - one move in the market game: appends one row to state/ledger.txt. A move the rules refuse is written as REFUSED|why, so the window can say so. "show" only prints the replayed numbers (cents).
 *   dsr_op next|cheap|buy|sell|borrow|repay|month|new|size|show <toy dir> [house]    (the window passes the toy dir and the house after the verb)
 * exit 0 done, 3 refused, 1 no data or no write, 2 usage. */
#include "dsr_core.h"
/* the value listed after the current one; for a list that is not all rising */
/* the typed Amount box: digits only, spaces around allowed; 0 = not a number we take (empty, letters, signs, decimals, too big) */
static long long dsr_typedval(const char *v) {
    long long n = 0; int any = 0;
    while (*v == ' ' || *v == '\t') v++;
    for (; *v >= '0' && *v <= '9'; v++) { n = n * 10 + (*v - '0'); any = 1; if (n > DSR_TYPED_MAX) return 0; }
    while (*v == ' ' || *v == '\t' || *v == '\r' || *v == '\n') v++;
    return any && !*v ? n : 0;
}
/* the Stock Symbol box: Enter hands the typed text over; Go reads what stands in the box from the window's own file. clear = empty the box */
static void dsr_boxtext(const char *pkg, const char *key, char *out, size_t cap, int clear) {
    char p[4200], ln[300], keep[4096]; size_t n = 0, lk = strlen(key); out[0] = 0; keep[0] = 0;
    snprintf(p, sizeof p, "%s/cli_io_state.txt", pkg); FILE *f = fopen(p, "r"); if (!f) return;
    while (fgets(ln, sizeof ln, f)) {
        if (!strncmp(ln, key, lk) && ln[lk] == '=') { ln[strcspn(ln, "\r\n")] = 0; snprintf(out, cap, "%s", ln + lk + 1); }
        else if (n + strlen(ln) < sizeof keep) n += (size_t)snprintf(keep + n, sizeof keep - n, "%s", ln);
    }
    fclose(f);
    if (clear && (f = fopen(p, "w"))) { fputs(keep, f); fclose(f); }
}
static int dsr_after(int now, const int *v, int n) { for (int k = 0; k < n; k++) if (v[k] == now) return v[(k + 1) % n]; return v[0]; }

#include "dsr_clock.h"
#ifdef _WIN32
#include <ctype.h>
#include <time.h>
#include <direct.h>
#else
#include <sys/stat.h>
#endif
/* bring the desk's house clock and the ledger to the same day. real_ms > 0 lets the clock run that long first. */
static void dsr_autosave(const char *pkg, long long before);
static void clock_sync(const char *pkg, long long real_ms, int fresh) {
    char bin[4096], root[4096], state[4200], date[128] = "", rate[32] = "", ln[256], num[64], want[32];
    snprintf(bin, sizeof bin, "%s/lc_clock.+x", pkg);
    FILE *f = fopen(bin, "rb"); if (f) fclose(f); else snprintf(bin, sizeof bin, "%s/../../&.widgits/livedesk-clock/ops/+x/lc_clock.+x", pkg);
    snprintf(root, sizeof root, "%s/state", pkg);
    snprintf(state, sizeof state, "%s/#.desktop/clocks/dsrclock.pdl", root);
    const char *del[] = {root, "del", "dsrclock", 0}, *mk[] = {root, "new", "dsrclock", "user", "market desk", 0};
    const char *step0[] = {root, "step", "0", 0};
    if (fresh) dsr_run(bin, del, 0, 0);
    static Dsr d; if (!dsr_load(pkg, &d)) return;
    long long have = d.month * 30 + d.day, at = 0;
    if (!(f = fopen(state, "r"))) {
        dsr_run(bin, mk, 0, 0);
        snprintf(num, sizeof num, "%lld", DSR_EPOCH0 + have * 86400000LL);
        const char *set[] = {root, "cmd", "dsrclock", "settime", num, 0}; dsr_run(bin, set, 0, 0); dsr_run(bin, step0, 0, 0);
    } else fclose(f);
    snprintf(want, sizeof want, "x%lld", 86400000LL / (4000 - (d.speed - 1) * 39));      /* speed 1: a day in 4 s */
    for (int pass = 0; pass < 2; pass++) {
        at = 0; rate[0] = 0;
        if ((f = fopen(state, "r"))) { while (fgets(ln, sizeof ln, f)) { sscanf(ln, "game_time_epoch_ms=%lld", &at); sscanf(ln, "rate=%31s", rate); } fclose(f); }
        if (pass) break;
        long long behind = have - (at - DSR_EPOCH0) / 86400000LL, queued = 0;
        if (behind > 0) { snprintf(num, sizeof num, "%lldd", behind); const char *adv[] = {root, "cmd", "dsrclock", "advance", num, 0}; dsr_run(bin, adv, 0, 0); queued = 1; }
        if (strcmp(rate, want)) { const char *set[] = {root, "cmd", "dsrclock", "rate", want, 0}; dsr_run(bin, set, 0, 0); queued = 1; }
        if (queued) dsr_run(bin, step0, 0, 0);
        if (real_ms > 0) { snprintf(num, sizeof num, "%lld", real_ms); const char *run[] = {root, "step", num, 0}; dsr_run(bin, run, 0, 0); }
    }
    long long ahead = (at - DSR_EPOCH0) / 86400000LL - have;
    if (real_ms > 0 && ahead > 0) {
        char path[4200]; snprintf(path, sizeof path, "%s/ledger.txt", root);
        for (int i = 0; i < ahead && i < 30; i++) {
            if (!dsr_load(pkg, &d) || !(f = fopen(path, "a"))) break;
            if (d.day >= 29) fprintf(f, "TICK|%lld\n", d.month + 1); else fprintf(f, "DAY|%lld|%d\n", d.month, d.day + 1);
            fclose(f); dsr_autosave(pkg, d.month); continue;
        }
    }
    const char *gd[] = {root, "gamedate", "dsrclock", "en", 0};
    if (dsr_run(bin, gd, date, sizeof date) == 0 && strlen(date) >= 10) { char path[4200]; snprintf(path, sizeof path, "%s/date.txt", root); if ((f = fopen(path, "w"))) { fprintf(f, "%.10s\n", date); fclose(f); } }
}

/* save and open: a saved game is a copy of the ledger, state/saves/game<N>.txt. Whatever is about to be replaced by
 * Open or New Game is copied to before.txt first, so one press never loses the game. */
static int copy_file(const char *from, const char *to) {
    FILE *a = fopen(from, "rb"); if (!a) return 0;
    FILE *b = fopen(to, "wb"); if (!b) { fclose(a); return 0; }
    char buf[8192]; size_t k; int ok = 1;
    while ((k = fread(buf, 1, sizeof buf, a)) > 0) if (fwrite(buf, 1, k, b) != k) ok = 0;
    fclose(a); if (fclose(b)) ok = 0;
    return ok;
}
static void saves_dir(const char *pkg, char *out, size_t sz);
static void dsr_autosave(const char *pkg, long long before) {
    static Dsr a; if (!dsr_load(pkg, &a) || !a.set[SET_AUTOSAVE] || a.month / 3 <= before / 3) return;
    char dir[4096], led[4096], slot[4200]; saves_dir(pkg, dir, sizeof dir); int k = dsr_freeslot(pkg); if (!k) return;
    snprintf(led, sizeof led, "%s/state/ledger.txt", pkg); snprintf(slot, sizeof slot, "%s/game%d.txt", dir, k);
    if (copy_file(led, slot)) { snprintf(slot, sizeof slot, "%s/current", dir); FILE *f = fopen(slot, "w"); if (f) { fprintf(f, "%d\n", k); fclose(f); } }
}
static void saves_dir(const char *pkg, char *out, size_t sz) {
    snprintf(out, sz, "%s/state/saves", pkg);
#ifdef _WIN32
    _mkdir(out);
#else
    mkdir(out, 0755);
#endif
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: dsr_op next|cheap|buy|sell|borrow|repay|month|new|size|show <toy dir>\n"); return 2; }
    const char *verb = argv[1], *pkg = argv[2]; static Dsr d; char row[900], path[4096]; const char *why = NULL;
    if (!dsr_load(pkg, &d)) { fprintf(stderr, "dsr_op: no companies in %s/companies.pdl\n", pkg); return 1; }
    DsrCo *c = &d.co[d.pick];
    if (!strcmp(verb, "show")) {
        int db = 0; for (int i = 0; i < d.n; i++) db += dsr_match(&d, &d.co[i]);
        printf("companies=%d next=%d month=%lld cash=%lld debt=%lld worth=%lld pick=%s price=%lld held=%lld paid=%lld day=%d report=%s prepaid=%lld db=%d short=%lld cocash=%lld shares=%lld\n", d.n, d.next_n, d.month, d.cash, d.debt, dsr_worth(&d), c->tick, c->price, c->held, c->paid, d.day, d.report[0] ? d.report : "none", d.prepaid, db, c->shorted, c->cash, c->shares);
        return 0;
    }
    if (!strcmp(verb, "events")) {      /* world news and tax state, for the tests and long runs */
        printf("fill="); for (int k = 0; k < d.n_dem; k++) printf("%s:%lld,", d.dem_ind[k], dsr_fill(&d, d.dem_ind[k])); printf(" ");
        printf("captax=%lld,%lld,%lld,%lld,%lld,%lld ", d.wealth_pct, d.shtax_pct, d.carbon_pct, d.hold_pct, d.oil_pct, d.care_pct);
        printf("events=%s month=%lld prime=%lld oil=%lld gold=%lld silver=%lld wheat=%lld corn=%lld tax=%lld cg=%lld debt=%lld running=", d.ev_on ? "on" : "off", d.month, d.rate, d.ap[0], d.ap[1], d.ap[2], d.ap[3], d.ap[4], d.tax, d.cg_add, d.gdebt);
        for (int k = 0, any = 0; k < d.n_ev; k++) if (d.ev_left[k]) printf("%s%s", any++ ? "," : "", d.ev[k].key);
        printf("\n"); for (int i = 0; i < d.n_news; i++) printf("news: %s\n", d.news[i]);
        return 0;
    }
    if (!strcmp(verb, "clock")) { if (d.on && argc > 3) clock_sync(pkg, atoll(argv[3]), 0); return 0; }
    static char todo_why[96];
    static char typed_verb[40];      /* a typed order (ours): the text box runs: <verb> <toy> <house> <number> */
    if (!strcmp(verb, "tbuy") || !strcmp(verb, "tsell") || !strcmp(verb, "tborrow") || !strcmp(verb, "trepay")) {
        long long v = dsr_typedval(argc > 4 ? argv[4] : "");
        const char *as = !strcmp(verb, "tbuy") ? "ask-buyn" : !strcmp(verb, "tsell") ? "ask-selln" : !strcmp(verb, "tborrow") ? "bnum" : "rnum";
        if (v) snprintf(typed_verb, sizeof(typed_verb), "%s-%lld", as, v); else strcpy(typed_verb, "badnum");
        verb = typed_verb;
    }
    long long aq = 0, apx = 0; int ask = !strncmp(verb, "ask-", 4) ? dsr_quote(&d, verb + 4, &aq, &apx) : 0;
    if (!ask && !strncmp(verb, "ask-", 4)) verb += 4;      /* no price impact: trade at once */
    if (!strncmp(verb, "todo-", 5)) {      /* a button on the desk whose function does not exist yet says so */
        snprintf(todo_why, sizeof(todo_why), "%.60s is not built yet.", verb + 5);
        for (char *p = todo_why; *p; p++) if (*p == '_') *p = ' ';
        why = todo_why;
    }
    else if (ask) snprintf(row, sizeof(row), "REPORT|ask%c%s%lld", ask, strstr(verb, "n-") ? "n" : "", atoll(strrchr(verb, '-') + 1));
    else if (!strcmp(verb, "badnum")) why = "Type a whole number from 1 to 999999999.";
    else if (!strncmp(verb, "buyn-", 5)) { long long q = atoll(verb + 5), left = c->shares - c->held - dsr_botheld(c), px = dsr_offerpx(c, q, d.level); static char w[80];
        if (q > left) { snprintf(w, sizeof(w), "Only %lld shares are on offer.", left > 0 ? left : 0); why = w; } else if (d.cash < dsr_cost(&d, q, px)) why = "Not enough cash for that buy."; else snprintf(row, sizeof(row), "BUY|%s|%lld|%lld", c->tick, q, px); }
    else if (!strncmp(verb, "selln-", 6)) { long long q = atoll(verb + 6); static char w[80];
        if (q > c->held) { snprintf(w, sizeof(w), "You hold only %lld shares.", c->held); why = w; } else snprintf(row, sizeof(row), "SELL|%s|%lld|%lld", c->tick, q, dsr_sellpx(c, q)); }
    else if (!strncmp(verb, "bnum-", 5)) { long long v = atoll(verb + 5) * 100, room = dsr_room(&d); static char w[96];
        if (v > room) { snprintf(w, sizeof(w), "The bank will lend at most %lld.%02lld more.", room > 0 ? room / 100 : 0, room > 0 ? room % 100 : 0); why = w; } else snprintf(row, sizeof(row), "BORROW|%lld", v); }
    else if (!strncmp(verb, "rnum-", 5)) { long long v = atoll(verb + 5) * 100; if (v > d.debt) v = d.debt;      /* paying more than is owed pays it off */
        if (v <= 0) why = "You owe nothing."; else if (v > d.cash) why = "Not enough cash to repay that much."; else snprintf(row, sizeof(row), "REPAY|%lld", v); }
    else if (!strncmp(verb, "vote-", 5)) { if (!d.bid_co) why = "No bid is waiting for your vote."; else snprintf(row, sizeof(row), "BVOTE|%d", strcmp(verb + 5, "yes") ? 2 : 1); }
    else if (!strcmp(verb, "new")) snprintf
(row, sizeof(row), "NEW|%d|2", d.next_n);
    else if (!strcmp(verb, "save") || !strncmp(verb, "saveas-", 7) || !strncmp(verb, "load-", 5)) {
        char dir[4096], led[4096], slot[4200], cur[4200], bak[4200]; int k = 0, load = verb[0] == 'l';
        saves_dir(pkg, dir, sizeof dir); snprintf(led, sizeof led, "%s/state/ledger.txt", pkg); snprintf(cur, sizeof cur, "%s/current", dir); snprintf(bak, sizeof bak, "%s/before.txt", dir);
        if (!strcmp(verb, "save")) { FILE *f = fopen(cur, "r"); if (f) { if (fscanf(f, "%d", &k) != 1) k = 0; fclose(f); } if (!k) k = dsr_freeslot(pkg); }
        else if (!strcmp(verb, "load-before")) k = -1; else k = atoi(verb + (load ? 5 : 7));
        if (k > 50 || (k < 1 && k != -1)) why = "No such game number.";
        else {
            if (k < 0) snprintf(slot, sizeof slot, "%s", bak); else snprintf(slot, sizeof slot, "%s/game%d.txt", dir, k);
            if (load) {
                FILE *f = fopen(slot, "rb");
                if (!f) why = "That game number is empty."; else { fclose(f);
                    char tmp[4200]; snprintf(tmp, sizeof tmp, "%s/loading.txt", dir);
                    if (!copy_file(slot, tmp) || (copy_file(led, bak), !copy_file(tmp, led))) why = "Could not open that game.";
                }
            } else if (!copy_file(led, slot)) why = "Could not save the game.";
            if (!why && k > 0) { FILE *f = fopen(cur, "w"); if (f) { fprintf(f, "%d\n", k); fclose(f); } }
            if (!why) snprintf(row, sizeof(row), "%s|%d", load ? "LOADED" : "SAVED", k);
        }
    }
    else if (!strcmp(verb, "print")) {      /* PRINT on a report: the whole report as a text file beside the saved games (ours; a printer can take it from there) */
        char dir[4096], from[4200], to[4200], nm[64], rp[24]; snprintf(rp, sizeof rp, "%s", d.report); rp[strcspn(rp, "+")] = 0;
        if (!rp[0]) why = "Open a report first.";
        else { saves_dir(pkg, dir, sizeof dir); snprintf(nm, sizeof nm, "report-%s-%lld-%lld.txt", rp, d.month, d.day + 0LL); snprintf(from, sizeof from, "%s/state/sheet.txt", pkg); snprintf(to, sizeof to, "%s/%s", dir, nm);
            if (!copy_file(from, to)) why = "Could not write the report."; else snprintf(row, sizeof(row), "PRINTED|%s", nm); }
    }
    else if (!strncmp(verb, "setup-", 6)) {      /* what the next new game starts with */
        int b = d.su_bots, y = d.su_years, lv = d.su_level ? d.su_level : 1; long long m = d.su_cash;
        if (!strcmp(verb + 6, "players")) b = b < 0 ? 0 : b >= DSR_BOTS ? -1 : b + 1;
        else if (!strcmp(verb + 6, "cash")) { static const long long cash[] = {0, 100000, 10000000, 100000000}; int k = 0; while (k < 3 && cash[k] != m) k++; m = cash[(k + 1) % 4]; }
        else if (!strcmp(verb + 6, "years")) { static const int yr[] = {0, 1, 5, 10, 20, 35}; int k = 0; while (k < 5 && yr[k] != y) k++; y = yr[(k + 1) % 6]; }
        else if (!strcmp(verb + 6, "level")) lv = lv % 4 + 1;
        else why = "No such setting.";
        if (!why) snprintf(row, sizeof(row), "SETUP|%d|%lld|%d|%d", b, m, y, lv);
    }
    else if (!strcmp(verb, "econ-people") || !strcmp(verb, "econ-resources")) {      /* step through: the universe's own figure, then these percents */
        static const int people[] = {50, 100, 150, 200, 300}, resources[] = {25, 50, 100, 200, 400};
        int pp = d.pop_next, rp = d.res_next, *v = verb[5] == 'p' ? &pp : &rp; const int *steps = verb[5] == 'p' ? people : resources;
        int k = 0; while (k < 5 && steps[k] <= *v) k++; *v = k < 5 ? steps[k] : 0;
        snprintf(row, sizeof(row), "ECON|%d|%s|%d|%d", d.econ_next, d.uni_next[0] ? d.uni_next : "Earth", pp, rp);
    }
    else if (!strcmp(verb, "econ-mode") || !strcmp(verb, "econ-universe")) {      /* the economy and universe the next new game starts with */
        char up[4096], un[16]; snprintf(up, sizeof(up), "%s/universe.pdl", pkg);
        int mode = verb[5] == 'm' ? !d.econ_next : d.econ_next;
        if (!wb_next_universe(up, verb[5] == 'u' ? d.uni_next : "", un, sizeof(un))) why = "There is no universe.pdl beside the desk.";
        else { if (verb[5] == 'm' && d.uni_next[0]) snprintf(un, sizeof(un), "%s", d.uni_next); snprintf(row, sizeof(row), "ECON|%d|%s|%d|%d", mode, un, d.pop_next, d.res_next); }
    }
    else if (!strcmp(verb, "size")) {      /* how many companies the next new game starts with: 1, 2, 5, the first set (BASE), all */
        int m = d.next_n < 2 ? 2 : d.next_n < 5 ? 5 : d.next_n < d.base && d.base < d.all ? d.base : d.next_n < DSR_SET2 && DSR_SET2 < d.all ? DSR_SET2 : d.next_n < d.all ? d.all : 1;
        snprintf(row, sizeof(row), "SIZE|%d", m > d.all ? d.all : m);
    }
    else if (!strncmp(verb, "size-", 5)) {      /* the Companies menu: pick a count outright */
        int m = atoi(verb + 5); if (m < 1 || m > d.all) why = "No such number of companies."; else snprintf(row, sizeof(row), "SIZE|%d", m);
    }
    else if (!strcmp(verb, "next")) snprintf(row, sizeof(row), "PICK|%s", d.co[(d.pick + 1) % d.n].tick);
    else if (!strncmp(verb, "swap-", 5) && strlen(verb) == 8) {      /* swap-<p|l|s>-<r|p>: the company on screen, on its own net worth, for a year */
        int k = verb[5], lg = verb[7] == 'r'; long long nt = c->book * (c->shares > 0 ? c->shares : d.shares);
        if (!dsr_control(&d, c)) why = "You need control: 20% and more than anyone."; else if (c->swleft) why = "That company already has a swap."; else snprintf(row, sizeof(row), "SWAP|%s|%c|%d|%lld|%lld", c->tick, k, lg, nt, dsr_swrate(&d, k)); }
    else if (!strcmp(verb, "swapx")) { if (!c->swleft) why = "That company has no swap."; else snprintf(row, sizeof(row), "SWAPX|%s", c->tick); }
    else if (!strcmp(verb, "rumor")) {
        if (d.rum_at == d.month + 1) why = "Too many rumors lately. The media are not buying it."; else snprintf(row, sizeof(row), "RUMOR|%s", c->tick);
    }
    else if (!strcmp(verb, "look")) snprintf(row, sizeof(row), "LOOK|%d", (d.look + 1) % 4);      /* Settings, Look: step through the four */
    else if (!strcmp(verb, "view")) snprintf(row, sizeof(row), "VIEW|%s", d.mid ? "big" : "mid");      /* snap the desk between its two sizes */
    else if (!strcmp(verb, "ticker")) snprintf(row, sizeof(row), "CLOCK|%s", d.on ? "off" : "on");      /* TICKER ON/OFF: days pass only while on */
    else if (!strcmp(verb, "speed")) {      /* Settings, ticker speed: step through 1 to 100 */
        static const int steps[] = {1, 10, 25, 50, 75, 100}; int k = 0; while (k < 6 && steps[k] <= d.speed) k++;
        snprintf(row, sizeof(row), "SPEED|%d", steps[k < 6 ? k : 0]);
    }
    else if (!strncmp(verb, "split-", 6) || !strncmp(verb, "rsplit-", 7)) { long long k = verb[0] == 'r' ? -atoi(verb + 7) : atoi(verb + 6);
        if (!dsr_control(&d, c)) why = "You need control: 20% and more than anyone."; else if (!dsr_cansplit(c, k)) why = k > 0 ? "A split needs a price of 10.00 and at least 3.00 after." : "A reverse split needs a price under 100.00 and even holdings."; else snprintf(row, sizeof(row), "SPLIT|%s|%lld", c->tick, k); }
    else if (!strcmp(verb, "short")) { long long q = d.lot; if (d.amt == 5) q = d.typed; else if (d.amt && c->price > 0) { long long most = dsr_shortroom(&d, c), by = (dsr_worth(&d) * 2 - dsr_shortval(&d)) / c->price; if (by < most) most = by; if (most > q) { q = dsr_amount(&d, d.lot, most); if (q > most) q = most; } }
        if (q > dsr_shortroom(&d, c)) why = "No more of this stock can be borrowed."; else if (dsr_worth(&d) * 2 < dsr_shortval(&d) + q * c->price) why = "Your net worth must be half of what you short."; else snprintf(row, sizeof(row), "SHORT|%s|%lld", c->tick, q); }
    else if (!strcmp(verb, "cover")) { long long q = dsr_amount(&d, d.lot, c->shorted); if (d.amt != 5 && q > c->shorted) q = c->shorted; if (!c->shorted) why = "You are not short this company."; else if (q > c->shorted) why = "You typed more shares than you are short."; else snprintf(row, sizeof(row), "COVER|%s|%lld", c->tick, q); }
    else if (!strcmp(verb, "lbo")) { why = dsr_lbowhy(&d, c); if (!why) snprintf(row, sizeof(row), "LBO|%s", c->tick); }
    else if (!strcmp(verb, "cbuy") || !strcmp(verb, "csell") || !strcmp(verb, "green") || !strcmp(verb, "merge") || !strncmp(verb, "merge-", 6)) {
        int a = dsr_actor(&d);
        if (a < 0) why = "Select a company you control first, then the other one.";
        else if (verb[0] == 'g') why = dsr_greenwhy(&d, a, d.pick);
        else if (verb[0] == 'm') why = dsr_mergewhy(&d, a, d.pick, verb[5] ? atoi(verb + 6) : 30);
        else if (verb[1] == 'b') { long long lot = d.lot, q = dsr_corder(&d, a, d.pick, 1); d.lot = q; why = dsr_cbuywhy(&d, a, d.pick); d.lot = lot; }
        else if (d.co[a].own[d.pick] <= 0) why = "It holds none of that stock.";
        if (d.amt == 5 && verb[0] == 'c' && a >= 0) {      /* a typed order: not past the free shares, or what it holds */
            if (verb[1] == 'b' && d.typed > c->shares - c->held - dsr_botheld(c)) why = "You typed more shares than are on offer.";
            else if (verb[1] == 's' && !why && d.typed > d.co[a].own[d.pick]) why = "You typed more shares than it holds."; }
        if (!why && verb[0] == 'm') snprintf(row, sizeof(row), "MERGE|%s|%s|%d", d.co[a].tick, c->tick, verb[5] ? atoi(verb + 6) : 30);
        else if (!why && verb[0] == 'c' && d.amt) snprintf(row, sizeof(row), "%s|%s|%s|%lld", verb[1] == 'b' ? "CBUY" : "CSELL", d.co[a].tick, c->tick, dsr_corder(&d, a, d.pick, verb[1] == 'b'));
        else if (!why) snprintf(row, sizeof(row), "%s|%s|%s", verb[0] == 'g' ? "GREEN" : verb[0] == 'm' ? "MERGE" : verb[1] == 'b' ? "CBUY" : "CSELL", d.co[a].tick, c->tick); }
    else if (!strcmp(verb, "fin-taxfree")) { if (dsr_parent(&d, d.pick) < 0) why = "It must be wholly owned by a company of yours in its industry. Use Taxable Liquidation."; else snprintf(row, sizeof(row), "TFLIQ|%s", c->tick); }
    else if (!strcmp(verb, "afee")) {      /* Set Fund Advisor Fee: 0.2 to 1.0 percent a year in steps of 0.2, the same for every fund this company advises */
        if (!dsr_control(&d, c) || !dsr_advises(&d, c)) why = "You need control of a company that advises a fund.";
        else { int was = 6; for (int i = 0; i < d.n; i++) if (d.co[i].kind == 3 && !strcmp(d.co[i].adviser, c->tick)) { was = d.co[i].afee; break; } snprintf(row, sizeof(row), "AFEE|%s|%d", c->tick, was >= 10 ? 2 : was + 2); } }
    else if (!strcmp(verb, "antitrust")) { why = dsr_trustwhy(&d, d.pick); if (!why) snprintf(row, sizeof(row), "ATRUST|%s", c->tick); }
    else if (!strcmp(verb, "advance")) { long long a = dsr_sum(&d, d.step, d.cash); if (!dsr_control(&d, c)) why = "You can lend only to a company you control."; else if (a < d.step) why = "The smallest advance is one step: type more."; else if (d.cash < a) why = "Not enough cash to advance."; else snprintf(row, sizeof(row), "ADV|%s|%lld", c->tick, a); }
    else if (!strcmp(verb, "recall-adv")) { long long a = dsr_sum(&d, d.step, c->adv); if (d.amt != 5 && a > c->adv) a = c->adv; if (d.amt && d.amt != 5 && a > c->cash && c->cash > 0) a = c->cash; if (!a || !c->adv) why = "That company owes you no advance."; else if (a > c->adv) why = "You typed more than it owes you."; else if (a > c->cash) why = "The company has not the cash to repay."; else snprintf(row, sizeof(row), "RECALL|%s|%lld", c->tick, a); }
    else if (!strcmp(verb, "prepay")) { long long a = dsr_prepayable(&d); if (!a) why = "Nothing available to prepay."; else snprintf(row, sizeof(row), "PREPAY|%lld", a); }
    else if (!strncmp(verb, "filt-", 5)) snprintf(row, sizeof(row), "FILT|%d", verb[5] == 'x' ? -1 : atoi(verb + 5));
    else if (!strcmp(verb, "report-recalls")) snprintf(row, sizeof(row), "REPORT|%s", dsr_anyflt(&d) ? "results" : "search");      /* Recall Search: nothing set yet, so open the search screen, which says so */
    else if (!strncmp(verb, "fchk-", 5)) { int k = atoi(verb + 5); if (k < 0 || k >= DSR_NFLT) why = "There is no such test."; else snprintf(row, sizeof(row), "FCHK|%d|%d", k, !dsr_fv(&d, k)); }
    else if (!strncmp(verb, "flim-", 5)) { int k = atoi(verb + 5); char t[32]; snprintf(t, sizeof t, "%s", argc > 4 ? argv[4] : ""); t[strcspn(t, "%")] = 0; long long v = dsr_typedval(t); if (!v) why = "Type a whole number."; else if (k < 0 || k >= DSR_NFLT) why = "There is no such test."; else snprintf(row, sizeof(row), "FLIM|%d|%lld", k, v); }
    else if (!strncmp(verb, "fchg-", 5)) { int k = atoi(verb + 5); if (k < 0 || k >= DSR_NFLT) why = "There is no such test."; else snprintf(row, sizeof(row), "FLIM|%d|%d", k, dsr_flimit(&d, k) % (dsr_fltn(k) - 1) + 1); }
    else if (!strncmp(verb, "cur-", 4)) snprintf(row, sizeof(row), "CUR|%d", atoi(verb + 4));
    else if (!strcmp(verb, "tspeed")) { long long v = dsr_typedval(argc > 4 ? argv[4] : ""); if (v < 1 || v > 100) why = "The speed is a number from 1 to 100."; else snprintf(row, sizeof(row), "SPEED|%lld", v); }
    else if (!strncmp(verb, "newind-", 7)) { if (d.n >= DSR_MAX) why = "No room for another company."; else if (d.month < d.st3 + 24) why = "Only three startups in any two years."; else snprintf(row, sizeof(row), "NEWIND|%.19s", verb + 7); }
    else if (!strncmp(verb, "newcap", 6)) {
        long long least = (d.nw_kind ? 20 : 2) * d.step, v = !verb[6] ? dsr_typedval(argc > 4 ? argv[4] : "") * 100 : atoi(verb + 7) ? d.cash * atoi(verb + 7) / 100 : least;
        if (!d.nw_ind[0]) why = "Choose an industry first."; else if (!v) why = "Type a whole number of dollars."; else if (v < least) why = "That is under the least this kind of company needs."; else if (v > d.cash) why = "Not enough cash to start a company that size."; else snprintf(row, sizeof(row), "NEWCAP|%lld", v); }
    else if (!strncmp(verb, "newland-", 8)) { const DsrCo *n = &d.co[d.pick]; int l = dsr_landno(verb + 8); if (l < 0) why = "There is no such country on the list."; else if (d.out || !d.nw_land || n->born != d.month || !dsr_control(&d, n)) why = "The country is chosen when a company is started."; else snprintf(row, sizeof(row), "LAND|%s|%s", n->tick, dsr_land[l]); }
    else if (!strcmp(verb, "newname")) {      /* typed as "Name, SYM"; an empty box lets the game choose */
        const char *v = argc > 4 ? argv[4] : ""; char nm[48], sym[12] = ""; int n = 0, s = 0; const char *cm = strrchr(v, ',');
        for (const char *p = v; *p && p != cm && n < 47; p++) if (*p >= ' ' && *p < 127 && *p != '|' && *p != '$' && *p != '`' && (n || *p != ' ')) nm[n++] = *p;
        while (n && nm[n - 1] == ' ') n--;
        nm[n] = 0;
        if (cm) { for (const char *p = cm + 1; *p && s <= 5; p++) if (isalpha((unsigned char)*p)) sym[s++] = (char)toupper((unsigned char)*p); else if (*p != ' ') s = 6; if (s <= 5) sym[s] = 0; }
        if (!n) { int k = 1; do snprintf(sym, sizeof sym, "NEW%d", k++); while (dsr_find(&d, sym) >= 0); snprintf(nm, sizeof nm, "New %.20s Company %d", d.nw_ind, k - 1); s = 1; }
        if (!d.nw_ind[0] || !d.nw_cap) why = "Choose an industry and the capital first."; else if (d.n >= DSR_MAX) why = "No room for another company."; else if (d.month < d.st3 + 24) why = "Only three startups in any two years.";
        else if (d.nw_cap > d.cash) why = "You no longer have that much cash."; else if (s < 1 || s > 5) why = "Add a comma and a symbol of one to five letters."; else if (dsr_find(&d, sym) >= 0) why = "Another company has that symbol.";
        else snprintf(row, sizeof(row), "STARTUP|%lld|%d|%s|%s|%s", d.nw_cap, d.nw_kind, d.nw_ind, sym, nm); }
    else if (!strcmp(verb, "player")) snprintf(row, sizeof(row), "WHO|you");      /* Select Player */
    else if (!strcmp(verb, "report-entity") && d.who) snprintf(row, sizeof(row), "REPORT|player");      /* Entity Info follows the active entity */
    else if (!strncmp(verb, "report-", 7)) snprintf(row, sizeof(row), "REPORT|%.11s", verb + 7);      /* the desk's lists and reports, shown in the news box */
    else if (!strncmp(verb, "abuy-", 5) || !strncmp(verb, "asell-", 6)) {      /* a commodity or government bond, one lot */
        int buy = verb[1] == 'b', k = atoi(verb + (buy ? 5 : 6));
        if (k < 0 || k >= DSR_NA) { fprintf(stderr, "dsr_op: no such good\n"); return 2; }
        long long lot = dsr_kind[k].lot, q;
        if (buy) { q = dsr_amount(&d, lot, d.cash / (d.ap[k] + d.ap[k] * d.fee / 1000 + 1)); if (d.amt != 5) q -= q % lot; }      /* whole lots */
        else { q = dsr_amount(&d, lot, d.ah[k]); if (q > d.ah[k] && d.amt && d.amt != 5) q = d.ah[k]; }
        if (d.amt == 5 && q % lot && (buy || q != d.ah[k])) why = "Goods trade in whole lots: type a multiple of the lot, or all you hold to sell.";      /* ours */
        else if (buy && (q < lot || d.cash < dsr_cost(&d, q, d.ap[k]))) why = "Not enough cash for that buy.";
        else if (!buy && (q <= 0 || d.ah[k] < q)) why = "You do not hold enough to sell.";
        else snprintf(row, sizeof(row), "%s|%d|%lld|%lld", buy ? "ABUY" : "ASELL", k, q, d.ap[k]);
    }
    else if (!strncmp(verb, "call-", 5) || !strncmp(verb, "put-", 4)) {      /* buy 1% of the shares' worth of options at today's price, 1 3 6 or 12 months */
        int put = verb[0] == 'p', m = atoi(verb + (put ? 4 : 5)); long long q = c->shares / 100 > 0 ? c->shares / 100 : 1, pr = dsr_tv(c->price, m), have = 0;
        for (int i = 0; i < DSR_NOPT; i++) if (d.opt[i].on && d.opt[i].co == d.pick && d.opt[i].put == put && d.opt[i].qty > 0) have += d.opt[i].qty;
        { long long room = c->shares / 10 - have; if (d.amt == 5) q = d.typed; else if (d.amt && room > q) { q = dsr_amount(&d, q, room); if (q > room) q = room; } }
        if (m < 1 || m > 12 || !c->shares) why = "No options are offered."; else if (have + q > c->shares / 10) why = "Options are limited to a tenth of the shares."; else if (d.cash < dsr_cost(&d, q, pr)) why = "Not enough cash for those options.";
        else snprintf(row, sizeof(row), "OPT|%s|%c|%d|%lld|%lld|%lld", c->tick, put ? 'P' : 'C', m, c->price, pr, q);
    }
    else if (!strncmp(verb, "cw-", 3)) {      /* the company selected before this one sells an option on this one: cw-call-3, cw-put-12 */
        int put = verb[3] == 'p', m = atoi(verb + (put ? 7 : 8)), a = dsr_actor(&d); long long q = c->shares / 100 > 0 ? c->shares / 100 : 1, pr = dsr_tv(c->price, m);
        why = dsr_cwritewhy(&d, a, d.pick, put, m, pr);
        if (!why) snprintf(row, sizeof(row), "CWRITE|%s|%s|%c|%d|%lld|%lld|%lld", d.co[a].tick, c->tick, put ? 'P' : 'C', m, c->price, pr, q);
    }
    else if (!strcmp(verb, "cback")) { int a = dsr_actor(&d); why = dsr_cbackwhy(&d, a, d.pick); if (!why) snprintf(row, sizeof(row), "CBACK|%s|%s", d.co[a].tick, c->tick); }
    else if (!strncmp(verb, "wcall-", 6) || !strncmp(verb, "wput-", 5)) {      /* sell an option short: today's price as the strike, 1% of the shares */
        int put = verb[1] == 'p', m = atoi(verb + (put ? 5 : 6)), free_ = 0; long long q = c->shares / 100 > 0 ? c->shares / 100 : 1, pr = dsr_tv(c->price, m), have = 0;
        for (int i = 0; i < DSR_NOPT; i++) { if (!d.opt[i].on) free_ = 1; else if (d.opt[i].co == d.pick && d.opt[i].put == put && d.opt[i].qty < 0) have -= d.opt[i].qty; }
        { long long room = c->shares / 10 - have; if (d.amt == 5) q = d.typed; else if (d.amt && room > q) { q = dsr_amount(&d, q, room); if (q > room) q = room; } }
        if (m < 1 || m > 12 || !c->shares || pr <= 0) why = "No options are offered.";
        else if (put && (c->price < 500 || c->price > 100000)) why = "Puts are not written on stock under 5.00 or over 1000.00.";
        else if (have + q > c->shares / 10) why = "Options are limited to a tenth of the shares.";
        else if (!put && dsr_control(&d, c) && have + q > c->held) why = "You control it: sell calls only against stock you hold yourself.";
        else if (!free_) why = "You already have too many options open.";
        else if (dsr_shortopts(&d) + q * pr > 2 * dsr_adjworth(&d)) why = "Your short options would pass twice your net worth.";
        else snprintf(row, sizeof(row), "OPTW|%s|%c|%d|%lld|%lld|%lld", c->tick, put ? 'P' : 'C', m, c->price, pr, q);
    }
    else if (!strncmp(verb, "opt-", 4)) {      /* opt-sell-call, opt-sell-put, opt-exercise-call, opt-exercise-put: the oldest one on this company */
        int ex = verb[4] == 'e', put = strstr(verb, "-put") != NULL, n = -1;
        int back = verb[4] == 'c';      /* opt-cover-call, opt-cover-put: buy back one you sold short */
        for (int i = 0; i < DSR_NOPT; i++) if (d.opt[i].on && d.opt[i].co == d.pick && d.opt[i].put == put && (back ? d.opt[i].qty < 0 : d.opt[i].qty > 0) && (n < 0 || d.opt[i].exp < d.opt[n].exp)) n = i;

        int eso = n < 0 && !put && !back ? dsr_esofind(&d, d.pick) : -1;      /* executive options go by the same Sell and Exercise */
        if (eso >= 0) {
            if (d.month < d.eso[eso].vest) why = "Your executive options have not vested: a year after the grant.";
            else if (ex && c->price <= d.eso[eso].strike) why = "That option is not in the money.";
            else if (ex && d.eso[eso].strike * d.eso[eso].qty > d.cash + dsr_room(&d)) why = "Not enough cash or credit to exercise.";
            else if (!ex && dsr_esoval(&d, eso) <= 0) why = "They are worth nothing now.";
            else snprintf(row, sizeof(row), "ESOX|%d|%c", eso, ex ? 'E' : 'S');
        }
        else if (n < 0 && verb[4] == 's') snprintf(row, sizeof(row), "REPORT|write"); else if (n < 0) why = back ? "You have sold no such option short on this company." : "You hold no such option on this company."; else if (ex && !dsr_intrinsic(&d, n)) why = "That option is not in the money."; else snprintf(row, sizeof(row), "OPTX|%d|%c", n, ex ? 'E' : 'S');
    }
    else if (!strncmp(verb, "hbuy-", 5) || !strncmp(verb, "hsell-", 6)) {      /* the company on screen hedges: futures on a good its business depends on */
        int buy = verb[1] == 'b', k = atoi(verb + (buy ? 5 : 6));
        if (k < 0 || k >= DSR_NFUT) { fprintf(stderr, "dsr_op: no such contract\n"); return 2; }
        long long q = dsr_horder(&d, d.pick, k, buy) * (buy ? 1 : -1);
        why = !dsr_control(&d, c) ? "You need control: 20% and more than anyone." : dsr_hwhy(&d, d.pick, k, q);
        if (!why) snprintf(row, sizeof(row), "HFUT|%s|%d|%lld|%lld", c->tick, k, q, d.ap[k]);
    }
    else if (!strcmp(verb, "hclose")) { if (!dsr_control(&d, c)) why = "You need control: 20% and more than anyone."; else if (!dsr_hvalue(&d, d.pick)) why = "It has no hedges to close."; else snprintf(row, sizeof(row), "HCLOSE|%s", c->tick); }
    else if (!strncmp(verb, "fbuy-", 5) || !strncmp(verb, "fsell-", 6)) {      /* one futures contract; Sell with none held opens a short */
        int buy = verb[1] == 'b', f = atoi(verb + (buy ? 5 : 6));
        if (f < 0 || f >= DSR_NFUT) { fprintf(stderr, "dsr_op: no such contract\n"); return 2; }
        long long val = dsr_contract(f) * d.ap[f], need = val * d.fee / 1000 + (d.fu[f] * (buy ? 1 : -1) >= 0 ? val / 20 : 0);
        long long n = 1;
        if (d.amt == 5) n = d.typed; else if (d.amt == 1) n = 10; else if (d.amt > 1) { long long one = val / 20 + val * d.fee / 1000; n = one > 0 ? d.cash * (d.amt == 2 ? 25 : d.amt == 3 ? 50 : 100) / 100 / one : 1; if (n > 100) n = 100; if (n < 1) n = 1; }
        if (n > 100) why = "At most 100 contracts in one order."; else if (d.cash < need + (d.fu[f] * (buy ? 1 : -1) >= 0 ? dsr_fumargin(&d) : 0)) why = "Not enough cash for the margin."; else snprintf(row, sizeof(row), "FUT|%d|%lld|%lld", f, buy ? n : -n, d.ap[f]);
    }
    else if (!strcmp(verb, "mcall-stock") || !strcmp(verb, "mcall-goods")) { if (!d.mcall) why = "There is no margin call to answer."; else snprintf(row, sizeof(row), "MCALL|%d", verb[6] == 's' ? 1 : 2); }
    else if (!strcmp(verb, "ibuy") || !strcmp(verb, "isell")) {      /* stock index futures, the same amounts and limits as the commodity ones */
        int sg = verb[1] == 'b' ? 1 : -1, opening = d.ixn * sg >= 0; dsr_ixmark(&d); long long val = DSR_IXMUL * d.ixp, one = val / 20 + val * d.fee / 1000, n = 1;
        if (d.amt == 5) n = d.typed; else if (d.amt == 1) n = 10; else if (d.amt > 1) { n = one > 0 ? d.cash * (d.amt == 2 ? 25 : d.amt == 3 ? 50 : 100) / 100 / one : 1; if (n > 100) n = 100; if (n < 1) n = 1; }
        if (n > 100) why = "At most 100 contracts in one order."; else if (d.cash < (opening ? one + dsr_fumargin(&d) : val * d.fee / 1000)) why = "Not enough cash for the margin."; else snprintf(row, sizeof(row), "IXF|%lld|%lld", n * sg, d.ixp);
    }
    else if (!strcmp(verb, "fin-bank") || !strcmp(verb, "fin-insurer")) {      /* ten times an ordinary startup, as in the reference: 1,000 M against 100 M */
        if (d.n >= DSR_MAX) why = "No room for another company."; else if (d.month < d.st3 + 24) why = "Only three startups in any two years."; else if (d.cash < 20 * d.step) why = "Not enough cash: a bank or insurer needs ten times an ordinary startup."; else { long long v = d.amt > 1 ? dsr_sum(&d, 20 * d.step, d.cash) : 20 * d.step; if (v < 20 * d.step) why = "That is under the least a bank or insurer costs."; else if (v > d.cash) why = "Not enough cash to start a company that size."; else snprintf(row, sizeof(row), "STARTUP|%lld|%d", v, verb[4] == 'b' ? 1 : 2); }
    }
    else if (!strncmp(verb, "nl-", 3) && verb[3] && verb[4] == '-') {      /* nl-B-TICK: buy, Sell, Call half, Freeze the loan to TICK at the picked bank */
        if (c->kind != 1 || !dsr_control(&d, c)) why = "You need to control a bank."; else snprintf(row, sizeof(row), "NLOAN|%s|%.11s|%c", c->tick, verb + 5, verb[3]);
    }
    else if (!strncmp(verb, "loan-", 5) && (verb[5] == 'b' || verb[5] == 's') && verb[6] == '-') {      /* loan-b-0: buy business loans; 1 consumer, 2 mortgage, 3 subprime */
        int lk = atoi(verb + 7); if (!c->kind || (c->kind == 2 && lk != 3)) why = "That company does not hold loans of that kind."; else if (!dsr_control(&d, c)) why = "You need control: 20% and more than anyone."; else snprintf(row, sizeof(row), "LOAN|%s|%d|%d", c->tick, lk, verb[5] == 'b' ? 1 : -1);
    }
    else if (!strcmp(verb, "change-bank")) {      /* the next bank after the one you use */
        int to = -1; for (int k = 1; k <= d.n; k++) { int i = (d.lender + k + d.n) % d.n; if (d.co[i].kind == 1 && d.co[i].shares > 0 && i != d.lender) { to = i; break; } }
        if (to < 0) why = "There is no other bank to move to."; else snprintf(row, sizeof(row), "LENDER|%s", d.co[to].tick);
    }
    else if (!strcmp(verb, "fin-startup")) { if (d.n >= DSR_MAX) why = "No room for another company."; else if (d.month < d.st3 + 24) why = "Only three startups in any two years."; else if (d.cash < 2 * d.step) why = "Not enough cash to start a company."; else if (dsr_sum(&d, 2 * d.step, d.cash) < 2 * d.step) why = "That is under the least a company costs to start."; else if (dsr_sum(&d, 2 * d.step, d.cash) > d.cash) why = "Not enough cash to start a company that size."; else snprintf(row, sizeof(row), "STARTUP|%lld", dsr_sum(&d, 2 * d.step, d.cash)); }
    else if (!strcmp(verb, "fin-bonds") || !strcmp(verb, "fin-bonds-big")) {      /* a quarter of the company's book at 9 percent, or half at 12: less gets a better rate */
        int big = verb[9] != 0; long long face = c->book * c->shares / (big ? 2 : 4);
        if (!dsr_control(&d, c)) why = "You need control: 20% and more than anyone."; else if (d.month < c->born + 24) why = "Too new: the underwriters cannot float bonds without an earnings history."; else if (c->bonds) why = "No more bonds until the existing issue is retired.";
        else snprintf(row, sizeof(row), "ISSUE|%s|%lld|%d", c->tick, face, big ? 1200 : 900);
    }
    else if (!strcmp(verb, "fin-bondcall")) { if (!c->bonds) why = "This company has no bond issue outstanding."; else if (!dsr_control(&d, c)) why = "You need control: 20% and more than anyone."; else snprintf(row, sizeof(row), "RETIRE|%s|1", c->tick); }
    else if (!strcmp(verb, "bond-buy") || !strcmp(verb, "bond-sell")) {
        int buy = verb[5] == 'b'; long long px = dsr_bondpx(&d, c), left = buy ? c->bonds - c->mybonds : c->mybonds, q = dsr_sum(&d, d.step, buy ? (px > 0 ? d.cash * 100 / (px + px * d.fee / 1000 + 1) : 0) : left); if (d.amt != 5 && q > left) q = left;      /* typed: face value */
        if (!c->bonds) why = "This company has no bonds."; else if (left > 0 && q > left) why = "You typed more face value than there is."; else if (d.amt == 5 && q < d.step && q != left) why = "The smallest bond trade is one step: type more."; else if (q <= 0) why = buy ? "You hold the whole issue." : "You hold none of these bonds."; else if (buy && d.cash < q * px / 100 + q * px / 100 * d.fee / 1000) why = "Not enough cash for those bonds.";
        else snprintf(row, sizeof(row), "CBOND|%s|%lld|%lld", c->tick, buy ? q : -q, px);
    }
    else if (!strcmp(verb, "ot-lawsuit")) { if (!c->shares || dsr_control(&d, c)) why = "Pick a company you do not control."; else { long long unit = d.step * dsr_lawfee[d.set[SET_LAW]] / 100, fee = d.amt == 5 ? d.typed * 100 : unit * (d.amt + 1);      /* the reference asks for 100 to 500 M: the Amount button picks which, or type it */
        if (fee < unit || fee > 5 * unit) why = "Type a fee from one to five times the smallest one."; else if (d.cash < fee) why = "Not enough cash for the legal fees."; else snprintf(row, sizeof(row), "SUE|%s|%lld", c->tick, fee); } }
    else if (!strncmp(verb, "set-", 4)) {      /* the Settings switches: set-<number> steps it */
        int k = atoi(verb + 4); if (k < 0 || k >= DSR_NSET) { fprintf(stderr, "dsr_op: no such setting\n"); return 2; }
        snprintf(row, sizeof(row), "SET|%d|%d", k, (d.set[k] + 1) % (k == SET_LAW ? 3 : 2));
    }
    else if (!strcmp(verb, "pilot")) { if (!dsr_control(&d, c)) why = "You need control: 20% and more than anyone."; else snprintf(row, sizeof(row), "PILOT|%s", c->tick); }
    else if (!strcmp(verb, "sale-stock")) { long long q = c->held - c->ofq; if (q > d.lot) q = d.lot; if (q <= 0) why = c->held ? "All your shares are already offered." : "You hold no shares to offer."; else snprintf(row, sizeof(row), "OSTOCK|%s|%lld", c->tick, q); }
    else if (!strcmp(verb, "sale-assets")) { if (!dsr_control(&d, c)) why = "You need control: 20% and more than anyone."; else if (c->kind) why = "Banks and insurers have no business assets to sell."; else if (c->aof) why = "Its assets are already offered."; else if (c->book * c->shares - c->cash < 10) why = "It has no business assets to sell."; else snprintf(row, sizeof(row), "OASSET|%s", c->tick); }
    else if (!strcmp(verb, "sale-cancel")) { int any = 0; for (int i = 0; i < d.n; i++) any |= d.co[i].ofq > 0 || d.co[i].aof > 0; if (!any) why = "You have nothing offered for sale."; else snprintf(row, sizeof(row), "OCANCEL|all"); }
    else if (!strcmp(verb, "rename")) {      /* typed as "New Name, SYM"; the symbol may be left off */
        const char *v = argc > 4 ? argv[4] : "";      /* the text box runs: rename <toy> <house> <typed> */ char nm[48], sym[12]; int n = 0, s = 0; const char *cm = strrchr(v, ',');
        snprintf(sym, sizeof sym, "%s", c->tick);
        for (const char *p = v; *p && p != cm && n < 47; p++) if (*p >= ' ' && *p < 127 && *p != '|' && *p != '$' && *p != '`' && (n || *p != ' ')) nm[n++] = *p;
        while (n && nm[n - 1] == ' ') n--;
        nm[n] = 0;
        if (cm) { for (const char *p = cm + 1; *p && s <= 5; p++) if (isalpha((unsigned char)*p)) sym[s++] = (char)toupper((unsigned char)*p); else if (*p != ' ') s = 6; if (s >= 1 && s <= 5) sym[s] = 0; }
        int j = dsr_find(&d, sym);
        if (!dsr_control(&d, c)) why = "You need control: 20% and more than anyone.";
        else if (!n) why = "Type the new name in the box, then a comma and a symbol if you want one.";
        else if (cm && (s < 1 || s > 5)) why = "A symbol is one to five letters.";
        else if (j >= 0 && j != d.pick) why = "Another company has that symbol.";
        else snprintf(row, sizeof(row), "RENAME|%s|%s|%s", c->tick, sym, nm);
    }
    else if (!strcmp(verb, "sweep")) snprintf(row, sizeof(row), "SWEEP|%d", !d.sweep);
    else if (!strcmp(verb, "sell-assets")) { int a = dsr_actor(&d); DsrCo *s = dsr_control(&d, c) ? c : a >= 0 ? &d.co[a] : 0; if (!s) why = "Pick a company you control."; else if (s->kind) why = "Banks and insurers have no business assets to sell."; else if (s->book * s->shares - s->cash < 10) why = "No business assets to sell."; else if (s->asset_month == d.month) why = "That company has dealt in assets this month."; else snprintf(row, sizeof(row), "CASSET|%s", s->tick); }
    else if (!strcmp(verb, "buy-assets")) { int s = dsr_seller(&d); if (!dsr_control(&d, c)) why = "Pick a company you control to buy the assets."; else if (s < 0) why = "Nothing is offered."; else if (c->asset_month == d.month) why = "That company has bought this month."; else snprintf(row, sizeof(row), "ASSET|%s|1", c->tick); }
    else if (!strcmp(verb, "fin-spin")) { if (!dsr_control(&d, c)) why = "You need control: 20% and more than anyone."; else if (dsr_spinsub(&d, d.pick) < 0) why = "It owns no stock in a subsidiary to spin off."; else snprintf(row, sizeof(row), "SPIN|%s", c->tick); }
    else if (!strcmp(verb, "ot-less") || !strcmp(verb, "ot-more")) {      /* at most a tenth of a quarter's earnings goes in at a time */
        long long q = c->book * d.grow * 3 / 1000, step = q / 10 > 0 ? q / 10 : 1;
        if (!dsr_control(&d, c)) why = "You need control: 20% and more than anyone.";
        else if (verb[3] == 'm' && c->reserve <= 0) why = "There is no reserve to draw down.";
        else snprintf(row, sizeof(row), "RESERVE|%s|%lld", c->tick, verb[3] == 'l' ? step : -(step < c->reserve ? step : c->reserve));
    }
    else if (!strcmp(verb, "fin-liquidate")) { if (!dsr_control(&d, c)) why = "You need control: 20% and more than anyone."; else snprintf(row, sizeof(row), "LIQUIDATE|%s|1", c->tick); }
    else if (!strcmp(verb, "mgt-fire") || !strcmp(verb, "mgt-restruct")) { if (!dsr_control(&d, c)) why = "You need control: 20% and more than anyone."; else if (verb[4] == 'f') snprintf(row, sizeof(row), "FIRE|%s", c->tick); else snprintf(row, sizeof(row), "RESTRUCT|%s|10", c->tick); }      /* a tenth at a time */
    else if (!strncmp(verb, "offer-", 6)) {      /* offer-you and offer-out are the private offering; offer-ipo is the public one */
        int you = !strcmp(verb, "offer-you"), ipo = !strcmp(verb, "offer-ipo");
        if (!dsr_control(&d, c)) why = "You need control: 20% and more than anyone.";
        else if (ipo && d.month < c->born + 24) why = "The underwriters say the company is too new. It needs a track record.";
        else if (d.month < c->offered + 12) why = "It cannot do another stock offering so soon.";
        else if (c->price <= 0 || d.step < c->price) why = "One share costs more than the offering.";
        else if (you && d.cash < d.step) why = "Not enough cash to buy the new shares.";
        else snprintf(row, sizeof(row), "OFFER|%s|%d|%lld", c->tick, you, d.step);
    }
    else if (!strcmp(verb, "fin-contrib")) { if (!dsr_control(&d, c)) why = "You need control: 20% and more than anyone."; else if (dsr_sum(&d, d.step, d.cash) < d.step) why = "The smallest contribution is one step: type more."; else if (d.cash < dsr_sum(&d, d.step, d.cash)) why = "Not enough cash to contribute."; else snprintf(row, sizeof(row), "CONTRIB|%s|%lld", c->tick, dsr_sum(&d, d.step, d.cash)); }      /* one STEP, as Borrow does */
    else if (!strcmp(verb, "fin-xdiv")) { if (!dsr_control(&d, c)) why = "You need control: 20% and more than anyone."; else if (c->book <= 100) why = "The company cannot afford that dividend."; else snprintf(row, sizeof(row), "XDIV|%s|100", c->tick); }      /* one dollar a share */
    else if (!strcmp(verb, "mset-div") || !strcmp(verb, "mset-prod") || !strcmp(verb, "mset-growth")) {      /* the typed boxes: 1.25 a share, 12%, -5% */
        const char *k = verb + 5, *t = argc > 4 ? argv[4] : ""; char *end; double x; int dv = k[0] == 'd', gr = k[0] == 'g'; while (*t == ' ' || *t == '$') t++;
        x = strtod(t, &end); if (end != t && !dv && *end == '%') end++;
        while (*end == ' ' || *end == '\r' || *end == '\n') end++;
        double lo = gr ? -10 : 0, hi = dv ? 10 : gr ? 60 : 30; long long v = (long long)(x * (dv ? 100 : 1) + (x < 0 ? -0.5 : 0.5));
        if (!dsr_control(&d, c)) why = "You need control: 20% and more than anyone."; else if (end == t || *end) why = "Type a number.";
        else if (!(x >= lo && x <= hi)) why = dv ? "The dividend is from 0 to 10.00 a share." : gr ? "The growth rate is from -10% to 60%." : "Spending is from 0% to 30% of sales."; else snprintf(row, sizeof(row), "MGT|%s|%s|%lld", c->tick, k, v);
    }
    else if (!strncmp(verb, "mgt-", 4)) {      /* the Management list: a majority owner sets things; the chief executive office is one company at a time */
        static const int divs[] = {0, 50, 100, 200}, prods[] = {0, 2, 5, 10, 20, 30}, grows[] = {0, 5, 10, 20, 40, 60, -10};
        const char *k = verb + 4; int v = -1; const char *key = k;
        if (!dsr_control(&d, c)) why = "You need control: 20% and more than anyone.";
        else if (!strcmp(k, "elect")) { key = "ceo"; v = 1; }
        else if (!strcmp(k, "resign")) { key = "ceo"; v = 0; }
        else if (!strcmp(k, "div")) v = dsr_step(c->div, divs, 4);
        else if (!strcmp(k, "prod")) v = dsr_step(c->prod, prods, 6);
        else if (!strcmp(k, "growth")) v = dsr_after(c->growth, grows, 7);
        else { fprintf(stderr, "dsr_op: unknown setting %s\n", k); return 2; }
        if (!why) snprintf(row, sizeof(row), "MGT|%s|%s|%d", c->tick, key, v);
    }
    else if (!strcmp(verb, "symbol")) {      /* Stock Symbol and Go: symbol <toy> <house> [typed] */
        char t[64], sym[12]; int n = 0; static char no[96]; snprintf(t, sizeof t, "%s", argc > 4 ? argv[4] : ""); if (argc <= 4) dsr_boxtext(pkg, "symbol", t, sizeof t, 0);
        for (const char *p = t; *p && n < 11; p++) if (*p > ' ' && *p < 127 && *p != '|') sym[n++] = (char)(*p >= 'a' && *p <= 'z' ? *p - 32 : *p);
        sym[n] = 0; int at = n ? dsr_find(&d, sym) : -1;
        if (!n) why = "Type a stock symbol first, then Go.";
        else if (at < 0 || !d.co[at].shares) { snprintf(no, sizeof no, "No company found with stock symbol %s.", sym); why = no; }
        else { snprintf(row, sizeof(row), "PICK|%s", sym); dsr_boxtext(pkg, "symbol", t, sizeof t, 1); }
    }
    else if (!strncmp(verb, "indg-", 5)) { int i = 0; while (i < d.n && (!d.co[i].shares || strcmp(d.co[i].ind, verb + 5))) i++; if (i == d.n) why = "No company is in that industry."; else snprintf(row, sizeof(row), "INDG|%s", d.co[i].ind); }      /* the Industry Group list */
    else if (!strncmp(verb, "pick-", 5)) { if (dsr_find(&d, verb + 5) < 0) why = "No such company."; else snprintf(row, sizeof(row), "PICK|%s", verb + 5); }      /* from the Sell Stock list */
    else if (!strcmp(verb, "watch")) snprintf(row, sizeof(row), "WATCH|%s", c->tick);      /* Add or Delete: the company on screen */
    else if (!strcmp(verb, "fill")) snprintf(row, sizeof(row), "WFILL|all");      /* Fill: every stock you own or control */
    else if (!strcmp(verb, "unwatch")) snprintf(row, sizeof(row), "UNWATCH|all");
    else if (!strcmp(verb, "watched")) {      /* Select: the next company on the watch list */
        int k = 1; while (k <= d.n && !d.co[(d.pick + k) % d.n].watched) k++;
        if (k > d.n) why = "The watch list is empty."; else if (k == d.n && !d.who) why = "That is the only company on your watch list."; else snprintf(row, sizeof(row), "PICK|%s", d.co[(d.pick + k) % d.n].tick);
    }
    else if (!strcmp(verb, "cheap")) {
        int k = 1; while (k <= d.n && !dsr_cheap(&d, &d.co[(d.pick + k) % d.n])) k++;
        if (k > d.n) why = "No company is at or below book value this month."; else snprintf(row, sizeof(row), "PICK|%s", d.co[(d.pick + k) % d.n].tick);
    }
    else if (!strcmp(verb, "buy")) { if (c->held + dsr_botheld(c) + d.lot > c->shares) why = "No shares are on offer."; else if (d.cash < dsr_cost(&d, d.lot, c->price)) why = "Not enough cash for that buy."; else snprintf(row, sizeof(row), "BUY|%s|%lld|%lld", c->tick, d.lot, c->price); }
    else if (!strncmp(verb, "buy-", 4)) { int pct = atoi(verb + 4); long long q = dsr_buyqty(&d, c, pct), px = dsr_offerpx(c, q, d.level);
        if (q <= 0) why = pct ? "No shares are on offer." : "Not enough cash for one share."; else if (d.cash < dsr_cost(&d, q, px)) why = "Not enough cash for that buy."; else snprintf(row, sizeof(row), "BUY|%s|%lld|%lld", c->tick, q, px); }
    else if (!strncmp(verb, "sell-", 5)) { long long q = c->held * atoi(verb + 5) / 100; if (q <= 0) why = "You hold no shares of this company."; else snprintf(row, sizeof(row), "SELL|%s|%lld|%lld", c->tick, q, dsr_sellpx(c, q)); }
    else if (!strcmp(verb, "amount")) snprintf(row, sizeof(row), "AMT|%d", d.amt >= 4 ? 0 : d.amt + 1);
    else if (!strcmp(verb, "typed")) {      /* the Amount box (ours): the text box runs: typed <toy> <house> <number> */
        long long v = dsr_typedval(argc > 4 ? argv[4] : "");
        if (!v) why = "Type a whole number from 1 to 999999999."; else snprintf(row, sizeof(row), "AMT|5|%lld", v); }
    else if (!strncmp(verb, "borrow-", 7)) { long long v = dsr_room(&d) * atoi(verb + 7) / 100; if (v <= 0) why = "The bank will not lend more against your worth."; else snprintf(row, sizeof(row), "BORROW|%lld", v); }
    else if (!strncmp(verb, "repay-", 6)) { long long most = d.debt < d.cash ? d.debt : d.cash, v = most * atoi(verb + 6) / 100; if (v <= 0) why = d.debt ? "You have no cash to repay with." : "You owe nothing."; else snprintf(row, sizeof(row), "REPAY|%lld", v); }
    else if (!strcmp(verb, "sell")) { if (c->held < d.lot) why = "You do not hold enough shares to sell."; else snprintf(row, sizeof(row), "SELL|%s|%lld|%lld", c->tick, d.lot, c->price); }
    else if (!strcmp(verb, "borrow")) { if (d.step > dsr_room(&d)) why = "The bank will not lend more against your worth."; else snprintf(row, sizeof(row), "BORROW|%lld", d.step); }
    else if (!strcmp(verb, "repay")) {
        long long a = d.step; if (a > d.debt) a = d.debt; if (a > d.cash) a = d.cash;
        if (a <= 0) why = d.debt ? "No cash to repay with." : "You owe nothing."; else snprintf(row, sizeof(row), "REPAY|%lld", a);
    }
    else if (!strcmp(verb, "end-turn")) snprintf(row, sizeof(row), "TURN|%lld", d.turns + 1);
    else if (!strcmp(verb, "month")) snprintf(row, sizeof(row), "TICK|%lld", d.month + 1);
    else { fprintf(stderr, "dsr_op: unknown move %s\n", verb); return 2; }
    if (!why && dsr_haltrow(&d, row)) why = "Trading is halted: a takeover bid is pending.";
    if (d.out && !why && !dsr_stays(row)) why = "You are bankrupt. File: Restart, or Open a saved game.";
    if (!why && dsr_gameover(&d) && !dsr_stays(row)) why = "The game is over. File: Restart, or Open a saved game.";
    if (!why && !strcmp(verb, "new") && d.month > 0) {      /* the game being left goes on the High Score list */
        char hs[4096]; snprintf(hs, sizeof(hs), "%s/state/highscores.txt", pkg); FILE *f = fopen(hs, "a"); if (f) { fprintf(f, "%lld|%lld|%d\n", dsr_worth(&d), d.month, d.level); fclose(f); } }
    if (!why && !strcmp(verb, "new") && (d.su_bots >= 0 || d.su_cash || d.su_years || d.su_level > 1)) {
        size_t l = strlen(row); snprintf(row + l, sizeof(row) - l, "\nGAME|%d|%lld|%d|%d", d.su_bots, d.su_cash, d.su_years, d.su_level ? d.su_level : 1); }
    if (!why && !strcmp(verb, "new") && d.econ_next) {      /* the world is written into the new game's ledger, after NEW */
        char up[4096]; size_t l = strlen(row); snprintf(up, sizeof(up), "%s/universe.pdl", pkg); row[l++] = '\n';
        if (!wb_universe_rows(up, d.uni_next, d.pop_next, d.res_next, row + l, sizeof(row) - l)) why = "universe.pdl is missing or incomplete.";
    }
    if (!why && !strcmp(verb, "new")) { size_t l = strlen(row); snprintf(row + l, sizeof(row) - l, "\nHEDGE|1"); }
    if (!why && !strcmp(verb, "new") && d.rnd) { size_t l = strlen(row); snprintf(row + l, sizeof(row) - l, "\nSEED|%lld", (long long)((time(NULL) % 1000000000) * 37 + clock() % 37 + 1)); }
    if (!why && !strcmp(verb, "new") && !d.dem_no) { size_t l = strlen(row); snprintf(row + l, sizeof(row) - l, "\nDEMAND|1"); }      /* a new game models industry demand; an older ledger replays without it */      /* after the world, so the others hedge from the start */
    if (why) { snprintf(row, sizeof(row), "REFUSED|%s", why); fprintf(stderr, "dsr_op: %s\n", why); }
    snprintf(path, sizeof(path), "%s/state/ledger.txt", pkg);
    if (!why && !strcmp(verb, "new")) { char dir[4096], bak[4200]; saves_dir(pkg, dir, sizeof dir); snprintf(bak, sizeof bak, "%s/before.txt", dir); copy_file(path, bak); }
    FILE *f = fopen(path, "a+"); if (!f) { perror(path); return 1; }
    int half = !fseek(f, -1, SEEK_END) && fgetc(f) != '\n';      /* a row cut short must not swallow this one */
    fseek(f, 0, SEEK_END);
    if (ftell(f) == 0 && strcmp(verb, "new")) fprintf(f, "NEW|%d|2\n", d.n);      /* a game says how many companies it began with */
    fprintf(f, "%s%s\n", half ? "\n" : "", row);
    /* a game gets world news from its start; a saved game begun without it stays without it, so its ledger replays the same */
    if (!why && d.ev_ok && (!strcmp(verb, "new") || (!d.ev_on && !d.month && strncmp(verb, "load-", 5)))) fprintf(f, "EVENTS|1\n");
    fclose(f);
    if (!why) dsr_autosave(pkg, d.month);      /* any move can end the turn, so any move can end a quarter */
    if (!why && !strcmp(verb, "new")) { char cur[4200]; snprintf(cur, sizeof cur, "%s/state/saves/current", pkg); remove(cur); }      /* a new game has no number yet */
    if (!why && (!strcmp(verb, "new") || !strcmp(verb, "end-turn") || !strcmp(verb, "month") || !strncmp(verb, "load-", 5))) clock_sync(pkg, 0, !strcmp(verb, "new") || !strncmp(verb, "load-", 5));
    return why ? 3 : 0;
}
