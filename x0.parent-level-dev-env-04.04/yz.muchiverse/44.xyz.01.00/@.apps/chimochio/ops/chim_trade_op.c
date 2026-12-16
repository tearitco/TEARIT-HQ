/*
 * chim_trade_op -- Chimochio trade & economy (catalogue section 3):
 * offer / accept / execute trades between seats, derived holdings.
 *
 * Usage: chim_trade_op <rules.pdl> <ledger.pdl> <verb> [args]
 *   offer    <trade-id> <from-seat> <give-spec> <want-spec>
 *   accept   <trade-id> <seat>
 *   execute  <trade-id>
 *   holdings <seat>
 *
 * A leg spec is <kind>:<id>:<qty> with kind in {unit,item,pts}.
 *   unit  give-id is a unit name; qty must be 1.
 *   pts   id is a free label (fixture convention: "gold"); qty points.
 *   item  id is a free label; qty abstract units (see v1 note below).
 * Example: offer t1 P1 unit:u1:1 pts:gold:5
 *
 * Appended ledger rows (only after validation; one single-line write):
 *   OFFER  | <trade-id> | from <seat> | gives | <give-spec> | wants | <want-spec>
 *   ACCEPT | <trade-id> | <seat>
 *   TRADE  | <trade-id> | <from> | <to> | gave <give-spec> got <want-spec> | fee | <fee>
 * Prints on success: "OFFERED | <id>" / "ACCEPTED | <id>" /
 * "TRADED | <id> | <from> -> <to>", exit 0.
 *
 * RULE row (single authority for the fee, exact form):
 *   RULE | trade_fee | all | <n>          (n >= 0; first such row wins;
 *                                          other scopes are ignored)
 * The fee is charged to the offerer (the "giver" of the give leg) at
 * execute time, on top of the legs: derived pts[from] -= fee. A missing
 * trade_fee row is NORULE at execute (never a silent default 0).
 *
 * merchant patch:
 * Merchant-alive gate (backlog item 1): offer AND execute refuse
 * "REFUSE | NOMERCHANT" when no living merchant-token unit of the
 * OFFERING seat exists. Token: "RULE | merchant_token | <tok>"
 * (first-match wins, default "merchant"; every merchant_token row is
 * validated, a malformed one is exit 2). Case-insensitive substring
 * on the unit id; unit must be SPAWNed and not a CAPTURE target.
 * Seat = the unit's SPAWN seat (fields[2] of SPAWN, kept separately
 * from the TRADE-derived owner) compared to the offering seat: the
 * offer arg <from-seat> for offer, the OFFER row's "from <seat>" for
 * execute. Position: LAST check, after all existing checks (offer:
 * BADLEG->DUP->DEAD->NOTOWN->NOMERCHANT; execute: NOID->DUP->
 * NOACCEPT->SELF->NORULE->DEAD->NOTOWN->NOMERCHANT).
 * end merchant patch:
 *
 * Derived holdings (replay of the ledger in file order, no state file):
 *   points per seat = sum of INCOME totals for that seat, plus/minus
 *     TRADE legs (give leg moves from->to, want leg moves to->from;
 *     pts legs move qty points, unit/item legs move no points), minus
 *     the TRADE fee charged to its <from> seat.
 *   unit owner = seat of the last TRADE leg giving that unit (give leg
 *     -> to-seat, want leg -> from-seat), else its SPAWN seat.
 *   dead units = units named as CAPTURE target (field 4), as in
 *     chim_capture_op.c.
 * INCOME row: INCOME | P<n> | <turn> | base | <n> | territory | <n> | total | <n>
 *   (adds the total field).
 * STRONG v1: a unit leg is legal only if the giving seat currently owns
 * the unit (derived) and the unit is not dead; a pts leg only if the
 * giving seat's derived points cover qty (for the give leg at execute,
 * qty + fee). Item legs have no derived inventory in v1 (no item
 * source row exists), so they are syntax-checked only -- documented
 * here so a later item inventory can be added without changing legs.
 * holdings prints "HOLDINGS | <seat> | pts=<n> | units=<list|->" with
 * owned, non-dead, SPAWNed units in SPAWN order. Unknown seat: pts=0,
 * units=-. holdings appends nothing and needs no trade_fee row.
 *
 * Refusals (stdout "REFUSE | <CODE>", exit 3, NOTHING appended):
 *   NOID     offer id unknown (accept/execute)
 *   DUP      offer id already exists; accept twice; execute twice
 *   SELF     accept by the offerer (also: execute of a hand-written
 *            ACCEPT by the offerer)
 *   NORULE   no "RULE | trade_fee | all | <n>" row (execute only; the
 *            fee is charged at execute, offers do not need it yet)
 *   NOTOWN   giver does not own the unit / insufficient points
 *   NOMERCHANT merchant patch: no living merchant-token unit
 *            of the offering seat (offer and execute, last check)
 *            end merchant patch:
 *   DEAD     a unit leg names a CAPTUREd (dead) unit
 *   BADLEG   malformed kind/qty (unknown kind, qty not a positive int,
 *            unit qty != 1, empty id, extra ':')
 *   NOACCEPT execute without a prior ACCEPT by the counterparty
 * Check order (first failure wins; leg syntax always first):
 *   offer:   BADLEG -> DUP -> DEAD -> NOTOWN (give leg vs offerer;
 *            DEAD also covers a dead unit in the want leg)
 *            -> NOMERCHANT merchant patch: last
 *   accept:  NOID -> SELF -> DUP   (SELF before DUP: accepting your
 *            own already-executed offer reports SELF, fixture case d)
 *   execute: NOID -> DUP -> NOACCEPT -> SELF -> NORULE -> DEAD ->
 *            NOTOWN (give leg vs offerer incl. fee cover, then want
 *            leg vs acceptor) -> NOMERCHANT merchant patch: last
 * Usage / file / malformed-ledger-row errors: stderr, exit 2.
 *
 * Parsing style copied from @.apps/chimochio/ops/chim_capture_op.c
 * (trim / split_fields on '|' / parse_int / parse_pair / first-match
 * RULE lookup / refuse() / die2() exit-2 errors) and the single-line
 * append_line() from chim_play_op.c.
 */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <limits.h>

