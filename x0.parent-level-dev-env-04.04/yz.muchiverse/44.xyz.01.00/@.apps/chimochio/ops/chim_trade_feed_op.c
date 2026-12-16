/*
 * chim_trade_feed_op -- Chimochio trade-screen publisher for the EXISTING
 * deskopoly trade screen + gm control popup (no new board rows).
 *
 * This is the chim analogue of deskopoly_driver's publisher half
 * (@.apps/deskopoly/ops/deskopoly_driver.c tp_head/tp_item/tp_end,
 * tr_screen/tr_cmd/tr_open, lines ~190-260 and the tp_on= clear at :380):
 * it writes the same feed keys the board already renders
 * (@.apps/rpg-edit-hq/board/pchq-board.xhtpm rows tpa/tpg/tpr/tpb and the
 * generic game-ov popup gm_title, gmt_.. rows, gmb_.. rows), and it writes
 * NOTHING else.
 * Holdings are derived by replaying the ledger exactly like
 * chim_trade_op.c (SPAWN owners, INCOME pts, TRADE legs move pts/units,
 * CAPTUREd units are dead; item legs are INERT in v1 -- no item source row
 * exists, item legs move nothing, same gap chim_trade_op documents).
 * The publisher only READS the ledger. The one write to the ledger happens
 * inside chim_trade_op when `send` execs its `offer` verb.
 *
 * Usage: chim_trade_feed_op <verb> ...
 *   open   <ledger> <draftfile> <feedfile> <seatA> <seatB>
 *   toggle <ledger> <draftfile> <feedfile> <seatA> <seatB> <give|get> <spec>
 *   step   <ledger> <draftfile> <feedfile> <seatA> <seatB> <give|get> <delta>
 *   send   <trade_op_path|-> <ledger> <draftfile> <feedfile> <seatA> <seatB> [rules.pdl]
 *   close  <feedfile>
 *
 * Feed written by open/toggle/step (atomically: "<feedfile>.tmp.<pid>" then
 * rename(2), so the board never reads a half-written feed -- the same
 * tmp+rename shape as deskopoly_driver's publish()):
 *   tp_on=1
 *   game-ov_x=344  game-ov_y=270        (deskopoly tr_screen values)
 *   gm_on=1  gm_title=Trade <seatA> -> <seatB>
 *   gmt_<i>_text   holdings summary lines, then the draft line
 *   gmb_<i>_label/_act  "Send offer" and "Back to game" buttons
 *   gm_nt=<n> gm_nb=<n>
 *   four panes, each tp<id>_x / tp<id>_y=8 / tp<id>_title / tp<id>_n /
 *   tp<id>_<i>_label / tp<id>_<i>_act:
 *     tpa x=0   "<seatA> holds"  seatA unit rows + a "pts: <n>" row
 *     tpg x=224 "you GIVE"       pts steppers, then the give draft spec
 *     tpr x=448 "you GET"        pts steppers, then the get draft spec
 *     tpb x=672 "<seatB> holds"  seatB unit rows + a "pts: <n>" row
 *   A unit already in the give/get draft is not listed again in tpa/tpb
 *   (deskopoly's "moved" mask); it appears in tpg/tpr as
 *   "<spec> (press: back)". Zero holdings (no units and 0 pts) shows one
 *   "(nothing to trade)" row whose act is the plain word void -- deskopoly
 *   writes '<CTL>' void '<GDIR>' for that row; a bare void is fine here
 *   because every other act here is already a full command line, and void
 *   is not a program the board can exec (it does nothing), document.
 *   The pts row in tpa/tpb has act=step <side> +5 (pressing it offers 5
 *   draft points); its label is "pts: <derived pts>".
 *   Stepper rows in tpg/tpr: labels "give pts: +5 (now <draft pts>)" and
 *   "give pts: -5 (now <draft pts>)" (get likewise), act=step <side> +5/-5.
 *
 * Click acts are single-quoted command lines in the deskopoly tp_item shape
 * ('<CTL>' <cmd> '<GDIR>'), adapted to standalone argv:
 *   '<bin>' toggle '<ledger>' '<draft>' '<feed>' <seatA> <seatB> give <spec>
 *   '<bin>' step   '<ledger>' '<draft>' '<feed>' <seatA> <seatB> give +5
 * where <bin> is this binary's own path resolved from /proc/self/exe
 * (readlink), falling back to argv[0] verbatim when that fails. Paths are
 * assumed free of single quotes (true of house paths; deskopoly assumes
 * the same).
 *
 * Draft file (a PREFERENCE -- it decides nothing, the ledger is the only
 * authority; a lost draft loses only the half-typed offer, exactly like
 * deskopoly's in-process draft). One spec per side, v1:
 *   # chim_trade_feed draft v1 (PREFERENCE, never ledger)
 *   seatA=<seat>  seatB=<seat>          (informational; argv seats win)
 *   give_spec=<spec|empty>  get_spec=<spec|empty>
 *   give_pts=<n>  get_pts=<n>           (draft cash counters, min 0)
 * Written atomically (tmp+rename) by open/toggle/step. `open` starts a
 * FRESH empty draft (deskopoly tr_open clears its draft too); the seat
 * arguments are authoritative on every verb.
 *
 * Verbs:
 *   open    derive holdings(A/B), write an empty draft, publish the feed.
 *   toggle  toggling the side's current spec removes it ("press: back"),
 *           any other spec replaces it; then republish.
 *   step    draft pts for the side += delta, floored at 0 (no upper cap
 *           in v1 -- chim_trade_op refuses NOTOWN at offer time if the
 *           draft overpromises); then republish.
 *   close   atomically write the deskopoly :380 clear shape:
 *           "tp_on=\ngame-ov_x=\ngame-ov_y=\n".
 *   send    build one leg per side from the draft: the toggle spec if set,
 *           else pts:gold:<draft pts> when draft pts > 0, else refuse
 *           NOTHING (both sides need a leg in v1; a unit spec beats draft
 *           pts, the pts are then ignored). Trade id is "t" followed by
 *           (count of OFFER rows in the ledger + 1) -- derived, no random,
 *           no state file; a refused send appends nothing so the retry
 *           reuses the same id, and a hand-written ledger with gaps could
 *           collide, which chim_trade_op then refuses as DUP (documented
 *           v1 limitation). Fork/exec:
 *             <trade_op_path> <rules.pdl> <ledger> offer <tid> <seatA> <give> <want>
 *           its stdout is relayed verbatim. On success also prints
 *           "SENT | <tid> | gives <give-spec> wants <want-spec>", clears
 *           the draft and closes the feed. On any failure (our NOTHING,
 *           or the child's nonzero exit) prints the refusal, exits 3 and
 *           leaves the feed OPEN and untouched.
 *
 * Rules file: the publisher itself never reads rules (fee checking is
 * chim_trade_op's job at execute; offer only needs the file to exist).
 * Because chim_trade_op's argv puts <rules.pdl> first and `send`'s
 * specified argv has no rules slot, send resolves it, first hit wins:
 *   1. the optional trailing [rules.pdl] argument of send itself;
 *   2. $CHIM_RULES_PDL;
 *   3. <ledger dir>/rules.pdl;
 *   4. <trade_op dir>/rules.pdl, <trade_op dir>/../rules.pdl,
 *      <trade_op dir>/../../rules.pdl (the live house layout:
 *      @.apps/chimochio/ops/+x/chim_trade_op.+x -> ../../rules.pdl);
 *   5. <ledger dir>/rules.pdl anyway (the child then dies exit 2 and the
 *      relayed refusal is mapped to our exit 3).
 * trade_op_path "-" (what the feed's own Send button emits, since `open`
 * never learns a trade-op path) resolves to $CHIM_TRADE_OP, else a sibling
 * of this binary: chim_trade_op.+x then chim_trade_op next to /proc/self/exe.
 *
 * Exit codes: 0 ok; 3 refusal (REFUSE | ... on stdout, nothing appended,
 * feed left open); 2 usage / unreadable or malformed ledger (stderr).
 * Parsing style (trim/split_fields/parse_int/parse_pair/parse_leg/die2)
 * copied from chim_trade_op.c, which copied it from chim_capture_op.c.
 */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <limits.h>
