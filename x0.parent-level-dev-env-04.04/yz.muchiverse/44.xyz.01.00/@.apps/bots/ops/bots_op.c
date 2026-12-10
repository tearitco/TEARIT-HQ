/* bots_op - B.O.T.S. v1 quick slice op: a two-player board game on an 8x8 board whose whole state is derived by replaying ledger.txt.
 * The ledger (<dir>/ledger.txt) is the only authority: show, do, place and check all replay it from the rules in <dir>/bots_rules.pdl through the one apply_row logic, and a new row is appended only after the action was validated against the replayed state. Same ledger gives the same show bytes.
 *   bots_op new   <dir> <rules.pdl> [empty]          make <dir>, copy the rules in as <dir>/bots_rules.pdl, write the ledger; prints "new <units1> <units2>" (0 0 with empty)
 *   bots_op place <dir> <player 1|2> <letter> <x> <y>  place a piece, only before any action row; prints "placed"
 *   bots_op show  <dir>                              print the 8 board rows (y=0 first) then the status line
 *   bots_op do    <dir> move   <x> <y> <nx> <ny>     one orthogonal step of the current player's piece; prints "moved"
 *   bots_op do    <dir> attack <x> <y> <tx> <ty>     attack an enemy piece; prints "hit hp=<left>", "killed", or "killed winner=<player>" for a Queen
 *   bots_op do    <dir> buy bullets <n>              buy bullets; prints "bought bullets <n> cost <c>"
 *   bots_op do    <dir> end_turn                     pay the blood tax ceil(units/tax_units_per_credit) and pass, or go bankrupt; prints "tax paid=<t> bank=<b> next=<p>" or "bankrupt winner=<other>"
 *   bots_op check <dir>                              replay the whole ledger; prints "ok rows=<n>"
 *   bots_op legal <dir>                              read-only: print "PLAYER <p>" then one ACT line per action `do` would accept, end_turn last; exit 4 if a winner exists
 * Ledger rows: SETUP|<back>|<front> (or SETUP|empty), PLACE|p|L|x|y, MOVE|p|x|y|nx|ny, ATTACK|p|x|y|tx|ty, BUY|p|bullets|n, END|p.
 * Exit 0 ok | 1 check failed (a ledger row is illegal when replayed) | 2 usage or bad data | 3 illegal move or target | 4 game over | 5 no actions left | 6 not enough credits or bullets | 7 out of range. Errors are one short line on stderr.
 * Compile-time mutation: defining BOTS_MUT_NO_TAX skips the tax payment in end_turn; it is used only as a negative control.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o bots_op bots_op.c
 */
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <errno.h>
#include <ctype.h>
#include <sys/stat.h>
#include <sys/types.h>

#define BOARD_N 8
#define MAX_RULE_ROWS 64
#define MAX_PIECE_ROWS 64
#define MAX_SETUP_ROWS 64
#define MAX_LEDGER_ROWS 4096
#define LEDGER_LINE_MAX 256
#define MAX_FIELDS 16
#define LINE_BUF 512
#define PATH_BUF 4096

typedef struct {
    char letter;
    long hp;
    long range;
    long damage;
    long uses_bullet;
} PieceDef;

typedef struct {
    long board_size;
    long start_credits;
    long actions_per_turn;
    long tax_units_per_credit;
    long bullet_price;
    long move_steps;
    int has_board_size;
    int has_start_credits;
    int has_actions_per_turn;
    int has_tax_units_per_credit;
    int has_bullet_price;
    int has_move_steps;
    PieceDef pieces[MAX_PIECE_ROWS];
    int n_pieces;
    int n_rule_rows;
    int n_setup_rows;
    char setup_back[BOARD_N + 1];
    char setup_front[BOARD_N + 1];
    int has_back;
    int has_front;
} Rules;

typedef struct {
    char letter;
    int owner;
    long hp;
} Cell;

typedef struct {
    Cell board[BOARD_N][BOARD_N];
    long turn;
    int player;
    long actions;
    long bank[3];
    long bullets[3];
    int winner;
    int started;
    int have_setup;
    long rows;
} State;

typedef struct {
    long damage;
    long hp_left;
    int killed;
    int queen_killed;
    long cost;
    long n;
    long tax_paid;
    long bank_after;
    int next_player;
    int bankrupt;
} ApplyInfo;

static char *op_trim(char *s) {
    char *e;
    while (*s && isspace((unsigned char)*s)) s++;
    e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1])) e--;
    *e = '\0';
    return s;
}

static int op_split(char *line, char **f, int cap) {
    int n = 0;
    char *p;
    f[n++] = line;
    for (p = line; *p; p++) if (*p == '|') {
        *p = '\0';
        if (n >= cap) return -1;
        f[n++] = p + 1;
    }
    for (int i = 0; i < n; i++) f[i] = op_trim(f[i]);
    return n;
}

static int op_long(const char *s, long *out) {
    char *end;
    long v;
    if (!s || !*s) return -1;
    errno = 0;
    v = strtol(s, &end, 10);
    if (errno == ERANGE || end == s || *end != '\0') return -1;
    *out = v;
    return 0;
}

static int op_data_line(char *line) {
    char *p = line;
    while (*p && isspace((unsigned char)*p)) p++;
    return (*p && *p != '#');
}

