/* dsr_op - one move in the market game: appends one row to state/ledger.txt. A move the rules refuse is written as REFUSED|why, so the window can say so. "show" only prints the replayed numbers (cents).
 *   dsr_op next|cheap|buy|sell|borrow|repay|month|new|size|show <toy dir> [house]    (the window passes the toy dir and the house after the verb)
 * exit 0 done, 3 refused, 1 no data or no write, 2 usage. */
#include "dsr_core.h"
/* the value listed after the current one; for a list that is not all rising */
/* the typed boxes: a whole number, "1,000" and "$1,000" too; 0 = not a number we take (empty, letters, signs, decimals, commas in the wrong place, too big) */
static long long dsr_typedto(const char *v, long long most) {
    long long n = 0; int any = 0, com = 0, run = 0;
    while (*v == ' ' || *v == '\t') v++;
    if (*v == '$') v++;
    for (; (*v >= '0' && *v <= '9') || *v == ','; v++) {
        if (*v == ',') { if (!any || (com ? run != 3 : run > 3)) return 0; com = 1; run = 0; continue; }
        n = n * 10 + (*v - '0'); any = 1; run++; if (n > most) return 0; }
    while (*v == ' ' || *v == '\t' || *v == '\r' || *v == '\n') v++;
    return any && !*v && (!com || run == 3) ? n : 0;
}
static long long dsr_typedval(const char *v) { return dsr_typedto(v, DSR_TYPED_MAX); }      /* shares, lots, percents */
/* dollars, up to nine trillion. Only where the sum is held against what there is before anything is multiplied by it */
static long long dsr_typeddol(const char *v) { return dsr_typedto(v, 9000000000000LL); }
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
#include "dsr_corpop.h"
static int dsr_after(int now, const int *v, int n) { for (int k = 0; k < n; k++) if (v[k] == now) return v[(k + 1) % n]; return v[0]; }

#include "dsr_clock.h"
#include "dsr_opmore.h"
#ifdef _WIN32
#include <ctype.h>
#include <time.h>
#include <direct.h>
#else
#include <sys/stat.h>
#endif
/* bring the desk's house clock and the ledger to the same day. real_ms > 0 lets the clock run that long first. */
static void dsr_autosave(const char *pkg, long long before);
/* custom mode (never deleted): state/botwhy.txt, one row a computer move, written again from the whole ledger. A classic game has no such file */
static void cu_explain(const char *pkg) {
#ifdef DSR_RESUME
    (void)pkg;
#else
    static Dsr w; char tmp[4200], to[4200]; snprintf(tmp, sizeof tmp, "%s/state/botwhy.new", pkg); snprintf(to, sizeof to, "%s/state/botwhy.txt", pkg);
    snprintf(cu_whypath, sizeof cu_whypath, "%s", tmp); if (!(cu_why = fopen(tmp, "wb"))) return;
    int ok = dsr_load(pkg, &w); if (cu_why) fclose(cu_why); cu_why = NULL;
    remove(to); if (ok && w.custom) rename(tmp, to); else remove(tmp);
#endif
}
static void clock_sync(const char *pkg, long long real_ms, int fresh) {
#ifdef DSR_RESUME
    (void)pkg; (void)real_ms; (void)fresh; return;      /* robots have no clock on the desk */
#endif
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
            if (!dsr_load(pkg, &d) || dsr_gameover(&d) || !(f = fopen(path, "a"))) break;
            int was = d.out || dsr_gameover(&d);
            if (d.day >= 29) fprintf(f, "TICK|%lld\n", d.month + 1); else fprintf(f, "DAY|%lld|%d\n", d.month, d.day + 1);
            fclose(f); if (d.years) dsr_finish(pkg, was);
            dsr_autosave(pkg, d.month); continue;
        }
    }
    const char *gd[] = {root, "gamedate", "dsrclock", "en", 0};
    if (d.custom && real_ms > 0) cu_explain(pkg);      /* days that pass can end a turn */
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

