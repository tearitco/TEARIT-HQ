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
 *   tax        <unit>                  (banker2 patch)
 *   loanto     <unit> <opp-unit> <amount>  (banker2 patch)
 *   withdraw   <unit> <amount>         (banker2 patch)
 *
 * VALIDATE / DERIVE ONLY: this op appends NOTHING to any file. On an
 * acting-verb OK the CALLER appends the matching row through its
 * event page / driver:
 *   LOAN  | <unit> | <amount> | <turn=counter> | loan
 *   LOAN  | <unit> | <amount> | <turn=counter> | invest
 *   REPAY | <unit> | <amount> | <turn=counter>
 * banker2 patch caller rows:
 *   TAX     | <unit> | <amt> | <counter>
 *   LOANTO  | <lender> | <borrower> | <amt> | <counter>
 *   WITHDRAW| <unit> | <amt> | <counter>
 *   (WITHDRAW clean form adopted; backlog replica form was
 *    "WITHDRAW | <unit> <amt> | turn=<counter>" -- documented
 *    deviation: field2 carries a space-valued composite there,
 *    clean split chosen here.)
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
 *   RULE | banker_tax     | <n>     (banker2 patch; tax amount,
 *                                    n>=0; default 0 if absent --
 *                                    backlog source amount 15000 is
 *                                    a RULE row to add in data, not
 *                                    a compiled default; first wins,
 *                                    every matching row validated,
 *                                    malformed = exit 2)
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
 *   TAX     | <unit> | <amt> | <turn>          (banker2 patch)
 *   WITHDRAW| <unit> | <amt> | <turn>          (banker2 patch)
 *   LOANTO  | <lender> | <borrower> | <amt> | <turn> (banker2 patch)
 *   Malformed SPAWN/TURN/CAPTURE/LEVEL/LOAN/REPAY rows: stderr, exit 2
 *   (LOAN: principal must be a positive int, turn a non-negative int,
 *   kind exactly "loan" or "invest"; REPAY amount positive int).
 *   banker2 patch malformed = exit 2: TAX amt non-negative int and
 *   turn non-negative int (0 allowed: default banker_tax=0 rows);
 *   WITHDRAW amt positive int, turn non-negative; LOANTO amt
 *   positive int, turn non-negative, lender/borrower nonempty.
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
 *     NOLOAN. (banker2 patch: withdrawal now modelled, see below.)
 *   - Future-dated LOAN rows (turn > counter) accrue 0 interest.
 * banker2 patch derivation extensions:
 *   - tax_paid = sum of TAX amt for U (balance token tax_paid=<sum>).
 *   - loan_owed also includes, per LOANTO row where borrower==U:
 *     principal + floor(principal*interest_pct*borrower_level*
 *     elapsed/100)  (interest by BORROWER level, elapsed from its
 *     turn to counter; REPAY sums subtract from the total as before).
 *   - lent_out (lender balance token) = sum over LOANTO rows where
 *     lender==U of principal+interest computed exactly as the
 *     borrower's owed term above (borrower level), so lent_out
 *     mirrors the borrower's LOANTO owed portion.
 *   - invest bucket nets WITHDRAW sums: invest_derived = (invest
 *     LOAN principals+interest) - sum(WITHDRAW amt for U). Like
 *     REPAY, WITHDRAW does not reduce the interest base. No clamp:
 *     hand-written WITHDRAW rows above the bucket make it negative.
 *   - Balance line gains appended tokens tax_paid=<sum> and
 *     lent_out=<sum> after banker=<id|none>; existing tokens are
 *     prefix-stable (legacy ledgers without new rows print
 *     tax_paid=0 | lent_out=0 appended).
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
 *   banker2 patch additions:
 *   tax:    (common acting order) -> TAXED (a TAX row for the unit
 *           with turn == current counter)
 *   loanto: NOUNIT(lender) -> NOUNIT(borrower) -> DEAD(lender) ->
 *           DEAD(borrower) -> NOTURN(lender seat is current) ->
 *           NOBANKER -> BADAMOUNT (<=0 or >loan_max)
 *   withdraw: NOINVEST (derived invest bucket <=0) -> BADAMOUNT
 *           (<=0) -> OVERDRAW | have=<derived invest>
 *           (amount > derived invest; documented format)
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
 *   OK | <unit> tax <amt> | turn=<counter>        (banker2 patch)
 *   OK | <lender> loans <amt> to <borrower> | turn=<counter> |
 *      rate_pct=<interest_pct*lender_level>       (banker2 patch;
 *      OK-line rate uses LENDER level per spec, derivation of the
 *      borrower's owed uses BORROWER level -- documented asymmetry)
 *   OK | <unit> withdraws <amt> | invest_after=<n> (banker2 patch)
 *   BALANCE gains: | tax_paid=<sum> | lent_out=<sum> (banker2 patch)
 *
 * NOT MODELLED (phase 2): item-holding, per-seat wallets (this op is
 * per-UNIT, matching EV97 pieces-hold-own-money). Tax, loan-to-
 * opponent and invest withdrawal are modelled by banker2 patch.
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

/* banker2 patch: TAX / WITHDRAW / LOANTO records */
typedef struct {
    char unit[NAME_CAP];
    long long amt;
    int turn;
} AmtRec;

typedef struct {
    char lender[NAME_CAP];
    char borrower[NAME_CAP];
    long long principal;
    int turn;
} LoanToRec;
/* end banker2 patch */

static Unit *units = NULL;
static size_t nunits = 0, unitcap = 0;
static MoneyRec *money = NULL;
static size_t nmoney = 0, moneycap = 0;
/* banker2 patch */
static AmtRec *taxrecs = NULL;
static size_t ntaxrecs = 0, taxcap = 0;
static AmtRec *withdrawrecs = NULL;
static size_t nwithdrawrecs = 0, withdrawcap = 0;
static LoanToRec *loantorecs = NULL;
static size_t nloantorecs = 0, loantocap = 0;
/* end banker2 patch */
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
/* banker2 patch */
static long long banker_tax = 0;  /* absent RULE = 0 (documented) */
/* end banker2 patch */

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
    /* banker2 patch: LOANTO owed (borrower level) + WITHDRAW net */
    for (size_t i = 0; i < nloantorecs; i++) {
        if (strcmp(loantorecs[i].borrower, u->name) != 0)
            continue;
        long long elapsed = (long long)turn_counter -
                            loantorecs[i].turn;
        if (elapsed < 0)
            elapsed = 0;
        long long interest = floor_div100(loantorecs[i].principal *
            interest_pct * (long long)u->level * elapsed);
        owed += loantorecs[i].principal + interest;
    }
    for (size_t i = 0; i < nwithdrawrecs; i++)
        if (strcmp(withdrawrecs[i].unit, u->name) == 0)
            invest -= withdrawrecs[i].amt;
    /* end banker2 patch */
    *owed_out = owed;
    *invest_out = invest;
}