static int make_path(char *out, size_t cap, const char *dir, const char *name) {
    int k = snprintf(out, cap, "%s/%s", dir, name);
    return (k < 0 || (size_t)k >= cap) ? -1 : 0;
}

static int find_piece(const Rules *rules, char letter) {
    for (int i = 0; i < rules->n_pieces; i++)
        if (rules->pieces[i].letter == letter) return i;
    return -1;
}

static int on_board(long x, long y) {
    return x >= 0 && x < BOARD_N && y >= 0 && y < BOARD_N;
}

static long units_of(const State *st, int p) {
    long n = 0;
    for (int y = 0; y < BOARD_N; y++)
        for (int x = 0; x < BOARD_N; x++)
            if (st->board[y][x].owner == p) n++;
    return n;
}

static void init_state(const Rules *rules, State *st) {
    memset(st, 0, sizeof *st);
    st->turn = 1;
    st->player = 1;
    st->actions = rules->actions_per_turn;
    st->bank[1] = rules->start_credits;
    st->bank[2] = rules->start_credits;
    st->bullets[1] = 0;
    st->bullets[2] = 0;
    st->winner = 0;
    st->started = 0;
    st->have_setup = 0;
    st->rows = 0;
}

static int load_rules(const char *path, Rules *rules) {
    FILE *in = fopen(path, "r");
    char line[LINE_BUF];
    if (!in) {
        fprintf(stderr, "bots_op: cannot open %s\n", path);
        return 2;
    }
    memset(rules, 0, sizeof *rules);
    while (fgets(line, sizeof line, in)) {
        char *f[MAX_FIELDS];
        int nf;
        size_t len = strlen(line);
        if (len == sizeof line - 1 && line[len - 1] != '\n' && !feof(in)) {
            fprintf(stderr, "bots_op: bad row in %s\n", path);
            fclose(in);
            return 2;
        }
        if (!op_data_line(line)) continue;
        nf = op_split(line, f, MAX_FIELDS);
        if (nf < 0) {
            fprintf(stderr, "bots_op: bad row in %s\n", path);
            fclose(in);
            return 2;
        }
        if (!strcmp(f[0], "RULE")) {
            long v;
            rules->n_rule_rows++;
            if (rules->n_rule_rows > MAX_RULE_ROWS) {
                fprintf(stderr, "bots_op: too many RULE rows in %s\n", path);
                fclose(in);
                return 2;
            }
            if (nf < 3) {
                fprintf(stderr, "bots_op: bad rule row in %s\n", path);
                fclose(in);
                return 2;
            }
            if (!strcmp(f[1], "board_size")) {
                if (op_long(f[2], &v)) { fprintf(stderr, "bots_op: bad rule row in %s\n", path); fclose(in); return 2; }
                rules->board_size = v; rules->has_board_size = 1;
            } else if (!strcmp(f[1], "start_credits")) {
                if (op_long(f[2], &v)) { fprintf(stderr, "bots_op: bad rule row in %s\n", path); fclose(in); return 2; }
                rules->start_credits = v; rules->has_start_credits = 1;
            } else if (!strcmp(f[1], "actions_per_turn")) {
                if (op_long(f[2], &v)) { fprintf(stderr, "bots_op: bad rule row in %s\n", path); fclose(in); return 2; }
                rules->actions_per_turn = v; rules->has_actions_per_turn = 1;
            } else if (!strcmp(f[1], "tax_units_per_credit")) {
                if (op_long(f[2], &v)) { fprintf(stderr, "bots_op: bad rule row in %s\n", path); fclose(in); return 2; }
                rules->tax_units_per_credit = v; rules->has_tax_units_per_credit = 1;
            } else if (!strcmp(f[1], "bullet_price")) {
                if (op_long(f[2], &v)) { fprintf(stderr, "bots_op: bad rule row in %s\n", path); fclose(in); return 2; }
                rules->bullet_price = v; rules->has_bullet_price = 1;
            } else if (!strcmp(f[1], "move_steps")) {
                if (op_long(f[2], &v)) { fprintf(stderr, "bots_op: bad rule row in %s\n", path); fclose(in); return 2; }
                rules->move_steps = v; rules->has_move_steps = 1;
            }
        } else if (!strcmp(f[0], "PIECE")) {
            PieceDef *pc;
            long v;
            if (rules->n_pieces >= MAX_PIECE_ROWS) {
                fprintf(stderr, "bots_op: too many PIECE rows in %s\n", path);
                fclose(in);
                return 2;
            }
            if (nf < 7 || strlen(f[1]) != 1 || !f[2][0]) {
                fprintf(stderr, "bots_op: bad piece row in %s\n", path);
                fclose(in);
                return 2;
            }
            if (op_long(f[3], &v)) { fprintf(stderr, "bots_op: bad piece row in %s\n", path); fclose(in); return 2; }
            if (rules->n_pieces >= MAX_PIECE_ROWS) { fclose(in); return 2; }
            pc = &rules->pieces[rules->n_pieces];
            pc->letter = (char)toupper((unsigned char)f[1][0]);
            pc->hp = v;
            if (op_long(f[4], &pc->range) || op_long(f[5], &pc->damage) || op_long(f[6], &pc->uses_bullet)) {
                fprintf(stderr, "bots_op: bad piece row in %s\n", path);
                fclose(in);
                return 2;
            }
            if (pc->hp < 1 || pc->range < 0 || pc->damage < 0 || (pc->uses_bullet != 0 && pc->uses_bullet != 1)) {
                fprintf(stderr, "bots_op: bad piece row in %s\n", path);
                fclose(in);
                return 2;
            }
            for (int i = 0; i < rules->n_pieces; i++) {
                if (rules->pieces[i].letter == pc->letter) {
                    fprintf(stderr, "bots_op: duplicate piece row in %s\n", path);
                    fclose(in);
                    return 2;
                }
            }
            rules->n_pieces++;
        } else if (!strcmp(f[0], "SETUP")) {
            char *dst;
            rules->n_setup_rows++;
            if (rules->n_setup_rows > MAX_SETUP_ROWS) {
                fprintf(stderr, "bots_op: too many SETUP rows in %s\n", path);
                fclose(in);
                return 2;
            }
            if (nf < 3 || strlen(f[2]) != BOARD_N) {
                fprintf(stderr, "bots_op: bad setup row in %s\n", path);
                fclose(in);
                return 2;
            }
            if (!strcmp(f[1], "back")) dst = rules->setup_back;
            else if (!strcmp(f[1], "front")) dst = rules->setup_front;
            else {
                fprintf(stderr, "bots_op: bad setup row in %s\n", path);
                fclose(in);
                return 2;
            }
            snprintf(dst, BOARD_N + 1, "%s", f[2]);
            if (!strcmp(f[1], "back")) rules->has_back = 1;
            else rules->has_front = 1;
        }
    }
    if (ferror(in)) {
        fprintf(stderr, "bots_op: cannot read %s\n", path);
        fclose(in);
        return 2;
    }
    fclose(in);
    if (!rules->n_rule_rows || !rules->n_pieces) {
        fprintf(stderr, "bots_op: no RULE/PIECE row in %s\n", path);
        return 2;
    }
    if (!rules->has_board_size || !rules->has_start_credits || !rules->has_actions_per_turn ||
        !rules->has_tax_units_per_credit || !rules->has_bullet_price || !rules->has_move_steps) {
        fprintf(stderr, "bots_op: missing RULE row in %s\n", path);
        return 2;
    }
    if (rules->board_size != BOARD_N || rules->start_credits < 0 || rules->actions_per_turn < 0 ||
        rules->tax_units_per_credit < 1 || rules->bullet_price < 0 || rules->move_steps < 1) {
        fprintf(stderr, "bots_op: bad RULE value in %s\n", path);
        return 2;
    }
    if (rules->has_back) {
        for (int x = 0; x < BOARD_N; x++) {
            if (find_piece(rules, rules->setup_back[x]) < 0) {
                fprintf(stderr, "bots_op: bad setup row in %s\n", path);
                return 2;
            }
        }
    }
    if (rules->has_front) {
        for (int x = 0; x < BOARD_N; x++) {
            if (find_piece(rules, rules->setup_front[x]) < 0) {
                fprintf(stderr, "bots_op: bad setup row in %s\n", path);
                return 2;
            }
        }
    }
    return 0;
}

