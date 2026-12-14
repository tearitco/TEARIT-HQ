/* fx_phone_op.c - +fx, a +phone app for currency-pair paper trading.
 *
 * Usage:
 *   fx_phone_op <house> <package dir>                     module mode (KHTPM_ARG3 = instance)
 *   fx_phone_op <house> <package dir> --once <instance>   test mode: publish once, exit 0
 *   fx_phone_op ui_page   <pairs|pair|account|help> <instance>
 *   fx_phone_op ui_pair   <PAIRID> <instance>
 *   fx_phone_op ui_trade  <PAIRID>:<BUY|SELL>:<UNITS> <instance>
 *   fx_phone_op ui_stub   <name> <instance>
 *
 * Input: <pkg>/data/fx.pdl (or $FX_DATA if set). '#' comment lines; rows split
 *   on " | " and trimmed. CCY | code | name ; PAIR | id | base | quote | mid |
 *   spread ; FACT | code | text ; LOT | units | name | default (ticket sizes, one default). Prices are placeholders, not market quotes.
 *   FACT rows per currency are numbered 0,1,... in file order.
 * Ledger: <instance>/fx/ledger.txt, append only, integer hundredths, rate 5dp:
 *   OPEN|<ts>|<CCY>|<hundredths>
 *   TRADE|<ts>|<PAIR>|<BUY or SELL>|<units>|<rate 5dp>|<PAY CCY>|<pay hundredths>|<GET CCY>|<get hundredths>
 *   SETUP|<ts>|START|<hundredths> (start money, only before the first TRADE)
 *   SETUP|<ts>|ALLOW|<hundredths> (monthly allowance, any time)
 *   ALLOW|<ts>|<YYYY-MM>|<hundredths> (an allowance credit, one per month since the OPEN month)
 *   On first run one row OPEN|<ts>|USD|10000 (100.00 USD) is written; allowance defaults to 100.00 a month.
 *   FX_NOW (epoch seconds) overrides the clock: harness only.
 *   Balances are a replay from 0; OPEN adds; TRADE subtracts pay, adds get.
 *   bid = mid - spread/2; ask = mid + spread/2.
 *   BUY base : pay QUOTE at ASK; pay = llround(units*ask*100); get = units*100.
 *   SELL base: pay BASE; receive QUOTE at BID; pay = units*100; get = llround(units*bid*100).
 *   Trade refused (exit 1, no row; message "not enough <CCY>") when the pay
 *   currency holds less than pay.
 *   Fact shown for a currency on a pair page: index = (sum of bytes of pair id
 *   + sum of bytes of currency code + TRADE rows for this pair) mod number of
 *   FACT rows for that currency.
 * Output projections (tmp + rename; nothing written under the package dir):
 *   <instance>/.hq_manager/ui.txt keys: page_title=, window_title=+<phone>
 *   :<port> +fx (from <instance>/phone.txt PHONE | n / PORT | n, '?' if
 *   missing), i_N_text=, a_N_label=, a_N_verb=, a_N_arg=, t_N_label=,
 *   t_N_verb=ui_page, t_N_arg=, menu_on=0, n_t=, n_i=, n_a=.
 *   <instance>/.hq_manager/last.txt  one message line.
 *   <instance>/.hq_manager/marker.txt one byte per change; truncate over 4096.
 *   <instance>/fx/page.txt     pairs|pair|account|help (default pairs)
 *   <instance>/fx/selected.txt pair id last opened (default EURUSD)
 *   Tabs: Pairs/Account/Help; current tab label gets a "> " prefix.
 * Pages: pairs | pair | account | help; last.txt shown first on pair/account.
 * Exit: 0 ok; 1 trade refused; 2 usage/bad input/data file missing or
 *   unreadable (message in last.txt); 6 write failed.
 * Build: gcc -std=gnu11 -Wall -Wextra -O2 -o fx_phone_op ops/fx_phone_op.c -lm
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>

#define P 4096
#define UIMAX 32768
#define MAXC 32
#define MAXP 32
#define MAXF 256

typedef struct { char code[8], name[64]; } Ccy;
typedef struct { char id[16], base[8], quote[8]; double mid, spread; } Pair;
typedef struct { char code[8], text[256]; } Fact;
typedef struct {
    char ts[32], pair[16], side[8], rate[32], pay_ccy[8], get_ccy[8];
    long units, pay_h, get_h;
} Trade;
typedef struct { long units; char label[32]; int is_default; } Lot;
#define MAXL 8
typedef struct { Ccy ccy[MAXC]; Pair pairs[MAXP]; Fact facts[MAXF]; Lot lots[MAXL]; int nccy, npairs, nfacts, nlots; } Data;

/* 2026-12-14 RATE SOURCE: the mid of a pair is one function, rate_at(). RULE rows choose the source: `fixed` (the data mid,
 * the default, so nothing changes until the owner picks `cycle`) or `cycle` (a cycle around the mid with noise on top; a GAME
 * CONVENTION, owner direction 2026-12-14). The seed and the phase come from the OPEN time (a ledger row), so no rate is stored
 * per tick. A later real sim is one more branch in rate_at(). Parameters are RULE rows, with defaults below. */
static char RATE_SOURCE[16] = "fixed";
static long CYC_PERIOD_DAYS = 2557, CYC_AMP_PERMILLE = 100, CYC_NOISE_UNITS = 150, CYC_BUCKET_DAYS = 30;
static long OPEN_TS = 0;

static char INST[P], HQD[P], FXD[P], PKGD[P];
static char UI[UIMAX];
static size_t UN;
static int NI, NA, NT;

