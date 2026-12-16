/*
 * chim_bank_op -- Chimochio banker/merchant gate + loan derivation
 * (TSOTSSECRETS design extract section 7, Trade/economy: merchant
 * EV51 dead => cannot buy/sell; banker EV1 Get Loan/Repay/Invest/
 * Loan-to-opponent, pays 15000 tax, holds items, deposits earn
 * interest by level and can go negative; AI finance buy-low/sell-high
 * get-loan).
 *
 * Usage: chim_bank_op <rules.pdl> <ledger.pdl> <verb> [args]
 *   bankerok   <unit>
 *   merchantok <unit>
 *   loan       <unit> <amount>
 *   repay      <unit> <amount>
 *   invest     <unit> <amount>
 *   balance    <unit>
 *
 * VALIDATE / DERIVE ONLY: this op appends NOTHING to any file. On an
 * acting-verb OK the CALLER appends the matching row through its
 * event page / driver:
 *   LOAN  | <unit> | <amount> | <turn=counter> | loan
 *   LOAN  | <unit> | <amount> | <turn=counter> | invest
 *   REPAY | <unit> | <amount> | <turn=counter>
 * No state file; all state is derived by replaying the ledger.
 *
 * PRESENCE (definitions, TO-TEST -- the design names banker/merchant
 * pieces but no tokening rule):
 *   banker-present   = a spawned, living unit whose id CONTAINS the
 *                      RULE banker_token (default "banker") as a
 *                      case-insensitive substring, e.g. Banker_1.
 *   merchant-present = same with merchant_token (default "merchant").
 *   "First" = smallest spawn order (order of first SPAWN rows).
 *   The subject unit itself counts if it matches (a banker may use
 *   its own bank). Dead (CAPTUREd) token units do not count.
 *
 * RULE ROWS (rules.pdl; first matching row wins for the value, but
 * EVERY matching row is validated -- a malformed one is exit 2):
 *   RULE | banker_token   | <tok>   (default "banker"; nonempty)
 *   RULE | merchant_token | <tok>   (default "merchant"; nonempty)
 *   RULE | loan_max       | <n>     (per-loan cap, TO-TEST; n >= 0.
 *                                    Absent = no cap. Applies to
 *                                    loan AND invest, documented.)
 *   RULE | interest_pct   | <n>     (loan interest per level per
 *                                    turn; default 0 if absent)
 *   RULE | invest_pct     | <n>     (invest interest, same form,
 *                                    separate bucket; default 0)
 *   interest/invest pct may be negative (design: deposits can go
 *   negative / bank failure); floor division below handles it.
 *   Amounts are expected to stay well inside 64-bit range.
 *   Other RULE kinds are ignored.
 *
 * LEDGER ROWS READ (pipe-separated, fields trimmed; other kinds
 * ignored):
 *   SPAWN   | <unit> | <seat> | <sheet> | <char> | <x> | <y>
 *   TURN    | <n> | <seat> [| <t_ms>]     (see TURN COUNTER)
 *   CAPTURE | <unit> | takes | <target> | <x>,<y>   (target DEAD)
 *   LEVEL   | <unit> | <lv>     (lv 1..99; LAST row wins; default 1)
 *   LOAN    | <unit> | <principal> | <turn> | <loan|invest>
 *   REPAY   | <unit> | <amount> | <turn>
 *   Malformed SPAWN/TURN/CAPTURE/LEVEL/LOAN/REPAY rows: stderr, exit 2
 *   (LOAN: principal must be a positive int, turn a non-negative int,
 *   kind exactly "loan" or "invest"; REPAY amount positive int).
 *
 * TURN COUNTER (choice, documented; chim_yield_op precedent): the
 * current turn counter = number of TURN rows replayed so far (first
 * TURN row => 1), regardless of the TURN row's own number field
 * (parsed strictly, then ignored). The current seat = last TURN
 * row's seat. The <turn> printed on OK lines is this counter, and
 * the caller writes it into the LOAN/REPAY row, so elapsed time is
 * measured in the same unit. (Fixtures number their TURN rows
 * 1,2,... which then agree with the counter.)
 *
 * DERIVATION (exact integer math, per unit U; level = U's final
 * derived LEVEL, evaluated at derive/balance time, not at loan
 * time; counter = current turn counter):
 *   elapsed_i  = max(0, counter - loan_turn_i)
 *   interest_i = floor(principal_i * pct * level * elapsed_i / 100)
 *                (floor toward -infinity; 64-bit product, one div)
 *   loan_owed  = sum over kind=loan LOAN rows of
 *                  (principal_i + interest_i  [pct=interest_pct])
 *                - sum of ALL REPAY amounts for U
 *   invest_bal = sum over kind=invest LOAN rows of
 *                  (principal_j + interest_j  [pct=invest_pct])
 * Consequences, all deliberate and documented:
 *   - Partial REPAYs subtract from the total but do NOT reduce the
 *     principal base for later interest (interest keeps accruing on
 *     the original principals of every LOAN row). LOAN rows taken
 *     after a REPAY simply add new principal terms.
 *   - No clamping at 0: hand-written ledgers with REPAY sums above
 *     the derived total yield a negative loan_owed (the repay verb
 *     itself never allows that -- see OVERPAY).
 *   - Invest money is a SEPARATE bucket: REPAY never touches it and
 *     repay on a unit with invest rows but no loan-kind LOAN row is
 *     NOLOAN. Withdrawal is phase 2 (not modelled here).
 *   - Future-dated LOAN rows (turn > counter) accrue 0 interest.
 *
 * CHECK ORDER (first failure wins; refusals print
 * "REFUSE | <CODE>..." to stdout, exit 3, nothing appended):
 *   All verbs: NOUNIT (no SPAWN row for <unit>) first.
 *   bankerok / merchantok / balance are derive-only: NOUNIT only
 *   (subject may be dead; NOTURN is never checked -- "any seat").
 *     bankerok:   no living banker-token unit -> NOBANKER
 *     merchantok: no living merchant-token unit -> NOMERCHANT
 *     balance:    prints derived buckets (below), banker=<id|none>
 *   Acting verbs (loan/invest/repay):
 *     NOUNIT -> DEAD (subject is a CAPTURE target) ->
 *     NOTURN (subject seat != last TURN seat, incl. no TURN row) ->
 *     NOBANKER (no living banker-token unit) -> then per verb:
 *   loan:   BADAMOUNT (amount <= 0 or amount > loan_max)
 *   invest: BADAMOUNT (amount <= 0 or amount > loan_max; the cap
 *           applies to invests too, documented above)
 *   repay:  NOLOAN (no kind=loan LOAN row for the unit) ->
 *           BADAMOUNT (amount <= 0) ->
 *           OVERPAY | owed=<derived loan_owed> (amount > owed)
 *   A non-integer <amount> is a usage error (stderr, exit 2)
 *   detected before any file is read.
 *
 * SUCCESS LINES (exit 0):
 *   OK | banker present | banker=<id first in spawn order>
 *   OK | merchant present | merchant=<id first in spawn order>
 *   OK | <unit> loan <amt> | turn=<counter> | rate_pct=<interest_pct*level>
 *   OK | <unit> invest <amt> | turn=<counter> | rate_pct=<invest_pct*level> | kind=invest
 *   OK | <unit> repays <amt> | owed_after=<loan_owed-amt>
 *   BALANCE | <unit> | loan_owed=<n> | invest=<n> | banker=<id|none>
 *   (balance always exits 0 once the unit is spawned, dead or alive)
 *
 * NOT MODELLED (phase 2): the banker's 15000 tax and item-holding,
 * loan-to-opponent, invest withdrawal, per-seat wallets (this op is
 * per-UNIT, matching EV97 pieces-hold-own-money).
 *
 * Parsing style copied from chim_yield_op.c / chim_trade_op.c
 * (trim / split_fields on '|' / parse_int / parse_pair / first-match
 * RULE lookup / refuse() / die2-with-exit-2; SPAWN/CAPTURE/LEVEL
 * forms as in chim_skill_op.c).
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <limits.h>

#define LINE_CAP 8192
#define NAME_CAP 64
#define MAX_FIELDS 16

typedef struct {
    char name[NAME_CAP];
    char seat[NAME_CAP];
    int has_spawn;
    int dead;
    int level;              /* derived LEVEL, default 1, last wins */
    int spawn_seq;          /* order of first SPAWN row, 0 = none */
    long long repay_sum;    /* sum of REPAY amounts for this unit */
} Unit;