/* Legality predicates shared by apply_row (the `do`/replay path) and cmd_legal,
 * so `legal` lists exactly the actions `do` would accept. Each returns 0 when
 * the action is currently legal for player p, else the exit code `do` gives. */

static int check_move(const State *st, const Rules *rules, long p, long x, long y, long nx, long ny) {
    long dx, dy;
    if (st->winner != 0) return 4;
    if (p != 1 && p != 2) return 3;
    if ((int)p != st->player) return 3;
    if (st->actions <= 0) return 5;
    if (!on_board(x, y) || !on_board(nx, ny)) return 3;
    if (st->board[y][x].owner != (int)p) return 3;
    if (st->board[ny][nx].owner != 0) return 3;
    dx = labs(nx - x);
    dy = labs(ny - y);
    if (!((dy == 0 && dx == rules->move_steps) || (dx == 0 && dy == rules->move_steps))) return 3;
    return 0;
}

static int check_attack(const State *st, const Rules *rules, long p, long x, long y, long tx, long ty,
                        long *damage_out, int *spend_out) {
    long d, damage;
    int idx, spend = 0;
    if (damage_out) *damage_out = 0;
    if (spend_out) *spend_out = 0;
    if (st->winner != 0) return 4;
    if (p != 1 && p != 2) return 3;
    if ((int)p != st->player) return 3;
    if (st->actions <= 0) return 5;
    if (!on_board(x, y) || !on_board(tx, ty)) return 3;
    if (st->board[y][x].owner != (int)p) return 3;
    if (st->board[ty][tx].owner == 0 || st->board[ty][tx].owner == (int)p) return 3;
    idx = find_piece(rules, st->board[y][x].letter);
    if (idx < 0) return 3;
    d = labs(tx - x) + labs(ty - y);
    if (d > rules->pieces[idx].range) return 7;
    if (rules->pieces[idx].uses_bullet) {
        if (st->bullets[p] >= 1) {
            damage = rules->pieces[idx].damage;
            spend = 1;
        } else if (d == 1) {
            damage = 1;
        } else {
            return 6;
        }
    } else {
        damage = rules->pieces[idx].damage;
    }
    if (damage_out) *damage_out = damage;
    if (spend_out) *spend_out = spend;
    return 0;
}

