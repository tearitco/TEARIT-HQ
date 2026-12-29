/* tmojio - the rules of Tmojio (2026-12-27): a kid-friendly 7 by 7 meadow game, 4 Tmojis a side, played in rpg-edit.
 *   tmojio [--page <id>] <book_dir> <game_dir> <verb> [args]      (page default: tactics; the page folder maps/tmojio/<id>/ holds map.txt, start.txt and an optional rules.pdl that overlays the book's)
 * Questions (2026-12-28, for the tactics UI): reach <id> prints REACH rows for every legal hop square; targets <id> prints TARGET rows for every Tmoji it may boop. Both ask hop_why / boop_why, the checks the live verbs use.
 * Verbs:  new [seed]            start a game (writes <game_dir>/ledger.txt, refuses if one exists)
 *         state                 print the state derived by REPLAYING the ledger (STATE row, then one U row per Tmoji)
 *         hop <id> <x> <y>      move a Tmoji up to RULE hop squares (it may jump a hedge, it needs a free grass square)
 *         boop <id> <target>    hit a neighbouring awake Tmoji of the other side; the element advantage hits harder
 *         snack <id>            +1 heart (to the maximum)
 *         end                   end the turn (the other side starts; its napping Tmojis count down and wake with 1 heart)
 *         ai                    ONE step of the buddy for the side to move: the best hop, boop or snack, or `end` when no action is left
 *         seat auto|you         who plays blue (a driver change is a ledger row): auto = the game plays your Tmojis, the player may still step in
 *         desk <out> [active]   write the page's events.txt PROJECTION (a base in the team colour, white for the active Tmoji, grey for a napper)
 * Files read: <book>/rules.pdl (RULE rows: hearts actions hop nap buddy_aggr buddy_greed buddy_noise), the page folder maps/tmojio/<page>/{map.txt,start.txt,rules.pdl (optional overlay)}.
 * Levels (RULE rows xp_boop xp_nap level_xp level_max level_heart; on when level_xp and level_max > 1): U rows gain | level | points, and NEW carries: seed | epoch (0 = no clock) | the five numbers.
 * Nothing is stored but the ledger (no ghost data): every verb replays it, validates ONE new row with the same function the replay uses, appends it.
 *   Ledger rows: KIND | seq | args   NEW seed / HOP id x y / BOOP id target dmg left / SNACK id / END.  Right after NEW comes the match block, NUM / MAP / TMOJI (see write_block): the numbers, map and start squares of THAT match.  A row that breaks a rule on replay refuses the whole ledger (exit 3). NEWB = NEW on a page whose blue side starts at the bottom (see load_board).
 * Exit: 0 ok, 2 bad usage or data file, 3 a refused move or a refused ledger (the reason is on stdout as `REFUSED | reason`).
 * Roles by sprite index: 0 flame, 1 leaf, 2 splash, 3 helper (flame beats leaf beats splash beats flame; the helper is neutral). A napper sleeps through RULE nap of its own side's turns (2) and wakes at the start of the next.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o tmojio tmojio.c */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#define MAXU 16
#define MAXW 32
#define P 1024
typedef struct { int x, y, h, nap, team, idx, dir, pat; char sheet[32]; int xp; } U;
static U u[MAXU], u0[MAXU];
static int nu, W, H;
static char mp[MAXW][MAXW + 1];
static int turn, act, rnd_, winner, seed;
static int blue_auto;   /* who plays blue: 0 the player, 1 the game (the SEAT row; the player may still act at any time). The driver reads it from STATE and asks `ai`. */
static long seq;
/* CLOCK (2026-12-28, owner: "per side, per turn / hybrid allowance, roguelike realtime, but we will use per side for now, we may switch to test/check; Chimochio had one for 4 players, reuse that"). The model is chim_clock_op's (@.apps/chimochio/ops/chim_clock_op.c, design @.apps/chimochio/modes.pdl): remaining time is DERIVED by replaying times stored in the ledger, never stored; a completed turn deducts what it took and adds the increment; the clock FLAGS when the bank is spent after the increment. Rules rows (data, switch them freely): clock_mode 0 none, 1 per-side bank (default), 2 per-turn limit; 3 hybrid and 4 realtime are reserved names and refused until built; clock_bank seconds, clock_inc seconds added after a completed turn (mode 1). Flag fall = the side out of time loses (a PROPOSAL, chim OD-5, not decided). Ledger: NEW | seq | seed | epoch_seconds, then every time field is TENTHS of a second since that NEW second (a ledger int is 32 bits): END | seq | t, PAUSE | seq | t, RESUME | seq | t, FLAG | seq | side | t. Rows without a time (older ledgers, clock_mode 0) mean "no clock". TMOJIO_NOW_MS overrides the time source for tests. 4 seats = the same arrays with 4 slots (chim already does 4). */
static int R_ck_mode = 0, R_ck_bank = 300, R_ck_inc = 5;
static long long ck_base, ck_bank[2], ck_t0, ck_hold, ck_pause, ck_row_t;   /* ms: base = the NEW second; bank = remaining at the start of the turn in progress; t0 = that turn's start (0 = no clock data); hold = paused time inside it; pause = when paused (0 = running) */
static long long now_ms(void) { const char *e = getenv("TMOJIO_NOW_MS"); if (e && *e) return atoll(e); struct timespec ts; clock_gettime(CLOCK_REALTIME, &ts); return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000; }
static long long ck_ms(int ds) { return ck_base + (long long)ds * 100; }
static void ck_reset(void) { ck_base = ck_t0 = ck_hold = ck_pause = ck_row_t = 0; ck_bank[0] = ck_bank[1] = (long long)R_ck_bank * 1000; }
static long long ck_limit(void) { return (long long)R_ck_bank * 1000; }
/* remaining ms of a side at absolute time t; -1 = no clock */
static long long ck_remaining(int side, long long t) {
    if (!R_ck_mode || !ck_t0) return -1; long long base = R_ck_mode == 1 ? ck_bank[side] : ck_limit(); if (side != turn || winner >= 0) return base;
    long long el = (ck_pause ? ck_pause : t) - ck_t0 - ck_hold; if (el < 0) el = 0; return base - el;
}
/* the stamp a live row carries: absolute ms rounded to a tenth of a second, 0 when there is no clock */
static void stamp(void) { ck_row_t = (R_ck_mode && ck_base) ? ck_base + (now_ms() - ck_base) / 100 * 100 : 0; }
static int R_hearts = 3, R_actions = 2, R_hop = 2, R_nap = 2, R_aggr = 6, R_greed = 3, R_noise = 2;
/* LEVELS (2026-12-28): experience and level are DERIVED by replaying BOOP rows, never stored. R_lv = the RULE rows of today (xp_boop xp_nap level_xp level_max level_heart, a missing row = 0); M_lv = the numbers of THIS match, read back from its NEW row, so editing rules.pdl never changes a saved match. A NEW row without them (an older ledger) has levels off. */
enum { XP_BOOP, XP_NAP, LV_XP, LV_MAX, LV_HEART, NLV };
static const char *LV_NAME[NLV] = { "xp_boop", "xp_nap", "level_xp", "level_max", "level_heart" };
static const int LV_TOP[NLV] = { 9, 9, 99, 9, 9 };
static int R_lv[NLV], M_lv[NLV];
static int lv_on(const int *v) { return v[LV_XP] > 0 && v[LV_MAX] > 1; }
static int level_of(const U *a) { int l = 1 + a->xp / M_lv[LV_XP]; return l > M_lv[LV_MAX] ? M_lv[LV_MAX] : l; }   /* only when lv_on(M_lv) */
static char BOOK[480], GDIR[480], LEDGER[P];
static const char *ROLE[4] = { "flame", "leaf", "splash", "helper" };
static char SHOUT[4][4][16];   /* SHOUT rows of rules.pdl, [attacker role][target role]: words to show, never a rule */
static int role_no(const char *s) { for (int i = 0; i < 4; i++) if (!strcmp(s, ROLE[i])) return i; return -1; }