#include <unistd.h>
#include <sys/wait.h>

#define LINE_CAP 8192
#define NAME_CAP 64
#define SPEC_CAP 256
#define PATHBUF 4096
#define MAX_FIELDS 16
#define FEED_CAP 65536

typedef struct {
    char kind[32];              /* "unit" | "item" | "pts" */
    char id[NAME_CAP];
    int qty;
    char raw[SPEC_CAP];
} Leg;

typedef struct {
    char name[NAME_CAP];
    long long pts;
} SeatPts;

typedef struct {
    char name[NAME_CAP];
    char owner[NAME_CAP];
    int has_spawn;
} Unit;

typedef struct {
    char give_spec[SPEC_CAP];
    char get_spec[SPEC_CAP];
    long long give_pts;
    long long get_pts;
} Draft;

static char SELF_BIN[PATHBUF];
static char FEED[FEED_CAP];
static int nt_, nb_;
static long offer_count;

static SeatPts *seats;
static size_t nseats, seatcap;
static Unit *units;
static size_t nunits, unitcap;
static char (*dead)[NAME_CAP];
static size_t ndead, deadcap;

static void die2(const char *path, const char *msg)
{
    fprintf(stderr, "chim_trade_feed_op: %s: %s\n", path, msg);
    exit(2);
}