/* join dir + name with a slash, bounded; name may contain subdirs */
static void join_path(char *out, size_t cap, const char *dir, const char *name) {
    size_t i = 0, j = 0;
    if (cap == 0) return;
    while (dir[i] && i + 1 < cap) { out[i] = dir[i]; i++; }
    if (i + 1 < cap && i > 0 && out[i - 1] != '/' && name[0] != '/') out[i++] = '/';
    while (name[j] && i + 1 < cap) out[i++] = name[j++];
    out[i] = 0;
}

/* make the instance's projection folders and remember the instance dir */
static void setup(const char *inst) {
    snprintf(INST, sizeof INST, "%s", inst);
    join_path(HQD, sizeof HQD, inst, ".hq_manager");
    join_path(FXD, sizeof FXD, inst, "fx");
    mkdir(INST, 0775);
    mkdir(HQD, 0775);
    mkdir(FXD, 0775);
}

/* write text to a file atomically: tmp + rename */
static int atomic_write(const char *f, const char *data) {
    char t[P + 8];
    snprintf(t, sizeof t, "%s.tmp", f);
    FILE *w = fopen(t, "w");
    if (!w) return -1;
    int ok = fputs(data, w) != EOF;
    if (fclose(w) != 0) ok = 0;
    if (!ok || rename(t, f)) { unlink(t); return -1; }
    return 0;
}

/* write the one message line of last.txt */
static int say(const char *text) {
    char f[P + 32], msg[512];
    size_t j = 0;
    for (size_t i = 0; text[i] && j + 1 < sizeof msg; i++)
        if (text[i] != '\n' && text[i] != '\r') msg[j++] = text[i];
    msg[j] = 0;
    join_path(f, sizeof f, HQD, "last.txt");
    return atomic_write(f, msg);
}

/* add one byte to marker.txt, truncate first when over 4096 bytes */
static void bump(void) {
    char f[P + 32];
    struct stat sb;
    join_path(f, sizeof f, HQD, "marker.txt");
    if (!stat(f, &sb) && sb.st_size > 4096) { FILE *z = fopen(f, "w"); if (z) fclose(z); }
    FILE *m = fopen(f, "a");
    if (m) { fputc('x', m); fclose(m); }
}

/* marker.txt size for module-mode polling */
static long marker_size(void) {
    char f[P + 32];
    struct stat sb;
    join_path(f, sizeof f, HQD, "marker.txt");
    return stat(f, &sb) ? 0 : (long)sb.st_size;
}

/* path of the append-only ledger */
static void ledger_path(char *out, size_t cap) { join_path(out, cap, FXD, "ledger.txt"); }

/* append one complete line to a file */
static int append_line(const char *f, const char *line) {
    FILE *w = fopen(f, "a");
    if (!w) return -1;
    int ok = fputs(line, w) != EOF;
    if (fclose(w) != 0) ok = 0;
    return ok ? 0 : -1;
}

/* clock: FX_NOW (epoch seconds) overrides the real time, for the harness only */
static long now_ts(void) {
    const char *e = getenv("FX_NOW");
    return (e && e[0]) ? strtol(e, NULL, 10) : (long)time(NULL);
}

/* "YYYY-MM" of an epoch time, local time */
static void month_of(long ts, char *out, size_t cap) {
    time_t t = (time_t)ts;
    struct tm tmv;
    localtime_r(&t, &tmv);
    strftime(out, cap, "%Y-%m", &tmv);
}

/* if the ledger does not exist, write one OPEN row first (start money 100.00 USD); only then */
static int ensure_ledger(void) {
    char f[P + 32], line[128];
    ledger_path(f, sizeof f);
    if (access(f, F_OK) == 0) return 0;
    snprintf(line, sizeof line, "OPEN|%ld|USD|10000\n", now_ts());
    return append_line(f, line);
}

/* trim spaces at both ends, in place */
static char *trim(char *s) {
    while (isspace((unsigned char)*s)) s++;
    char *e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1])) *--e = 0;
    return s;
}

/* split a ledger line on '|'; returns field count */
static int split_pipe(char *ln, char **f, int max) {
    int n = 0;
    if (max <= 0) return 0;
    char *p = ln;
    f[n++] = p;
    while (*p && n < max) {
        char *hit = strchr(p, '|');
        if (!hit) break;
        *hit = 0;
        p = hit + 1;
        f[n++] = p;
    }
    for (int i = 0; i < n; i++) f[i] = trim(f[i]);
    return n;
}

/* split a line on " | ", trim fields; returns field count */
static int split_fields(char *ln, char **f, int max) {
    int n = 0;
    if (max <= 0) return 0;
    char *p = ln;
    f[n++] = p;
    while (*p && n < max) {
        char *hit = strstr(p, " | ");
        if (!hit) break;
        *hit = 0;
        p = hit + 3;
        f[n++] = p;
    }
    for (int i = 0; i < n; i++) f[i] = trim(f[i]);
    return n;
}

/* read the first line of a small file, empty if missing */
static void read_line(const char *path, char *out, size_t cap) {
    out[0] = 0;
    FILE *fp = fopen(path, "r");
    if (!fp) return;
    if (fgets(out, (int)cap, fp)) out[strcspn(out, "\r\n")] = 0;
    fclose(fp);
}

/* set a plain preference file, atomically */
static int set_pref(const char *name, const char *val) {
    char f[P + 32], s[300];
    join_path(f, sizeof f, FXD, name);
    snprintf(s, sizeof s, "%s\n", val);
    return atomic_write(f, s);
}

/* which pages exist */
static int valid_page(const char *p) {
    static const char *ok[] = { "pairs", "pair", "account", "help" };
    for (size_t i = 0; i < sizeof ok / sizeof ok[0]; i++) if (!strcmp(p, ok[i])) return 1;
    return 0;
}

/* current page preference, default pairs */
static void get_page(char *out, size_t cap) {
    char f[P + 32];
    join_path(f, sizeof f, FXD, "page.txt");
    read_line(f, out, cap);
    if (!valid_page(out)) snprintf(out, cap, "pairs");
}

