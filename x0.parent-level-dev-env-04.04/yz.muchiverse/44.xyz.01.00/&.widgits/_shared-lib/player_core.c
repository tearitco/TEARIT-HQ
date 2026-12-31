/* player_core.c - robot players for any house game (2026-12-29, asked for by the owner: "fake tester players ... reusable in house").
 * Text-included by a game's own player op, after the game's code. The parts:
 *   the CHOOSER  brain_op.c, the one shared AI chooser: a personality is WEIGHT rows, a legal move is an ACT line with feature=value pairs
 *   the MACHINE  STATE rows: what to do, where to go when it worked, where to go when it did not. No game rule and no order of play is in C
 *   the CHAINS   a move is a chain of presses, the same buttons a person presses, with what must be in the ledger at the end
 * It fails nicely: a refused press ends the chain, TIDY presses put the desk back, the move is not tried again this turn, and a kind of move that keeps
 * being refused rests for some turns. A move the adapter called legal and the game refused is reported: it is a wrong legal list or a bug in the game.
 *
 * The game gives (all static): int  pl_press(const char *verb, const char *typed)      0 done, 3 refused, 2 no such verb
 *                              void pl_why(char *out, size_t n)                        the words of the last refusal
 *                              int  pl_legal(void)                                     calls pl_act("name args ; feature=value ; ...") for each legal move, returns how many
 *                              int  pl_must(char *out, size_t n)                       1 = something on the desk must be answered first: the chain to run
 *                              long pl_mark(void); int pl_wrote(long mark, const char *start)      a row that begins so was written since the mark
 *                              int  pl_mine(void)                                      1 while it is still this player's turn
 * Rows of the game's players.pdl (fields split by |, # is a comment):
 *   STATE | name | do | next when done | next when not      do: must, look, pick, run, check, tidy, note, rest. The first row is where a turn begins; `end` ends it
 *   CHAIN | name | ledger row it must write (- = none)      STEP | verb | typed text (- = none) | stop, skip or a chain to run instead
 *         $1 to $5 in a verb or a text are the words after the chain's name in the move
 *   TIDY  | verb                                           LIMIT | name | number     moves, fails (a turn), tired (refusals in a row), sleep (turns) */
#define BRAIN_LIB
#include "ops/brain_op.c"
#define PL_MAXSTATE 24
#define PL_MAXCHAIN 64
#define PL_MAXSTEP 12
typedef struct { char name[20], what[12], ok[20], no[20]; } PlState;
typedef struct { char name[20], want[40]; struct { char verb[48], text[48], no[20]; } st[PL_MAXSTEP]; int n; long tried, done, failed; char why[4][120]; long whyn[4]; } PlChain;
typedef struct { char name[24]; int rest[PL_MAXCHAIN], row[PL_MAXCHAIN]; long moves, fails; } PlMind;      /* what one player remembers between turns */
static PlState pl_state[PL_MAXSTATE]; static int pl_nstate;
static PlChain pl_chain[PL_MAXCHAIN]; static int pl_nchain;
static char pl_tidyv[8][48]; static int pl_ntidy;
static int pl_lmoves = 6, pl_lfails = 3, pl_ltired = 3, pl_lsleep = 6;
static char pl_acts[MAX_ACTS][BR_LINE_MAX + 1]; static int pl_nacts;
static char pl_ban[64][BR_LINE_MAX + 1]; static int pl_nban;
static FILE *pl_log; static char pl_move[BR_LINE_MAX + 1], pl_said[160]; static long long pl_score;

static int pl_press(const char *verb, const char *typed); static void pl_why(char *out, size_t n); static int pl_legal(void); static int pl_must(char *out, size_t n);
static long pl_mark(void); static int pl_wrote(long mark, const char *start); static int pl_mine(void);