typedef struct {
    char unit[NAME_CAP];
    long long principal;
    int turn;
    int is_invest;          /* 0 = loan kind, 1 = invest kind */
} MoneyRec;

static Unit *units = NULL;
static size_t nunits = 0, unitcap = 0;
static MoneyRec *money = NULL;
static size_t nmoney = 0, moneycap = 0;
static char current_seat[NAME_CAP] = "";
static int have_turn = 0;
static int turn_counter = 0;    /* count of TURN rows replayed */
static int spawn_counter = 0;

/* RULE-derived globals (defaults documented in the header). */
static char banker_token[NAME_CAP] = "banker";
static char merchant_token[NAME_CAP] = "merchant";
static long long loan_max = LLONG_MAX;  /* absent RULE = no cap */
static long long interest_pct = 0;
static long long invest_pct = 0;

static void die2(const char *path, const char *msg)
{
    fprintf(stderr, "chim_bank_op: %s: %s\n", path, msg);
    exit(2);
}

static void bad_row(const char *path, long lineno, const char *what)
{
    fprintf(stderr, "chim_bank_op: %s:%ld: bad %s row\n", path, lineno, what);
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

static int parse_int(const char *s, int *out)
{
    if (!s || !*s)
        return 0;
    char *end = NULL;
    long v = strtol(s, &end, 10);
    if (end == s || *end != '\0' || v < INT_MIN || v > INT_MAX)
        return 0;
    *out = (int)v;
    return 1;
}

static int parse_pair(const char *s, int *x, int *y)
{
    const char *comma = strchr(s, ',');
    if (!comma)
        return 0;
    char left[32];
    size_t llen = (size_t)(comma - s);
    if (llen == 0 || llen >= sizeof left)
        return 0;
    memcpy(left, s, llen);
    left[llen] = '\0';
    return parse_int(trim(left), x) && parse_int(trim((char *)comma + 1), y);
}

static int refuse(const char *code)
{
    printf("REFUSE | %s\n", code);
    return 3;
}

/* floor(n / 100) toward -infinity (C division truncates toward 0). */
static long long floor_div100(long long n)
{
    if (n >= 0)
        return n / 100;
    return -((-n + 99) / 100);
}

/* Case-insensitive substring test (needle nonempty by RULE checks). */
static int contains_ci(const char *hay, const char *needle)
{
    size_t nlen = strlen(needle);
    if (nlen == 0)
        return 1;
    for (const char *p = hay; *p; p++) {
        size_t i = 0;
        while (needle[i] && p[i] &&
               tolower((unsigned char)p[i]) ==
               tolower((unsigned char)needle[i]))
            i++;
        if (i == nlen)
            return 1;
    }
    return 0;
}

static int unit_find_or_add(const char *name)
{
    for (size_t i = 0; i < nunits; i++)
        if (strcmp(units[i].name, name) == 0)
            return (int)i;
    if (nunits == unitcap) {
        unitcap = unitcap ? unitcap * 2 : 16;
        units = xrealloc(units, unitcap * sizeof *units, "ledger");
    }
    memset(&units[nunits], 0, sizeof units[nunits]);
    snprintf(units[nunits].name, sizeof units[nunits].name, "%s", name);
    units[nunits].level = 1;
    return (int)(nunits++);
}

static int unit_find(const char *name)
{
    for (size_t i = 0; i < nunits; i++)
        if (strcmp(units[i].name, name) == 0)
            return (int)i;
    return -1;
}

/* Index of the living token unit earliest in spawn order, or -1. */
static int first_present(const char *token)
{
    int best = -1;
    for (size_t i = 0; i < nunits; i++) {
        if (!units[i].has_spawn || units[i].dead)
            continue;
        if (!contains_ci(units[i].name, token))
            continue;
        if (best < 0 || units[i].spawn_seq < units[best].spawn_seq)
            best = (int)i;
    }
    return best;
}

/* Derived buckets for a unit (see header DERIVATION for exact math). */
static void derive(const Unit *u, long long *owed_out, long long *invest_out)
{
    long long owed = -u->repay_sum;
    long long invest = 0;
    for (size_t i = 0; i < nmoney; i++) {
        if (strcmp(money[i].unit, u->name) != 0)
            continue;
        long long elapsed = (long long)turn_counter - money[i].turn;
        if (elapsed < 0)
            elapsed = 0;
        long long pct = money[i].is_invest ? invest_pct : interest_pct;
        long long interest = floor_div100(money[i].principal * pct *
                                          (long long)u->level * elapsed);
        if (money[i].is_invest)
            invest += money[i].principal + interest;
        else
            owed += money[i].principal + interest;
    }
    *owed_out = owed;
    *invest_out = invest;
}

static int has_loan_row(const char *name)
{
    for (size_t i = 0; i < nmoney; i++)
        if (!money[i].is_invest && strcmp(money[i].unit, name) == 0)
            return 1;
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 4) {
        fprintf(stderr,
                "usage: chim_bank_op <rules.pdl> <ledger.pdl> <verb> [args]\n"
                "  bankerok   <unit>\n"
                "  merchantok <unit>\n"
                "  loan       <unit> <amount>\n"
                "  repay      <unit> <amount>\n"
                "  invest     <unit> <amount>\n"
                "  balance    <unit>\n");
        return 2;
    }
    const char *rules_path = argv[1];
    const char *ledger_path = argv[2];
    const char *verb = argv[3];

    enum { V_BANKEROK, V_MERCHANTOK, V_LOAN, V_REPAY, V_INVEST,
           V_BALANCE } vop;
    const char *unit_name = NULL;
    int amount = 0;

    if (strcmp(verb, "bankerok") == 0 || strcmp(verb, "merchantok") == 0 ||
        strcmp(verb, "balance") == 0) {
        if (argc != 5) {
            fprintf(stderr,
                    "usage: chim_bank_op %s %s %s <unit>\n",
                    rules_path, ledger_path, verb);
            return 2;
        }
        unit_name = argv[4];
        vop = (strcmp(verb, "bankerok") == 0) ? V_BANKEROK :
              (strcmp(verb, "merchantok") == 0) ? V_MERCHANTOK :
              V_BALANCE;
    } else if (strcmp(verb, "loan") == 0 || strcmp(verb, "repay") == 0 ||
               strcmp(verb, "invest") == 0) {
        if (argc != 6) {
            fprintf(stderr,
                    "usage: chim_bank_op %s %s %s <unit> <amount>\n",
                    rules_path, ledger_path, verb);
            return 2;
        }
        if (!parse_int(argv[5], &amount)) {
            fprintf(stderr, "chim_bank_op: bad amount '%s'\n", argv[5]);
            return 2;
        }
        unit_name = argv[4];
        vop = (strcmp(verb, "loan") == 0) ? V_LOAN :
              (strcmp(verb, "repay") == 0) ? V_REPAY : V_INVEST;
    } else {
        fprintf(stderr, "chim_bank_op: unknown verb '%s'\n", verb);
        return 2;
    }

    char line[LINE_CAP];

    /* --- rules.pdl: tokens / loan_max / pcts (first wins) --- */
    int have_banker_tok = 0, have_merchant_tok = 0, have_loan_max = 0;
    int have_interest = 0, have_invest = 0;
    FILE *f = open_path(rules_path);
    long lineno = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        char *t = trim(line);
        if (*t == '\0' || *t == '#')
            continue;
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        if (nf < 2 || strcmp(fields[0], "RULE") != 0)
            continue;
        if (strcmp(fields[1], "banker_token") == 0) {
            if (nf != 3 || !*fields[2] || strlen(fields[2]) >= NAME_CAP)
                bad_row(rules_path, lineno, "banker_token RULE");
            if (!have_banker_tok) {
                snprintf(banker_token, sizeof banker_token, "%s",
                         fields[2]);
                have_banker_tok = 1;
            }
        } else if (strcmp(fields[1], "merchant_token") == 0) {
            if (nf != 3 || !*fields[2] || strlen(fields[2]) >= NAME_CAP)
                bad_row(rules_path, lineno, "merchant_token RULE");
            if (!have_merchant_tok) {
                snprintf(merchant_token, sizeof merchant_token, "%s",
                         fields[2]);
                have_merchant_tok = 1;
            }
        } else if (strcmp(fields[1], "loan_max") == 0) {
            int v;
            if (nf != 3 || !parse_int(fields[2], &v) || v < 0)
                bad_row(rules_path, lineno, "loan_max RULE");
            if (!have_loan_max) {
                loan_max = v;
                have_loan_max = 1;
            }
        } else if (strcmp(fields[1], "interest_pct") == 0) {
            int v;
            if (nf != 3 || !parse_int(fields[2], &v))
                bad_row(rules_path, lineno, "interest_pct RULE");
            if (!have_interest) {
                interest_pct = v;
                have_interest = 1;
            }
        } else if (strcmp(fields[1], "invest_pct") == 0) {
            int v;
            if (nf != 3 || !parse_int(fields[2], &v))
                bad_row(rules_path, lineno, "invest_pct RULE");
            if (!have_invest) {
                invest_pct = v;
                have_invest = 1;
            }
        }
        /* other RULE kinds are ignored here */
    }
    fclose(f);

    /* --- ledger.pdl: replay SPAWN/TURN/CAPTURE/LEVEL/LOAN/REPAY --- */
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
        if (strcmp(fields[0], "SPAWN") == 0) {
            int sx, sy;
            if (nf < 7 || !*fields[1] || !*fields[2] ||
                !parse_int(fields[5], &sx) || !parse_int(fields[6], &sy))
                bad_row(ledger_path, lineno, "SPAWN");
            (void)sx; (void)sy;
            int idx = unit_find_or_add(fields[1]);
            if (!units[idx].has_spawn)
                units[idx].spawn_seq = ++spawn_counter;
            snprintf(units[idx].seat, sizeof units[idx].seat, "%s",
                     fields[2]);
            units[idx].has_spawn = 1;
        } else if (strcmp(fields[0], "TURN") == 0) {
            int turn_no;
            if (nf < 3 || !parse_int(fields[1], &turn_no) || !*fields[2])
                bad_row(ledger_path, lineno, "TURN");
            (void)turn_no;  /* counter counts rows (see header) */
            turn_counter++;
            have_turn = 1;
            snprintf(current_seat, sizeof current_seat, "%s", fields[2]);
        } else if (strcmp(fields[0], "CAPTURE") == 0) {
            int cx, cy;
            if (nf < 5 || !*fields[3] || !parse_pair(fields[4], &cx, &cy))
                bad_row(ledger_path, lineno, "CAPTURE");
            (void)cx; (void)cy;
            int idx = unit_find_or_add(fields[3]);
            units[idx].dead = 1;
        } else if (strcmp(fields[0], "LEVEL") == 0) {
            int lv;
            if (nf != 3 || !*fields[1] || !parse_int(fields[2], &lv) ||
                lv < 1 || lv > 99)
                bad_row(ledger_path, lineno, "LEVEL");
            int idx = unit_find_or_add(fields[1]);
            units[idx].level = lv;
        } else if (strcmp(fields[0], "LOAN") == 0) {
            int principal, turn;
            if (nf != 5 || !*fields[1] || !parse_int(fields[2], &principal) ||
                principal <= 0 || !parse_int(fields[3], &turn) || turn < 0 ||
                (strcmp(fields[4], "loan") != 0 &&
                 strcmp(fields[4], "invest") != 0))
                bad_row(ledger_path, lineno, "LOAN");
            if (nmoney == moneycap) {
                moneycap = moneycap ? moneycap * 2 : 16;
                money = xrealloc(money, moneycap * sizeof *money,
                                 ledger_path);
            }
            memset(&money[nmoney], 0, sizeof money[nmoney]);
            snprintf(money[nmoney].unit, sizeof money[nmoney].unit,
                     "%s", fields[1]);
            money[nmoney].principal = principal;
            money[nmoney].turn = turn;
            money[nmoney].is_invest = (strcmp(fields[4], "invest") == 0);
            nmoney++;
            unit_find_or_add(fields[1]);
        } else if (strcmp(fields[0], "REPAY") == 0) {
            int amt, turn;
            if (nf != 4 || !*fields[1] || !parse_int(fields[2], &amt) ||
                amt <= 0 || !parse_int(fields[3], &turn) || turn < 0)
                bad_row(ledger_path, lineno, "REPAY");
            (void)turn;    /* repays subtract in full (see header) */
            int idx = unit_find_or_add(fields[1]);
            units[idx].repay_sum += amt;
        }
        /* SEAT, MOVE, INCOME, TRADE, etc. carry no bank state here. */
    }
    fclose(f);

    /* --- common first check: NOUNIT (all verbs) --- */
    int mi = unit_find(unit_name);
    if (mi < 0 || !units[mi].has_spawn)
        return refuse("NOUNIT");
    Unit *me = &units[mi];

    /* --- derive-only verbs: NOUNIT only (dead allowed, any seat) --- */
    if (vop == V_BALANCE) {
        long long owed, invest;
        derive(me, &owed, &invest);
        int bi = first_present(banker_token);
        printf("BALANCE | %s | loan_owed=%lld | invest=%lld | banker=%s\n",
               unit_name, owed, invest,
               bi >= 0 ? units[bi].name : "none");
        return 0;
    }
    if (vop == V_BANKEROK) {
        int bi = first_present(banker_token);
        if (bi < 0)
            return refuse("NOBANKER");
        printf("OK | banker present | banker=%s\n", units[bi].name);
        return 0;
    }
    if (vop == V_MERCHANTOK) {
        int ti = first_present(merchant_token);
        if (ti < 0)
            return refuse("NOMERCHANT");
        printf("OK | merchant present | merchant=%s\n", units[ti].name);
        return 0;
    }

    /* --- acting verbs: DEAD -> NOTURN -> NOBANKER -> verb checks --- */
    if (me->dead)
        return refuse("DEAD");
    if (!have_turn || strcmp(me->seat, current_seat) != 0)
        return refuse("NOTURN");
    if (first_present(banker_token) < 0)
        return refuse("NOBANKER");

    if (vop == V_LOAN) {
        if (amount <= 0 || (long long)amount > loan_max)
            return refuse("BADAMOUNT");
        printf("OK | %s loan %d | turn=%d | rate_pct=%lld\n",
               unit_name, amount, turn_counter,
               interest_pct * (long long)me->level);
        return 0;
    }
    if (vop == V_INVEST) {
        if (amount <= 0 || (long long)amount > loan_max)
            return refuse("BADAMOUNT");
        printf("OK | %s invest %d | turn=%d | rate_pct=%lld | kind=invest\n",
               unit_name, amount, turn_counter,
               invest_pct * (long long)me->level);
        return 0;
    }
    /* V_REPAY */
    if (!has_loan_row(unit_name))
        return refuse("NOLOAN");
    if (amount <= 0)
        return refuse("BADAMOUNT");
    {
        long long owed, invest;
        derive(me, &owed, &invest);
        (void)invest;       /* separate bucket, never repaid here */
        if ((long long)amount > owed) {
            printf("REFUSE | OVERPAY | owed=%lld\n", owed);
            return 3;
        }
        printf("OK | %s repays %d | owed_after=%lld\n",
               unit_name, amount, owed - amount);
        return 0;
    }
}
