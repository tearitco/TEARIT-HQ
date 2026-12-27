/*
 * chim_market_op -- Chimochio market: stock prices, supply shipments
 * and gasoline per turn (SECRETS-BACKLOG-V2 2026-12-16 item 10; READ
 * sources C:1132-1138 resupply 1-3 turns by delivery paid, bank buys
 * less the more you sell; C:1168-1169 gasoline per turn adjusts
 * prices).
 *
 * Usage: chim_market_op <rules.pdl> <ledger.pdl> <verb> [args]
 *   price    <item>
 *   ship     <seat> <item> <qty> <delay-turns>
 *   gas      <seat> <qty>
 *   holdings <seat>
 *   tick
 *
 * VALIDATE / DERIVE ONLY: this op appends NOTHING to any file. On an
 * acting-verb OK the CALLER appends the matching row through its
 * event page / driver:
 *   SHIP   | <seat> | <item> | <qty> | arrives_turn=<n> | cost=<n>
 *   GAS    | <seat> | <qty> | <turn>
 *   ARRIVE | <seat> | <item> | <qty> | turn=<n>
 * No state file; all state is derived by replaying the ledger.
 *
 * RULE ROWS (rules.pdl; first matching row wins for the value, but
 * EVERY matching row is validated -- a malformed one is exit 2):
 *   RULE | price | <item> | base=<n> | gas_permille=<n> | decay_permille=<n>
 *        (the three key=value fields must be in that exact order;
 *         item nonempty; base, gas_permille, decay_permille >= 0)
 *   RULE | ship_delay_max | <n>   (default 3; n >= 0)
 *   RULE | ship_cost      | <n>   (default 0 = free; n >= 0)
 *   RULE | gas_per_turn   | <n>   (default 1; n >= 0)
 *   Other RULE kinds are ignored. A missing price RULE for an item is
 *   not a malformed row: price refuses NOPRICE (see below).
 *
 * LEDGER ROWS READ (pipe-separated, fields trimmed; other kinds
 * ignored):
 *   TURN   | <n> | <seat> [| <t_ms>]
 *   BUY    | <seat> | <item> | <qty> | <turn>
 *   SELL   | <seat> | <item> | <qty> | <turn>
 *   SHIP   | <seat> | <item> | <qty> | arrives_turn=<n> | cost=<n>
 *   ARRIVE | <seat> | <item> | <qty> | turn=<n>
 *   GAS    | <seat> | <qty> | <turn>
 *   Malformed BUY/SELL/SHIP/ARRIVE/GAS/TURN rows: stderr, exit 2.
 *   Constraints: BUY/SELL/ARRIVE/SHIP qty > 0; GAS qty >= 0 (a zero
 *   grant is legal); every <turn>/arrives_turn/cost >= 0; seat and item
 *   nonempty and shorter than 64 chars. The TURN row's own number is
 *   parsed strictly, then ignored (see TURN COUNTER). An ARRIVE row's
 *   <turn> is parsed/validated but not used for pairing (file order is
 *   the pairing order, documented below).
 *
 * TURN COUNTER (choice, documented; chim_bank_op precedent): the
 * current turn counter = number of TURN rows replayed so far (first
 * TURN row => 1), regardless of the TURN row's number field. The
 * current seat = last TURN row's seat. If there is no TURN row the
 * counter is 0 and there is no current seat.
 *
 * STOCK (per seat per item) = sum(BUY qty) + sum(ARRIVE qty)
 *                            - sum(SELL qty)          for that seat/item.
 * SHIP is the ORDER and credits nothing; ARRIVE is the DELIVERY and is
 * the only shipment credit. holdings before arrival is therefore
 * unchanged. No clamp at 0: a hand-written ledger that sells more than
 * it bought shows a negative holding (documented). A seat/item with no
 * such row has stock 0.
 *
 * PRICE (exact integer math, 64-bit, floor at each division; the only
 * inputs are RULE price rows and the ledger):
 *   gas_now = sum of GAS qty over ALL seats whose <turn> == counter
 *             (gas supplied in the CURRENT turn only: next turn those
 *             rows no longer count -- SECRETS: gasoline adjusts price)
 *   sold    = sum of ALL SELL qty for the item, all seats, all turns
 *             (the bank's cumulative purchases: buy more of it and it
 *             is worth less)
 *   g       = base * (1000 + gas_now * gas_permille) / 1000
 *   d       = min(900, sold * decay_permille)
 *   now     = g * (1000 - d) / 1000;  if now < 1 then now = 1
 * Hand example: base=100, gas_permille=50, gas_now=6 => g=130;
 *   sold=12, decay_permille=100 => d=1200 clamped to 900 =>
 *   now = 130*100/1000 = 13.
 *
 * SHIP COST (exact integer math, 64-bit product, one floor division;
 * sooner costs more, OWNER numbers):
 *   cost = qty * ship_cost * (ship_delay_max + 1 - delay) / 100
 * With ship_cost=250, max=3, delay=2, qty=10: 10*250*2/100 = 50.
 * delay is 1..ship_delay_max. stock_after = current stock + qty (the
 * would-be stock if the order arrived now; pending SHIPs are not in
 * stock).
 *
 * TICK ARRIVALS (the preview for the CURRENT seat): SHIP rows of that
 * seat are kept in file order as a queue with a remaining qty. Each
 * ARRIVE row (same seat+item), in file order, consumes qty from the
 * head of that queue (an excess ARRIVE is ignored for pairing, it
 * still credits stock). A SHIP is delivered when its remaining qty is
 * 0. arrivals = per item, the sum of remaining qty of that seat's SHIP
 * rows with arrives_turn <= counter, aggregated by item and printed
 * sorted by item name ("-" when none). gas_grant is the gas_per_turn
 * preview; tick does not check whether this turn's GAS row already
 * exists (the caller appends once per turn).
 *
 * SUCCESS LINES (exit 0):
 *   PRICE | <item> | base=<n> | now=<n> | gas=<n> | sold=<n>
 *   OK | <seat> ships <qty> <item> | arrives_turn=<n> | cost=<n> | stock_after=<n>
 *   OK | <seat> gas +<qty> | gas_after=<n>
 *   HOLDINGS | <seat> | <item>=<qty> <item>=<qty> ... | gas=<n>
 *     (every item touched by that seat's BUY/ARRIVE/SELL rows, zero
 *      included, sorted by item name; "-" when none; gas = sum GAS qty
 *      for the seat)
 *   TICK | <seat> | gas_grant=<n> | arrivals=<item:qty,item:qty|->
 *
 * REFUSALS (stdout "REFUSE | <CODE>", exit 3, nothing appended):
 *   BADDELAY  ship: delay outside 1..ship_delay_max
 *   NOPRICE   price: no RULE price row for the item
 *   NOTURN    tick: no TURN row (no current seat)
 * Usage / file / malformed-row errors: stderr, exit 2.
 *
 * Parsing style copied from chim_bank_op.c / chim_trade_op.c
 * (trim / split_fields on '|' / parse_int / first-match RULE lookup /
 * refuse() / die2-with-exit-2).
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <limits.h>
#include <errno.h>

#define LINE_CAP 8192
#define NAME_CAP 64
#define MAX_FIELDS 16

typedef struct {
    char item[NAME_CAP];
    long long base;
    long long gas_permille;
    long long decay_permille;
} PriceRule;

typedef struct {
    char seat[NAME_CAP];
    char item[NAME_CAP];
    long long qty;
} Stock;

typedef struct {
    char seat[NAME_CAP];
    long long qty;
    int turn;
} GasRec;

typedef struct {
    char item[NAME_CAP];
    long long qty;
} Sold;

typedef struct {
    char seat[NAME_CAP];
    char item[NAME_CAP];
    long long qty;
    long long remaining;       /* not yet consumed by an ARRIVE row */
    int arrives_turn;
} ShipOrder;