#define LINE_CAP 8192
#define NAME_CAP 64
#define SPEC_CAP 256
#define MAX_FIELDS 16

typedef struct {
    char kind[32];              /* "unit" | "item" | "pts" */
    char id[NAME_CAP];
    int qty;
    char raw[SPEC_CAP];         /* spec exactly as written */
} Leg;

typedef struct {
    char name[NAME_CAP];        /* seat, e.g. "P1" */
    long long pts;
} SeatPts;

typedef struct {
    char name[NAME_CAP];        /* unit name */
    char owner[NAME_CAP];       /* derived owner seat */
    /* merchant patch: SPAWN seat (never rewritten by TRADE legs) */
    char spawn_seat[NAME_CAP];
    /* end merchant patch */
    int has_spawn;
} Unit;

typedef struct {
    char id[NAME_CAP];
    char from[NAME_CAP];
    Leg give;
    Leg want;
} Offer;

typedef struct {
    char tid[NAME_CAP];
    char seat[NAME_CAP];
} AcceptRec;

typedef struct {
    char tid[NAME_CAP];
    char from[NAME_CAP];
    char to[NAME_CAP];
    Leg give;
    Leg want;
    long long fee;
} TradeRec;

static void die2(const char *path, const char *msg)
{
    fprintf(stderr, "chim_trade_op: %s: %s\n", path, msg);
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

/* Trim leading/trailing blanks in place; return pointer to trimmed start. */
static char *trim(char *s)
{
    while (*s && isspace((unsigned char)*s))
        s++;
    size_t len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1]))
        s[--len] = '\0';
    return s;
}

/* Split a line on '|' in place; trim each field. Returns field count. */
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

/* Strict whole-string int parse. Returns 1 on success. */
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

/* Parse "<x>,<y>" (the <x0>,<y0> ledger form, as in chim_capture_op.c). */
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

/* Append one line as a single write: open append, write, close. */
static void append_line(const char *ledger_path, const char *line)
{
    FILE *f = fopen(ledger_path, "a");
    if (!f)
        die2(ledger_path, strerror(errno));
    size_t len = strlen(line);
    if (fwrite(line, 1, len, f) != len) {
        int e = errno;
        fclose(f);
        die2(ledger_path, strerror(e));
    }
    if (fclose(f) != 0)
        die2(ledger_path, strerror(errno));
}