static void die2(const char *m) { fprintf(stderr, "tmojio: %s\n", m); exit(2); }
static char *trim(char *s) { while (*s == ' ' || *s == '\t') s++; char *e = s + strlen(s); while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\n' || e[-1] == '\r')) *--e = 0; return s; }
static int split(char *line, char **f, int max) { int n = 0; char *p = line; while (n < max) { f[n++] = p; char *b = strchr(p, '|'); if (!b) break; *b = 0; p = b + 1; } for (int i = 0; i < n; i++) f[i] = trim(f[i]); return n; }
static int to_int_t(const char *s, int *out) { char *e; long v = strtol(s, &e, 10); if (!*s || *e || v < -2000000000L || v > 2000000000L) return 0; *out = (int)v; return 1; }   /* the clock rows only: an epoch second or a count of tenths of a second does not fit the +-1000000 bound of a game row */
static int to_int(const char *s, int *out) { char *e; long v = strtol(s, &e, 10); if (!*s || *e || v < -1000000 || v > 1000000) return 0; *out = (int)v; return 1; }
static uint64_t mix(uint64_t z) { z += 0x9e3779b97f4a7c15ULL; z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL; z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL; return z ^ (z >> 31); }

static char PAGE[P], PAGEID[64] = "tactics";   /* the page this game runs on: --page <id>, default tactics (2026-12-28: the fork into tactics, rtb, rpg, mmo, rts) */
static void rules_from(const char *p, int must) {
    FILE *f = fopen(p, "r"); if (!f) { if (must) die2("rules.pdl is missing"); return; }
    char ln[256]; while (fgets(ln, sizeof ln, f)) { if (ln[0] == '#') continue; char *fl[4]; int n = split(ln, fl, 4); if (n == 4 && !strcmp(fl[0], "SHOUT")) { int a = role_no(fl[1]), t = role_no(fl[2]); size_t l = strlen(fl[3]); if (a < 0 || t < 0 || l >= sizeof SHOUT[0][0] || strspn(fl[3], "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz!") != l) die2("a SHOUT row is: attacker | target | word (letters and !, 15 at most)"); strcpy(SHOUT[a][t], fl[3]); continue; }
        if (n != 3 || strcmp(fl[0], "RULE")) continue; int v;
        if (!to_int(fl[2], &v)) die2("a RULE value is not an integer");
        for (int i = 0; i < NLV; i++) if (!strcmp(fl[1], LV_NAME[i])) { if (v < 0 || v > LV_TOP[i]) die2("a level RULE is out of range (level_xp 0 to 99, the others 0 to 9)"); R_lv[i] = v; }
        if (!strcmp(fl[1], "hearts")) { if (v < 1 || v > 9) die2("hearts must be 1 to 9"); R_hearts = v; }
        else if (!strcmp(fl[1], "actions")) { if (v < 1 || v > 6) die2("actions must be 1 to 6"); R_actions = v; }
        else if (!strcmp(fl[1], "hop")) { if (v < 1 || v > 4) die2("hop must be 1 to 4"); R_hop = v; }
        else if (!strcmp(fl[1], "nap")) { if (v < 1 || v > 3) die2("nap must be 1 to 3"); R_nap = v; }
        else if (!strcmp(fl[1], "clock_mode")) { if (v < 0 || v > 2) die2("clock_mode must be 0 (none), 1 (per side) or 2 (per turn): 3 hybrid and 4 realtime are not built"); R_ck_mode = v; } else if (!strcmp(fl[1], "clock_bank")) { if (v < 5 || v > 86400) die2("clock_bank must be 5 to 86400 seconds"); R_ck_bank = v; } else if (!strcmp(fl[1], "clock_inc")) { if (v < 0 || v > 600) die2("clock_inc must be 0 to 600 seconds"); R_ck_inc = v; } else if (!strcmp(fl[1], "buddy_aggr")) R_aggr = v; else if (!strcmp(fl[1], "buddy_greed")) R_greed = v; else if (!strcmp(fl[1], "buddy_noise")) R_noise = v; }
    fclose(f);
}
/* RULE rows: the book's rules.pdl first, then the page's own rules.pdl (optional) over it: a page changes the numbers it wants and nothing else */
static void load_rules(void) { char p[P + 32]; snprintf(p, sizeof p, "%s/rules.pdl", BOOK); rules_from(p, 1); snprintf(p, sizeof p, "%s/rules.pdl", PAGE); rules_from(p, 0); }
/* BLUE AT THE BOTTOM (2026-12-28). A ledger made on such a page starts with NEWB. A plain NEW ledger on it is older than the change (blue was at the top): its HOP rows are in the old squares, the upside-down of today's, so `mir` flips their y on replay and on every row appended to it. */
static int page_bottom, mir;
static int led_y(int y) { return mir ? H - 1 - y : y; }
static void load_board(void) {
    /* PAGE is set in main before load_rules (the page may carry its own rules.pdl) */
    char p[P + 32]; snprintf(p, sizeof p, "%s/map.txt", PAGE); FILE *f = fopen(p, "r"); if (!f) die2("map.txt is missing");
    char ln[256]; H = 0; W = 0; while (fgets(ln, sizeof ln, f) && H < MAXW) { char *t = trim(ln); int n = (int)strlen(t); if (!n) continue; if (n > MAXW) die2("map row too wide"); if (strchr(t, '|')) die2("a map row may not hold the ledger separator"); if (n > W) W = n; memset(mp[H], '.', MAXW); memcpy(mp[H], t, (size_t)n); mp[H][MAXW] = 0; H++; }
    fclose(f); if (H < 2 || W < 2) die2("map.txt is too small");
    snprintf(p, sizeof p, "%s/start.txt", PAGE); f = fopen(p, "r"); if (!f) die2("start.txt is missing");
    nu = 0; while (fgets(ln, sizeof ln, f)) { char *t = trim(ln); if (!*t || *t == '#') continue; U a; memset(&a, 0, sizeof a); int r, g, b;
        if (sscanf(t, "%d %d %d %d %d %31s %d %d %d", &a.x, &a.y, &r, &g, &b, a.sheet, &a.idx, &a.dir, &a.pat) != 9) die2("a start.txt row needs 9 fields");
        if (a.x < 0 || a.y < 0 || a.x >= W || a.y >= H || mp[a.y][a.x] == 'W') die2("a start square is off the board or in a hedge");
        if (nu >= MAXU) die2("too many Tmojis"); a.team = b > r ? 0 : 1; a.h = R_hearts; u0[nu++] = a; }   /* the TEAM is the row's colour (blue = b > r), not where it stands */
    fclose(f); if (nu < 2) die2("start.txt needs Tmojis");
    page_bottom = 1; for (int i = 0; i < nu; i++) if ((2 * u0[i].y >= H) != (u0[i].team == 0)) page_bottom = 0;
}
static void reset(int sd) { memcpy(u, u0, sizeof u); for (int i = 0; i < nu; i++) { u[i].h = R_hearts; u[i].nap = 0; u[i].xp = 0; } memset(M_lv, 0, sizeof M_lv); turn = 0; blue_auto = 0; act = R_actions; rnd_ = 1; winner = -1; seed = sd; ck_reset(); }
static int role(const U *a) { return a->idx & 3; }
static int beats(int a, int b) { return (a == 0 && b == 1) || (a == 1 && b == 2) || (a == 2 && b == 0); }
static int awake_of(int team) { int n = 0; for (int i = 0; i < nu; i++) if (u[i].team == team && !u[i].nap) n++; return n; }
static int at(int x, int y) { for (int i = 0; i < nu; i++) if (u[i].x == x && u[i].y == y) return i; return -1; }

/* hop_why / boop_why: the legality checks ONLY (NULL = legal), shared by the live verbs and by the `reach` / `targets` questions a tactics UI asks (which squares may I hop to, whom may I boop), so the UI never guesses a rule. */
static const char *hop_why(int id, int x, int y) {
    if (winner >= 0) return "the game is over"; if (id < 0 || id >= nu) return "no such Tmoji"; U *a = &u[id];
    if (a->team != turn) return "it is not that side's turn"; if (a->nap) return "that Tmoji is napping"; if (act <= 0) return "no actions left";
    if (x < 0 || y < 0 || x >= W || y >= H) return "that square is off the board"; if (mp[y][x] == 'W') return "a hedge is in the way";
    int d = abs(x - a->x) + abs(y - a->y); if (d < 1 || d > R_hop) return "too far to hop"; if (at(x, y) >= 0) return "that square is taken";
    return NULL;
}
static const char *do_hop(int id, int x, int y) {
    const char *why = hop_why(id, x, y); if (why) return why;
    u[id].x = x; u[id].y = y; act--; return NULL;
}
static int dmg_for(const U *a, const U *t) { return 1 + (beats(role(a), role(t)) ? 1 : 0); }
static const char *boop_why(int id, int t) {
    if (winner >= 0) return "the game is over"; if (id < 0 || id >= nu || t < 0 || t >= nu) return "no such Tmoji"; U *a = &u[id], *b = &u[t];
    if (a->team != turn) return "it is not that side's turn"; if (a->nap) return "that Tmoji is napping"; if (act <= 0) return "no actions left";
    if (b->team == a->team) return "that is a friend"; if (b->nap) return "that Tmoji is already napping"; if (abs(a->x - b->x) + abs(a->y - b->y) != 1) return "not next to each other";
    return NULL;
}
static const char *do_boop(int id, int t, int *dmg, int *left) {
    const char *why = boop_why(id, t); if (why) return why; U *a = &u[id], *b = &u[t];
    int d = dmg_for(a, b); b->h -= d; if (b->h <= 0) { b->h = 0; b->nap = R_nap + 1; } act--; if (!awake_of(b->team)) winner = a->team; *dmg = d; *left = b->h;
    if (lv_on(M_lv)) { int was = level_of(a); a->xp += M_lv[XP_BOOP] + (b->h == 0 ? M_lv[XP_NAP] : 0); a->h += (level_of(a) - was) * M_lv[LV_HEART]; if (a->h > R_hearts) a->h = R_hearts; }
    return NULL;
}
/* after a landed live boop: the word for it, only when the advantage hit harder (never on replay) */
static void say_shout(int id, int t, int dmg) { const char *w = SHOUT[role(&u[id])][role(&u[t])]; if (dmg > 1 && *w) printf("SHOUT | %s | %d | %d\n", w, id, t); }
static const char *do_snack(int id) {
    if (winner >= 0) return "the game is over"; if (id < 0 || id >= nu) return "no such Tmoji"; U *a = &u[id];
    if (a->team != turn) return "it is not that side's turn"; if (a->nap) return "that Tmoji is napping"; if (act <= 0) return "no actions left"; if (a->h >= R_hearts) return "already full of hearts";
    a->h++; act--; return NULL;
}
static const char *do_end(void) {
    if (winner >= 0) return "the game is over"; int side = turn, flagged = 0;
    if (R_ck_mode && ck_t0 && ck_row_t) {   /* the clock: a completed turn deducts what it took (paused time excluded), a per-side bank then gains the increment; out of time after that = flagged (chim_clock_op's rule) */
        if (ck_pause) return "the clock is paused: resume first"; long long el = ck_row_t - ck_t0 - ck_hold; if (el < 0) el = 0;
        if (R_ck_mode == 1) { ck_bank[side] += (long long)R_ck_inc * 1000 - el; if (ck_bank[side] <= 0) flagged = 1; } else if (el > ck_limit()) flagged = 1;
        ck_t0 = ck_row_t; ck_hold = 0;
    } else ck_t0 = 0;   /* a row with no time: the clock is lost for the rest of this game (an older ledger) */
    turn ^= 1; act = R_actions; if (turn == 0) rnd_++;
    for (int i = 0; i < nu; i++) if (u[i].team == turn && u[i].nap > 0 && --u[i].nap == 0) u[i].h = 1;
    if (flagged) winner = side ^ 1; return NULL;
}
static const char *do_seat(int a) {
    if (winner >= 0) return "the game is over"; if (a != 0 && a != 1) return "a seat is auto or you"; if (a == blue_auto) return a ? "your team already plays itself" : "you are already playing";
    blue_auto = a; return NULL;
}
static void append_end(void);
/* ONE place that applies a row: replay and live verbs both come through here. */
static const char *apply(const char *kind, const int *a, int na) {
    if (!strcmp(kind, "NEW")) { if (na != 1 && na != 2 && na != 2 + NLV) return "NEW needs a seed (and optionally the epoch second, then the five level numbers)"; reset(a[0]);
        if (na == 2 + NLV) { for (int i = 0; i < NLV; i++) { if (a[2 + i] < 0 || a[2 + i] > LV_TOP[i]) return "a level number is out of range"; M_lv[i] = a[2 + i]; } }
        if (na >= 2 && R_ck_mode && !(na > 2 && a[1] == 0)) { if (a[1] <= 0) return "NEW needs a positive epoch second"; ck_base = (long long)a[1] * 1000; ck_t0 = ck_base; } return NULL; }   /* a level NEW row writes epoch 0 for "no clock" */
    if (!strcmp(kind, "END")) { if (na > 1) return "END takes at most a time"; ck_row_t = (na == 1 && ck_base) ? ck_ms(a[0]) : 0; return do_end(); }
    if (!strcmp(kind, "PAUSE")) { if (na != 1) return "PAUSE needs a time"; if (!R_ck_mode || !ck_t0) return "there is no clock"; if (ck_pause) return "the clock is already paused"; if (winner >= 0) return "the game is over"; if (ck_ms(a[0]) < ck_t0) return "a time goes backwards"; ck_pause = ck_ms(a[0]); return NULL; }
    if (!strcmp(kind, "RESUME")) { if (na != 1) return "RESUME needs a time"; if (!ck_pause) return "the clock is not paused"; if (ck_ms(a[0]) < ck_pause) return "a time goes backwards"; ck_hold += ck_ms(a[0]) - ck_pause; ck_pause = 0; return NULL; }
    if (!strcmp(kind, "FLAG")) { if (na != 2) return "FLAG needs a side and a time"; if (winner >= 0) return "the game is over"; if (a[0] != turn) return "only the side to move can run out of time"; if (!R_ck_mode || !ck_t0) return "there is no clock"; if (ck_remaining(a[0], ck_ms(a[1])) > 0) return "that side still has time"; winner = a[0] ^ 1; return NULL; }
    if (!strcmp(kind, "HOP")) { if (na != 3) return "HOP needs id x y"; return do_hop(a[0], a[1], a[2]); }
    if (!strcmp(kind, "BOOP")) { if (na != 4) return "BOOP needs id target dmg left"; int d = 0, l = 0; const char *e = do_boop(a[0], a[1], &d, &l); if (e) return e; if (d != a[2] || l != a[3]) return "a BOOP row disagrees with the rules"; return NULL; }
    if (!strcmp(kind, "SEAT")) { if (na != 1) return "SEAT needs 0 or 1"; return do_seat(a[0]); }
    if (!strcmp(kind, "SNACK")) { if (na != 1) return "SNACK needs id"; return do_snack(a[0]); }
    return "unknown row kind";
}
/* THE MATCH BLOCK (2026-12-28): everything the replay reads goes into the ledger right after NEW, so editing rules.pdl, map.txt or start.txt never changes or bricks a saved match.
 *   NUM | n | 1 (version) | hearts | actions | hop | nap | clock_mode | clock_bank | clock_inc      MAP | n | y | cells (one per board row)      TMOJI | n | id | x | y | team (0 blue) | idx | dir
 * A ledger whose second row is not NUM is older: it reads the live files, as before. The buddy_* rules are not carried: they only choose NEW rows. */
static void write_block(const char *kind, const char *args) {
    static char b[8192]; size_t l = 0;
#define ROW(...) do { l += (size_t)snprintf(b + l, sizeof b - l, __VA_ARGS__); if (l >= sizeof b) die2("the match block is too long"); } while (0)
    ROW("%s | %ld | %s\n", kind, ++seq, args);
    ROW("NUM | %ld | 1 | %d | %d | %d | %d | %d | %d | %d\n", ++seq, R_hearts, R_actions, R_hop, R_nap, R_ck_mode, R_ck_bank, R_ck_inc);
    for (int y = 0; y < H; y++) ROW("MAP | %ld | %d | %.*s\n", ++seq, y, W, mp[y]);
    for (int i = 0; i < nu; i++) ROW("TMOJI | %ld | %d | %d | %d | %d | %d | %d\n", ++seq, i, u0[i].x, u0[i].y, u0[i].team, u0[i].idx, u0[i].dir);
#undef ROW
    int fd = open(LEDGER, O_WRONLY | O_CREAT | O_APPEND, 0644); if (fd < 0) die2("cannot write the ledger"); if (write(fd, b, l) != (ssize_t)l) die2("short write"); close(fd);
}
/* the next ledger row split into fields, its sequence checked and counted in *n; 0 = end of file */
static int next_row(FILE *f, char *ln, int size, char **fl, int *n) {
    while (fgets(ln, size, f)) { char *t = trim(ln); if (!*t || *t == '#') continue; int nf = split(t, fl, 12), sq = -1; ++*n;
        if (nf < 2 || !to_int(fl[1], &sq)) { printf("REFUSED | ledger row %d is malformed\n", *n); exit(3); }
        if (sq != *n) { printf("REFUSED | ledger row %d has sequence %d\n", *n, sq); exit(3); }
        return nf; }
    return 0;
}
static void bad_block(int n, const char *why) { printf("REFUSED | ledger row %d: %s\n", n, why); exit(3); }
/* reads the block behind NEW into the R_ numbers, the map and u0; 0 = there is none (nothing consumed). The ranges are rules_from's and load_board's. */
static int read_block(FILE *f, int *n) {
    char ln[256], *fl[12]; long pos = ftell(f); int k = *n, nf = next_row(f, ln, sizeof ln, fl, &k);
    if (!nf || strcmp(fl[0], "NUM")) { fseek(f, pos, SEEK_SET); return 0; }
    static const int LO[7] = { 1, 1, 1, 1, 0, 5, 0 }, HI[7] = { 9, 6, 4, 3, 2, 86400, 600 }; int v[7], ver = 0;
    if (nf != 10 || !to_int(fl[2], &ver) || ver != 1) bad_block(k, "an unknown NUM row");
    for (int i = 0; i < 7; i++) if (!to_int(fl[3 + i], &v[i]) || v[i] < LO[i] || v[i] > HI[i]) bad_block(k, "a rule number is out of range");
    R_hearts = v[0]; R_actions = v[1]; R_hop = v[2]; R_nap = v[3]; R_ck_mode = v[4]; R_ck_bank = v[5]; R_ck_inc = v[6];
    H = 0; W = 0; nu = 0;
    for (;;) { *n = k; pos = ftell(f); nf = next_row(f, ln, sizeof ln, fl, &k); if (!nf) break;
        if (!strcmp(fl[0], "MAP") && !nu) { int y, w = nf == 4 ? (int)strlen(fl[3]) : 0; if (H >= MAXW || !w || w > MAXW || (H && w != W) || !to_int(fl[2], &y) || y != H) bad_block(k, "a bad MAP row"); W = w; memset(mp[H], '.', MAXW); memcpy(mp[H], fl[3], (size_t)w); mp[H][MAXW] = 0; H++; }
        else if (!strcmp(fl[0], "TMOJI")) { int t[6]; if (nf != 8 || nu >= MAXU) bad_block(k, "a bad TMOJI row"); for (int i = 0; i < 6; i++) if (!to_int(fl[2 + i], &t[i])) bad_block(k, "a bad TMOJI row");
            if (t[0] != nu || t[1] < 0 || t[2] < 0 || t[1] >= W || t[2] >= H || mp[t[2]][t[1]] == 'W' || (t[3] != 0 && t[3] != 1) || t[4] < 0) bad_block(k, "a bad TMOJI row");
            U a; memset(&a, 0, sizeof a); a.x = t[1]; a.y = t[2]; a.team = t[3]; a.idx = t[4]; a.dir = t[5]; u0[nu++] = a; }
        else break; }
    fseek(f, pos, SEEK_SET); if (H < 2 || W < 2 || nu < 2) bad_block(*n, "the match block is not complete");
    return 1;
}
static int have_ledger = 0;
static void replay(void) {
    have_ledger = 0; mir = 0; FILE *f = fopen(LEDGER, "r"); if (!f) { load_board(); reset(0); return; } have_ledger = 1; char ln[256], *fl[12]; int n = 0, nf; seq = 0;
    while ((nf = next_row(f, ln, sizeof ln, fl, &n))) {
        int a[8], na = 0, row = n;
        if (n == 1) { int nb = !strcmp(fl[0], "NEWB"); if (nb) fl[0][3] = 0;
            if (strcmp(fl[0], "NEW")) { printf("REFUSED | the ledger does not start with NEW\n"); exit(3); }
            if (!read_block(f, &n)) { load_board(); mir = nb != page_bottom; } }   /* a match with a block is already in its own squares; an older one takes today's board */
        int tk = !strcmp(fl[0], "NEW") || !strcmp(fl[0], "END") || !strcmp(fl[0], "PAUSE") || !strcmp(fl[0], "RESUME") || !strcmp(fl[0], "FLAG");
        for (int i = 2; i < nf && na < 8; i++) if (!(tk ? to_int_t(fl[i], &a[na++]) : to_int(fl[i], &a[na++]))) { printf("REFUSED | ledger row %d has a non-number\n", row); exit(3); }
        if (!strcmp(fl[0], "HOP") && na == 3) a[2] = led_y(a[2]);
        const char *e = apply(fl[0], a, na); if (e) { printf("REFUSED | ledger row %d (%s): %s\n", row, fl[0], e); exit(3); } seq = n; }
    if (!n) { load_board(); reset(0); }
    fclose(f);
}
static void append(const char *kind, const char *args) {
    int fd = open(LEDGER, O_WRONLY | O_CREAT | O_APPEND, 0644); if (fd < 0) die2("cannot write the ledger"); char ln[160]; int l = snprintf(ln, sizeof ln, "%s | %ld%s%s\n", kind, seq + 1, args[0] ? " | " : "", args); if (write(fd, ln, (size_t)l) != l) die2("short write"); close(fd); seq++;
}
static void append_end(void) { char a[32] = ""; if (ck_row_t) snprintf(a, sizeof a, "%lld", (ck_row_t - ck_base) / 100); append("END", a); }
static void print_state(void) {
    printf("STATE | round=%d | turn=%s | actions=%d | winner=%s | seed=%d | rows=%ld | hearts=%d | hop=%d", rnd_, turn ? "orange" : "blue", act, winner < 0 ? "none" : winner ? "orange" : "blue", seed, seq, R_hearts, R_hop);
    if (lv_on(M_lv)) printf(" | level_xp=%d | level_max=%d", M_lv[LV_XP], M_lv[LV_MAX]);   /* this match's numbers, for the points shown toward the next level */
    if (blue_auto) printf(" | auto=1");
    printf("\n");
    for (int i = 0; i < nu; i++) { printf("U | %d | %s | %d | %d | %d | %d | %s | %d", i, u[i].team ? "orange" : "blue", u[i].x, u[i].y, u[i].h, u[i].nap, ROLE[role(&u[i])], u[i].idx);
        if (lv_on(M_lv)) printf(" | %d | %d", level_of(&u[i]), u[i].xp);   /* level | points, only in a match with levels */
        printf("\n"); }
}
static void refuse(const char *e) { printf("REFUSED | %s\n", e); exit(3); }
/* one buddy step for the side to move: scores a hop, a boop or a snack per awake Tmoji; ties and noise come from a seeded hash, never from rand() */
static int dist_to_foe(int x, int y, int team) { int m = 99; for (int i = 0; i < nu; i++) if (u[i].team != team && !u[i].nap) { int d = abs(x - u[i].x) + abs(y - u[i].y); if (d < m) m = d; } return m; }
static void buddy_step(void) {
    if (winner >= 0) refuse("the game is over");
    if (act <= 0) { stamp(); const char *e = do_end(); if (e) refuse(e); append_end(); printf("OK | END\n"); return; }
    double best = -1e18; int bk = 0, b1 = 0, b2 = 0, b3 = 0; long cand = 0;
    for (int i = 0; i < nu; i++) { if (u[i].team != turn || u[i].nap) continue; int d0 = dist_to_foe(u[i].x, u[i].y, turn);
        for (int t = 0; t < nu; t++) if (u[t].team != turn && !u[t].nap && abs(u[i].x - u[t].x) + abs(u[i].y - u[t].y) == 1) { int dm = dmg_for(&u[i], &u[t]); double s = R_aggr + (dm > 1 ? 2 : 0) + (u[t].h <= dm ? 3 : 0) + (double)(mix((uint64_t)seed * 1000003ULL + (uint64_t)seq * 131ULL + (uint64_t)cand++) % 1000) / 1000.0 * R_noise; if (s > best) { best = s; bk = 1; b1 = i; b2 = t; } }
        if (u[i].h < R_hearts) { double s = (u[i].h == 1 ? 2.5 : 0.5) + (double)(mix((uint64_t)seed * 1000003ULL + (uint64_t)seq * 131ULL + (uint64_t)cand++) % 1000) / 1000.0 * R_noise; if (s > best) { best = s; bk = 3; b1 = i; } }
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { int d = abs(x - u[i].x) + abs(y - u[i].y); if (d < 1 || d > R_hop || mp[y][x] == 'W' || at(x, y) >= 0) continue;
            double s = R_greed * (double)(d0 - dist_to_foe(x, y, turn)) + (double)(mix((uint64_t)seed * 1000003ULL + (uint64_t)seq * 131ULL + (uint64_t)cand++) % 1000) / 1000.0 * R_noise; if (s > best) { best = s; bk = 2; b1 = i; b2 = x; b3 = y; } } }
    if (!bk) { stamp(); const char *e = do_end(); if (e) refuse(e); append_end(); printf("OK | END | nothing to do\n"); return; }
    char args[96];
    if (bk == 1) { int d = 0, l = 0; const char *e = do_boop(b1, b2, &d, &l); if (e) refuse(e); snprintf(args, sizeof args, "%d | %d | %d | %d", b1, b2, d, l); append("BOOP", args); printf("OK | BOOP | %d | %d | %d | %d\n", b1, b2, d, l); say_shout(b1, b2, d); }
    else if (bk == 2) { const char *e = do_hop(b1, b2, b3); if (e) refuse(e); snprintf(args, sizeof args, "%d | %d | %d", b1, b2, led_y(b3)); append("HOP", args); printf("OK | HOP | %d | %d | %d\n", b1, b2, b3); }
    else { const char *e = do_snack(b1); if (e) refuse(e); snprintf(args, sizeof args, "%d", b1); append("SNACK", args); printf("OK | SNACK | %d\n", b1); }
}
static int write_desk(const char *out, int active) {
    char tmp[P + 8]; snprintf(tmp, sizeof tmp, "%s.tmp", out); FILE *f = fopen(tmp, "w"); if (!f) return 0;
    for (int i = 0; i < nu; i++) { int r = u[i].team ? 255 : 40, g = u[i].team ? 140 : 120, b = u[i].team ? 40 : 255; int pat = 1;
        if (u[i].nap) { r = g = 120; b = 130; pat = 0; } else if (i == active) { r = g = b = 250; }
        fprintf(f, "%d %d %d %d %d rig:%s_%s_%d %d %d %d\n", u[i].x, u[i].y, r, g, b, u[i].team ? "orange" : "blue", ROLE[role(&u[i])], i, u[i].idx, u[i].dir, pat); }
    fclose(f); if (rename(tmp, out) != 0) return 0;
    /* The editor's BOTTOM BAR lists every entity of a desk from `bar.txt` beside events.txt (owner 2026-12-28: "all entities on screen should be in the bottom tb like usual"): one row per Tmoji, TAB-separated `id name x y trigger hp` (id = 7000 + unit: the strip looks a sprite up by this number, and 1, 2, 3 collided with unrelated desk entities that have a sprite, so a Leaf showed a squid, seen 2026-12-28), hp = ko when asleep, low at one heart, else ok. A projection of the same units, rewritten byte for byte with events.txt; nothing reads it back. */
    size_t ol = strlen(out); if (ol < 10 || strcmp(out + ol - 10, "events.txt")) return 1;
    char bp[P + 8], bt[P + 16]; snprintf(bp, sizeof bp, "%.*sbar.txt", (int)(ol - 10), out); snprintf(bt, sizeof bt, "%s.tmp", bp); FILE *b = fopen(bt, "w"); if (!b) return 1;
    for (int i = 0; i < nu; i++) { char nm[16]; snprintf(nm, sizeof nm, "%s", ROLE[role(&u[i])]); if (nm[0] >= 'a' && nm[0] <= 'z') nm[0] = (char)(nm[0] - 32);
        fprintf(b, "%d\t%s (%s)\t%d\t%d\ton-click\t%s\n", 7000 + i, nm, u[i].team ? "buddy" : "blue", u[i].x, u[i].y, u[i].nap ? "ko" : (u[i].h <= 1 ? "low" : "ok")); }
    fclose(b); rename(bt, bp); return 1;
}
int main(int argc, char **argv) {
    if (argc >= 3 && !strcmp(argv[1], "--page")) { const char *id = argv[2]; if (!*id || strlen(id) >= sizeof PAGEID) die2("--page needs a page id"); for (const char *c = id; *c; c++) if (!((*c >= 0x30 && *c <= 0x39) || (*c >= 0x61 && *c <= 0x7a) || *c == 0x5f || *c == 0x2d)) die2("a page id is letters, digits, _ and - only"); snprintf(PAGEID, sizeof PAGEID, "%s", id); argv += 2; argc -= 2; }   /* optional LEADING flag: tmojio [--page <id>] <book_dir> <game_dir> <verb> [args] */
    if (argc < 4) { fprintf(stderr, "usage: tmojio <book_dir> <game_dir> <verb> [args]\n"); return 2; }
    snprintf(BOOK, sizeof BOOK, "%s", argv[1]); snprintf(PAGE, sizeof PAGE, "%s/tmojio-pchq/pieces/system/maps/tmojio/%s", BOOK, PAGEID); snprintf(GDIR, sizeof GDIR, "%s", argv[2]); snprintf(LEDGER, sizeof LEDGER, "%s/ledger.txt", GDIR); const char *v = argv[3];
    load_rules();   /* the board is loaded by `new` and by replay: a match with a block needs no page files */
    if (!strcmp(v, "new")) { int sd = 7; if (argc > 4 && !to_int(argv[4], &sd)) die2("the seed must be a number"); struct stat st; if (!stat(LEDGER, &st)) refuse("a game is already in progress (archive or remove its ledger first)");
        load_board(); mkdir(GDIR, 0755); reset(sd); seq = 0; char a[96]; if (lv_on(R_lv)) { memcpy(M_lv, R_lv, sizeof M_lv); snprintf(a, sizeof a, "%d | %lld | %d | %d | %d | %d | %d", sd, R_ck_mode ? now_ms() / 1000 : 0, M_lv[0], M_lv[1], M_lv[2], M_lv[3], M_lv[4]); } else if (R_ck_mode) snprintf(a, sizeof a, "%d | %lld", sd, now_ms() / 1000); else snprintf(a, sizeof a, "%d", sd); write_block(page_bottom ? "NEWB" : "NEW", a); print_state(); return 0; }
    replay();
    if (!strcmp(v, "state")) { if (!have_ledger) { printf("NOGAME\n"); return 0; } print_state(); return 0; }
    if (!strcmp(v, "reach")) { int id; if (argc < 5 || !to_int(argv[4], &id)) die2("reach needs a Tmoji id"); if (!have_ledger) { printf("NOGAME\n"); return 0; }   /* every square the Tmoji may hop to NOW, asked of the same checks as the live hop (a tactics UI highlights these) */
        if (argc > 5 && !strcmp(argv[5], "look") && id >= 0 && id < nu) { turn = u[id].team; if (act < 1) act = 1; }   /* reach <id> look: where it could go if it were its turn (an enemy is looked at, never moved: nothing is written) */
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) if (!hop_why(id, x, y)) printf("REACH | %d | %d | %d\n", id, x, y); return 0; }
    if (!strcmp(v, "targets")) { int id; if (argc < 5 || !to_int(argv[4], &id)) die2("targets needs a Tmoji id"); if (!have_ledger) { printf("NOGAME\n"); return 0; }   /* every Tmoji it may boop NOW */
        for (int t = 0; t < nu; t++) if (!boop_why(id, t)) printf("TARGET | %d | %d\n", id, t); return 0; }
    if (!strcmp(v, "desk")) { if (argc < 5) die2("desk needs an output path"); int act_id = argc > 5 ? atoi(argv[5]) : -1; return write_desk(argv[4], act_id) ? 0 : 2; }
    if (!strcmp(v, "clock")) { if (!have_ledger) { printf("NOGAME\n"); return 0; } long long t = now_ms(), b = ck_remaining(0, t), o = ck_remaining(1, t); if (R_ck_mode && ck_t0) { if (b < 0) b = 0; if (o < 0) o = 0; }   /* -1 = no clock (an overdue clock prints 0); the UI asks once a second, the clock itself is derived here and nowhere else */
        printf("CLOCK | mode=%d | turn=%s | blue_ms=%lld | orange_ms=%lld | paused=%d | winner=%s | bank_ms=%lld | inc_ms=%lld\n", R_ck_mode, turn ? "orange" : "blue", b, o, ck_pause ? 1 : 0, winner < 0 ? "none" : winner ? "orange" : "blue", ck_limit(), (long long)R_ck_inc * 1000); return 0; }
    if (!have_ledger) refuse("no game: run new first");
    int a[4] = { 0 }; char args[96]; const char *e;
    if (!strcmp(v, "hop")) { if (argc < 7) die2("hop needs id x y"); for (int i = 0; i < 3; i++) if (!to_int(argv[4 + i], &a[i])) die2("hop arguments must be numbers"); e = do_hop(a[0], a[1], a[2]); if (e) refuse(e); snprintf(args, sizeof args, "%d | %d | %d", a[0], a[1], led_y(a[2])); append("HOP", args); }
    else if (!strcmp(v, "boop")) { if (argc < 6) die2("boop needs id target"); for (int i = 0; i < 2; i++) if (!to_int(argv[4 + i], &a[i])) die2("boop arguments must be numbers"); int d = 0, l = 0; e = do_boop(a[0], a[1], &d, &l); if (e) refuse(e); snprintf(args, sizeof args, "%d | %d | %d | %d", a[0], a[1], d, l); append("BOOP", args); printf("OK | BOOP | dmg=%d | left=%d%s\n", d, l, l == 0 ? " | NAP" : ""); say_shout(a[0], a[1], d); print_state(); return 0; }
    else if (!strcmp(v, "snack")) { if (argc < 5 || !to_int(argv[4], &a[0])) die2("snack needs an id"); e = do_snack(a[0]); if (e) refuse(e); snprintf(args, sizeof args, "%d", a[0]); append("SNACK", args); }
    else if (!strcmp(v, "seat")) { if (argc < 5 || (strcmp(argv[4], "auto") && strcmp(argv[4], "you"))) die2("seat needs auto or you"); a[0] = argv[4][0] == 97; e = do_seat(a[0]); if (e) refuse(e); snprintf(args, sizeof args, "%d", a[0]); append("SEAT", args); }
    else if (!strcmp(v, "end")) { stamp(); e = do_end(); if (e) refuse(e); append_end(); }
    else if (!strcmp(v, "pause") || !strcmp(v, "resume") || !strcmp(v, "flag")) { stamp(); if (!ck_row_t) refuse("there is no clock"); int ds = (int)((ck_row_t - ck_base) / 100), fl = v[0] == 'f'; a[0] = turn; a[1] = ds; const char *kind = v[0] == 'p' ? "PAUSE" : v[0] == 'r' ? "RESUME" : "FLAG";
        e = apply(kind, fl ? a : &a[1], fl ? 2 : 1); if (e) refuse(e); if (fl) snprintf(args, sizeof args, "%d | %d", a[0], ds); else snprintf(args, sizeof args, "%d", ds); append(kind, args); }
    else if (!strcmp(v, "ai")) { buddy_step(); print_state(); return 0; }
    else die2("unknown verb");
    printf("OK | %s\n", v); print_state(); return 0;
}