static void *xrealloc(void *p, size_t n, const char *what)
{
    void *q = realloc(p, n);
    if (!q)
        die2(what, "out of memory");
    return q;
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

/* "<kind>:<id>:<qty>" (copied from chim_trade_op.c parse_leg). */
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

static int unit_is_dead(const char *name)
{
    for (size_t i = 0; i < ndead; i++)
        if (strcmp(dead[i], name) == 0)
            return 1;
    return 0;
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

/* Move one leg from seat a to seat b in the derived state (chim_trade_op). */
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

/* Replay the ledger exactly like chim_trade_op.c (same row checks). */
static void replay(const char *ledger_path)
{
    FILE *f = fopen(ledger_path, "r");
    if (!f)
        die2(ledger_path, "cannot open (missing?)");
    char line[LINE_CAP];
    long lineno = 0;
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
                fclose(f);
                die2(ledger_path, "bad SEAT row");
            }
            seat_find_or_add(fields[1]);
        } else if (strcmp(fields[0], "SPAWN") == 0) {
            int sx, sy;
            if (nf < 7 || !parse_int(fields[5], &sx) ||
                !parse_int(fields[6], &sy)) {
                fclose(f);
                die2(ledger_path, "bad SPAWN row");
            }
            (void)sx; (void)sy;
            int idx = unit_find_or_add(fields[1]);
            snprintf(units[idx].owner, sizeof units[idx].owner, "%s", fields[2]);
            units[idx].has_spawn = 1;
            seat_find_or_add(fields[2]);
        } else if (strcmp(fields[0], "INCOME") == 0) {
            int base, terr, total;
            if (nf < 9 || strcmp(fields[3], "base") != 0 ||
                strcmp(fields[5], "territory") != 0 ||
                strcmp(fields[7], "total") != 0 ||
                !parse_int(fields[4], &base) || !parse_int(fields[6], &terr) ||
                !parse_int(fields[8], &total)) {
                fclose(f);
                die2(ledger_path, "bad INCOME row");
            }
            (void)base; (void)terr;
            seats[seat_find_or_add(fields[1])].pts += total;
        } else if (strcmp(fields[0], "CAPTURE") == 0) {
            int cx, cy;
            if (nf < 5 || !parse_pair(fields[4], &cx, &cy)) {
                fclose(f);
                die2(ledger_path, "bad CAPTURE row");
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
                fclose(f);
                die2(ledger_path, "bad REVIVE row");
            }
            dead_clear(dead, &ndead, fields[1]);
        } else if (strcmp(fields[0], "OFFER") == 0) {
            Leg give, want;
            if (nf < 7 || strncmp(fields[2], "from ", 5) != 0 ||
                strcmp(fields[3], "gives") != 0 ||
                strcmp(fields[5], "wants") != 0 ||
                !parse_leg(fields[4], &give) || !parse_leg(fields[6], &want)) {
                fclose(f);
                die2(ledger_path, "bad OFFER row");
            }
            offer_count++;
        } else if (strcmp(fields[0], "TRADE") == 0) {
            int fee_int;
            if (nf < 7 || strcmp(fields[5], "fee") != 0 ||
                !parse_int(fields[6], &fee_int) || fee_int < 0) {
                fclose(f);
                die2(ledger_path, "bad TRADE row");
            }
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
                fclose(f);
                die2(ledger_path, "bad TRADE row");
            }
            apply_leg(fields[2], fields[3], &give);
            apply_leg(fields[3], fields[2], &want);
            seats[seat_find_or_add(fields[2])].pts -= fee_int;
        }
        /* other rows (TURN, ACCEPT, ...) carry no holdings state here;
         * ACCEPT is recorded by chim_trade_op, not needed to derive. */
    }
    fclose(f);
}