static int check_buy(const State *st, const Rules *rules, long p, const char *item, long n, long *cost_out) {
    long cost;
    if (cost_out) *cost_out = 0;
    if (st->winner != 0) return 4;
    if (p != 1 && p != 2) return 3;
    if ((int)p != st->player) return 3;
    if (st->actions <= 0) return 5;
    if (strcmp(item, "bullets")) return 2;
    if (n < 1) return 2;
    if (rules->bullet_price > 0 && n > LONG_MAX / rules->bullet_price) return 6;
    cost = n * rules->bullet_price;
    if (st->bank[p] < cost) return 6;
    if (cost_out) *cost_out = cost;
    return 0;
}

static int check_end_turn(const State *st, long p) {
    if (st->winner != 0) return 4;
    if (p != 1 && p != 2) return 3;
    if ((int)p != st->player) return 3;
    return 0;
}

static int apply_row(State *st, const Rules *rules, const char *text, ApplyInfo *info) {
    char buf[LINE_BUF];
    char *f[MAX_FIELDS];
    int nf;
    size_t tlen = strlen(text);
    if (info) memset(info, 0, sizeof *info);
    if (tlen >= sizeof buf) return 1;
    memcpy(buf, text, tlen + 1);
    nf = op_split(buf, f, MAX_FIELDS);
    if (nf < 1) return 1;
    if (!strcmp(f[0], "SETUP")) {
        int ib, ifront;
        if (st->have_setup) return 1;
        if (nf == 2 && !strcmp(f[1], "empty")) {
            st->have_setup = 1;
            return 0;
        }
        if (nf != 3) return 1;
        if (strlen(f[1]) != BOARD_N || strlen(f[2]) != BOARD_N) return 1;
        for (int x = 0; x < BOARD_N; x++) {
            if (find_piece(rules, f[1][x]) < 0 || find_piece(rules, f[2][x]) < 0) return 1;
        }
        for (int x = 0; x < BOARD_N; x++) {
            ib = find_piece(rules, f[1][x]);
            ifront = find_piece(rules, f[2][x]);
            if (ib < 0 || ifront < 0) return 1;
            st->board[0][x].letter = rules->pieces[ib].letter;
            st->board[0][x].owner = 1;
            st->board[0][x].hp = rules->pieces[ib].hp;
            st->board[BOARD_N - 1][x].letter = rules->pieces[ib].letter;
            st->board[BOARD_N - 1][x].owner = 2;
            st->board[BOARD_N - 1][x].hp = rules->pieces[ib].hp;
            st->board[1][x].letter = rules->pieces[ifront].letter;
            st->board[1][x].owner = 1;
            st->board[1][x].hp = rules->pieces[ifront].hp;
            st->board[BOARD_N - 2][x].letter = rules->pieces[ifront].letter;
            st->board[BOARD_N - 2][x].owner = 2;
            st->board[BOARD_N - 2][x].hp = rules->pieces[ifront].hp;
        }
        st->have_setup = 1;
        return 0;
    }
    if (!st->have_setup) return 1;
    if (st->winner != 0) return 4;
    if (!strcmp(f[0], "PLACE")) {
        long p, x, y;
        int idx;
        if (nf != 5) return 1;
        if (op_long(f[1], &p) || op_long(f[3], &x) || op_long(f[4], &y)) return 1;
        if (p != 1 && p != 2) return 3;
        if (st->started) return 3;
        if (strlen(f[2]) != 1) return 3;
        idx = find_piece(rules, f[2][0]);
        if (idx < 0) return 3;
        if (!on_board(x, y)) return 3;
        if (st->board[y][x].owner != 0) return 3;
        st->board[y][x].letter = rules->pieces[idx].letter;
        st->board[y][x].owner = (int)p;
        st->board[y][x].hp = rules->pieces[idx].hp;
        return 0;
    }
    if (!strcmp(f[0], "MOVE")) {
        long p, x, y, nx, ny;
        int rc;
        if (nf != 6) return 1;
        if (op_long(f[1], &p) || op_long(f[2], &x) || op_long(f[3], &y) ||
            op_long(f[4], &nx) || op_long(f[5], &ny)) return 1;
        rc = check_move(st, rules, p, x, y, nx, ny);
        if (rc) return rc;
        st->board[ny][nx] = st->board[y][x];
        st->board[y][x].letter = 0;
        st->board[y][x].owner = 0;
        st->board[y][x].hp = 0;
        st->actions--;
        st->started = 1;
        return 0;
    }
    if (!strcmp(f[0], "ATTACK")) {
        long p, x, y, tx, ty, damage;
        int spend = 0, rc;
        Cell *target;
        char killed_letter;
        if (nf != 6) return 1;
        if (op_long(f[1], &p) || op_long(f[2], &x) || op_long(f[3], &y) ||
            op_long(f[4], &tx) || op_long(f[5], &ty)) return 1;
        rc = check_attack(st, rules, p, x, y, tx, ty, &damage, &spend);
        if (rc) return rc;
        if (info) info->damage = damage;
        if (spend) st->bullets[p]--;
        st->actions--;
        st->started = 1;
        target = &st->board[ty][tx];
        target->hp -= damage;
        if (target->hp <= 0) {
            killed_letter = target->letter;
            target->letter = 0;
            target->owner = 0;
            target->hp = 0;
            if (info) {
                info->killed = 1;
                if (killed_letter == 'Q') {
                    info->queen_killed = 1;
                    st->winner = (int)p;
                }
            }
        } else if (info) {
            info->hp_left = target->hp;
        }
        return 0;
    }
    if (!strcmp(f[0], "BUY")) {
        long p, n, cost;
        int rc;
        if (nf != 4) return 1;
        if (op_long(f[1], &p) || op_long(f[3], &n)) return 1;
        rc = check_buy(st, rules, p, f[2], n, &cost);
        if (rc) return rc;
        st->bank[p] -= cost;
        st->bullets[p] += n;
        st->actions--;
        st->started = 1;
        if (info) {
            info->cost = cost;
            info->n = n;
        }
        return 0;
    }
    if (!strcmp(f[0], "END")) {
        long p, units, tax;
        int other, rc;
        if (nf != 2) return 1;
        if (op_long(f[1], &p)) return 1;
        rc = check_end_turn(st, p);
        if (rc) return rc;
        other = (p == 1) ? 2 : 1;
        units = units_of(st, (int)p);
        tax = (units + rules->tax_units_per_credit - 1) / rules->tax_units_per_credit;
#ifdef BOTS_MUT_NO_TAX
        tax = 0;
#endif
        st->started = 1;
        if (info) {
            info->tax_paid = tax;
            info->bank_after = st->bank[p];
            info->next_player = other;
        }
        if (st->bank[p] < tax) {
            st->winner = other;
            if (info) {
                info->bankrupt = 1;
                info->bank_after = st->bank[p];
            }
            return 0;
        }
        st->bank[p] -= tax;
        if (info) info->bank_after = st->bank[p];
        st->player = other;
        st->turn++;
        st->actions = rules->actions_per_turn;
        return 0;
    }
    return 1;
}