/* "<kind>:<id>:<qty>", kind in {unit,item,pts}, qty a positive int,
 * unit qty exactly 1, no blanks, exactly two ':'. Returns 1 on success. */
static int parse_leg(const char *s, Leg *out)
{
    memset(out, 0, sizeof *out);
    if (!s || !*s || strlen(s) >= SPEC_CAP)
        return 0;
    for (const char *p = s; *p; p++)
        if (isspace((unsigned char)*p))
            return 0;
    const char *c1 = strchr(s, ':');
    if (!c1 || c1 == s)
        return 0;
    const char *c2 = strchr(c1 + 1, ':');
    if (!c2 || c2 == c1 + 1 || strchr(c2 + 1, ':') != NULL)
        return 0;
    size_t klen = (size_t)(c1 - s);
    size_t ilen = (size_t)(c2 - (c1 + 1));
    if (klen >= sizeof out->kind || ilen == 0 || ilen >= sizeof out->id)
        return 0;
    memcpy(out->kind, s, klen);
    out->kind[klen] = '\0';
    memcpy(out->id, c1 + 1, ilen);
    out->id[ilen] = '\0';
    if (strcmp(out->kind, "unit") != 0 && strcmp(out->kind, "item") != 0 &&
        strcmp(out->kind, "pts") != 0)
        return 0;
    int qty;
    if (!parse_int(c2 + 1, &qty) || qty <= 0)
        return 0;
    if (strcmp(out->kind, "unit") == 0 && qty != 1)
        return 0;
    out->qty = qty;
    snprintf(out->raw, sizeof out->raw, "%s", s);
    return 1;
}

/* --- derived-state containers --- */

static SeatPts *seats = NULL;
static size_t nseats = 0, seatcap = 0;
static Unit *units = NULL;
static size_t nunits = 0, unitcap = 0;
static char (*dead)[NAME_CAP] = NULL;
static size_t ndead = 0, deadcap = 0;
static Offer *offers = NULL;
static size_t noffers = 0, offercap = 0;
static AcceptRec *accepts = NULL;
static size_t naccepts = 0, acceptcap = 0;
static TradeRec *trades = NULL;
static size_t ntrades = 0, tradecap = 0;

static int seat_index(const char *name)
{
    for (size_t i = 0; i < nseats; i++)
        if (strcmp(seats[i].name, name) == 0)
            return (int)i;
    return -1;
}

static int seat_find_or_add(const char *name)
{
    int idx = seat_index(name);
    if (idx >= 0)
        return idx;
    if (nseats == seatcap) {
        seatcap = seatcap ? seatcap * 2 : 16;
        seats = xrealloc(seats, seatcap * sizeof *seats, "ledger");
    }
    memset(&seats[nseats], 0, sizeof seats[nseats]);
    snprintf(seats[nseats].name, sizeof seats[nseats].name, "%s", name);
    return (int)(nseats++);
}

static long long seat_pts(const char *name)
{
    int idx = seat_index(name);
    return idx >= 0 ? seats[idx].pts : 0;
}

static int unit_find(const char *name)
{
    for (size_t i = 0; i < nunits; i++)
        if (strcmp(units[i].name, name) == 0)
            return (int)i;
    return -1;
}

static int unit_find_or_add(const char *name)
{
    int idx = unit_find(name);
    if (idx >= 0)
        return idx;
    if (nunits == unitcap) {
        unitcap = unitcap ? unitcap * 2 : 16;
        units = xrealloc(units, unitcap * sizeof *units, "ledger");
    }
    memset(&units[nunits], 0, sizeof units[nunits]);
    snprintf(units[nunits].name, sizeof units[nunits].name, "%s", name);
    return (int)(nunits++);
}

/* Un-dead: drop every list entry named <name> (REVIVE row). A later
 * CAPTURE appends it again, so file order still decides. */
static void dead_clear(char (*dead)[NAME_CAP], size_t *ndead, const char *name)
{
    size_t w = 0;
    for (size_t i = 0; i < *ndead; i++) {
        if (strcmp(dead[i], name) == 0)
            continue;
        if (w != i)
            memcpy(dead[w], dead[i], NAME_CAP);
        w++;
    }
    *ndead = w;
}

static int unit_is_dead(const char *name)
{
    for (size_t i = 0; i < ndead; i++)
        if (strcmp(dead[i], name) == 0)
            return 1;
    return 0;
}