/* --- atomic whole-file write: "<path>.tmp.<pid>" + rename --- */

static void write_atomic(const char *path, const char *content)
{
    char tmp[PATHBUF];
    snprintf(tmp, sizeof tmp, "%s.tmp.%ld", path, (long)getpid());
    FILE *w = fopen(tmp, "w");
    if (!w)
        die2(tmp, strerror(errno));
    if (fputs(content, w) == EOF || fclose(w) != 0) {
        int e = errno;
        unlink(tmp);
        die2(tmp, strerror(e));
    }
    if (rename(tmp, path) != 0) {
        int e = errno;
        unlink(tmp);
        die2(path, strerror(e));
    }
}

/* --- draft file (PREFERENCE, see header) --- */

static void draft_save(const char *path, const char *seatA, const char *seatB,
                       const Draft *d)
{
    char buf[LINE_CAP];
    snprintf(buf, sizeof buf,
             "# chim_trade_feed draft v1 (PREFERENCE, never ledger)\n"
             "seatA=%s\nseatB=%s\n"
             "give_spec=%s\nget_spec=%s\n"
             "give_pts=%lld\nget_pts=%lld\n",
             seatA, seatB, d->give_spec, d->get_spec, d->give_pts, d->get_pts);
    write_atomic(path, buf);
}

static void draft_load(const char *path, Draft *d)
{
    memset(d, 0, sizeof *d);
    FILE *f = fopen(path, "r");
    if (!f)
        return; /* no draft yet: an empty one (open creates it) */
    char line[LINE_CAP];
    while (fgets(line, sizeof line, f)) {
        char *t = trim(line);
        if (*t == '\0' || *t == '#')
            continue;
        char *eq = strchr(t, '=');
        if (!eq)
            continue;
        *eq = '\0';
        const char *val = eq + 1;
        if (strcmp(t, "give_spec") == 0)
            snprintf(d->give_spec, sizeof d->give_spec, "%s", val);
        else if (strcmp(t, "get_spec") == 0)
            snprintf(d->get_spec, sizeof d->get_spec, "%s", val);
        else if (strcmp(t, "give_pts") == 0)
            d->give_pts = strtoll(val, NULL, 10);
        else if (strcmp(t, "get_pts") == 0)
            d->get_pts = strtoll(val, NULL, 10);
        /* seatA/seatB in the file are informational only */
    }
    fclose(f);
    if (d->give_pts < 0)
        d->give_pts = 0;
    if (d->get_pts < 0)
        d->get_pts = 0;
}

/* --- feed building (deskopoly catn/add_text/add_btn/tp_* shapes) --- */

static void catn(const char *s)
{
    size_t used = strlen(FEED);
    snprintf(FEED + used, sizeof FEED - used, "%s", s);
}

static void add_text(const char *s)
{
    char b[600];
    snprintf(b, sizeof b, "gmt_%d_text=%s\n", nt_++, s[0] ? s : " ");
    catn(b);
}

static void add_btn_act(const char *label, const char *act)
{
    char b[PATHBUF * 4];
    snprintf(b, sizeof b, "gmb_%d_label=%s\ngmb_%d_act=%s\n", nb_, label, nb_, act);
    catn(b);
    nb_++;
}

static void tp_head(char id, int x, const char *title)
{
    char b[300];
    snprintf(b, sizeof b, "tp%c_x=%d\ntp%c_y=8\ntp%c_title=%s\n", id, x, id, id, title);
    catn(b);
}

static void tp_item(char id, int *n, const char *label, const char *act)
{
    char b[PATHBUF * 4];
    snprintf(b, sizeof b, "tp%c_%d_label=%s\ntp%c_%d_act=%s\n", id, *n, label, id, *n, act);
    catn(b);
    (*n)++;
}

static void tp_end(char id, int n)
{
    char b[40];
    snprintf(b, sizeof b, "tp%c_n=%d\n", id, n);
    catn(b);
}