static int pl_findchain(const char *n) { for (int i = 0; i < pl_nchain; i++) if (!strcmp(pl_chain[i].name, n)) return i; return -1; }
static int pl_findstate(const char *n) { for (int i = 0; i < pl_nstate; i++) if (!strcmp(pl_state[i].name, n)) return i; return -1; }
/* 1 = read and sound: every state and chain that is named exists */
static int pl_load(const char *path) {
    FILE *f = fopen(path, "r"); char ln[512], *x[8]; if (!f) { printf("players: cannot open %s\n", path); return 0; }
    pl_nstate = pl_nchain = pl_ntidy = 0; int bad = 0;
    while (fgets(ln, sizeof ln, f)) {
        strip_eol(ln, strlen(ln)); if (!op_data_line(ln)) continue;
        int n = split_pipe(ln, x, 8); PlChain *c = pl_nchain ? &pl_chain[pl_nchain - 1] : 0;
        if (n == 5 && !strcmp(x[0], "STATE") && pl_nstate < PL_MAXSTATE) { PlState *s = &pl_state[pl_nstate++]; snprintf(s->name, 20, "%s", x[1]); snprintf(s->what, 12, "%s", x[2]); snprintf(s->ok, 20, "%s", x[3]); snprintf(s->no, 20, "%s", x[4]); }
        else if (n == 3 && !strcmp(x[0], "CHAIN") && pl_nchain < PL_MAXCHAIN) { c = &pl_chain[pl_nchain++]; memset(c, 0, sizeof *c); snprintf(c->name, 20, "%s", x[1]); snprintf(c->want, 40, "%s", strcmp(x[2], "-") ? x[2] : ""); for (char *p = c->want; *p; p++) if (*p == '/') *p = '|'; }
        else if (n == 4 && !strcmp(x[0], "STEP") && c && c->n < PL_MAXSTEP) { snprintf(c->st[c->n].verb, 48, "%s", x[1]); snprintf(c->st[c->n].text, 48, "%s", strcmp(x[2], "-") ? x[2] : ""); snprintf(c->st[c->n++].no, 20, "%s", x[3]); }
        else if (n == 2 && !strcmp(x[0], "TIDY") && pl_ntidy < 8) snprintf(pl_tidyv[pl_ntidy++], 48, "%s", x[1]);
        else if (n == 3 && !strcmp(x[0], "LIMIT")) { int v = atoi(x[2]); if (!strcmp(x[1], "moves")) pl_lmoves = v; else if (!strcmp(x[1], "fails")) pl_lfails = v; else if (!strcmp(x[1], "tired")) pl_ltired = v; else if (!strcmp(x[1], "sleep")) pl_lsleep = v; else bad++; }
        else { printf("players: bad row: %s\n", x[0]); bad++; } }
    fclose(f);
    for (int i = 0; i < pl_nstate; i++) { if (strcmp(pl_state[i].ok, "end") && pl_findstate(pl_state[i].ok) < 0) { printf("players: no state %s\n", pl_state[i].ok); bad++; } if (strcmp(pl_state[i].no, "end") && pl_findstate(pl_state[i].no) < 0) { printf("players: no state %s\n", pl_state[i].no); bad++; } }
    for (int i = 0; i < pl_nchain; i++) for (int k = 0; k < pl_chain[i].n; k++) { const char *t = pl_chain[i].st[k].no; if (strcmp(t, "stop") && strcmp(t, "skip") && pl_findchain(t) < 0) { printf("players: no chain %s\n", t); bad++; } }
    return !bad && pl_nstate && pl_nchain; }
static char pl_facts[256];      /* facts about the whole position, put on every move offered; the game fills it, may stay empty */
static void pl_act(const char *fmt, ...) {
    if (pl_nacts >= MAX_ACTS) return;
    va_list a; va_start(a, fmt); int n = snprintf(pl_acts[pl_nacts], sizeof pl_acts[0], "ACT "); vsnprintf(pl_acts[pl_nacts] + n, sizeof pl_acts[0] - (size_t)n, fmt, a); va_end(a); n = (int)strlen(pl_acts[pl_nacts]); if (n + (int)strlen(pl_facts) < BR_LINE_MAX) strcpy(pl_acts[pl_nacts] + n, pl_facts); pl_nacts++; }
/* the text of a move without its features; its first word is the chain */
static void pl_text(const char *line, char *out) { snprintf(out, BR_LINE_MAX + 1, "%s", line + 4); char *s = strstr(out, " ; "); if (s) *s = 0; }
static int pl_chainof(const char *move) { char w[20]; return sscanf(move, "%19s", w) == 1 ? pl_findchain(w) : -1; }
static int pl_banned(const char *move) { for (int i = 0; i < pl_nban; i++) if (!strcmp(pl_ban[i], move)) return 1; return 0; }
/* a "temp" weight above 0 makes the player explore: the move with the best score + temp * Gumbel noise, which draws with odds exp(score/temp).
 * The noise comes from the seed and the weights, so a run repeats exactly. No temp row, no change. */