/* find a pair by id */
static Pair *find_pair(Data *d, const char *id) {
    for (int i = 0; i < d->npairs; i++) if (!strcmp(d->pairs[i].id, id)) return &d->pairs[i];
    return NULL;
}

/* index of a currency code, -1 if none */
static int ccy_index(const Data *d, const char *code) {
    for (int i = 0; i < d->nccy; i++) if (!strcmp(d->ccy[i].code, code)) return i;
    return -1;
}

/* name of a currency area, or the code itself */
static const char *ccy_name(const Data *d, const char *code) {
    int i = ccy_index(d, code);
    return i >= 0 ? d->ccy[i].name : code;
}

/* current selected pair id, default EURUSD */
static void get_selected(const Data *d, char *out, size_t cap) {
    char f[P + 32];
    join_path(f, sizeof f, FXD, "selected.txt");
    read_line(f, out, cap);
    if (!find_pair((Data *)d, out)) snprintf(out, cap, "EURUSD");
}

/* where the read-only data file lives */
static void data_path(char *out, size_t cap) {
    const char *env = getenv("FX_DATA");
    if (env && env[0]) snprintf(out, cap, "%s", env);
    else join_path(out, cap, PKGD, "data/fx.pdl");
}

/* can the data file be opened */
static int data_ok(void) {
    char f[P + 32];
    data_path(f, sizeof f);
    FILE *fp = fopen(f, "r");
    if (!fp) return 0;
    fclose(fp);
    return 1;
}

/* read CCY / PAIR / FACT rows from the data file */
static int load_data(Data *d) {
    char f[P + 32], ln[512];
    memset(d, 0, sizeof *d);
    data_path(f, sizeof f);
    FILE *fp = fopen(f, "r");
    if (!fp) return 0;
    while (fgets(ln, sizeof ln, fp)) {
        ln[strcspn(ln, "\r\n")] = 0;
        char *s = trim(ln);
        if (!*s || *s == '#') continue;
        char *fl[8];
        int nf = split_fields(s, fl, 8);
        if (nf < 1) continue;
        if (!strcmp(fl[0], "CCY") && nf == 3 && d->nccy < MAXC) {
            Ccy *c = &d->ccy[d->nccy++];
            snprintf(c->code, sizeof c->code, "%s", fl[1]);
            snprintf(c->name, sizeof c->name, "%s", fl[2]);
        } else if (!strcmp(fl[0], "PAIR") && nf == 6 && d->npairs < MAXP) {
            Pair *p = &d->pairs[d->npairs++];
            snprintf(p->id, sizeof p->id, "%s", fl[1]);
            snprintf(p->base, sizeof p->base, "%s", fl[2]);
            snprintf(p->quote, sizeof p->quote, "%s", fl[3]);
            p->mid = strtod(fl[4], NULL);
            p->spread = strtod(fl[5], NULL);
        } else if (!strcmp(fl[0], "LOT") && nf >= 3 && d->nlots < MAXL) {
            Lot *l = &d->lots[d->nlots++];
            l->units = strtol(fl[1], NULL, 10);
            snprintf(l->label, sizeof l->label, "%s", fl[2]);
            l->is_default = nf >= 4 && !strcmp(fl[3], "default");
        } else if (!strcmp(fl[0], "RULE") && nf == 3) {
            /* 2026-12-14: rate source rules (see rate_at); unknown names are ignored, so an old data file still loads */
            if (!strcmp(fl[1], "rate_source")) snprintf(RATE_SOURCE, sizeof RATE_SOURCE, "%s", fl[2]);
            else if (!strcmp(fl[1], "cycle_period_days")) CYC_PERIOD_DAYS = strtol(fl[2], NULL, 10);
            else if (!strcmp(fl[1], "cycle_amp_permille")) CYC_AMP_PERMILLE = strtol(fl[2], NULL, 10);
            else if (!strcmp(fl[1], "cycle_noise_units")) CYC_NOISE_UNITS = strtol(fl[2], NULL, 10);
            else if (!strcmp(fl[1], "cycle_bucket_days")) CYC_BUCKET_DAYS = strtol(fl[2], NULL, 10);
        } else if (!strcmp(fl[0], "FACT") && nf == 3 && d->nfacts < MAXF) {
            Fact *x = &d->facts[d->nfacts++];
            snprintf(x->code, sizeof x->code, "%s", fl[1]);
            snprintf(x->text, sizeof x->text, "%s", fl[2]);
        }
    }
    fclose(fp);
    return 1;
}

/* settings as the ledger last set them (replay sets these): start money and monthly allowance, hundredths USD */
static long CUR_START = 10000, CUR_ALLOW = 10000;
/* TRADE rows seen by the last replay: start money is locked once this is above 0 */
static int TRADE_ROWS = 0;

/* replay the ledger into per-currency balances; collect last 5 trades oldest first.
 * OPEN adds the opening money; SETUP START moves the opening money (a delta, so balances stay a sum);
 * ALLOW credits the monthly allowance; SETUP ALLOW sets the amount for later credits. */