typedef struct {
    char item[NAME_CAP];
    long long qty;
} ItemQty;

static PriceRule *prices = NULL;
static size_t nprices = 0, pricecap = 0;
static Stock *stocks = NULL;
static size_t nstocks = 0, stockcap = 0;
static GasRec *gases = NULL;
static size_t ngases = 0, gascap = 0;
static Sold *solds = NULL;
static size_t nsolds = 0, soldcap = 0;
static ShipOrder *ships = NULL;
static size_t nships = 0, shipcap = 0;

static char current_seat[NAME_CAP] = "";
static int have_turn = 0;
static int turn_counter = 0;

/* RULE-derived globals (defaults documented in the header). */
static long long ship_delay_max = 3;
static long long ship_cost = 0;
static long long gas_per_turn = 1;

#define GROW(arr, n, cap, what) do {                                   \
    if ((n) == (cap)) {                                               \
        (cap) = (cap) ? (cap) * 2 : 16;                                \
        (arr) = xrealloc((arr), (cap) * sizeof *(arr), (what));        \
    }                                                                 \
} while (0)

static void die2(const char *path, const char *msg)
{
    fprintf(stderr, "chim_market_op: %s: %s\n", path, msg);
    exit(2);
}

static void bad_row(const char *path, long lineno, const char *what)
{
    fprintf(stderr, "chim_market_op: %s:%ld: bad %s row\n", path, lineno,
            what);
    exit(2);
}