static const char *err_text(int rc) {
    switch (rc) {
    case 2: return "usage or bad data";
    case 3: return "illegal move or target";
    case 4: return "game over";
    case 5: return "no actions left";
    case 6: return "not enough credits or bullets";
    case 7: return "out of range";
    default: return "bad ledger row";
    }
}

static int replay_ledger(const char *dir, const Rules *rules, State *st) {
    char path[PATH_BUF];
    char line[LINE_BUF];
    FILE *in;
    init_state(rules, st);
    if (make_path(path, sizeof path, dir, "ledger.txt")) {
        fprintf(stderr, "bots_op: path too long\n");
        return 2;
    }
    in = fopen(path, "r");
    if (!in) {
        fprintf(stderr, "bots_op: cannot open %s\n", path);
        return 2;
    }
    while (fgets(line, sizeof line, in)) {
        size_t len = strlen(line);
        ApplyInfo info;
        int rc;
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) line[--len] = '\0';
        if (len > LEDGER_LINE_MAX) {
            fprintf(stderr, "bots_op: bad ledger row %ld\n", st->rows + 1);
            fclose(in);
            return 1;
        }
        if (st->rows >= MAX_LEDGER_ROWS) {
            fprintf(stderr, "bots_op: too many ledger rows\n");
            fclose(in);
            return 1;
        }
        rc = apply_row(st, rules, line, &info);
        if (rc != 0) {
            fprintf(stderr, "bots_op: bad ledger row %ld: %s\n", st->rows + 1, line);
            fclose(in);
            return 1;
        }
        st->rows++;
    }
    if (ferror(in)) {
        fprintf(stderr, "bots_op: cannot read %s\n", path);
        fclose(in);
        return 2;
    }
    fclose(in);
    if (!st->have_setup) {
        fprintf(stderr, "bots_op: bad ledger row %ld\n", st->rows + 1);
        return 1;
    }
    return 0;
}

static int load_game(const char *dir, Rules *rules, State *st) {
    char path[PATH_BUF];
    int rc;
    if (make_path(path, sizeof path, dir, "bots_rules.pdl")) {
        fprintf(stderr, "bots_op: path too long\n");
        return 2;
    }
    rc = load_rules(path, rules);
    if (rc) return rc;
    return replay_ledger(dir, rules, st);
}

static int append_row(const char *dir, const char *row) {
    char path[PATH_BUF];
    FILE *o;
    if (make_path(path, sizeof path, dir, "ledger.txt")) {
        fprintf(stderr, "bots_op: path too long\n");
        return 2;
    }
    o = fopen(path, "a");
    if (!o) {
        fprintf(stderr, "bots_op: cannot write %s\n", path);
        return 2;
    }
    if (fprintf(o, "%s\n", row) < 0 || fclose(o)) {
        fprintf(stderr, "bots_op: cannot write %s\n", path);
        return 2;
    }
    return 0;
}

static int try_apply(const State *st, const Rules *rules, const char *row, ApplyInfo *info) {
    State copy = *st;
    int rc = apply_row(&copy, rules, row, info);
    if (rc) fprintf(stderr, "bots_op: %s\n", err_text(rc));
    return rc;
}