static void replay(const Data *d, long *bal, Trade *recent, int *nrecent) {
    char f[P + 32], ln[512], work[512];
    long open_h = 0;
    memset(bal, 0, (size_t)d->nccy * sizeof(long));
    if (nrecent) *nrecent = 0;
    CUR_START = 10000;
    CUR_ALLOW = 10000;
    TRADE_ROWS = 0;
    OPEN_TS = 0;
    ledger_path(f, sizeof f);
    FILE *fp = fopen(f, "r");
    if (!fp) return;
    while (fgets(ln, sizeof ln, fp)) {
        ln[strcspn(ln, "\r\n")] = 0;
        snprintf(work, sizeof work, "%s", ln);
        char *fl[10];
        int nf = split_pipe(work, fl, 10);
        if (nf < 1) continue;
        if (!strcmp(fl[0], "OPEN") && nf == 4) {
            if (!OPEN_TS) OPEN_TS = strtol(fl[1], NULL, 10);   /* the rate seed and phase (RATE SOURCE) */
            int i = ccy_index(d, fl[2]);
            if (i >= 0) bal[i] += strtol(fl[3], NULL, 10);
            if (i >= 0 && !strcmp(fl[2], "USD")) open_h = strtol(fl[3], NULL, 10);
        } else if (!strcmp(fl[0], "SETUP") && nf == 4) {
            long v = strtol(fl[3], NULL, 10);
            int u = ccy_index(d, "USD");
            if (!strcmp(fl[2], "START") && u >= 0) { bal[u] += v - open_h; open_h = v; CUR_START = v; }
            else if (!strcmp(fl[2], "ALLOW")) CUR_ALLOW = v;
        } else if (!strcmp(fl[0], "ALLOW") && nf == 4) {
            int u = ccy_index(d, "USD");
            if (u >= 0) bal[u] += strtol(fl[3], NULL, 10);
        } else if (!strcmp(fl[0], "TRADE") && nf == 10) {
            TRADE_ROWS++;
            int pi = ccy_index(d, fl[6]);
            int gi = ccy_index(d, fl[8]);
            if (pi >= 0) bal[pi] -= strtol(fl[7], NULL, 10);
            if (gi >= 0) bal[gi] += strtol(fl[9], NULL, 10);
            if (recent && nrecent) {
                Trade t;
                memset(&t, 0, sizeof t);
                snprintf(t.ts, sizeof t.ts, "%s", fl[1]);
                snprintf(t.pair, sizeof t.pair, "%s", fl[2]);
                snprintf(t.side, sizeof t.side, "%s", fl[3]);
                t.units = strtol(fl[4], NULL, 10);
                snprintf(t.rate, sizeof t.rate, "%s", fl[5]);
                snprintf(t.pay_ccy, sizeof t.pay_ccy, "%s", fl[6]);
                t.pay_h = strtol(fl[7], NULL, 10);
                snprintf(t.get_ccy, sizeof t.get_ccy, "%s", fl[8]);
                t.get_h = strtol(fl[9], NULL, 10);
                if (*nrecent < 5) recent[(*nrecent)++] = t;
                else { memmove(recent, recent + 1, 4 * sizeof(Trade)); recent[4] = t; }
            }
        }
    }
    fclose(fp);
}

/* credit the monthly allowance for every month since the last credit (the OPEN month or the last ALLOW row),
 * up to 12 months, as ALLOW|ts|YYYY-MM|hundredths rows. The OPEN month itself is not credited (start money
 * is the start). Nothing is written when the allowance is 0 or the ledger has no OPEN row. */
static void grant_allowance(void) {
    Data d;
    if (!load_data(&d)) return;
    long bal[MAXC];
    replay(&d, bal, NULL, NULL);
    if (CUR_ALLOW <= 0) return;
    char f[P + 32], ln[512], work[512], last[16] = "", now[16];
    ledger_path(f, sizeof f);
    FILE *fp = fopen(f, "r");
    if (!fp) return;
    while (fgets(ln, sizeof ln, fp)) {
        ln[strcspn(ln, "\r\n")] = 0;
        snprintf(work, sizeof work, "%s", ln);
        char *fl[10];
        int nf = split_pipe(work, fl, 10);
        if (nf == 4 && !strcmp(fl[0], "OPEN")) month_of(strtol(fl[1], NULL, 10), last, sizeof last);
        else if (nf == 4 && !strcmp(fl[0], "ALLOW")) snprintf(last, sizeof last, "%s", fl[2]);
    }
    fclose(fp);
    if (!last[0]) return;
    month_of(now_ts(), now, sizeof now);
    int y = 0, m = 0, ny = 0, nm = 0;
    if (sscanf(last, "%d-%d", &y, &m) != 2 || sscanf(now, "%d-%d", &ny, &nm) != 2) return;
    int credits = 0;
    while (credits < 12) {
        m++;
        if (m > 12) { m = 1; y++; }
        if (y > ny || (y == ny && m > nm)) break;
        char line[128], mon[16];
        snprintf(mon, sizeof mon, "%04d-%02d", y, m);
        snprintf(line, sizeof line, "ALLOW|%ld|%s|%ld\n", now_ts(), mon, CUR_ALLOW);
        if (append_line(f, line)) return;
        credits++;
    }
}

/* count TRADE rows for one pair id */
static int count_trades(const char *pairid) {
    char f[P + 32], ln[512], work[512];
    int n = 0;
    ledger_path(f, sizeof f);
    FILE *fp = fopen(f, "r");
    if (!fp) return 0;
    while (fgets(ln, sizeof ln, fp)) {
        ln[strcspn(ln, "\r\n")] = 0;
        snprintf(work, sizeof work, "%s", ln);
        char *fl[10];
        int nf = split_pipe(work, fl, 10);
        if (nf >= 3 && !strcmp(fl[0], "TRADE") && !strcmp(fl[2], pairid)) n++;
    }
    fclose(fp);
    return n;
}

/* sum of the bytes of a string */
static long sum_bytes(const char *s) { long n = 0; for (const unsigned char *p = (const unsigned char *)s; *p; p++) n += *p; return n; }

/* pick the fact for a currency on a pair page */
static const char *pick_fact(const Data *d, const char *pairid, const char *code) {
    int total = 0;
    for (int i = 0; i < d->nfacts; i++) if (!strcmp(d->facts[i].code, code)) total++;
    if (total == 0) return "";
    int want = (int)((sum_bytes(pairid) + sum_bytes(code) + count_trades(pairid)) % total);
    int seen = 0;
    for (int i = 0; i < d->nfacts; i++) {
        if (strcmp(d->facts[i].code, code)) continue;
        if (seen == want) return d->facts[i].text;
        seen++;
    }
    return "";
}