static int pl_sample(PlMind *m, unsigned long long seed, int b) {
    long long t = 0; if (!lookup_weight(m->name, "temp", &t) && t <= 0) return b; if (t <= 0) return b;
    unsigned long long mix = seed; for (int i = 0; i < n_weights; i++) mix = mix * 1099511628211ULL + (unsigned long long)weights[i].weight;
    double top = -1e300; for (int i = 0; i < n_acts; i++) { double u = ((splitmix64_hash(mix, (uint64_t)i) >> 11) + 0.5) / 9007199254740992.0, s = (double)acts[i].score - (double)t * log(-log(u)); if (s > top) { top = s; b = i; } }
    return b; }
/* PL_DEMO=<file>: write what was on offer and what was taken, for irl_op to learn from */
static void pl_demo(PlMind *m) {
    const char *p = getenv("PL_DEMO"); if (!p) return; FILE *f = (fopen)(p, "a"); if (!f) return; 
#ifdef PL_WORTH
    (fprintf)(f, "WORTH|%lld\n", (long long)pl_worth());      /* for review_op: what each choice was followed by */
#endif
    (fprintf)(f, "PICK|%s\n", pl_move); char t[BR_LINE_MAX + 1];
    for (int i = 0; i < pl_nacts; i++) { pl_text(pl_acts[i], t); int c = pl_chainof(t); if (pl_banned(t) || (c >= 0 && m->rest[c] > 0)) continue; (fprintf)(f, "%s\n", pl_acts[i]); }
    (fclose)(f); }
#include "net_core.c"
/* a robot may have players/<name>.net beside its weights: a hidden layer and attention added to the plain score. None, no change */
static Net pl_net[4]; static char pl_netname[4][24]; static int pl_nnet;
static void pl_netload(const char *dir, const char *name) {
    for (int i = 0; i < pl_nnet; i++) if (!strcmp(pl_netname[i], name)) return;
    char p[900]; snprintf(p, sizeof p, "%s/%s.net", dir, name); if (pl_nnet < 4 && nt_load(&pl_net[pl_nnet], p)) snprintf(pl_netname[pl_nnet++], 24, "%s", name); }
static void pl_netscore(const char *name, const int *from) {
    for (int w = 0; w < pl_nnet; w++) { if (strcmp(pl_netname[w], name)) continue; static double x[NT_MOVES][NT_F], ans[NT_MOVES]; int m = n_acts < NT_MOVES ? n_acts : NT_MOVES;
        for (int i = 0; i < m; i++) nt_line(&pl_net[w], pl_acts[from[i]], x[i], 0);
        nt_run(&pl_net[w], m, (const double (*)[NT_F])x, ans, 0, 0, 0); for (int i = 0; i < m; i++) acts[i].score += llround(ans[i] * pl_net[w].unit); } }
/* the chooser scores what is left; 0 = nothing it likes: `pass` won, or no move */
static int pl_choose(PlMind *m, unsigned long long seed) {
    n_acts = 0; char t[BR_LINE_MAX + 1]; static int from[NT_MOVES];
    for (int i = 0; i < pl_nacts; i++) { pl_text(pl_acts[i], t); int c = pl_chainof(t); if (pl_banned(t) || (c >= 0 && m->rest[c] > 0)) continue; if (!parse_act_line(pl_acts[i], m->name, seed, n_acts, &acts[n_acts])) { if (n_acts < NT_MOVES) from[n_acts] = i; n_acts++; } }
    if (!n_acts) return 0;
    pl_netscore(m->name, from);
    int b = choose_best(); b = pl_sample(m, seed, b); snprintf(pl_move, sizeof pl_move, "%s", acts[b].text); pl_score = acts[b].score; pl_demo(m); return strcmp(pl_move, "pass") != 0; }
static void pl_fill(const char *from, char w[6][32], char *out, size_t n) {
    size_t k = 0; for (; *from && k + 1 < n; from++) if (*from == '$' && from[1] >= '1' && from[1] <= '5') { const char *v = w[*++from - '0']; while (*v && k + 1 < n) out[k++] = *v++; } else out[k++] = *from;
    out[k] = 0; }