static void *xrealloc(void *p, size_t n, const char *what)
{
    void *q = realloc(p, n);
    if (!q)
        die2(what, "out of memory");
    return q;
}

static FILE *open_path(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f)
        die2(path, "cannot open (missing?)");
    return f;
}

static char *trim(char *s)
{
    while (*s && isspace((unsigned char)*s))
        s++;
    size_t len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1]))
        s[--len] = '\0';
    return s;
}

static int split_fields(char *line, char *fields[], int maxf)
{
    int n = 0;
    char *p = line;
    for (;;) {
        char *bar = strchr(p, '|');
        if (bar)
            *bar = '\0';
        if (n < maxf)
            fields[n] = trim(p);
        n++;
        if (!bar)
            break;
        p = bar + 1;
    }
    return n;
}

static int parse_ll(const char *s, long long *out)
{
    if (!s || !*s)
        return 0;
    char *end = NULL;
    errno = 0;
    long long v = strtoll(s, &end, 10);
    if (end == s || *end != '\0' || errno == ERANGE)
        return 0;
    *out = v;
    return 1;
}

/* key=<int>: the field must start with exactly "<key>=". */
static int parse_kv(const char *s, const char *key, long long *out)
{
    size_t k = strlen(key);
    if (strncmp(s, key, k) != 0 || s[k] != '=')
        return 0;
    return parse_ll(s + k + 1, out);
}

static void copy_name(char dst[NAME_CAP], const char *src)
{
    size_t n = strlen(src);
    if (n >= NAME_CAP)
        n = NAME_CAP - 1;
    memcpy(dst, src, n);
    dst[n] = '\0';
}

static int refuse(const char *code)
{
    printf("REFUSE | %s\n", code);
    return 3;
}

/* ---- derived tables -------------------------------------------------- */

static const PriceRule *price_rule(const char *item)
{
    for (size_t i = 0; i < nprices; i++)
        if (strcmp(prices[i].item, item) == 0)
            return &prices[i];
    return NULL;
}

static Stock *stock_slot(const char *seat, const char *item, int create)
{
    for (size_t i = 0; i < nstocks; i++)
        if (strcmp(stocks[i].seat, seat) == 0 &&
            strcmp(stocks[i].item, item) == 0)
            return &stocks[i];
    if (!create)
        return NULL;
    GROW(stocks, nstocks, stockcap, "stock");
    Stock *s = &stocks[nstocks++];
    memset(s, 0, sizeof *s);
    copy_name(s->seat, seat);
    copy_name(s->item, item);
    return s;
}