/* Owned, non-dead, SPAWNed units of a seat, as a comma list (or "-"). */
static void units_csv(const char *seat, char *out, size_t cap)
{
    size_t used = 0;
    out[0] = '\0';
    for (size_t i = 0; i < nunits; i++) {
        if (!units[i].has_spawn || strcmp(units[i].owner, seat) != 0 ||
            unit_is_dead(units[i].name))
            continue;
        int w = snprintf(out + used, cap - used, "%s%s", used ? "," : "",
                         units[i].name);
        if (w < 0 || (size_t)w >= cap - used)
            die2("holdings", "unit list too long");
        used += (size_t)w;
    }
    if (!used)
        snprintf(out, cap, "%s", "-");
}

/* Spec for a unit toggle, e.g. unit:u1:1. */
static void unit_spec(const char *unit, char *out, size_t cap)
{
    snprintf(out, cap, "unit:%s:1", unit);
}

/* Inventory pane (tpa/tpb): units not already in this side's draft, plus
 * the pts row (step +5 on press); "(nothing to trade)"/void when empty. */
static void inventory_pane(char id, int x, const char *seat, const char *moved_spec,
                           const char *side, const char *ledger,
                           const char *draftfile, const char *feedfile,
                           const char *seatA, const char *seatB)
{
    char title[128];
    snprintf(title, sizeof title, "%s holds", seat);
    tp_head(id, x, title);
    int n = 0;
    char act[PATHBUF * 2], lab[256], spec[SPEC_CAP];
    for (size_t i = 0; i < nunits; i++) {
        if (!units[i].has_spawn || strcmp(units[i].owner, seat) != 0 ||
            unit_is_dead(units[i].name))
            continue;
        unit_spec(units[i].name, spec, sizeof spec);
        if (moved_spec[0] && strcmp(moved_spec, spec) == 0)
            continue; /* already in the offer pane (deskopoly moved mask) */
        snprintf(act, sizeof act, "'%s' toggle '%s' '%s' '%s' %s %s %s %s",
                 SELF_BIN, ledger, draftfile, feedfile, seatA, seatB, side, spec);
        tp_item(id, &n, units[i].name, act);
    }
    long long pts = seat_pts(seat);
    if (pts > 0) {
        snprintf(lab, sizeof lab, "pts: %lld", pts);
        snprintf(act, sizeof act, "'%s' step '%s' '%s' '%s' %s %s %s +5",
                 SELF_BIN, ledger, draftfile, feedfile, seatA, seatB, side);
        tp_item(id, &n, lab, act);
    }
    if (n == 0)
        tp_item(id, &n, "(nothing to trade)", "void");
    tp_end(id, n);
}

/* Offer pane (tpg/tpr): steppers first (deskopoly order), then the draft
 * spec ("press: back"), else a "(nothing yet)"/void row. */
static void offer_pane(char id, int x, const char *title, const char *side,
                       const char *spec, long long pts,
                       const char *ledger, const char *draftfile,
                       const char *feedfile, const char *seatA, const char *seatB)
{
    tp_head(id, x, title);
    int n = 0;
    char act[PATHBUF * 2], lab[256];
    snprintf(lab, sizeof lab, "%s pts: +5 (now %lld)", side, pts);
    snprintf(act, sizeof act, "'%s' step '%s' '%s' '%s' %s %s %s +5",
             SELF_BIN, ledger, draftfile, feedfile, seatA, seatB, side);
    tp_item(id, &n, lab, act);
    snprintf(lab, sizeof lab, "%s pts: -5 (now %lld)", side, pts);
    snprintf(act, sizeof act, "'%s' step '%s' '%s' '%s' %s %s %s -5",
             SELF_BIN, ledger, draftfile, feedfile, seatA, seatB, side);
    tp_item(id, &n, lab, act);
    if (spec[0]) {
        snprintf(lab, sizeof lab, "%s (press: back)", spec);
        snprintf(act, sizeof act, "'%s' toggle '%s' '%s' '%s' %s %s %s %s",
                 SELF_BIN, ledger, draftfile, feedfile, seatA, seatB, side, spec);
        tp_item(id, &n, lab, act);
    } else if (pts == 0) {
        tp_item(id, &n, "(nothing yet)", "void");
    }
    tp_end(id, n);
}