/* integer hundredths to "X.XX" with sign */
static void fmt_money(long hund, char *out, size_t cap) {
    int neg = hund < 0;
    long a = neg ? -hund : hund;
    snprintf(out, cap, "%s%ld.%02ld", neg ? "-" : "", a / 100, a % 100);
}

/* append one text row */
static void txt(const char *t) { UN += snprintf(UI + UN, UIMAX - UN, "i_%d_text=%s\n", NI++, t); }

/* append one button */
static void btn(const char *label, const char *verb, const char *arg) {
    UN += snprintf(UI + UN, UIMAX - UN, "a_%d_label=%s\na_%d_verb=%s\na_%d_arg=%s\n", NA, label, NA, verb, NA, arg);
    NA++;
}

/* append one tab */
static void tab(const char *label, const char *arg) {
    UN += snprintf(UI + UN, UIMAX - UN, "t_%d_label=%s\nt_%d_verb=ui_page\nt_%d_arg=%s\n", NT, label, NT, NT, arg);
    NT++;
}

/* show last.txt as the first text row when not empty */
static void emit_last(void) {
    char f[P + 32], last[512] = "";
    join_path(f, sizeof f, HQD, "last.txt");
    read_line(f, last, sizeof last);
    if (last[0]) txt(last);
}

/* one trade row as a sentence */
static void trade_sentence(const Trade *t, char *out, size_t cap) {
    char paid[32], got[32];
    fmt_money(t->pay_h, paid, sizeof paid);
    fmt_money(t->get_h, got, sizeof got);
    snprintf(out, cap, "%s %ld %s at %s: paid %s %s, got %s %s",
        t->side, t->units, t->pair, t->rate, paid, t->pay_ccy, got, t->get_ccy);
}

/* a triangle wave, -1000..+1000 (permille), period in days: integer, so every machine gets the same value */
static long long tri_permille(long long day, long long period) {
    long long x = day % period, h = period / 2;
    if (h < 1) h = 1;
    return x < h ? -1000 + (2000 * x) / h : 1000 - (2000 * (x - h)) / h;
}
static unsigned long long mix64(unsigned long long x) {
    x += 0x9e3779b97f4a7c15ULL;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}
/* the mid of a pair at time `now` (see RATE SOURCE above). fixed: the data mid. cycle: mid + cycle + noise, in integer
 * units of 0.00001; the cycle's phase and the noise come from OPEN_TS, so a reader at any time gets the same rate. */
static double rate_at(const Pair *p, long now) {
    if (strcmp(RATE_SOURCE, "cycle") != 0) return p->mid;
    long long mid_u = llround(p->mid * 100000.0);
    long long days = now > OPEN_TS ? (now - OPEN_TS) / 86400 : 0;
    long long period = CYC_PERIOD_DAYS > 1 ? CYC_PERIOD_DAYS : 2557;
    long long phase = (OPEN_TS / 86400) % period;
    long long cyc = mid_u * CYC_AMP_PERMILLE * tri_permille(days + phase, period) / 1000000LL;
    long long bucket = days / (CYC_BUCKET_DAYS > 0 ? CYC_BUCKET_DAYS : 30);
    unsigned long long h = 0;
    for (const char *c = p->id; *c; c++) h = h * 131 + (unsigned char)*c;
    long long noise = 0;
    if (CYC_NOISE_UNITS > 0)
        noise = (long long)(mix64((unsigned long long)OPEN_TS * 1000003ULL + h * 7919ULL + (unsigned long long)bucket)
                            % (unsigned long long)(2 * CYC_NOISE_UNITS + 1)) - CYC_NOISE_UNITS;
    return (double)(mid_u + cyc + noise) / 100000.0;
}

/* bid and ask for a pair now */
static void bid_ask(const Pair *p, double *bid, double *ask) {
    double mid = rate_at(p, now_ts());
    *bid = mid - p->spread / 2.0;
    *ask = mid + p->spread / 2.0;
}

/* window title line: +<phone> :<port> +fx from phone.txt, '?' if missing */
static void emit_window_title(void) {
    char pf[P + 32], pnum[32] = "?", pport[32] = "?", pl[256];
    join_path(pf, sizeof pf, INST, "phone.txt");
    FILE *pp = fopen(pf, "r");
    if (pp) {
        while (fgets(pl, sizeof pl, pp)) {
            if (!strncmp(pl, "PHONE", 5)) {
                char *b = strchr(pl, '|');
                if (b) { char *v = b + 1; while (*v == ' ') v++; snprintf(pnum, sizeof pnum, "%s", v); pnum[strcspn(pnum, "\r\n ")] = 0; if (!pnum[0]) snprintf(pnum, sizeof pnum, "?"); }
            }
            if (!strncmp(pl, "PORT", 4)) {
                char *b = strchr(pl, '|');
                if (b) { char *v = b + 1; while (*v == ' ') v++; snprintf(pport, sizeof pport, "%s", v); pport[strcspn(pport, "\r\n ")] = 0; if (!pport[0]) snprintf(pport, sizeof pport, "?"); }
            }
        }
        fclose(pp);
    }
    UN += snprintf(UI + UN, UIMAX - UN, "window_title=+%s :%s +fx\n", pnum, pport);
}

/* pairs page: header plus one button per pair */
static void render_pairs(const Data *d) {
    char ln[256];
    txt("Paper money. The rates are placeholders, not market quotes.");
    for (int i = 0; i < d->npairs; i++) {
        const Pair *p = &d->pairs[i];
        double bid, ask;
        bid_ask(p, &bid, &ask);
        snprintf(ln, sizeof ln, "%s  bid %.5f  ask %.5f", p->id, bid, ask);
        btn(ln, "ui_pair", p->id);
    }
}