/* merchant patch: case-insensitive substring + living merchant of a seat */
static char merchant_token_buf[NAME_CAP] = "merchant";
static int merchant_alive_for_seat(const char *seat)
{
    const char *needle = merchant_token_buf;
    size_t nlen = strlen(needle);
    for (size_t i = 0; i < nunits; i++) {
        if (!units[i].has_spawn || unit_is_dead(units[i].name))
            continue;
        if (strcmp(units[i].spawn_seat, seat) != 0)
            continue;
        if (nlen == 0)
            return 1;
        for (const char *p = units[i].name; *p; p++) {
            size_t j = 0;
            while (needle[j] && p[j] &&
                   tolower((unsigned char)p[j]) ==
                   tolower((unsigned char)needle[j]))
                j++;
            if (j == nlen)
                return 1;
        }
    }
    return 0;
}
/* end merchant patch */

/* Giver owns this unit leg? (SPAWNed and derived owner == giver seat.) */
static int owns_unit(const char *seat, const char *unit)
{
    int idx = unit_find(unit);
    return idx >= 0 && units[idx].has_spawn &&
           strcmp(units[idx].owner, seat) == 0;
}

static int offer_find(const char *tid)
{
    for (size_t i = 0; i < noffers; i++)
        if (strcmp(offers[i].id, tid) == 0)
            return (int)i;
    return -1;
}

static int accept_find(const char *tid)
{
    for (size_t i = 0; i < naccepts; i++)
        if (strcmp(accepts[i].tid, tid) == 0)
            return (int)i;
    return -1;
}

static int trade_find(const char *tid)
{
    for (size_t i = 0; i < ntrades; i++)
        if (strcmp(trades[i].tid, tid) == 0)
            return (int)i;
    return -1;
}

/* Move one leg from seat `a` to seat `b` in the derived state. */
static void apply_leg(const char *a, const char *b, const Leg *leg)
{
    if (strcmp(leg->kind, "pts") == 0) {
        seats[seat_find_or_add(a)].pts -= leg->qty;
        seats[seat_find_or_add(b)].pts += leg->qty;
    } else if (strcmp(leg->kind, "unit") == 0) {
        int idx = unit_find_or_add(leg->id);
        snprintf(units[idx].owner, sizeof units[idx].owner, "%s", b);
    }
    /* item legs: no derived inventory in v1 (see header). */
}

/* NOTOWN check for one leg given by `giver`; fee_cover adds the fee the
 * giver must also cover (give leg at execute). Returns 1 if satisfied. */
static int leg_satisfied(const char *giver, const Leg *leg, long long fee_cover)
{
    if (strcmp(leg->kind, "unit") == 0)
        return owns_unit(giver, leg->id);
    if (strcmp(leg->kind, "pts") == 0)
        return seat_pts(giver) >= (long long)leg->qty + fee_cover;
    return 1; /* item: no derived inventory in v1 */
}

static int leg_is_dead_unit(const Leg *leg)
{
    return strcmp(leg->kind, "unit") == 0 && unit_is_dead(leg->id);
}