static int format_row(char *out, size_t cap, const char *fmt, ...) {
    va_list ap;
    int k;
    va_start(ap, fmt);
    k = vsnprintf(out, cap, fmt, ap);
    va_end(ap);
    return (k < 0 || (size_t)k >= cap) ? -1 : 0;
}

static int copy_file(const char *src, const char *dst) {
    FILE *in = fopen(src, "rb");
    FILE *o;
    char buf[1024];
    size_t n;
    if (!in) {
        fprintf(stderr, "bots_op: cannot open %s\n", src);
        return 2;
    }
    o = fopen(dst, "wb");
    if (!o) {
        fprintf(stderr, "bots_op: cannot write %s\n", dst);
        fclose(in);
        return 2;
    }
    while ((n = fread(buf, 1, sizeof buf, in)) > 0) {
        if (fwrite(buf, 1, n, o) != n) {
            fprintf(stderr, "bots_op: cannot write %s\n", dst);
            fclose(in);
            fclose(o);
            remove(dst);
            return 2;
        }
    }
    if (ferror(in) || fclose(o)) {
        fprintf(stderr, "bots_op: cannot write %s\n", dst);
        fclose(in);
        remove(dst);
        return 2;
    }
    fclose(in);
    return 0;
}

static int cmd_new(const char *dir, const char *rules_path, int empty) {
    Rules rules;
    char ledger_path[PATH_BUF];
    char rules_dest[PATH_BUF];
    struct stat sb;
    FILE *o;
    long units;
    int rc = load_rules(rules_path, &rules);
    if (rc) return rc;
    if (!empty && (!rules.has_back || !rules.has_front)) {
        fprintf(stderr, "bots_op: missing SETUP row in %s\n", rules_path);
        return 2;
    }
    if (make_path(ledger_path, sizeof ledger_path, dir, "ledger.txt") ||
        make_path(rules_dest, sizeof rules_dest, dir, "bots_rules.pdl")) {
        fprintf(stderr, "bots_op: path too long\n");
        return 2;
    }
    if (stat(ledger_path, &sb) == 0) {
        fprintf(stderr, "bots_op: ledger already exists in %s\n", dir);
        return 2;
    }
    if (mkdir(dir, 0755) && errno != EEXIST) {
        fprintf(stderr, "bots_op: cannot create %s\n", dir);
        return 2;
    }
    if (copy_file(rules_path, rules_dest)) return 2;
    o = fopen(ledger_path, "w");
    if (!o) {
        fprintf(stderr, "bots_op: cannot write %s\n", ledger_path);
        return 2;
    }
    if (empty) {
        if (fprintf(o, "SETUP|empty\n") < 0) {
            fprintf(stderr, "bots_op: cannot write %s\n", ledger_path);
            fclose(o);
            remove(ledger_path);
            return 2;
        }
        units = 0;
    } else {
        if (fprintf(o, "SETUP|%s|%s\n", rules.setup_back, rules.setup_front) < 0) {
            fprintf(stderr, "bots_op: cannot write %s\n", ledger_path);
            fclose(o);
            remove(ledger_path);
            return 2;
        }
        units = (long)strlen(rules.setup_back) + (long)strlen(rules.setup_front);
    }
    if (fclose(o)) {
        fprintf(stderr, "bots_op: cannot write %s\n", ledger_path);
        remove(ledger_path);
        return 2;
    }
    printf("new %ld %ld\n", units, units);
    return 0;
}

static int cmd_show(const char *dir) {
    Rules rules;
    State st;
    char wbuf[8];
    int rc = load_game(dir, &rules, &st);
    if (rc) return rc;
    for (int y = 0; y < BOARD_N; y++) {
        for (int x = 0; x < BOARD_N; x++) {
            Cell *c = &st.board[y][x];
            char outc;
            if (c->owner == 1) outc = (char)toupper((unsigned char)c->letter);
            else if (c->owner == 2) outc = (char)tolower((unsigned char)c->letter);
            else outc = '.';
            putchar(outc);
        }
        putchar('\n');
    }
    if (st.winner == 0) snprintf(wbuf, sizeof wbuf, "-");
    else snprintf(wbuf, sizeof wbuf, "%d", st.winner);
    printf("turn=%ld player=%d actions=%ld bank1=%ld bank2=%ld bullets1=%ld bullets2=%ld winner=%s\n",
           st.turn, st.player, st.actions, st.bank[1], st.bank[2],
           st.bullets[1], st.bullets[2], wbuf);
    return 0;
}

static int cmd_check(const char *dir) {
    Rules rules;
    State st;
    int rc = load_game(dir, &rules, &st);
    if (rc) return rc;
    printf("ok rows=%ld\n", st.rows);
    return 0;
}