static long long stock_of(const char *seat, const char *item)
{
    const Stock *s = stock_slot(seat, item, 0);
    return s ? s->qty : 0;
}

static void stock_add(const char *seat, const char *item, long long delta)
{
    stock_slot(seat, item, 1)->qty += delta;
}

static long long sold_of(const char *item)
{
    for (size_t i = 0; i < nsolds; i++)
        if (strcmp(solds[i].item, item) == 0)
            return solds[i].qty;
    return 0;
}

static void sold_add(const char *item, long long qty)
{
    size_t i;
    for (i = 0; i < nsolds; i++)
        if (strcmp(solds[i].item, item) == 0)
            break;
    if (i == nsolds) {
        GROW(solds, nsolds, soldcap, "sold");
        memset(&solds[nsolds], 0, sizeof solds[nsolds]);
        copy_name(solds[nsolds].item, item);
        nsolds++;
    }
    solds[i].qty += qty;
}

/* Gas a seat has been given (all turns). */
static long long gas_seat(const char *seat)
{
    long long s = 0;
    for (size_t i = 0; i < ngases; i++)
        if (strcmp(gases[i].seat, seat) == 0)
            s += gases[i].qty;
    return s;
}

/* Gas supplied in one turn (all seats). */
static long long gas_at_turn(int turn)
{
    long long s = 0;
    for (size_t i = 0; i < ngases; i++)
        if (gases[i].turn == turn)
            s += gases[i].qty;
    return s;
}

/* Exact documented price math (see header PRICE). */
static long long derive_price(const PriceRule *r, long long gas_now,
                              long long sold)
{
    long long g = r->base * (1000 + gas_now * r->gas_permille) / 1000;
    long long d = sold * r->decay_permille;
    if (d > 900)
        d = 900;
    long long p = g * (1000 - d) / 1000;
    if (p < 1)
        p = 1;
    return p;
}

/* An ARRIVE row consumes qty from the earliest undelivered SHIP rows of
 * the same seat+item (file order). Excess qty is ignored for pairing. */
static void arrive_consume(const char *seat, const char *item,
                           long long qty)
{
    for (size_t i = 0; i < nships && qty > 0; i++) {
        if (strcmp(ships[i].seat, seat) != 0 ||
            strcmp(ships[i].item, item) != 0)
            continue;
        if (ships[i].remaining <= 0)
            continue;
        long long take = ships[i].remaining < qty ? ships[i].remaining
                                                  : qty;
        ships[i].remaining -= take;
        qty -= take;
    }
}

static int cmp_itemqty(const void *a, const void *b)
{
    const ItemQty *x = a, *y = b;
    return strcmp(x->item, y->item);
}

static int cmp_stock_ptr(const void *a, const void *b)
{
    const Stock *x = *(Stock *const *)a;
    const Stock *y = *(Stock *const *)b;
    return strcmp(x->item, y->item);
}

/* ---- main ------------------------------------------------------------ */

static void usage(void)
{
    fprintf(stderr,
            "usage: chim_market_op <rules.pdl> <ledger.pdl> <verb> [args]\n"
            "  price    <item>\n"
            "  ship     <seat> <item> <qty> <delay-turns>\n"
            "  gas      <seat> <qty>\n"
            "  holdings <seat>\n"
            "  tick\n");
}