/* ticket size in base units: the preference fx/lot.txt, which must be a LOT row of data/fx.pdl (10 by default, tenth-micro; 100, 1000, 10000 are the other rows).
 * The size of each trade is written into its TRADE row, so the ledger stays the authority. */
static int lot_known(const Data *d, long n) {
    for (int i = 0; i < d->nlots; i++) if (d->lots[i].units == n) return 1;
    return 0;
}

/* the ticket size in use: the preference if it is a LOT row, else the LOT marked default, else the first, else 10 */
static long lot_units(const Data *d) {
    char f[P + 32], v[32];
    join_path(f, sizeof f, FXD, "lot.txt");
    read_line(f, v, sizeof v);
    long n = strtol(v, NULL, 10);
    if (lot_known(d, n)) return n;
    for (int i = 0; i < d->nlots; i++) if (d->lots[i].is_default) return d->lots[i].units;
    return d->nlots ? d->lots[0].units : 10;
}

/* pair page: rate, two facts, holdings, trade buttons, ticket sizes, back */
static void render_pair(Data *d, const char *sel) {
    Pair *p = find_pair(d, sel);
    char ln[512];
    emit_last();
    if (p) {
        double bid, ask;
        bid_ask(p, &bid, &ask);
        snprintf(ln, sizeof ln, "%s  bid %.5f  ask %.5f", p->id, bid, ask);
        txt(ln);
        snprintf(ln, sizeof ln, "%s is %s. Fact: %s", p->base, ccy_name(d, p->base), pick_fact(d, p->id, p->base));
        txt(ln);
        snprintf(ln, sizeof ln, "%s is %s. Fact: %s", p->quote, ccy_name(d, p->quote), pick_fact(d, p->id, p->quote));
        txt(ln);
        {
            long bal[MAXC];
            replay(d, bal, NULL, NULL);
            size_t hn = 0;
            char hold[512] = "You hold: ";
            hn = strlen(hold);
            for (int i = 0; i < d->nccy; i++) {
                if (bal[i] == 0) continue;
                char m[32];
                int w;
                fmt_money(bal[i], m, sizeof m);
                w = snprintf(hold + hn, sizeof hold - hn, "%s  %s ", d->ccy[i].code, m);
                if (w > 0 && (size_t)w < sizeof hold - hn) hn += (size_t)w;
            }
            txt(hold);
        }
        {
            char arg[48];
            long lot = lot_units(d);
            snprintf(ln, sizeof ln, "Buy %ld %s (pay %s at the ask)", lot, p->base, p->quote);
            snprintf(arg, sizeof arg, "%s:BUY:%ld", p->id, lot);
            btn(ln, "ui_trade", arg);
            snprintf(ln, sizeof ln, "Sell %ld %s (receive %s at the bid)", lot, p->base, p->quote);
            snprintf(arg, sizeof arg, "%s:SELL:%ld", p->id, lot);
            btn(ln, "ui_trade", arg);
        }
        {
            /* 2026-12-13 PLAY TEST: the spread is what a round trip costs (buy at the ask, sell back at the bid), so the pair
             * page says it in USD for the ticket in use. Units are base currency; the loss is in the quote currency. */
            double loss = (double)lot_units(d) * p->spread;
            double usd = strcmp(p->quote, "USD") == 0 ? loss : loss / rate_at(p, now_ts());
            char sp[160];
            if (usd < 0.01) snprintf(sp, sizeof sp, "Round trip on %ld units costs about %.3f USD (the spread)", lot_units(d), usd);
            else snprintf(sp, sizeof sp, "Round trip on %ld units costs about %.2f USD (the spread)", lot_units(d), usd);
            txt(sp);
        }
        for (int i = 0; i < d->nlots; i++) {
            char lab[96], arg2[16];
            snprintf(lab, sizeof lab, "Ticket size %ld units (%s)", d->lots[i].units, d->lots[i].label);
            snprintf(arg2, sizeof arg2, "%ld", d->lots[i].units);
            btn(lab, "ui_lot", arg2);
        }
    }
    btn("Back to pairs", "ui_page", "pairs");
}

/* account page: balances per currency, last 5 trades newest first, back */
static void render_account(Data *d) {
    long bal[MAXC];
    Trade recent[5];
    int nrec = 0;
    char ln[512];
    replay(d, bal, recent, &nrec);
    emit_last();
    for (int i = 0; i < d->nccy; i++) {
        if (bal[i] == 0) continue;
        char m[32];
        fmt_money(bal[i], m, sizeof m);
        snprintf(ln, sizeof ln, "%s  %s", d->ccy[i].code, m);
        txt(ln);
    }
    for (int i = nrec - 1; i >= 0; i--) {
        char s[512];
        trade_sentence(&recent[i], s, sizeof s);
        txt(s);
    }
    /* settings: the start money can change only before the first trade; the allowance any time */
    char sm[32], am[32];
    fmt_money(CUR_START, sm, sizeof sm);
    fmt_money(CUR_ALLOW, am, sizeof am);
    snprintf(ln, sizeof ln, "Settings. Start money %s USD (changes only before the first trade). Allowance %s USD a month.", sm, am);
    txt(ln);
    /* 2026-12-13 PLAY TEST: the start buttons are shown only before the first trade (they were refused after it). */
    if (TRADE_ROWS > 0) txt("Start money is locked: the first trade is made.");
    else {
        btn("Start with 100.00 USD", "ui_setup", "START:10000");
        btn("Start with 500.00 USD", "ui_setup", "START:50000");
        btn("Start with 1,000.00 USD", "ui_setup", "START:100000");
    }
    btn("Allowance 0.00 a month", "ui_setup", "ALLOW:0");
    btn("Allowance 50.00 a month", "ui_setup", "ALLOW:5000");
    btn("Allowance 100.00 a month", "ui_setup", "ALLOW:10000");
    btn("Allowance 250.00 a month", "ui_setup", "ALLOW:25000");
    btn("Back to pairs", "ui_page", "pairs");
}