static void publish(const char *ledger, const char *draftfile,
                    const char *feedfile, const char *seatA, const char *seatB,
                    const Draft *d)
{
    FEED[0] = '\0';
    nt_ = nb_ = 0;
    char b[LINE_CAP + 1024], csv[LINE_CAP], act[PATHBUF * 2];

    catn("tp_on=1\ngame-ov_x=344\ngame-ov_y=270\n");
    catn("gm_on=1\n");
    snprintf(b, sizeof b, "gm_title=Trade %s -> %s\n", seatA, seatB);
    catn(b);

    units_csv(seatA, csv, sizeof csv);
    snprintf(b, sizeof b, "%s holds pts=%lld units=%s", seatA, seat_pts(seatA), csv);
    add_text(b);
    units_csv(seatB, csv, sizeof csv);
    snprintf(b, sizeof b, "%s holds pts=%lld units=%s", seatB, seat_pts(seatB), csv);
    add_text(b);
    snprintf(b, sizeof b, "draft give %s pts %lld | get %s pts %lld",
             d->give_spec[0] ? d->give_spec : "-", d->give_pts,
             d->get_spec[0] ? d->get_spec : "-", d->get_pts);
    add_text(b);

    /* The Send button cannot name a trade-op path: `open` never learns
     * one, so send gets "-" and resolves it (see header). */
    snprintf(act, sizeof act, "'%s' send - '%s' '%s' '%s' %s %s",
             SELF_BIN, ledger, draftfile, feedfile, seatA, seatB);
    add_btn_act("Send offer", act);
    snprintf(act, sizeof act, "'%s' close '%s'", SELF_BIN, feedfile);
    add_btn_act("Back to game", act);

    inventory_pane('a', 0, seatA, d->give_spec, "give", ledger, draftfile,
                   feedfile, seatA, seatB);
    offer_pane('g', 224, "you GIVE", "give", d->give_spec, d->give_pts,
               ledger, draftfile, feedfile, seatA, seatB);
    offer_pane('r', 448, "you GET", "get", d->get_spec, d->get_pts,
               ledger, draftfile, feedfile, seatA, seatB);
    inventory_pane('b', 672, seatB, d->get_spec, "get", ledger, draftfile,
                   feedfile, seatA, seatB);

    snprintf(b, sizeof b, "gm_nt=%d\ngm_nb=%d\n", nt_, nb_);
    catn(b);
    write_atomic(feedfile, FEED);
}

static void close_feed(const char *feedfile)
{
    /* deskopoly_driver.c publish() :380 shape, verbatim. */
    write_atomic(feedfile, "tp_on=\ngame-ov_x=\ngame-ov_y=\n");
}

/* --- path helpers for send's trade-op / rules resolution --- */

static void path_dir(const char *path, char *out, size_t cap)
{
    const char *slash = strrchr(path, '/');
    if (!slash)
        snprintf(out, cap, "%s", ".");
    else if (slash == path)
        snprintf(out, cap, "%s", "/");
    else
        snprintf(out, cap, "%.*s", (int)(slash - path), path);
}

static void path_join(const char *dir, const char *name, char *out, size_t cap)
{
    if (strcmp(dir, "/") == 0)
        snprintf(out, cap, "/%s", name);
    else
        snprintf(out, cap, "%s/%s", dir, name);
}

static int file_exists(const char *path)
{
    return access(path, F_OK) == 0;
}

static void resolve_trade_op(const char *arg, char *out, size_t cap)
{
    if (strcmp(arg, "-") != 0) {
        snprintf(out, cap, "%s", arg);
        return;
    }
    const char *env = getenv("CHIM_TRADE_OP");
    if (env && env[0]) {
        snprintf(out, cap, "%s", env);
        return;
    }
    char dir[PATHBUF], cand[PATHBUF];
    path_dir(SELF_BIN, dir, sizeof dir);
    path_join(dir, "chim_trade_op.+x", cand, sizeof cand);
    if (file_exists(cand)) {
        snprintf(out, cap, "%s", cand);
        return;
    }
    path_join(dir, "chim_trade_op", cand, sizeof cand);
    if (file_exists(cand)) {
        snprintf(out, cap, "%s", cand);
        return;
    }
    snprintf(out, cap, "%s", cand); /* last resort: the child exec fails */
}