/* banker2 patch helpers */
static long long tax_paid_sum(const char *name)
{
    long long s = 0;
    for (size_t i = 0; i < ntaxrecs; i++)
        if (strcmp(taxrecs[i].unit, name) == 0)
            s += taxrecs[i].amt;
    return s;
}

static int taxed_this_counter(const char *name)
{
    for (size_t i = 0; i < ntaxrecs; i++)
        if (strcmp(taxrecs[i].unit, name) == 0 &&
            taxrecs[i].turn == turn_counter)
            return 1;
    return 0;
}

static long long lent_out_sum(const char *lender)
{
    long long s = 0;
    for (size_t i = 0; i < nloantorecs; i++) {
        if (strcmp(loantorecs[i].lender, lender) != 0)
            continue;
        int bi = unit_find(loantorecs[i].borrower);
        long long blv = bi >= 0 ? (long long)units[bi].level : 1;
        long long elapsed = (long long)turn_counter -
                            loantorecs[i].turn;
        if (elapsed < 0)
            elapsed = 0;
        long long interest = floor_div100(loantorecs[i].principal *
            interest_pct * blv * elapsed);
        s += loantorecs[i].principal + interest;
    }
    return s;
}
/* end banker2 patch */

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
                "  balance    <unit>\n"
                "  tax        <unit>\n"
                "  loanto     <unit> <opp-unit> <amount>\n"
                "  withdraw   <unit> <amount>\n");
        return 2;
    }
    const char *rules_path = argv[1];
    const char *ledger_path = argv[2];
    const char *verb = argv[3];

    enum { V_BANKEROK, V_MERCHANTOK, V_LOAN, V_REPAY, V_INVEST,
           V_BALANCE,
           /* banker2 patch */ V_TAX, V_LOANTO, V_WITHDRAW
           /* end banker2 patch */ } vop;
    const char *unit_name = NULL;
    const char *opp_name = NULL;   /* banker2 patch: loanto borrower */
    int amount = 0;

    if (strcmp(verb, "bankerok") == 0 || strcmp(verb, "merchantok") == 0 ||
        strcmp(verb, "balance") == 0 ||
        strcmp(verb, "tax") == 0) { /* banker2 patch: tax shape */
        if (argc != 5) {
            fprintf(stderr,
                    "usage: chim_bank_op %s %s %s <unit>\n",
                    rules_path, ledger_path, verb);
            return 2;
        }
        unit_name = argv[4];
        vop = (strcmp(verb, "bankerok") == 0) ? V_BANKEROK :
              (strcmp(verb, "merchantok") == 0) ? V_MERCHANTOK :
              (strcmp(verb, "tax") == 0) ? V_TAX : /* banker2 patch */
              V_BALANCE;
    } else if (strcmp(verb, "loan") == 0 || strcmp(verb, "repay") == 0 ||
               strcmp(verb, "invest") == 0 ||
               strcmp(verb, "withdraw") == 0) { /* banker2 patch */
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
              (strcmp(verb, "repay") == 0) ? V_REPAY :
              (strcmp(verb, "withdraw") == 0) ? V_WITHDRAW : /* banker2 */
              V_INVEST;
    } else if (strcmp(verb, "loanto") == 0) { /* banker2 patch */
        if (argc != 7) {
            fprintf(stderr,
                    "usage: chim_bank_op %s %s %s <unit> <opp-unit> <amount>\n",
                    rules_path, ledger_path, verb);
            return 2;
        }
        if (!parse_int(argv[6], &amount)) {
            fprintf(stderr, "chim_bank_op: bad amount '%s'\n", argv[6]);
            return 2;
        }
        unit_name = argv[4];
        opp_name = argv[5];
        vop = V_LOANTO;
    } else {
        fprintf(stderr, "chim_bank_op: unknown verb '%s'\n", verb);
        return 2;
    }

    char line[LINE_CAP];

    /* --- rules.pdl: tokens / loan_max / pcts (first wins) --- */
    int have_banker_tok = 0, have_merchant_tok = 0, have_loan_max = 0;
    int have_interest = 0, have_invest = 0;
    int have_banker_tax = 0;   /* banker2 patch */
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
        } else if (strcmp(fields[1], "banker_tax") == 0) {
            /* banker2 patch: first wins, every row validated */
            int v;
            if (nf != 3 || !parse_int(fields[2], &v) || v < 0)
                bad_row(rules_path, lineno, "banker_tax RULE");
            if (!have_banker_tax) {
                banker_tax = v;
                have_banker_tax = 1;
            }
            /* end banker2 patch */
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
        } else if (strcmp(fields[0], "REVIVE") == 0) {
            /* REVIVE | <target> | by | <unit>: un-dead the target (CAPTURE
             * after REVIVE makes it dead again, file order). */
            if (nf != 4 || strcmp(fields[2], "by") != 0 ||
                !*fields[1] || !*fields[3])
                bad_row(ledger_path, lineno, "REVIVE");
            int idx = unit_find_or_add(fields[1]);
            units[idx].dead = 0;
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
        } else if (strcmp(fields[0], "TAX") == 0) {
            /* banker2 patch */
            int amt, turn;
            if (nf != 4 || !*fields[1] || !parse_int(fields[2], &amt) ||
                amt < 0 || !parse_int(fields[3], &turn) || turn < 0)
                bad_row(ledger_path, lineno, "TAX");
            if (ntaxrecs == taxcap) {
                taxcap = taxcap ? taxcap * 2 : 16;
                taxrecs = xrealloc(taxrecs, taxcap * sizeof *taxrecs,
                                   ledger_path);
            }
            memset(&taxrecs[ntaxrecs], 0, sizeof taxrecs[ntaxrecs]);
            snprintf(taxrecs[ntaxrecs].unit,
                     sizeof taxrecs[ntaxrecs].unit, "%s", fields[1]);
            taxrecs[ntaxrecs].amt = amt;
            taxrecs[ntaxrecs].turn = turn;
            ntaxrecs++;
            unit_find_or_add(fields[1]);
        } else if (strcmp(fields[0], "WITHDRAW") == 0) {
            int amt, turn;
            if (nf != 4 || !*fields[1] || !parse_int(fields[2], &amt) ||
                amt <= 0 || !parse_int(fields[3], &turn) || turn < 0)
                bad_row(ledger_path, lineno, "WITHDRAW");
            if (nwithdrawrecs == withdrawcap) {
                withdrawcap = withdrawcap ? withdrawcap * 2 : 16;
                withdrawrecs = xrealloc(withdrawrecs,
                    withdrawcap * sizeof *withdrawrecs, ledger_path);
            }
            memset(&withdrawrecs[nwithdrawrecs], 0,
                   sizeof withdrawrecs[nwithdrawrecs]);
            snprintf(withdrawrecs[nwithdrawrecs].unit,
                     sizeof withdrawrecs[nwithdrawrecs].unit,
                     "%s", fields[1]);
            withdrawrecs[nwithdrawrecs].amt = amt;
            withdrawrecs[nwithdrawrecs].turn = turn;
            nwithdrawrecs++;
            unit_find_or_add(fields[1]);
        } else if (strcmp(fields[0], "LOANTO") == 0) {
            int amt, turn;
            if (nf != 5 || !*fields[1] || !*fields[2] ||
                !parse_int(fields[3], &amt) || amt <= 0 ||
                !parse_int(fields[4], &turn) || turn < 0)
                bad_row(ledger_path, lineno, "LOANTO");
            if (nloantorecs == loantocap) {
                loantocap = loantocap ? loantocap * 2 : 16;
                loantorecs = xrealloc(loantorecs,
                    loantocap * sizeof *loantorecs, ledger_path);
            }
            memset(&loantorecs[nloantorecs], 0,
                   sizeof loantorecs[nloantorecs]);
            snprintf(loantorecs[nloantorecs].lender,
                     sizeof loantorecs[nloantorecs].lender,
                     "%s", fields[1]);
            snprintf(loantorecs[nloantorecs].borrower,
                     sizeof loantorecs[nloantorecs].borrower,
                     "%s", fields[2]);
            loantorecs[nloantorecs].principal = amt;
            loantorecs[nloantorecs].turn = turn;
            nloantorecs++;
            unit_find_or_add(fields[1]);
            unit_find_or_add(fields[2]);
            /* end banker2 patch */
        }
        /* SEAT, MOVE, INCOME, TRADE, etc. carry no bank state here. */
    }
    fclose(f);

    /* --- common first check: NOUNIT (all verbs) --- */
    int mi = unit_find(unit_name);
    if (mi < 0 || !units[mi].has_spawn)
        return refuse("NOUNIT");
    Unit *me = &units[mi];
    /* banker2 patch: loanto borrower NOUNIT right after lender */
    int oi_borrower = -1;
    if (vop == V_LOANTO) {
        oi_borrower = unit_find(opp_name);
        if (oi_borrower < 0 || !units[oi_borrower].has_spawn)
            return refuse("NOUNIT");
    }
    /* end banker2 patch */

    /* --- derive-only verbs: NOUNIT only (dead allowed, any seat) --- */
    if (vop == V_BALANCE) {
        long long owed, invest;
        derive(me, &owed, &invest);
        int bi = first_present(banker_token);
        /* banker2 patch: appended tokens, prefix-stable */
        printf("BALANCE | %s | loan_owed=%lld | invest=%lld | banker=%s"
               " | tax_paid=%lld | lent_out=%lld\n",
               unit_name, owed, invest,
               bi >= 0 ? units[bi].name : "none",
               tax_paid_sum(unit_name), lent_out_sum(unit_name));
        /* end banker2 patch */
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
    /* banker2 patch: borrower DEAD before NOTURN (loanto order) */
    if (vop == V_LOANTO && units[oi_borrower].dead)
        return refuse("DEAD");
    /* end banker2 patch */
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
    /* banker2 patch */
    if (vop == V_TAX) {
        if (taxed_this_counter(unit_name))
            return refuse("TAXED");
        printf("OK | %s tax %lld | turn=%d\n",
               unit_name, banker_tax, turn_counter);
        return 0;
    }
    if (vop == V_LOANTO) {
        if (amount <= 0 || (long long)amount > loan_max)
            return refuse("BADAMOUNT");
        printf("OK | %s loans %d to %s | turn=%d | rate_pct=%lld\n",
               unit_name, amount, opp_name, turn_counter,
               interest_pct * (long long)me->level);
        return 0;
    }
    if (vop == V_WITHDRAW) {
        long long owed_w, invest_w;
        derive(me, &owed_w, &invest_w);
        (void)owed_w;
        if (invest_w <= 0)
            return refuse("NOINVEST");
        if (amount <= 0)
            return refuse("BADAMOUNT");
        if ((long long)amount > invest_w) {
            printf("REFUSE | OVERDRAW | have=%lld\n", invest_w);
            return 3;
        }
        printf("OK | %s withdraws %d | invest_after=%lld\n",
               unit_name, amount, invest_w - amount);
        return 0;
    }
    /* end banker2 patch */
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