static int pl_maybe;      /* 1 while a step marked skip is pressed: its button may well not come, so a window robot need not wait long */
/* 1 = every press was taken (a skipped one may be refused) */
static int pl_run(const char *move, int deep) {
    char w[6][32]; memset(w, 0, sizeof w); (void)!sscanf(move, "%31s %31s %31s %31s %31s %31s", w[0], w[1], w[2], w[3], w[4], w[5]);
    int c = pl_findchain(w[0]); if (c < 0) { snprintf(pl_said, sizeof pl_said, "no chain %s", w[0]); return 0; }
    for (int k = 0; k < pl_chain[c].n; k++) {
        char v[64], t[64]; pl_fill(pl_chain[c].st[k].verb, w, v, sizeof v); pl_fill(pl_chain[c].st[k].text, w, t, sizeof t);
        pl_maybe = !strcmp(pl_chain[c].st[k].no, "skip"); int rc = pl_press(v, t[0] ? t : 0); pl_maybe = 0; if (!rc) continue;
        pl_why(pl_said, sizeof pl_said); if (rc == 2) snprintf(pl_said, sizeof pl_said, "NO SUCH VERB %.60s", v);
        const char *no = pl_chain[c].st[k].no; if (!strcmp(no, "skip") && rc != 2) continue;
        if (!strcmp(no, "stop") || deep > 2 || rc == 2) return 0;
        char other[BR_LINE_MAX + 1]; const char *args = strchr(move, ' '); snprintf(other, sizeof other, "%s%s", no, args ? args : ""); return pl_run(other, deep + 1); }
    return 1; }
static void pl_count(PlChain *c, const char *why) {
    c->failed++; int k = 0; while (k < 4 && c->whyn[k] && strcmp(c->why[k], why)) k++; if (k == 4) return; snprintf(c->why[k], sizeof c->why[k], "%s", why); c->whyn[k]++; }
/* one whole turn. Returns the moves made. who = a name for the log, seed breaks ties */
static int pl_turn(PlMind *m, const char *who, unsigned long long seed) {
    int s = 0, moves = 0, fails = 0, good = 0; long mark = 0; pl_nban = 0; for (int i = 0; i < pl_nchain; i++) if (m->rest[i] > 0) m->rest[i]--;
    for (int guard = 0; guard < 400; guard++) {
        const PlState *q = &pl_state[s]; int ok = 1; char ask[64];
        if (!strcmp(q->what, "must")) { if (!pl_mine()) return moves; for (int k = 0; k < 8 && ok && pl_must(ask, sizeof ask); k++) { ok = pl_run(ask, 0); if (!ok && pl_log) fprintf(pl_log, "STUCK|%s|%s|%s\n", who, ask, pl_said); } }
        else if (!strcmp(q->what, "look")) { pl_nacts = 0; ok = pl_mine() && moves < pl_lmoves && fails < pl_lfails && pl_legal() > 0; }
        else if (!strcmp(q->what, "pick")) ok = pl_choose(m, seed + (unsigned long long)guard);
        else if (!strcmp(q->what, "run")) { mark = pl_mark(); pl_said[0] = 0; ok = good = pl_run(pl_move, 0); }
        else if (!strcmp(q->what, "check")) { int c = pl_chainof(pl_move); if (c >= 0 && pl_chain[c].want[0] && !pl_wrote(mark, pl_chain[c].want)) { ok = 0; if (!pl_said[0]) snprintf(pl_said, sizeof pl_said, "no %s row was written", pl_chain[c].want); } }
        else if (!strcmp(q->what, "tidy")) { for (int k = 0; k < pl_ntidy && pl_mine(); k++) pl_press(pl_tidyv[k], 0); }
        else if (!strcmp(q->what, "note")) { int c = pl_chainof(pl_move); good = c < 0 || !pl_chain[c].want[0] || pl_wrote(mark, pl_chain[c].want);
            if (c >= 0) pl_chain[c].tried++;
            if (good) { moves++; m->moves++; if (c >= 0) { pl_chain[c].done++; m->row[c] = 0; } }
            else { fails++; m->fails++; if (c >= 0) { pl_count(&pl_chain[c], pl_said); if (++m->row[c] >= pl_ltired) { m->rest[c] = pl_lsleep; m->row[c] = 0; } } }
            if (pl_nban < 64) snprintf(pl_ban[pl_nban++], sizeof pl_ban[0], "%s", pl_move);      /* a move is made once a turn, taken or not */
            if (pl_log) fprintf(pl_log, "MOVE|%s|%s|%lld|%s\n", who, pl_move, pl_score, good ? "ok" : pl_said); }
        else if (!strcmp(q->what, "rest")) { if (pl_mine()) ok = !pl_press("end-turn", 0); }
        const char *to = ok ? q->ok : q->no; if (!strcmp(to, "end")) return moves;
        s = pl_findstate(to); if (s < 0) return moves; }
    if (pl_log) fprintf(pl_log, "STUCK|%s|the turn did not end\n", who);
    return moves; }