static int cmd_place(const char *dir, const char *player_s, const char *letter_s,
                     const char *x_s, const char *y_s) {
    Rules rules;
    State st;
    ApplyInfo info;
    char row[LINE_BUF];
    long p, x, y;
    int rc;
    if (op_long(player_s, &p) || op_long(x_s, &x) || op_long(y_s, &y) || (p != 1 && p != 2)) {
        fprintf(stderr, "bots_op: usage or bad data\n");
        return 2;
    }
    rc = load_game(dir, &rules, &st);
    if (rc) return rc;
    if (strlen(letter_s) != 1) {
        fprintf(stderr, "bots_op: illegal move or target\n");
        return 3;
    }
    if (format_row(row, sizeof row, "PLACE|%ld|%c|%ld|%ld", p, letter_s[0], x, y)) {
        fprintf(stderr, "bots_op: usage or bad data\n");
        return 2;
    }
    rc = try_apply(&st, &rules, row, &info);
    if (rc) return rc;
    rc = append_row(dir, row);
    if (rc) return rc;
    printf("placed\n");
    return 0;
}

static int cmd_move(const char *dir, const char *x_s, const char *y_s,
                    const char *nx_s, const char *ny_s) {
    Rules rules;
    State st;
    ApplyInfo info;
    char row[LINE_BUF];
    long x, y, nx, ny;
    int rc;
    if (op_long(x_s, &x) || op_long(y_s, &y) || op_long(nx_s, &nx) || op_long(ny_s, &ny)) {
        fprintf(stderr, "bots_op: usage or bad data\n");
        return 2;
    }
    rc = load_game(dir, &rules, &st);
    if (rc) return rc;
    if (format_row(row, sizeof row, "MOVE|%d|%ld|%ld|%ld|%ld", st.player, x, y, nx, ny)) {
        fprintf(stderr, "bots_op: usage or bad data\n");
        return 2;
    }
    rc = try_apply(&st, &rules, row, &info);
    if (rc) return rc;
    rc = append_row(dir, row);
    if (rc) return rc;
    printf("moved\n");
    return 0;
}

static int cmd_attack(const char *dir, const char *x_s, const char *y_s,
                      const char *tx_s, const char *ty_s) {
    Rules rules;
    State st;
    ApplyInfo info;
    char row[LINE_BUF];
    long x, y, tx, ty;
    int rc, p;
    if (op_long(x_s, &x) || op_long(y_s, &y) || op_long(tx_s, &tx) || op_long(ty_s, &ty)) {
        fprintf(stderr, "bots_op: usage or bad data\n");
        return 2;
    }
    rc = load_game(dir, &rules, &st);
    if (rc) return rc;
    p = st.player;
    if (format_row(row, sizeof row, "ATTACK|%d|%ld|%ld|%ld|%ld", p, x, y, tx, ty)) {
        fprintf(stderr, "bots_op: usage or bad data\n");
        return 2;
    }
    rc = try_apply(&st, &rules, row, &info);
    if (rc) return rc;
    rc = append_row(dir, row);
    if (rc) return rc;
    if (info.killed && info.queen_killed) printf("killed winner=%d\n", p);
    else if (info.killed) printf("killed\n");
    else printf("hit hp=%ld\n", info.hp_left);
    return 0;
}

static int cmd_buy(const char *dir, const char *item_s, const char *n_s) {
    Rules rules;
    State st;
    ApplyInfo info;
    char row[LINE_BUF];
    long n;
    int rc;
    if (strcmp(item_s, "bullets") || op_long(n_s, &n)) {
        fprintf(stderr, "bots_op: usage or bad data\n");
        return 2;
    }
    rc = load_game(dir, &rules, &st);
    if (rc) return rc;
    if (format_row(row, sizeof row, "BUY|%d|bullets|%ld", st.player, n)) {
        fprintf(stderr, "bots_op: usage or bad data\n");
        return 2;
    }
    rc = try_apply(&st, &rules, row, &info);
    if (rc) return rc;
    rc = append_row(dir, row);
    if (rc) return rc;
    printf("bought bullets %ld cost %ld\n", info.n, info.cost);
    return 0;
}

static int cmd_end_turn(const char *dir) {
    Rules rules;
    State st;
    ApplyInfo info;
    char row[LINE_BUF];
    int rc;
    rc = load_game(dir, &rules, &st);
    if (rc) return rc;
    if (format_row(row, sizeof row, "END|%d", st.player)) {
        fprintf(stderr, "bots_op: usage or bad data\n");
        return 2;
    }
    rc = try_apply(&st, &rules, row, &info);
    if (rc) return rc;
    rc = append_row(dir, row);
    if (rc) return rc;
    if (info.bankrupt) printf("bankrupt winner=%d\n", info.next_player);
    else printf("tax paid=%ld bank=%ld next=%d\n", info.tax_paid, info.bank_after, info.next_player);
    return 0;
}

static long nearest_enemy_queen_dist(const State *st, int player, long x, long y, int *found) {
    long best = LONG_MAX;
    int other = (player == 1) ? 2 : 1;
    for (int yy = 0; yy < BOARD_N; yy++) {
        for (int xx = 0; xx < BOARD_N; xx++) {
            if (st->board[yy][xx].owner == other &&
                toupper((unsigned char)st->board[yy][xx].letter) == 'Q') {
                long d = labs(x - xx) + labs(y - yy);
                if (d < best) best = d;
            }
        }
    }
    *found = (best != LONG_MAX);
    return *found ? best : 0;
}