static void resolve_rules(const char *explicit_rules, const char *ledger,
                          const char *trade_op, char *out, size_t cap)
{
    char dir[PATHBUF], cand[PATHBUF];
    if (explicit_rules && explicit_rules[0]) {
        snprintf(out, cap, "%s", explicit_rules);
        return;
    }
    const char *env = getenv("CHIM_RULES_PDL");
    if (env && env[0]) {
        snprintf(out, cap, "%s", env);
        return;
    }
    path_dir(ledger, dir, sizeof dir);
    path_join(dir, "rules.pdl", cand, sizeof cand);
    if (file_exists(cand)) {
        snprintf(out, cap, "%s", cand);
        return;
    }
    path_dir(trade_op, dir, sizeof dir);
    path_join(dir, "rules.pdl", cand, sizeof cand);
    if (file_exists(cand)) {
        snprintf(out, cap, "%s", cand);
        return;
    }
    path_join(dir, "../rules.pdl", cand, sizeof cand);
    if (file_exists(cand)) {
        snprintf(out, cap, "%s", cand);
        return;
    }
    path_join(dir, "../../rules.pdl", cand, sizeof cand);
    if (file_exists(cand)) {
        snprintf(out, cap, "%s", cand);
        return;
    }
    path_dir(ledger, dir, sizeof dir);
    path_join(dir, "rules.pdl", out, cap);
}

static int refuse(const char *code)
{
    printf("REFUSE | %s\n", code);
    return 3;
}

static void usage(void)
{
    fprintf(stderr,
            "usage: chim_trade_feed_op <verb> ...\n"
            "  open   <ledger> <draftfile> <feedfile> <seatA> <seatB>\n"
            "  toggle <ledger> <draftfile> <feedfile> <seatA> <seatB> <give|get> <spec>\n"
            "  step   <ledger> <draftfile> <feedfile> <seatA> <seatB> <give|get> <delta>\n"
            "  send   <trade_op_path|-> <ledger> <draftfile> <feedfile> <seatA> <seatB> [rules.pdl]\n"
            "  close  <feedfile>\n");
}

static void print_draft(const Draft *d)
{
    printf("DRAFT | give=%s get=%s give_pts=%lld get_pts=%lld\n",
           d->give_spec[0] ? d->give_spec : "-",
           d->get_spec[0] ? d->get_spec : "-",
           d->give_pts, d->get_pts);
}