int main(int argc, char **argv)
{
    if (argc < 4) {
        usage();
        return 2;
    }
    const char *rules_path = argv[1];
    const char *ledger_path = argv[2];
    const char *verb = argv[3];

    enum { V_PRICE, V_SHIP, V_GAS, V_HOLDINGS, V_TICK } vop;
    const char *arg_item = NULL;
    const char *arg_seat = NULL;
    long long arg_qty = 0;
    long long arg_delay = 0;

    if (strcmp(verb, "price") == 0) {
        if (argc != 5 || !*argv[4] || strlen(argv[4]) >= NAME_CAP) {
            usage();
            return 2;
        }
        arg_item = argv[4];
        vop = V_PRICE;
    } else if (strcmp(verb, "ship") == 0) {
        if (argc != 8 || !*argv[4] || strlen(argv[4]) >= NAME_CAP ||
            !*argv[5] || strlen(argv[5]) >= NAME_CAP) {
            usage();
            return 2;
        }
        if (!parse_ll(argv[6], &arg_qty) || arg_qty <= 0) {
            fprintf(stderr, "chim_market_op: bad qty '%s' (must be > 0)\n",
                    argv[6]);
            return 2;
        }
        if (!parse_ll(argv[7], &arg_delay)) {
            fprintf(stderr, "chim_market_op: bad delay '%s'\n", argv[7]);
            return 2;
        }
        arg_seat = argv[4];
        arg_item = argv[5];
        vop = V_SHIP;
    } else if (strcmp(verb, "gas") == 0) {
        if (argc != 6 || !*argv[4] || strlen(argv[4]) >= NAME_CAP) {
            usage();
            return 2;
        }
        if (!parse_ll(argv[5], &arg_qty) || arg_qty <= 0) {
            fprintf(stderr, "chim_market_op: bad qty '%s' (must be > 0)\n",
                    argv[5]);
            return 2;
        }
        arg_seat = argv[4];
        vop = V_GAS;
    } else if (strcmp(verb, "holdings") == 0) {
        if (argc != 5 || !*argv[4] || strlen(argv[4]) >= NAME_CAP) {
            usage();
            return 2;
        }
        arg_seat = argv[4];
        vop = V_HOLDINGS;
    } else if (strcmp(verb, "tick") == 0) {
        if (argc != 4) {
            usage();
            return 2;
        }
        vop = V_TICK;
    } else {
        fprintf(stderr, "chim_market_op: unknown verb '%s'\n", verb);
        return 2;
    }

    char line[LINE_CAP];
    long lineno = 0;

    /* --- rules.pdl --- */
    int have_delay_max = 0, have_ship_cost = 0, have_gas_per_turn = 0;
    FILE *f = open_path(rules_path);
    while (fgets(line, sizeof line, f)) {
        lineno++;
        char *t = trim(line);
        if (*t == '\0' || *t == '#')
            continue;
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        if (nf < 2 || strcmp(fields[0], "RULE") != 0)
            continue;
        if (strcmp(fields[1], "price") == 0) {
            long long base, gas_permille, decay_permille;
            if (nf != 6 || !*fields[2] || strlen(fields[2]) >= NAME_CAP ||
                !parse_kv(fields[3], "base", &base) || base < 0 ||
                !parse_kv(fields[4], "gas_permille", &gas_permille) ||
                gas_permille < 0 ||
                !parse_kv(fields[5], "decay_permille", &decay_permille) ||
                decay_permille < 0)
                bad_row(rules_path, lineno, "price RULE");
            GROW(prices, nprices, pricecap, rules_path);
            PriceRule *r = &prices[nprices++];
            memset(r, 0, sizeof *r);
            copy_name(r->item, fields[2]);
            r->base = base;
            r->gas_permille = gas_permille;
            r->decay_permille = decay_permille;
        } else if (strcmp(fields[1], "ship_delay_max") == 0) {
            long long v;
            if (nf != 3 || !parse_ll(fields[2], &v) || v < 0)
                bad_row(rules_path, lineno, "ship_delay_max RULE");
            if (!have_delay_max) {
                ship_delay_max = v;
                have_delay_max = 1;
            }
        } else if (strcmp(fields[1], "ship_cost") == 0) {
            long long v;
            if (nf != 3 || !parse_ll(fields[2], &v) || v < 0)
                bad_row(rules_path, lineno, "ship_cost RULE");
            if (!have_ship_cost) {
                ship_cost = v;
                have_ship_cost = 1;
            }
        } else if (strcmp(fields[1], "gas_per_turn") == 0) {
            long long v;
            if (nf != 3 || !parse_ll(fields[2], &v) || v < 0)
                bad_row(rules_path, lineno, "gas_per_turn RULE");
            if (!have_gas_per_turn) {
                gas_per_turn = v;
                have_gas_per_turn = 1;
            }
        }
        /* other RULE kinds are ignored */
    }
    fclose(f);

    /* --- ledger.pdl --- */
    f = open_path(ledger_path);
    lineno = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        char *t = trim(line);
        if (*t == '\0' || *t == '#')
            continue;
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        if (nf < 1)
            continue;
        if (strcmp(fields[0], "TURN") == 0) {
            long long turn_no;
            if (nf < 3 || !parse_ll(fields[1], &turn_no) ||
                turn_no < 0 || !*fields[2] ||
                strlen(fields[2]) >= NAME_CAP)
                bad_row(ledger_path, lineno, "TURN");
            turn_counter++;
            have_turn = 1;
            copy_name(current_seat, fields[2]);
        } else if (strcmp(fields[0], "BUY") == 0 ||
                   strcmp(fields[0], "SELL") == 0) {
            int is_sell = (strcmp(fields[0], "SELL") == 0);
            long long qty, turn;
            if (nf != 5 || !*fields[1] || strlen(fields[1]) >= NAME_CAP ||
                !*fields[2] || strlen(fields[2]) >= NAME_CAP ||
                !parse_ll(fields[3], &qty) || qty <= 0 ||
                !parse_ll(fields[4], &turn) || turn < 0)
                bad_row(ledger_path, lineno, is_sell ? "SELL" : "BUY");
            stock_add(fields[1], fields[2], is_sell ? -qty : qty);
            if (is_sell)
                sold_add(fields[2], qty);
        } else if (strcmp(fields[0], "SHIP") == 0) {
            long long qty, arrives, cost;
            if (nf != 6 || !*fields[1] || strlen(fields[1]) >= NAME_CAP ||
                !*fields[2] || strlen(fields[2]) >= NAME_CAP ||
                !parse_ll(fields[3], &qty) || qty <= 0 ||
                !parse_kv(fields[4], "arrives_turn", &arrives) ||
                arrives < 0 || arrives > INT_MAX ||
                !parse_kv(fields[5], "cost", &cost) || cost < 0)
                bad_row(ledger_path, lineno, "SHIP");
            GROW(ships, nships, shipcap, ledger_path);
            ShipOrder *s = &ships[nships++];
            memset(s, 0, sizeof *s);
            copy_name(s->seat, fields[1]);
            copy_name(s->item, fields[2]);
            s->qty = qty;
            s->remaining = qty;
            s->arrives_turn = (int)arrives;
        } else if (strcmp(fields[0], "ARRIVE") == 0) {
            long long qty, turn;
            if (nf != 5 || !*fields[1] || strlen(fields[1]) >= NAME_CAP ||
                !*fields[2] || strlen(fields[2]) >= NAME_CAP ||
                !parse_ll(fields[3], &qty) || qty <= 0 ||
                !parse_kv(fields[4], "turn", &turn) || turn < 0)
                bad_row(ledger_path, lineno, "ARRIVE");
            stock_add(fields[1], fields[2], qty);
            arrive_consume(fields[1], fields[2], qty);
        } else if (strcmp(fields[0], "GAS") == 0) {
            long long qty, turn;
            if (nf != 4 || !*fields[1] || strlen(fields[1]) >= NAME_CAP ||
                !parse_ll(fields[2], &qty) || qty < 0 ||
                !parse_ll(fields[3], &turn) || turn < 0 ||
                turn > INT_MAX)
                bad_row(ledger_path, lineno, "GAS");
            GROW(gases, ngases, gascap, ledger_path);
            GasRec *g = &gases[ngases++];
            memset(g, 0, sizeof *g);
            copy_name(g->seat, fields[1]);
            g->qty = qty;
            g->turn = (int)turn;
        }
        /* other row kinds are ignored */
    }
    fclose(f);

    /* --- verbs --- */
    if (vop == V_PRICE) {
        const PriceRule *r = price_rule(arg_item);
        if (!r)
            return refuse("NOPRICE");
        long long gas_now = gas_at_turn(turn_counter);
        long long sold = sold_of(arg_item);
        long long now = derive_price(r, gas_now, sold);
        printf("PRICE | %s | base=%lld | now=%lld | gas=%lld | sold=%lld\n",
               arg_item, r->base, now, gas_now, sold);
        return 0;
    }
    if (vop == V_SHIP) {
        if (arg_delay < 1 || arg_delay > ship_delay_max)
            return refuse("BADDELAY");
        long long cost = arg_qty * ship_cost *
                         (ship_delay_max + 1 - arg_delay) / 100;
        long long arrives = (long long)turn_counter + arg_delay;
        printf("OK | %s ships %lld %s | arrives_turn=%lld | cost=%lld | "
               "stock_after=%lld\n",
               arg_seat, arg_qty, arg_item, arrives, cost,
               stock_of(arg_seat, arg_item) + arg_qty);
        return 0;
    }
    if (vop == V_GAS) {
        printf("OK | %s gas +%lld | gas_after=%lld\n", arg_seat, arg_qty,
               gas_seat(arg_seat) + arg_qty);
        return 0;
    }
    if (vop == V_HOLDINGS) {
        Stock **list = NULL;
        size_t n = 0;
        if (nstocks) {
            list = xrealloc(NULL, nstocks * sizeof *list, "holdings");
            for (size_t i = 0; i < nstocks; i++)
                if (strcmp(stocks[i].seat, arg_seat) == 0)
                    list[n++] = &stocks[i];
            if (n > 1)
                qsort(list, n, sizeof *list, cmp_stock_ptr);
        }
        printf("HOLDINGS | %s | ", arg_seat);
        if (n == 0)
            printf("-");
        for (size_t i = 0; i < n; i++)
            printf("%s%s=%lld", i ? " " : "", list[i]->item, list[i]->qty);
        printf(" | gas=%lld\n", gas_seat(arg_seat));
        free(list);
        return 0;
    }
    /* V_TICK */
    if (!have_turn)
        return refuse("NOTURN");
    ItemQty *agg = NULL;
    size_t nagg = 0, aggcap = 0;
    for (size_t i = 0; i < nships; i++) {
        if (strcmp(ships[i].seat, current_seat) != 0)
            continue;
        if (ships[i].remaining <= 0)
            continue;
        if (ships[i].arrives_turn > turn_counter)
            continue;
        size_t j;
        for (j = 0; j < nagg; j++)
            if (strcmp(agg[j].item, ships[i].item) == 0)
                break;
        if (j == nagg) {
            GROW(agg, nagg, aggcap, "tick");
            memset(&agg[nagg], 0, sizeof agg[nagg]);
            copy_name(agg[nagg].item, ships[i].item);
            nagg++;
        }
        agg[j].qty += ships[i].remaining;
    }
    if (nagg > 1)
        qsort(agg, nagg, sizeof *agg, cmp_itemqty);
    printf("TICK | %s | gas_grant=%lld | arrivals=", current_seat,
           gas_per_turn);
    if (nagg == 0)
        printf("-");
    for (size_t i = 0; i < nagg; i++)
        printf("%s%s:%lld", i ? "," : "", agg[i].item, agg[i].qty);
    printf("\n");
    free(agg);
    return 0;
}