/* help page: three short rows on the tabs; money is paper */
static void render_help(void) {
    txt("Pairs lists the currency pairs; press one to see its rate, buy or sell.");
    txt("Account shows what you hold and your recent trades; Help explains the tabs.");
    txt("Money is paper; nothing real is bought or sold and the rates are placeholders.");
}

/* rebuild the whole ui.txt projection */
static void publish(void) {
    Data d;
    int have_data = load_data(&d);
    char page[32], sel[16];
    get_page(page, sizeof page);
    if (have_data) get_selected(&d, sel, sizeof sel);
    else snprintf(sel, sizeof sel, "EURUSD");
    UN = 0; NI = 0; NA = 0; NT = 0; UI[0] = 0;

    const char *page_title = "Pairs";
    if (!strcmp(page, "pair")) page_title = sel;
    else if (!strcmp(page, "account")) page_title = "Account";
    else if (!strcmp(page, "help")) page_title = "Help";
    UN += snprintf(UI + UN, UIMAX - UN, "page_title=%s\n", page_title);
    emit_window_title();

    int pairs_on = !strcmp(page, "pairs") || !strcmp(page, "pair");
    tab(pairs_on ? "> Pairs" : "Pairs", "pairs");
    tab(!strcmp(page, "account") ? "> Account" : "Account", "account");
    tab(!strcmp(page, "help") ? "> Help" : "Help", "help");

    if (!strcmp(page, "pairs")) { if (have_data) render_pairs(&d); }
    else if (!strcmp(page, "pair")) { if (have_data) render_pair(&d, sel); else { emit_last(); btn("Back to pairs", "ui_page", "pairs"); } }
    else if (!strcmp(page, "account")) { if (have_data) render_account(&d); else { emit_last(); btn("Back to pairs", "ui_page", "pairs"); } }
    else render_help();

    UN += snprintf(UI + UN, UIMAX - UN, "menu_on=0\nn_t=%d\nn_i=%d\nn_a=%d\n", NT, NI, NA);
    {
        char uf[P + 32];
        join_path(uf, sizeof uf, HQD, "ui.txt");
        atomic_write(uf, UI);
    }
}

/* one paper trade verb: PAIRID:BUY|SELL:UNITS */
static int do_trade(Data *d, const char *arg) {
    char copy[128];
    char *p1, *p2, *end = NULL;
    char *pairid, *side;
    long units = 0;
    snprintf(copy, sizeof copy, "%s", arg);
    p1 = strchr(copy, ':');
    if (!p1) { say("bad trade"); return 2; }
    *p1 = 0;
    p2 = strchr(p1 + 1, ':');
    if (!p2) { say("bad trade"); return 2; }
    *p2 = 0;
    pairid = copy;
    side = p1 + 1;
    units = strtol(p2 + 1, &end, 10);
    if (!end || *end != 0 || units <= 0) { say("bad trade"); return 2; }
    if (strcmp(side, "BUY") && strcmp(side, "SELL")) { say("bad trade"); return 2; }
    Pair *p = find_pair(d, pairid);
    if (!p) { say("unknown pair"); return 2; }

    double bid, ask;
    bid_ask(p, &bid, &ask);
    int is_buy = !strcmp(side, "BUY");
    const char *pay_ccy = is_buy ? p->quote : p->base;
    const char *get_ccy = is_buy ? p->base : p->quote;
    long pay_h = is_buy ? (long)llround((double)units * ask * 100.0) : units * 100;
    long get_h = is_buy ? units * 100 : (long)llround((double)units * bid * 100.0);
    long bal[MAXC];
    replay(d, bal, NULL, NULL);
    int pi = ccy_index(d, pay_ccy);
    int gi = ccy_index(d, get_ccy);
    if (pi < 0 || bal[pi] < pay_h) {
        char msg[64];
        snprintf(msg, sizeof msg, "not enough %s", pay_ccy);
        say(msg);
        fprintf(stderr, "fx_phone_op: %s\n", msg);
        return 1;
    }
    if (gi < 0) { say("unknown currency"); return 2; }

    double rate = is_buy ? ask : bid;
    char lf[P + 32], line[512], rate5[32], msg[256], amt[32];
    ledger_path(lf, sizeof lf);
    snprintf(rate5, sizeof rate5, "%.5f", rate);
    snprintf(line, sizeof line, "TRADE|%ld|%s|%s|%ld|%s|%s|%ld|%s|%ld\n",
        now_ts(), p->id, side, units, rate5, pay_ccy, pay_h, get_ccy, get_h);
    if (append_line(lf, line)) return 6;
    if (is_buy) {
        fmt_money(pay_h, amt, sizeof amt);
        snprintf(msg, sizeof msg, "bought %ld %s for %s %s at %.5f", units, p->base, amt, p->quote, rate);
    } else {
        fmt_money(get_h, amt, sizeof amt);
        snprintf(msg, sizeof msg, "sold %ld %s for %s %s at %.5f", units, p->base, amt, p->quote, rate);
    }
    say(msg);
    return 0;
}

/* settings: SETUP|ts|START|hund (start money, only before the first trade) or SETUP|ts|ALLOW|hund (monthly allowance).
 * arg is START:<hund> or ALLOW:<hund>, in hundredths of USD (10000 = 100.00). */