int main(int argc, char **argv)
{
    /* Own binary path for click acts: /proc/self/exe, else argv[0]. */
    ssize_t rl = readlink("/proc/self/exe", SELF_BIN, sizeof SELF_BIN - 1);
    if (rl > 0)
        SELF_BIN[rl] = '\0';
    else
        snprintf(SELF_BIN, sizeof SELF_BIN, "%s", argc > 0 ? argv[0] : "chim_trade_feed_op");

    if (argc < 2) {
        usage();
        return 2;
    }
    const char *verb = argv[1];

    if (strcmp(verb, "close") == 0) {
        if (argc != 3) {
            usage();
            return 2;
        }
        close_feed(argv[2]);
        printf("CLOSED\n");
        return 0;
    }

    if (strcmp(verb, "open") == 0) {
        if (argc != 7) {
            usage();
            return 2;
        }
        const char *ledger = argv[2], *draftfile = argv[3], *feedfile = argv[4];
        const char *seatA = argv[5], *seatB = argv[6];
        if (strcmp(seatA, seatB) == 0) {
            fprintf(stderr, "chim_trade_feed_op: seats must differ\n");
            return 2;
        }
        replay(ledger);
        Draft d;
        memset(&d, 0, sizeof d); /* open starts a fresh draft */
        draft_save(draftfile, seatA, seatB, &d);
        publish(ledger, draftfile, feedfile, seatA, seatB, &d);
        printf("OPEN | %s -> %s\n", seatA, seatB);
        return 0;
    }

    if (strcmp(verb, "toggle") == 0 || strcmp(verb, "step") == 0) {
        int is_toggle = strcmp(verb, "toggle") == 0;
        if (argc != 9) {
            usage();
            return 2;
        }
        const char *ledger = argv[2], *draftfile = argv[3], *feedfile = argv[4];
        const char *seatA = argv[5], *seatB = argv[6];
        const char *side = argv[7];
        if (strcmp(side, "give") != 0 && strcmp(side, "get") != 0) {
            fprintf(stderr, "chim_trade_feed_op: side must be give|get\n");
            return 2;
        }
        int give = strcmp(side, "give") == 0;
        Draft d;
        draft_load(draftfile, &d);
        if (is_toggle) {
            Leg leg;
            if (!parse_leg(argv[8], &leg)) {
                fprintf(stderr, "chim_trade_feed_op: bad spec '%s'\n", argv[8]);
                return 2;
            }
            char *slot = give ? d.give_spec : d.get_spec;
            if (strcmp(slot, argv[8]) == 0)
                slot[0] = '\0'; /* press: back */
            else
                snprintf(slot, SPEC_CAP, "%s", argv[8]);
        } else {
            int delta;
            if (!parse_int(argv[8], &delta)) {
                fprintf(stderr, "chim_trade_feed_op: bad delta '%s'\n", argv[8]);
                return 2;
            }
            long long *pts = give ? &d.give_pts : &d.get_pts;
            *pts += delta;
            if (*pts < 0)
                *pts = 0;
        }
        replay(ledger);
        draft_save(draftfile, seatA, seatB, &d);
        publish(ledger, draftfile, feedfile, seatA, seatB, &d);
        print_draft(&d);
        return 0;
    }

    if (strcmp(verb, "send") == 0) {
        if (argc != 8 && argc != 9) {
            usage();
            return 2;
        }
        const char *trade_op_arg = argv[2];
        const char *ledger = argv[3], *draftfile = argv[4], *feedfile = argv[5];
        const char *seatA = argv[6], *seatB = argv[7];
        const char *explicit_rules = argc == 9 ? argv[8] : NULL;

        replay(ledger); /* for the OFFER count (trade id) */
        Draft d;
        draft_load(draftfile, &d);

        char give_spec[SPEC_CAP], want_spec[SPEC_CAP];
        if (d.give_spec[0])
            snprintf(give_spec, sizeof give_spec, "%s", d.give_spec);
        else if (d.give_pts > 0)
            snprintf(give_spec, sizeof give_spec, "pts:gold:%lld", d.give_pts);
        else
            return refuse("NOTHING");
        if (d.get_spec[0])
            snprintf(want_spec, sizeof want_spec, "%s", d.get_spec);
        else if (d.get_pts > 0)
            snprintf(want_spec, sizeof want_spec, "pts:gold:%lld", d.get_pts);
        else
            return refuse("NOTHING");

        char tid[NAME_CAP];
        snprintf(tid, sizeof tid, "t%ld", offer_count + 1);

        char trade_op[PATHBUF], rules[PATHBUF];
        resolve_trade_op(trade_op_arg, trade_op, sizeof trade_op);
        resolve_rules(explicit_rules, ledger, trade_op, rules, sizeof rules);

        int pipefd[2];
        if (pipe(pipefd) != 0) {
            fprintf(stderr, "chim_trade_feed_op: pipe: %s\n", strerror(errno));
            return 2;
        }
        pid_t pid = fork();
        if (pid < 0) {
            fprintf(stderr, "chim_trade_feed_op: fork: %s\n", strerror(errno));
            return 2;
        }
        if (pid == 0) {
            close(pipefd[0]);
            if (dup2(pipefd[1], STDOUT_FILENO) < 0)
                _exit(127);
            close(pipefd[1]);
            execl(trade_op, trade_op, rules, ledger, "offer", tid, seatA,
                  give_spec, want_spec, (char *)NULL);
            _exit(127);
        }
        close(pipefd[1]);
        char relay[LINE_CAP];
        size_t used = 0;
        ssize_t r;
        char chunk[1024];
        while ((r = read(pipefd[0], chunk, sizeof chunk)) > 0) {
            if (used + (size_t)r < sizeof relay - 1) {
                memcpy(relay + used, chunk, (size_t)r);
                used += (size_t)r;
            }
        }
        close(pipefd[0]);
        relay[used] = '\0';
        int status = 0;
        if (waitpid(pid, &status, 0) < 0) {
            fprintf(stderr, "chim_trade_feed_op: waitpid: %s\n", strerror(errno));
            return 2;
        }
        fputs(relay, stdout);
        fflush(stdout);
        if (!WIFEXITED(status) || WEXITSTATUS(status) != 0)
            return 3; /* refusal relayed above; feed stays open, untouched */

        printf("SENT | %s | gives %s wants %s\n", tid, give_spec, want_spec);
        Draft empty_d;
        memset(&empty_d, 0, sizeof empty_d);
        draft_save(draftfile, seatA, seatB, &empty_d);
        close_feed(feedfile);
        return 0;
    }

    fprintf(stderr, "chim_trade_feed_op: unknown verb '%s'\n", verb);
    usage();
    return 2;
}