static int dsr_there(const char *path) { FILE *f = fopen(path, "rb"); if (f) fclose(f); return f != NULL; }
int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: dsr_op next|cheap|buy|sell|borrow|repay|month|new|size|show <toy dir>\n"); return 2; }
    const char *verb = argv[1], *pkg = argv[2]; static Dsr d; char row[900], path[4096]; const char *why = NULL;
    if (!dsr_load(pkg, &d)) { fprintf(stderr, "dsr_op: no companies in %s/companies.pdl\n", pkg); return 1; }
    DsrCo *c = &d.co[d.pick];
    if (!strcmp(verb, "show")) {
        int db = 0; for (int i = 0; i < d.n; i++) db += dsr_match(&d, &d.co[i]);
        printf("companies=%d next=%d month=%lld cash=%lld debt=%lld worth=%lld pick=%s price=%lld held=%lld paid=%lld day=%d report=%s prepaid=%lld db=%d short=%lld cocash=%lld shares=%lld\n", d.n, d.next_n, d.month, d.cash, d.debt, dsr_worth(&d), c->tick, c->price, c->held, c->paid, d.day, d.report[0] ? d.report : "none", d.prepaid, db, c->shorted, c->cash, c->shares);
        if (d.hum > 1) { printf("people=%d seat=%d hold=%d turns=%lld", d.hum, d.seat + 1, d.hold, d.turns); for (int k = 0; k < d.hum; k++) printf(" %d:%s=%lld%s", k + 1, dsr_pname(&d, k), dsr_worthof(&d, k), dsr_outof(&d, k) ? "(out)" : ""); printf("\n"); }
        return 0;
    }
    if (!strcmp(verb, "weights")) {      /* custom mode: the facts the computer players weigh, and the weights now. Reads only */
        if (!d.custom) { printf("classic game: the computer players follow fixed rules and weigh nothing.\n"); return 3; }
        for (int k = 0; k < CU_NF; k++) printf("WEIGHT | %s | %s | %lld\n", CU_WHO, cu_feat[k], d.cw[k]);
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
    if (!strcmp(verb, "clock")) { if (d.on && argc > 3 && !dsr_gameover(&d)) clock_sync(pkg, atoll(argv[3]), 0); return 0; }
    static char todo_why[96];
    static char typed_verb[40];      /* a typed order (ours): the text box runs: <verb> <toy> <house> <number> */
    if (!strcmp(verb, "tbuy") || !strcmp(verb, "tsell") || !strcmp(verb, "tborrow") || !strcmp(verb, "trepay")) {
        long long v = verb[1] == 'b' && verb[2] == 'o' ? dsr_typeddol(argc > 4 ? argv[4] : "") : !strcmp(verb, "trepay") ? dsr_typeddol(argc > 4 ? argv[4] : "") : dsr_typedval(argc > 4 ? argv[4] : "");
        const char *as = !strcmp(verb, "tbuy") ? "ask-buyn" : !strcmp(verb, "tsell") ? "ask-selln" : !strcmp(verb, "tborrow") ? "bnum" : "rnum";
        if (v) snprintf(typed_verb, sizeof(typed_verb), "%s-%lld", as, v); else strcpy(typed_verb, "badnum");
        verb = typed_verb;
    }
    verb = dsr_typedmove(verb, argc > 4 ? argv[4] : "");
    static char trwhy[128]; int tr = tr_op(&d, verb, argc > 4 ? argv[4] : "", !strcmp(verb, "tptax") ? dsr_typeddol(argc > 4 ? argv[4] : "") : dsr_typedval(argc > 4 ? argv[4] : ""), row, sizeof(row), trwhy, sizeof(trwhy));      /* the trades that are explained first (dsr_trade.h) */
    if (tr) why = tr == 2 ? trwhy : NULL;
    else if (corp_verb(&d, verb, argc > 4 ? argv[4] : "", row, sizeof(row), &why)) {}      /* running companies, dsr_corpop.h */
    else if (!strncmp(verb, "todo-", 5)) {      /* a button on the desk whose function does not exist yet says so */
        snprintf(todo_why, sizeof(todo_why), "%.60s is not built yet.", verb + 5);
        for (char *p = todo_why; *p; p++) if (*p == '_') *p = ' ';
        why = todo_why;
    }
    else if (dsr_moremove(&d, verb, argc > 4 ? argv[4] : "", row, sizeof(row), &why)) { if (!why && !row[0]) return 0; }
    else if (!strcmp(verb, "badnum")) why = "Type a whole number from 1 to 999999999.";
    else if (!strncmp(verb, "bnum-", 5)) { long long v = atoll(verb + 5) * 100, room = dsr_room(&d); static char w[96];
        if (v > room) { snprintf(w, sizeof(w), "The bank will lend at most %lld.%02lld more.", room > 0 ? room / 100 : 0, room > 0 ? room % 100 : 0); why = w; } else snprintf(row, sizeof(row), "BORROW|%lld", v); }
    else if (!strncmp(verb, "rnum-", 5)) { long long v = atoll(verb + 5) * 100; if (v > d.debt) v = d.debt;      /* paying more than is owed pays it off */
        if (v <= 0) why = "You owe nothing."; else if (v > d.cash) why = "Not enough cash to repay that much."; else snprintf(row, sizeof(row), "REPAY|%lld", v); }
    else if (!strncmp(verb, "vote-", 5)) { if (!d.bid_co) why = "No bid is waiting for your vote."; else snprintf(row, sizeof(row), "BVOTE|%d", strcmp(verb + 5, "yes") ? 2 : 1); }
    else if (!strcmp(verb, "new")) snprintf
(row, sizeof(row), "NEW|%d|%d", d.next_n, d.prices >= 13 ? 13 : d.prices >= 12 ? 12 : d.prices >= 11 ? 11 : d.prices >= 10 ? 10 : d.prices >= 9 ? 9 : d.prices >= 8 ? 8 : d.prices >= 7 ? 7 : d.prices >= 6 ? 6 : d.prices >= 5 ? 5 : d.prices >= 4 ? 4 : 3);
    else if (!strcmp(verb, "save") || !strncmp(verb, "saveas-", 7) || !strncmp(verb, "saveasy-", 8) || !strncmp(verb, "load-", 5)) {
        char dir[4096], led[4096], slot[4200], cur[4200], bak[4200]; int k = 0, load = verb[0] == 'l';
        saves_dir(pkg, dir, sizeof dir); snprintf(led, sizeof led, "%s/state/ledger.txt", pkg); snprintf(cur, sizeof cur, "%s/current", dir); snprintf(bak, sizeof bak, "%s/before.txt", dir);
        if (!strcmp(verb, "save")) { FILE *f = fopen(cur, "r"); if (f) { if (fscanf(f, "%d", &k) != 1) k = 0; fclose(f); } if (!k) k = dsr_freeslot(pkg); }
        else if (!strcmp(verb, "load-before")) k = -1; else k = atoi(strchr(verb, '-') + 1);
        if (k > 50 || (k < 1 && k != -1)) why = "No such game number.";
        else {
            if (k < 0) snprintf(slot, sizeof slot, "%s", bak); else snprintf(slot, sizeof slot, "%s/game%d.txt", dir, k);
            if (load) {
                FILE *f = fopen(slot, "rb");
                if (!f) why = "That game number is empty."; else { fclose(f);
                    char tmp[4200]; snprintf(tmp, sizeof tmp, "%s/loading.txt", dir);
                    if (!copy_file(slot, tmp) || (copy_file(led, bak), !copy_file(tmp, led))) why = "Could not open that game.";
                }
            } else if (!strncmp(verb, "saveas-", 7) && dsr_there(slot)) { char v[40]; snprintf(v, sizeof v, "REPORT|over%d", k); snprintf(row, sizeof(row), "%s", v); k = 0;      /* asked first: that number is taken */
            } else if (!copy_file(led, slot)) why = "Could not save the game.";
            if (!why && k > 0) { FILE *f = fopen(cur, "w"); if (f) { fprintf(f, "%d\n", k); fclose(f); } }
            if (!why && k) snprintf(row, sizeof(row), "%s|%d%s", load ? "LOADED" : "SAVED", k, !strncmp(d.report, "over", 4) && !load ? "\nREPORT|off" : "");
        }
    }
    else if (!strcmp(verb, "print")) {      /* PRINT on a report: the whole report as a text file beside the saved games (ours; a printer can take it from there) */
        char dir[4096], from[4200], to[4200], nm[64], rp[24]; snprintf(rp, sizeof rp, "%s", d.report); rp[strcspn(rp, "+")] = 0;
        if (!rp[0]) why = "Open a report first.";
        else { saves_dir(pkg, dir, sizeof dir); snprintf(nm, sizeof nm, "report-%s-%lld-%lld.txt", rp, d.month, d.day + 0LL); snprintf(from, sizeof from, "%s/state/sheet.txt", pkg); snprintf(to, sizeof to, "%s/%s", dir, nm);
            if (!copy_file(from, to)) why = "Could not write the report."; else snprintf(row, sizeof(row), "PRINTED|%s", nm); }
    }
    else if (!strcmp(verb, "setup-mode")) snprintf(row, sizeof(row), "SETMODE|%d", !d.su_mode);      /* classic or custom for the next new game */
    else if (!strcmp(verb, "teach")) {      /* custom games: teach <fact> <signed delta>. A window hands the house folder over first */
        const char *f = argc >= 6 ? argv[4] : argc > 3 ? argv[3] : "", *n = argc >= 6 ? argv[5] : argc > 4 ? argv[4] : ""; char *end; long long v = strtoll(n, &end, 10);
        if (!d.custom) why = "Only a custom game can be taught.";
        else if (cu_index(f) < 0) why = "No such fact: see the weights verb.";
        else if (end == n || *end || v < -1000000 || v > 1000000) why = "Type a number from -1000000 to 1000000.";
        else snprintf(row, sizeof(row), "TEACH|%s|%lld", f, v);
    }
    else if (!strncmp(verb, "setup-", 6)) {      /* what the next new game starts with */
        int b = d.su_bots, y = d.su_years, lv = d.su_level ? d.su_level : 1; long long m = d.su_cash;
        if (!strcmp(verb + 6, "players")) { int most = DSR_SEATS - d.su_hum; if (d.su_hum < 1) most = DSR_NPC; b = b < 0 ? 0 : b >= most ? (most >= DSR_NPC0 ? -1 : 0) : b + 1; }      /* 5 players in all, the reference */
        else if (!strcmp(verb + 6, "people")) {      /* how many of them are people */
            char tail[160]; int h = (d.su_hum < 1 ? 1 : d.su_hum) % DSR_SEATS + 1; dsr_seatwords(&d, 0, NULL, tail, sizeof tail);
            snprintf(row, sizeof(row), "SEATS|%d%s", h, tail); if ((b < 0 ? DSR_NPC0 : b) > DSR_SEATS - h) { size_t l = strlen(row); snprintf(row + l, sizeof(row) - l, "\nSETUP|%d|%lld|%d|%d", DSR_SEATS - h, m, y, lv); } }
        else if (!strcmp(verb + 6, "cash")) { static const long long cash[] = {0, 100000, 10000000, 100000000}; int k = 0; while (k < 3 && cash[k] != m) k++; m = cash[(k + 1) % 4]; }
        else if (!strcmp(verb + 6, "years")) { static const int yr[] = {0, 1, 5, 10, 20, 35}; int k = 0; while (k < 5 && yr[k] != y) k++; y = yr[(k + 1) % 6]; }
        else if (!strcmp(verb + 6, "level")) lv = lv % 4 + 1;
        else why = "No such setting.";
        if (!why && strcmp(verb + 6, "people")) snprintf(row, sizeof(row), "SETUP|%d|%lld|%d|%d", b, m, y, lv);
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
    else if (!strcmp(verb, "look")) snprintf(row, sizeof(row), "LOOK|%d", (d.look + 1) % 4);      /* Settings, Look: step through the four */
    else if (!strcmp(verb, "view")) snprintf(row, sizeof(row), "VIEW|%s", d.mid ? "big" : "mid");      /* snap the desk between its two sizes */
    else if (!strcmp(verb, "ticker")) snprintf(row, sizeof(row), "CLOCK|%s", d.on ? "off" : "on");      /* TICKER ON/OFF: days pass only while on */
    else if (!strcmp(verb, "speed")) {      /* Settings, ticker speed: step through 1 to 100 */
        static const int steps[] = {1, 10, 25, 50, 75, 100}; int k = 0; while (k < 6 && steps[k] <= d.speed) k++;
        snprintf(row, sizeof(row), "SPEED|%d", steps[k < 6 ? k : 0]);
    }
    else if (!strncmp(verb, "split-", 6) || !strncmp(verb, "rsplit-", 7)) { long long k = verb[0] == 'r' ? -atoi(verb + 7) : atoi(verb + 6);
        if (!dsr_control(&d, c)) why = "You need control: 20% and more than anyone."; else if (!dsr_cansplit(c, k)) why = k > 0 ? "A split needs a price of 10.00 and at least 3.00 after." : "A reverse split needs a price under 100.00 and even holdings."; else snprintf(row, sizeof(row), "SPLIT|%s|%lld", c->tick, k); }
    else if (!strcmp(verb, "green") || !strcmp(verb, "merge") || !strncmp(verb, "merge-", 6)) {
        int a = dsr_actor(&d);
        if (a < 0) why = "Select a company you control first, then the other one.";
        else if (verb[0] == 'g') why = dsr_greenwhy(&d, a, d.pick);
        else if (verb[0] == 'm') why = dsr_mergewhy(&d, a, d.pick, verb[5] ? atoi(verb + 6) : 30);
        if (!why && verb[0] == 'm') snprintf(row, sizeof(row), "MERGE|%s|%s|%d", d.co[a].tick, c->tick, verb[5] ? atoi(verb + 6) : 30);
        else if (!why) snprintf(row, sizeof(row), "GREEN|%s|%s", d.co[a].tick, c->tick); }
    else if (!strcmp(verb, "afee")) {      /* Set Fund Advisor Fee: 0.2 to 1.0 percent a year in steps of 0.2, the same for every fund this company advises */
        if (!dsr_control(&d, c) || !dsr_advises(&d, c)) why = "You need control of a company that advises a fund.";
        else { int was = 6; for (int i = 0; i < d.n; i++) if (d.co[i].kind == 3 && !strcmp(d.co[i].adviser, c->tick)) { was = d.co[i].afee; break; } snprintf(row, sizeof(row), "AFEE|%s|%d", c->tick, was >= 10 ? 2 : was + 2); } }
    else if (!strcmp(verb, "advance")) { long long a = dsr_sum(&d, d.step, d.cash); if (!dsr_control(&d, c)) why = "You can lend only to a company you control."; else if (a < d.step) why = "The smallest advance is one step: type more."; else if (d.cash < a) why = "Not enough cash to advance."; else snprintf(row, sizeof(row), "ADV|%s|%lld", c->tick, a); }
    else if (!strcmp(verb, "recall-adv")) { long long a = dsr_sum(&d, d.step, c->adv); if (d.amt != 5 && a > c->adv) a = c->adv; if (d.amt && d.amt != 5 && a > c->cash && c->cash > 0) a = c->cash; if (!a || !c->adv) why = "That company owes you no advance."; else if (a > c->adv) why = "You typed more than it owes you."; else if (a > c->cash) why = "The company has not the cash to repay."; else snprintf(row, sizeof(row), "RECALL|%s|%lld", c->tick, a); }
    else if (!strcmp(verb, "prepay")) { long long a = dsr_prepayable(&d); if (!a) why = "Nothing available to prepay."; else snprintf(row, sizeof(row), "PREPAY|%lld", a); }
    else if (!strncmp(verb, "filt-", 5)) snprintf(row, sizeof(row), "FILT|%d", verb[5] == 'x' ? -1 : atoi(verb + 5));
    else if (!strcmp(verb, "report-recalls")) snprintf(row, sizeof(row), "REPORT|%s", dsr_anyflt(&d) ? "results" : "search");      /* Recall Search: nothing set yet, so open the search screen, which says so */
    else if (!strncmp(verb, "fchk-", 5)) { int k = atoi(verb + 5); if (k < 0 || k >= DSR_NFLT) why = "There is no such test."; else snprintf(row, sizeof(row), "FCHK|%d|%d", k, !dsr_fv(&d, k)); }
    else if (!strncmp(verb, "flim-", 5)) { int k = atoi(verb + 5); char t[32]; snprintf(t, sizeof t, "%s", argc > 4 ? argv[4] : ""); t[strcspn(t, "%")] = 0; long long v = dsr_typedval(t); if (!v) why = "Type a whole number."; else if (k < 0 || k >= DSR_NFLT) why = "There is no such test."; else snprintf(row, sizeof(row), "FLIM|%d|%lld", k, v); }
    else if (!strncmp(verb, "fchg-", 5)) { int k = atoi(verb + 5); if (k < 0 || k >= DSR_NFLT) why = "There is no such test."; else snprintf(row, sizeof(row), "FLIM|%d|%d", k, dsr_flimit(&d, k) % (k == 6 && d.rules >= 9 ? 9 : dsr_fltn(k) - 1) + 1); }
    else if (!strncmp(verb, "cur-", 4)) snprintf(row, sizeof(row), "CUR|%d", atoi(verb + 4));
    else if (!strcmp(verb, "tspeed")) { long long v = dsr_typedval(argc > 4 ? argv[4] : ""); if (v < 1 || v > 100) why = "The speed is a number from 1 to 100."; else snprintf(row, sizeof(row), "SPEED|%lld", v); }
    else if (!strncmp(verb, "newind-", 7)) { if (d.n >= DSR_MAX) why = "No room for another company."; else if (d.month < d.st3 + 24) why = "Only three startups in any two years."; else snprintf(row, sizeof(row), "NEWIND|%.19s", verb + 7); }
    else if (!strncmp(verb, "newland-", 8)) { const DsrCo *n = &d.co[d.pick]; int l = dsr_landno(verb + 8); if (l < 0) why = "There is no such country on the list."; else if (d.out || !d.nw_land || n->born != d.month || !dsr_control(&d, n)) why = "The country is chosen when a company is started."; else snprintf(row, sizeof(row), "LAND|%s|%s", n->tick, dsr_land[l]); }
    else if (!strcmp(verb, "player")) snprintf(row, sizeof(row), "WHO|you");      /* Select Player */
    else if (!strcmp(verb, "report-entity") && d.who) snprintf(row, sizeof(row), "REPORT|player");      /* Entity Info follows the active entity */
    else if (!strcmp(verb, "list-portfolio") || !strcmp(verb, "list-options") || !strcmp(verb, "list-futures")) snprintf(row, sizeof(row), "REPORT|%s", d.who ? verb + 5 : verb[5] == 'p' ? "coport" : verb[5] == 'o' ? "coopt" : "cofut");      /* the desk's three lists follow the active entity: yours, or the company's */
    else if (!strncmp(verb, "report-", 7)) snprintf(row, sizeof(row), "REPORT|%.11s", verb + 7);      /* the desk's lists and reports, shown in the news box */
    else if (!strncmp(verb, "cw-", 3)) {      /* the company selected before this one sells an option on this one: cw-call-3, cw-put-12 */
        int put = verb[3] == 'p', m = atoi(verb + (put ? 7 : 8)), a = dsr_actor(&d); long long q = d.amt == 5 ? d.typed : c->shares / 100 > 0 ? c->shares / 100 : 1, pr = dsr_tv(c->price, m);
        why = dsr_cwritewhyq(&d, a, d.pick, put, m, pr, q);
        if (!why) snprintf(row, sizeof(row), "CWRITE|%s|%s|%c|%d|%lld|%lld|%lld", d.co[a].tick, c->tick, put ? 'P' : 'C', m, c->price, pr, q);
    }
    else if (!strcmp(verb, "cback")) { int a = dsr_actor(&d); why = dsr_cbackwhy(&d, a, d.pick); if (!why) snprintf(row, sizeof(row), "CBACK|%s|%s", d.co[a].tick, c->tick); }
    else if (!strncmp(verb, "hbuy-", 5) || !strncmp(verb, "hsell-", 6)) {      /* the company on screen hedges: futures on a good its business depends on */
        int buy = verb[1] == 'b', k = atoi(verb + (buy ? 5 : 6));
        if (k < 0 || k >= DSR_NFUT) { fprintf(stderr, "dsr_op: no such contract\n"); return 2; }
        long long q = dsr_horder(&d, d.pick, k, buy) * (buy ? 1 : -1);
        why = !dsr_control(&d, c) ? "You need control: 20% and more than anyone." : dsr_hwhy(&d, d.pick, k, q);
        static char hw[96]; long long pos = d.hg[d.pick][k]; if (!why && pos && (pos > 0) != buy && llabs(q) > llabs(pos)) { snprintf(hw, sizeof hw, "It holds %lld lots the other way: type at most that.", llabs(pos)); why = hw; }
        if (llabs(q) > 100 && why && !strncmp(why, "No such", 7)) why = "At most 100 lots at once.";
        if (!why) snprintf(row, sizeof(row), "HFUT|%s|%d|%lld|%lld", c->tick, k, q, d.ap[k]);
    }
    else if (!strcmp(verb, "hclose")) { if (!dsr_control(&d, c)) why = "You need control: 20% and more than anyone."; else if (!dsr_hvalue(&d, d.pick)) why = "It has no hedges to close."; else snprintf(row, sizeof(row), "HCLOSE|%s", c->tick); }
    else if (!strcmp(verb, "mcall-stock") || !strcmp(verb, "mcall-goods")) { if (!d.mcall) why = "There is no margin call to answer."; else snprintf(row, sizeof(row), "MCALL|%d", verb[6] == 's' ? 1 : 2); }
    else if (!strcmp(verb, "fin-bank") || !strcmp(verb, "fin-insurer")) {      /* ten times an ordinary startup, as in the reference: 1,000 M against 100 M */
        if (d.n >= DSR_MAX) why = "No room for another company."; else if (d.month < d.st3 + 24) why = "Only three startups in any two years."; else if (d.cash < 20 * d.step) why = "Not enough cash: a bank or insurer needs ten times an ordinary startup."; else { long long v = d.amt > 1 ? dsr_sum(&d, 20 * d.step, d.cash) : 20 * d.step; if (v < 20 * d.step) why = "That is under the least a bank or insurer costs."; else if (v > d.cash) why = "Not enough cash to start a company that size."; else snprintf(row, sizeof(row), "STARTUP|%lld|%d", v, verb[4] == 'b' ? 1 : 2); }
    }
    else if (!strncmp(verb, "nl-", 3) && verb[3] && verb[4] == '-') {      /* nl-B-TICK: buy, Sell, Call half, Freeze the loan to TICK at the picked bank */
        if (c->kind != 1 || !dsr_control(&d, c)) why = "You need to control a bank."; else snprintf(row, sizeof(row), "NLOAN|%s|%.11s|%c", c->tick, verb + 5, verb[3]);
    }
    else if (!strcmp(verb, "fin-startup")) { if (d.n >= DSR_MAX) why = "No room for another company."; else if (d.month < d.st3 + 24) why = "Only three startups in any two years."; else if (d.cash < 2 * d.step) why = "Not enough cash to start a company."; else if (dsr_sum(&d, 2 * d.step, d.cash) < 2 * d.step) why = "That is under the least a company costs to start."; else if (dsr_sum(&d, 2 * d.step, d.cash) > d.cash) why = "Not enough cash to start a company that size."; else snprintf(row, sizeof(row), "STARTUP|%lld", dsr_sum(&d, 2 * d.step, d.cash)); }
    else if (!strcmp(verb, "bond-buy") || !strcmp(verb, "bond-sell")) {
        int buy = verb[5] == 'b'; long long px = dsr_bondpx(&d, c), left = buy ? c->bonds - c->mybonds - cb_all(&d, d.pick) : c->mybonds, q = dsr_sum(&d, d.step, buy ? (px > 0 ? d.cash * 100 / (px + px * d.fee / 1000 + 1) : 0) : left); if (d.amt != 5 && q > left) q = left;      /* typed: face value */
        if (c->bonds && !buy && !left) why = "You hold none of these bonds.";
        else if (!c->bonds) why = "This company has no bonds."; else if (left > 0 && q > left) why = "You typed more face value than there is."; else if (d.amt == 5 && q < d.step && q != left) why = "The smallest bond trade is one step: type more."; else if (q <= 0) why = buy ? "You hold the whole issue." : "You hold none of these bonds."; else if (buy && d.cash < q * px / 100 + q * px / 100 * d.fee / 1000) why = "Not enough cash for those bonds.";
        else snprintf(row, sizeof(row), "CBOND|%s|%lld|%lld", c->tick, buy ? q : -q, px);
    }
    else if (!strncmp(verb, "set-", 4)) {      /* the Settings switches: set-<number> steps it */
        int k = atoi(verb + 4); if (k < 0 || k >= DSR_NSET) { fprintf(stderr, "dsr_op: no such setting\n"); return 2; }
        snprintf(row, sizeof(row), "SET|%d|%d", k, (d.set[k] + 1) % (k == SET_LAW ? 3 : 2));
    }
    else if (!strcmp(verb, "pilot")) { if (!dsr_control(&d, c)) why = "You need control: 20% and more than anyone."; else snprintf(row, sizeof(row), "PILOT|%s", c->tick); }
    else if (!strcmp(verb, "sale-stock")) { long long q = c->held - c->ofq, had = q; if (d.amt == 5) q = d.typed; else if (q > d.lot) q = d.lot; if (had > 0 && q > had) why = "You typed more shares than you hold and have not offered."; else if (had <= 0) why = c->held ? "All your shares are already offered." : "You hold no shares to offer."; else snprintf(row, sizeof(row), "OSTOCK|%s|%lld", c->tick, q); }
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
    else if (!strcmp(verb, "mset-div") || !strcmp(verb, "mset-prod") || !strcmp(verb, "mset-growth")) {      /* the typed boxes: 1.25 a share, 12%, -5% */
        const char *k = verb + 5, *t = argc > 4 ? argv[4] : ""; char *end; double x; int dv = k[0] == 'd', gr = k[0] == 'g'; while (*t == ' ' || *t == '$') t++;
        if (t[strspn(t, "0123456789.+-% \r\n")]) t = "";      /* strtod would also take 0x10 and 1e1 */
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
        else if (d.hum > 1 && n == 1 && sym[0] >= '1' && sym[0] < '1' + d.hum) {      /* the reference: a player's number, once the game is over, shows how that player ended */
            if (dsr_gameover(&d) || !dsr_alive(&d)) { snprintf(row, sizeof(row), "VIEWP|%c", sym[0]); dsr_boxtext(pkg, "symbol", t, sizeof t, 1); } else { snprintf(no, sizeof no, "You may not look at the books of player %c.", sym[0]); why = no; } }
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
    else if (!strcmp(verb, "amount")) snprintf(row, sizeof(row), "AMT|%d", d.amt >= 4 ? 0 : d.amt + 1);
    else if (!strcmp(verb, "typed")) {      /* the Amount box (ours): the text box runs: typed <toy> <house> <number> */
        long long v = dsr_typedval(argc > 4 ? argv[4] : "");
        if (!v) why = "Type a whole number from 1 to 999999999."; else snprintf(row, sizeof(row), "AMT|5|%lld", v); }
    else if (!strncmp(verb, "borrow-", 7)) { long long v = dsr_room(&d) * atoi(verb + 7) / 100; if (v <= 0) why = dsr_roomwhy(&d); else snprintf(row, sizeof(row), "BORROW|%lld", v); }
    else if (!strncmp(verb, "repay-", 6)) { long long most = d.debt < d.cash ? d.debt : d.cash, v = most * atoi(verb + 6) / 100; if (v <= 0) why = d.debt ? "You have no cash to repay with." : "You owe nothing."; else snprintf(row, sizeof(row), "REPAY|%lld", v); }
    else if (!strcmp(verb, "sell")) { if (c->held < d.lot) why = "You do not hold enough shares to sell."; else snprintf(row, sizeof(row), "SELL|%s|%lld|%lld", c->tick, d.lot, c->price); }
    else if (!strcmp(verb, "borrow")) { if (d.step > dsr_room(&d)) why = dsr_roomwhy(&d); else snprintf(row, sizeof(row), "BORROW|%lld", d.step); }
    else if (!strcmp(verb, "repay")) {
        long long a = d.step; if (a > d.debt) a = d.debt; if (a > d.cash) a = d.cash;
        if (a <= 0) why = d.debt ? "No cash to repay with." : "You owe nothing."; else snprintf(row, sizeof(row), "REPAY|%lld", a);
    }
    else if (!strcmp(verb, "end-turn")) snprintf(row, sizeof(row), "TURN|%lld", d.turns + 1);
    else if (!strcmp(verb, "month")) snprintf(row, sizeof(row), "TICK|%lld", d.month + 1);
    else { fprintf(stderr, "dsr_op: unknown move %s\n", verb); return 2; }
    if (!why && !strcmp(verb, "rumor") && dsr_halted(&d, d.pick)) why = "Trading is halted: a takeover bid is pending.";
    if (!why && dsr_haltrow(&d, row)) why = "Trading is halted: a takeover bid is pending.";
    if (!why) why = corp_bar(&d, row);
    if (d.hold && !why && strcmp(row, "REPORT|off") && strncmp(row, "NEW|", 4) && strncmp(row, "LOADED|", 7) && strncmp(row, "SAVED|", 6) && strncmp(row, "LOOK|", 5) && strncmp(row, "VIEW|", 5) && strncmp(row, "TEACH|", 6)) why = "Press OK on the notice first: a new turn begins.";
    int pass = d.out && d.hum > 1 && dsr_alive(&d) && !strncmp(row, "TURN|", 5);      /* somebody bankrupt hands the desk on */
    if (d.out && !why && !dsr_stays(row) && !pass) why = d.hum > 1 && dsr_alive(&d) ? "You are bankrupt. Press End Turn for the next player." : "You are bankrupt. File: Restart, or Open a saved game.";
    if (!why && dsr_gameover(&d) && !dsr_stays(row)) why = "The game is over. File: Restart, or Open a saved game.";
    if (!why && !strcmp(verb, "new") && (d.su_bots >= 0 || d.su_cash || d.su_years || d.su_level > 1)) {
        size_t l = strlen(row); snprintf(row + l, sizeof(row) - l, "\nGAME|%d|%lld|%d|%d", d.su_bots, d.su_cash, d.su_years, d.su_level ? d.su_level : 1); }
    if (!why && !strcmp(verb, "new") && d.econ_next) {      /* the world is written into the new game's ledger, after NEW */
        char up[4096]; size_t l = strlen(row); snprintf(up, sizeof(up), "%s/universe.pdl", pkg); row[l++] = '\n';
        if (!wb_universe_rows(up, d.uni_next, d.pop_next, d.res_next, row + l, sizeof(row) - l)) why = "universe.pdl is missing or incomplete.";
    }
    if (!why && !strcmp(verb, "new")) { size_t l = strlen(row); snprintf(row + l, sizeof(row) - l, "\nHEDGE|1\nTRUST|1"); }
    if (!why && !strcmp(verb, "new") && d.rnd) { size_t l = strlen(row); snprintf(row + l, sizeof(row) - l, "\nSEED|%lld", (long long)((time(NULL) % 1000000000) * 37 + clock() % 37 + 1)); }
    if (!why && !strncmp(verb, "indg-", 5) && !strncmp(d.report, "growth", 6)) { size_t l = strlen(row); snprintf(row + l, sizeof(row) - l, "\nREPORT|market"); }      /* chosen from the list of growth rates: back to the General menu, about that industry */
    if (!why && !strcmp(verb, "new") && !d.dem_no) { size_t l = strlen(row); snprintf(row + l, sizeof(row) - l, "\nDEMAND|1"); }      /* a new game models industry demand; an older ledger replays without it */      /* after the world, so the others hedge from the start */
    if (!why && !strcmp(verb, "new") && d.su_hum > 1) { char tail[160]; size_t l = strlen(row); dsr_seatwords(&d, 0, NULL, tail, sizeof tail); snprintf(row + l, sizeof(row) - l, "\nHUMANS|%d%s", d.su_hum, tail); }      /* last: everybody begins with what the rows above set up */
    if (!why && !strncmp(row, "SPLIT|", 6) && (!strcmp(d.report, "dosplit") || !strcmp(d.report, "dorsplit"))) strcat(row, "\nREPORT|misc");
    long long base[CU_NF] = {0};
    if (!why && !strcmp(verb, "new") && d.su_mode) {      /* custom mode: the base weights go into the ledger, so the game never reads the file again */
        char wp[4096]; snprintf(wp, sizeof wp, "%s/players/computer.pdl", pkg);
        if (load_weights(wp)) why = "players/computer.pdl is missing or bad.";
        else for (int k = 0; k < CU_NF; k++) lookup_weight(CU_WHO, cu_feat[k], &base[k]);
    }
    int was_over = d.out || dsr_gameover(&d);
    if (why) { snprintf(row, sizeof(row), "REFUSED|%s", why); fprintf(stderr, "dsr_op: %s\n", why); }
    snprintf(path, sizeof(path), "%s/state/ledger.txt", pkg);
    if (!why && !strcmp(verb, "new")) { char dir[4096], bak[4200]; saves_dir(pkg, dir, sizeof dir); snprintf(bak, sizeof bak, "%s/before.txt", dir); copy_file(path, bak); }
    FILE *f = fopen(path, "a+"); if (!f) { perror(path); return 1; }
    int half = !fseek(f, -1, SEEK_END) && fgetc(f) != '\n';      /* a row cut short must not swallow this one */
    fseek(f, 0, SEEK_END);
    if (ftell(f) == 0 && strcmp(verb, "new")) fprintf(f, "NEW|%d|%d\n", d.n, d.prices >= 13 ? 13 : d.prices >= 12 ? 12 : d.prices >= 11 ? 11 : d.prices >= 10 ? 10 : d.prices >= 9 ? 9 : d.prices >= 8 ? 8 : d.prices >= 7 ? 7 : d.prices >= 6 ? 6 : d.prices >= 5 ? 5 : d.prices >= 4 ? 4 : 3);      /* a game says how many companies it began with */
    fprintf(f, "%s%s\n", half ? "\n" : "", row);
    /* a game gets world news from its start; a saved game begun without it stays without it, so its ledger replays the same */
    if (!why && d.ev_ok && (!strcmp(verb, "new") || (!d.ev_on && !d.month && strncmp(verb, "load-", 5)))) fprintf(f, "EVENTS|1\n");
    if (!why && !strcmp(verb, "new") && d.su_mode) { fprintf(f, "CUSTOM|1\n"); for (int k = 0; k < CU_NF; k++) fprintf(f, "CWEIGHT|%s|%lld\n", cu_feat[k], base[k]); }
    fclose(f);
    if (!why && (d.custom || d.su_mode || !strncmp(verb, "load-", 5))) cu_explain(pkg);
    if (!why && d.years && strcmp(verb, "new") && strncmp(verb, "load-", 5)) dsr_finish(pkg, was_over);
    if (!why && d.set[SET_AUTOSAVE]) dsr_autosave(pkg, d.month);      /* any move can end the turn, so any move can end a quarter. Asked first: it reads the whole game again */
    if (!why && !strcmp(verb, "new")) { char cur[4200]; snprintf(cur, sizeof cur, "%s/state/saves/current", pkg); remove(cur); }      /* a new game has no number yet */
    if (!why && (!strcmp(verb, "new") || !strcmp(verb, "end-turn") || !strcmp(verb, "month") || !strncmp(verb, "load-", 5))) clock_sync(pkg, 0, !strcmp(verb, "new") || !strncmp(verb, "load-", 5));
    return why ? 3 : 0;
}