static int do_setup(Data *d, const char *arg) {
    char copy[64], msg[160], amt[32], lf[P + 32], line[128];
    char *colon, *end = NULL;
    long v;
    snprintf(copy, sizeof copy, "%s", arg);
    colon = strchr(copy, ':');
    if (!colon) { say("bad setting"); return 2; }
    *colon = 0;
    v = strtol(colon + 1, &end, 10);
    if (!end || *end != 0 || v < 0) { say("bad setting"); return 2; }
    long bal[MAXC];
    replay(d, bal, NULL, NULL);
    if (!strcmp(copy, "START")) {
        if (TRADE_ROWS > 0) { say("start money is locked after the first trade"); return 1; }
    } else if (strcmp(copy, "ALLOW")) { say("bad setting"); return 2; }
    ledger_path(lf, sizeof lf);
    snprintf(line, sizeof line, "SETUP|%ld|%s|%ld\n", now_ts(), copy, v);
    if (append_line(lf, line)) return 6;
    fmt_money(v, amt, sizeof amt);
    if (!strcmp(copy, "START")) snprintf(msg, sizeof msg, "start money is now %s USD", amt);
    else snprintf(msg, sizeof msg, "monthly allowance is now %s USD", amt);
    say(msg);
    return 0;
}

/* one button press; returns its exit code; publish + bump happen in main */
static int button(const char *v, const char *arg) {
    Data d;
    if (!load_data(&d)) { say("cannot read data file"); return 2; }
    if (!strcmp(v, "ui_page")) {
        if (!valid_page(arg)) { say("unknown page"); return 2; }
        if (set_pref("page.txt", arg)) return 6;
        char msg[64];
        snprintf(msg, sizeof msg, "opened %s", arg);
        say(msg);
    } else if (!strcmp(v, "ui_pair")) {
        if (!find_pair(&d, arg)) { say("unknown pair"); return 2; }
        if (set_pref("selected.txt", arg)) return 6;
        if (set_pref("page.txt", "pair")) return 6;
        char msg[64];
        snprintf(msg, sizeof msg, "opened %s", arg);
        say(msg);
    } else if (!strcmp(v, "ui_trade")) {
        return do_trade(&d, arg);
    } else if (!strcmp(v, "ui_lot")) {
        long n = strtol(arg, NULL, 10);
        char num[16], msg[96];
        if (!lot_known(&d, n)) { say("ticket size is not in the lot table"); return 2; }
        snprintf(num, sizeof num, "%ld", n);
        if (set_pref("lot.txt", num)) return 6;
        snprintf(msg, sizeof msg, "ticket size is now %ld units", n);
        say(msg);
    } else if (!strcmp(v, "ui_setup")) {
        return do_setup(&d, arg);
    } else if (!strcmp(v, "ui_stub")) {
        char msg[160];
        snprintf(msg, sizeof msg, "not built yet: %s", arg);
        say(msg);
    } else {
        fprintf(stderr, "fx_phone_op: unknown verb %s\n", v);
        return 2;
    }
    return 0;
}

/* module mode: republish on marker change or every 5 s; end when the parent is gone */
static int module_loop(void) {
    pid_t pp = getppid();
    long seen = -1;
    time_t last = 0;
    publish();
    for (;;) {
        if (getppid() != pp) return 0;
        long m = marker_size();
        time_t now = time(NULL);
        if (m != seen || now - last >= 5) { grant_allowance(); publish(); seen = m; last = now; }
        usleep(200000);
    }
}

/* package dir from argv[0]: binary is <pkg>/ops/+x/fx_phone_op.+x; strip the last /ops/ */
static void derive_pkg(const char *a0, char *out, size_t cap) {
    char tmp[P];
    snprintf(tmp, sizeof tmp, "%s", a0 ? a0 : ".");
    char *hit = NULL, *scan = tmp;
    while ((scan = strstr(scan, "/ops/"))) { hit = scan; scan += 1; }
    if (hit) *hit = 0;
    else if (!strncmp(tmp, "ops/", 4)) tmp[0] = 0;
    if (!tmp[0]) snprintf(tmp, sizeof tmp, ".");
    snprintf(out, cap, "%s", tmp);
}

int main(int argc, char **argv) {
    /* button mode: verb, arg, instance; package dir derived from argv[0] */
    if (argc >= 4 && !strncmp(argv[1], "ui_", 3)) {
        derive_pkg(argv[0], PKGD, sizeof PKGD);
        setup(argv[argc - 1]);
        int rc;
        if (!data_ok()) { say("cannot read data file"); fprintf(stderr, "fx_phone_op: cannot read data file\n"); rc = 2; }
        else if (ensure_ledger()) { say("could not write ledger"); rc = 6; }
        else { grant_allowance(); rc = button(argv[1], argv[2]); }
        publish();
        bump();
        return rc;
    }
    /* module + test modes need house and package dir */
    if (argc >= 3) {
        snprintf(PKGD, sizeof PKGD, "%s", argv[2]);
        if (argc >= 5 && !strcmp(argv[3], "--once")) {   /* test: publish once */
            setup(argv[4]);
            if (!data_ok()) { say("cannot read data file"); fprintf(stderr, "fx_phone_op: cannot read data file\n"); publish(); return 2; }
            if (ensure_ledger()) { say("could not write ledger"); return 6; }
            grant_allowance();
            publish();
            return 0;
        }
        {
            const char *ki = getenv("KHTPM_ARG3");
            if (!ki || !ki[0]) { fprintf(stderr, "fx_phone_op: no KHTPM_ARG3\n"); return 2; }
            setup(ki);
            if (!data_ok()) { say("cannot read data file"); publish(); fprintf(stderr, "fx_phone_op: cannot read data file\n"); return 2; }
            if (ensure_ledger()) { say("could not write ledger"); return 6; }
            grant_allowance();
            return module_loop();
        }
    }
    fprintf(stderr, "usage: fx_phone_op <house> <pkg> [--once <inst>] | ui_<verb> <arg> <instance>\n");
    return 2;
}