static int cmd_legal(const char *dir) {
    Rules rules;
    State st;
    long step;
    int rc = load_game(dir, &rules, &st);
    if (rc) return rc;
    if (st.winner != 0) {
        fprintf(stderr, "bots_op: %s\n", err_text(4));
        return 4;
    }
    printf("PLAYER %d\n", st.player);
    step = rules.move_steps;
    /* Moves: scan y then x; steps up, down, left, right. */
    for (int y = 0; y < BOARD_N; y++) {
        for (int x = 0; x < BOARD_N; x++) {
            long dxs[4], dys[4];
            if (st.board[y][x].owner != st.player) continue;
            dxs[0] = 0;    dys[0] = -step;
            dxs[1] = 0;    dys[1] = step;
            dxs[2] = -step; dys[2] = 0;
            dxs[3] = step;  dys[3] = 0;
            for (int s = 0; s < 4; s++) {
                long nx = x + dxs[s], ny = y + dys[s], advance = 0;
                int fb = 0, fa = 0;
                long before, after;
                if (check_move(&st, &rules, st.player, x, y, nx, ny) != 0) continue;
                before = nearest_enemy_queen_dist(&st, st.player, x, y, &fb);
                after = nearest_enemy_queen_dist(&st, st.player, nx, ny, &fa);
                if (fb && fa) advance = before - after;
                printf("ACT move %d %d %ld %ld ; dmg=0 ; kill=0 ; queen_kill=0 ; cost=0 ; advance=%ld\n",
                       x, y, nx, ny, advance);
            }
        }
    }
    /* Attacks: attacker scan y then x, target scan y then x. */
    for (int y = 0; y < BOARD_N; y++) {
        for (int x = 0; x < BOARD_N; x++) {
            if (st.board[y][x].owner != st.player) continue;
            for (int ty = 0; ty < BOARD_N; ty++) {
                for (int tx = 0; tx < BOARD_N; tx++) {
                    long damage = 0;
                    int spend = 0, kill, queen_kill;
                    Cell *target;
                    if (check_attack(&st, &rules, st.player, x, y, tx, ty, &damage, &spend) != 0) continue;
                    target = &st.board[ty][tx];
                    kill = (damage >= target->hp) ? 1 : 0;
                    queen_kill = (kill && toupper((unsigned char)target->letter) == 'Q') ? 1 : 0;
                    printf("ACT attack %d %d %d %d ; dmg=%ld ; kill=%d ; queen_kill=%d ; cost=0 ; advance=0\n",
                           x, y, tx, ty, damage, kill, queen_kill);
                }
            }
        }
    }
    /* Buy one bullet, if affordable (and actions remain, via check_buy). */
    {
        long cost = 0;
        if (check_buy(&st, &rules, st.player, "bullets", 1, &cost) == 0) {
            printf("ACT buy bullets 1 ; dmg=0 ; kill=0 ; queen_kill=0 ; cost=%ld ; advance=0\n", cost);
        }
    }
    /* end_turn is always legal here (no winner) and always last. */
    if (check_end_turn(&st, st.player) == 0) {
        printf("ACT end_turn ; dmg=0 ; kill=0 ; queen_kill=0 ; cost=0 ; advance=0\n");
    }
    return 0;
}

static int usage(void) {
    fprintf(stderr, "usage: bots_op new <dir> <rules.pdl> [empty] | place <dir> <player> <letter> <x> <y> | show <dir> | do <dir> move|attack|buy|end_turn ... | check <dir> | legal <dir>\n");
    return 2;
}

int main(int argc, char **argv) {
    if (argc >= 2 && !strcmp(argv[1], "new")) {
        int empty = 0;
        if (argc == 5) {
            if (strcmp(argv[4], "empty")) return usage();
            empty = 1;
        } else if (argc != 4) return usage();
        return cmd_new(argv[2], argv[3], empty);
    }
    if (argc >= 2 && !strcmp(argv[1], "show")) {
        if (argc != 3) return usage();
        return cmd_show(argv[2]);
    }
    if (argc >= 2 && !strcmp(argv[1], "check")) {
        if (argc != 3) return usage();
        return cmd_check(argv[2]);
    }
    if (argc >= 2 && !strcmp(argv[1], "legal")) {
        if (argc != 3) return usage();
        return cmd_legal(argv[2]);
    }
    if (argc >= 2 && !strcmp(argv[1], "place")) {
        if (argc != 7) return usage();
        return cmd_place(argv[2], argv[3], argv[4], argv[5], argv[6]);
    }
    if (argc >= 2 && !strcmp(argv[1], "do")) {
        if (argc < 4) return usage();
        if (!strcmp(argv[3], "move")) {
            if (argc != 8) return usage();
            return cmd_move(argv[2], argv[4], argv[5], argv[6], argv[7]);
        }
        if (!strcmp(argv[3], "attack")) {
            if (argc != 8) return usage();
            return cmd_attack(argv[2], argv[4], argv[5], argv[6], argv[7]);
        }
        if (!strcmp(argv[3], "buy")) {
            if (argc != 6) return usage();
            return cmd_buy(argv[2], argv[4], argv[5]);
        }
        if (!strcmp(argv[3], "end_turn")) {
            if (argc != 4) return usage();
            return cmd_end_turn(argv[2]);
        }
        return usage();
    }
    return usage();
}