int main(int argc, char **argv)
{
    if (argc < 4) {
        fprintf(stderr,
                "usage: chim_trade_op <rules.pdl> <ledger.pdl> <verb> [args]\n"
                "  offer    <trade-id> <from-seat> <give-spec> <want-spec>\n"
                "  accept   <trade-id> <seat>\n"
                "  execute  <trade-id>\n"
                "  holdings <seat>\n");
        return 2;
    }
    const char *rules_path = argv[1];
    const char *ledger_path = argv[2];
    const char *verb = argv[3];

    enum { V_OFFER, V_ACCEPT, V_EXECUTE, V_HOLDINGS } vop;
    if (strcmp(verb, "offer") == 0) {
        if (argc != 8) {
            fprintf(stderr, "usage: chim_trade_op <rules.pdl> <ledger.pdl> "
                            "offer <trade-id> <from-seat> <give-spec> <want-spec>\n");
            return 2;
        }
        vop = V_OFFER;
    } else if (strcmp(verb, "accept") == 0) {
        if (argc != 6) {
            fprintf(stderr, "usage: chim_trade_op <rules.pdl> <ledger.pdl> "
                            "accept <trade-id> <seat>\n");
            return 2;
        }
        vop = V_ACCEPT;
    } else if (strcmp(verb, "execute") == 0) {
        if (argc != 5) {
            fprintf(stderr, "usage: chim_trade_op <rules.pdl> <ledger.pdl> "
                            "execute <trade-id>\n");
            return 2;
        }
        vop = V_EXECUTE;
    } else if (strcmp(verb, "holdings") == 0) {
        if (argc != 5) {
            fprintf(stderr, "usage: chim_trade_op <rules.pdl> <ledger.pdl> "
                            "holdings <seat>\n");
            return 2;
        }
        vop = V_HOLDINGS;
    } else {
        fprintf(stderr, "chim_trade_op: unknown verb '%s'\n", verb);
        return 2;
    }

    char line[LINE_CAP];

    /* --- rules.pdl: first "RULE | trade_fee | all | <n>" row wins --- */
    int have_fee = 0;
    long long fee_value = 0;
    /* merchant patch: first merchant_token wins; every such row validated */
    int have_merchant_tok = 0;
    /* end merchant patch */
    FILE *f = open_path(rules_path);
    long lineno = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        char *t = trim(line);
        if (*t == '\0' || *t == '#')
            continue;
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        if (nf < 1 || strcmp(fields[0], "RULE") != 0)
            continue;
        if (nf == 4 && strcmp(fields[1], "trade_fee") == 0 &&
            strcmp(fields[2], "all") == 0 && !have_fee) {
            int v;
            if (!parse_int(fields[3], &v) || v < 0) {
                fprintf(stderr, "%s:%ld: bad trade_fee value '%s'\n",
                        rules_path, lineno, fields[3]);
                return 2;
            }
            fee_value = v;
            have_fee = 1;
        }
        /* merchant patch */
        if (nf >= 2 && strcmp(fields[1], "merchant_token") == 0) {
            if (nf != 3 || !*fields[2] ||
                strlen(fields[2]) >= NAME_CAP) {
                fprintf(stderr, "%s:%ld: bad merchant_token RULE\n",
                        rules_path, lineno);
                return 2;
            }
            if (!have_merchant_tok) {
                snprintf(merchant_token_buf,
                         sizeof merchant_token_buf, "%s", fields[2]);
                have_merchant_tok = 1;
            }
        }
        /* end merchant patch */
    }
    fclose(f);

    /* --- ledger.pdl: replay SPAWN/INCOME/CAPTURE/OFFER/ACCEPT/TRADE
     *     in file order to derive points, unit owners, dead units --- */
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
        if (strcmp(fields[0], "SEAT") == 0) {
            if (nf < 2) {
                fprintf(stderr, "%s:%ld: bad SEAT row\n", ledger_path, lineno);
                return 2;
            }
            seat_find_or_add(fields[1]);
        } else if (strcmp(fields[0], "SPAWN") == 0) {
            int sx, sy;
            if (nf < 7 || !parse_int(fields[5], &sx) ||
                !parse_int(fields[6], &sy)) {
                fprintf(stderr, "%s:%ld: bad SPAWN row\n",
                        ledger_path, lineno);
                return 2;
            }
            (void)sx; (void)sy;
            int idx = unit_find_or_add(fields[1]);
            snprintf(units[idx].owner, sizeof units[idx].owner, "%s", fields[2]);
            /* merchant patch */
            snprintf(units[idx].spawn_seat,
                     sizeof units[idx].spawn_seat, "%s", fields[2]);
            /* end merchant patch */
            units[idx].has_spawn = 1;
            seat_find_or_add(fields[2]);
        } else if (strcmp(fields[0], "INCOME") == 0) {
            int base, terr, total;
            if (nf < 9 || strcmp(fields[3], "base") != 0 ||
                strcmp(fields[5], "territory") != 0 ||
                strcmp(fields[7], "total") != 0 ||
                !parse_int(fields[4], &base) || !parse_int(fields[6], &terr) ||
                !parse_int(fields[8], &total)) {
                fprintf(stderr, "%s:%ld: bad INCOME row\n",
                        ledger_path, lineno);
                return 2;
            }
            (void)base; (void)terr;
            seats[seat_find_or_add(fields[1])].pts += total;
        } else if (strcmp(fields[0], "CAPTURE") == 0) {
            int cx, cy;
            if (nf < 5 || !parse_pair(fields[4], &cx, &cy)) {
                fprintf(stderr, "%s:%ld: bad CAPTURE row\n",
                        ledger_path, lineno);
                return 2;
            }
            (void)cx; (void)cy;
            if (ndead == deadcap) {
                deadcap = deadcap ? deadcap * 2 : 16;
                dead = xrealloc(dead, deadcap * sizeof *dead, ledger_path);
            }
            snprintf(dead[ndead], sizeof dead[ndead], "%s", fields[3]);
            ndead++;
        } else if (strcmp(fields[0], "REVIVE") == 0) {
            /* REVIVE | <target> | by | <unit>: un-dead the target (CAPTURE
             * after REVIVE makes it dead again, file order). */
            if (nf != 4 || strcmp(fields[2], "by") != 0 ||
                !*fields[1] || !*fields[3]) {
                fprintf(stderr, "%s:%ld: bad REVIVE row\n",
                        ledger_path, lineno);
                return 2;
            }
            dead_clear(dead, &ndead, fields[1]);
        } else if (strcmp(fields[0], "OFFER") == 0) {
            Leg give, want;
            if (nf < 7 || strncmp(fields[2], "from ", 5) != 0 ||
                strcmp(fields[3], "gives") != 0 ||
                strcmp(fields[5], "wants") != 0 ||
                !parse_leg(fields[4], &give) || !parse_leg(fields[6], &want)) {
                fprintf(stderr, "%s:%ld: bad OFFER row\n",
                        ledger_path, lineno);
                return 2;
            }
            if (noffers == offercap) {
                offercap = offercap ? offercap * 2 : 16;
                offers = xrealloc(offers, offercap * sizeof *offers,
                                  ledger_path);
            }
            Offer *o = &offers[noffers++];
            memset(o, 0, sizeof *o);
            snprintf(o->id, sizeof o->id, "%s", fields[1]);
            snprintf(o->from, sizeof o->from, "%s", fields[2] + 5);
            o->give = give;
            o->want = want;
        } else if (strcmp(fields[0], "ACCEPT") == 0) {
            if (nf < 3) {
                fprintf(stderr, "%s:%ld: bad ACCEPT row\n",
                        ledger_path, lineno);
                return 2;
            }
            if (naccepts == acceptcap) {
                acceptcap = acceptcap ? acceptcap * 2 : 16;
                accepts = xrealloc(accepts, acceptcap * sizeof *accepts,
                                   ledger_path);
            }
            snprintf(accepts[naccepts].tid, sizeof accepts[naccepts].tid,
                     "%s", fields[1]);
            snprintf(accepts[naccepts].seat, sizeof accepts[naccepts].seat,
                     "%s", fields[2]);
            naccepts++;
        } else if (strcmp(fields[0], "TRADE") == 0) {
            int fee_int;
            if (nf < 7 || strcmp(fields[5], "fee") != 0 ||
                !parse_int(fields[6], &fee_int) || fee_int < 0) {
                fprintf(stderr, "%s:%ld: bad TRADE row\n",
                        ledger_path, lineno);
                return 2;
            }
            /* legs field: "gave <give-spec> got <want-spec>" */
            char legs_copy[LINE_CAP];
            snprintf(legs_copy, sizeof legs_copy, "%s", fields[4]);
            char *toks[4];
            int ntok = 0;
            char *save = NULL;
            char *tok = strtok_r(legs_copy, " \t", &save);
            while (tok && ntok < 4) {
                toks[ntok++] = tok;
                tok = strtok_r(NULL, " \t", &save);
            }
            Leg give, want;
            if (ntok != 4 || strcmp(toks[0], "gave") != 0 ||
                strcmp(toks[2], "got") != 0 ||
                !parse_leg(toks[1], &give) || !parse_leg(toks[3], &want)) {
                fprintf(stderr, "%s:%ld: bad TRADE legs '%s'\n",
                        ledger_path, lineno, fields[4]);
                return 2;
            }
            if (ntrades == tradecap) {
                tradecap = tradecap ? tradecap * 2 : 16;
                trades = xrealloc(trades, tradecap * sizeof *trades,
                                  ledger_path);
            }
            TradeRec *tr = &trades[ntrades++];
            memset(tr, 0, sizeof *tr);
            snprintf(tr->tid, sizeof tr->tid, "%s", fields[1]);
            snprintf(tr->from, sizeof tr->from, "%s", fields[2]);
            snprintf(tr->to, sizeof tr->to, "%s", fields[3]);
            tr->give = give;
            tr->want = want;
            tr->fee = fee_int;
            /* derived holdings: give leg from->to, want leg to->from,
             * fee charged to the offerer (<from>). */
            apply_leg(tr->from, tr->to, &tr->give);
            apply_leg(tr->to, tr->from, &tr->want);
            seats[seat_find_or_add(tr->from)].pts -= tr->fee;
        }
        /* other row kinds carry no trade state */
    }
    fclose(f);

    /* --- verbs --- */
    char row[LINE_CAP];

    if (vop == V_HOLDINGS) {
        const char *seat = argv[4];
        char list[LINE_CAP];
        size_t used = 0;
        list[0] = '\0';
        for (size_t i = 0; i < nunits; i++) {
            if (!units[i].has_spawn ||
                strcmp(units[i].owner, seat) != 0 ||
                unit_is_dead(units[i].name))
                continue;
            int w = snprintf(list + used, sizeof list - used, "%s%s",
                             used ? "," : "", units[i].name);
            if (w < 0 || (size_t)w >= sizeof list - used)
                die2("holdings", "unit list too long");
            used += (size_t)w;
        }
        printf("HOLDINGS | %s | pts=%lld | units=%s\n", seat,
               seat_pts(seat), used ? list : "-");
        return 0;
    }

    if (vop == V_OFFER) {
        const char *tid = argv[4];
        const char *from = argv[5];
        Leg give, want;
        if (!parse_leg(argv[6], &give) || !parse_leg(argv[7], &want))
            return refuse("BADLEG");
        if (offer_find(tid) >= 0)
            return refuse("DUP");
        if (leg_is_dead_unit(&give) || leg_is_dead_unit(&want))
            return refuse("DEAD");
        if (!leg_satisfied(from, &give, 0))
            return refuse("NOTOWN");
        /* merchant patch: last check, offerer seat from arg */
        if (!merchant_alive_for_seat(from))
            return refuse("NOMERCHANT");
        /* end merchant patch */
        snprintf(row, sizeof row,
                 "OFFER | %s | from %s | gives | %s | wants | %s\n",
                 tid, from, give.raw, want.raw);
        append_line(ledger_path, row);
        printf("OFFERED | %s\n", tid);
        return 0;
    }

    if (vop == V_ACCEPT) {
        const char *tid = argv[4];
        const char *seat = argv[5];
        int oi = offer_find(tid);
        if (oi < 0)
            return refuse("NOID");
        if (strcmp(seat, offers[oi].from) == 0)
            return refuse("SELF");
        if (accept_find(tid) >= 0 || trade_find(tid) >= 0)
            return refuse("DUP");
        snprintf(row, sizeof row, "ACCEPT | %s | %s\n", tid, seat);
        append_line(ledger_path, row);
        printf("ACCEPTED | %s\n", tid);
        return 0;
    }

    /* V_EXECUTE */
    {
        const char *tid = argv[4];
        int oi = offer_find(tid);
        if (oi < 0)
            return refuse("NOID");
        if (trade_find(tid) >= 0)
            return refuse("DUP");
        int ai = accept_find(tid);
        if (ai < 0)
            return refuse("NOACCEPT");
        Offer *o = &offers[oi];
        const char *to = accepts[ai].seat;
        if (strcmp(to, o->from) == 0)
            return refuse("SELF");
        if (!have_fee)
            return refuse("NORULE");
        if (leg_is_dead_unit(&o->give) || leg_is_dead_unit(&o->want))
            return refuse("DEAD");
        if (!leg_satisfied(o->from, &o->give, fee_value) ||
            !leg_satisfied(to, &o->want, 0))
            return refuse("NOTOWN");
        /* merchant patch: last check, offerer seat from OFFER row */
        if (!merchant_alive_for_seat(o->from))
            return refuse("NOMERCHANT");
        /* end merchant patch */
        snprintf(row, sizeof row,
                 "TRADE | %s | %s | %s | gave %s got %s | fee | %lld\n",
                 tid, o->from, to, o->give.raw, o->want.raw, fee_value);
        append_line(ledger_path, row);
        printf("TRADED | %s | %s -> %s\n", tid, o->from, to);
        return 0;
    }
}
