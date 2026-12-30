/* tmojio_say_op <words.pdl> <events.txt> "<heard text>" - one heard sentence -> one game command. Prints ONE line, changes nothing.
 * CMD | <command> [; <command>]  exit 0     NONE | not an order  exit 1     ASK | <question>  exit 4     usage / unreadable file  exit 2
 * THE NOT-AN-ORDER RULE: unknown words (3 at most) are forgiven only when the sentence names a monster AND says where to go or who to boop ("move slime down two tiles", the owner's first real try, 2026-12-28).
 * Any other sentence with an unknown word is NONE; a `no` word (dont, not, wait, no, why ...) always is, wherever it stands. NONE | did not understand: <word> = it sounded like an order, so the player should be told.
 * A sentence ending in "?" is ASKed back instead of obeyed, unless it holds a `request` word (can you, could you) or only shows where to go.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o tmojio_say_op tmojio_say_op.c */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define BLUE 1
#define ORANGE 2
#define BOARD 7
#define MAXW 512
#define MAXU 64
#define MAXT 64

typedef struct { char heard[48], mean[24], role[16]; int team; } Word;   /* team 0 = a WORD row, else a NAME row */
typedef struct { int x, y, team, id; char role[16]; } Unit;
static Word W[MAXW]; static int nw;
static Unit U[MAXU]; static int nu;

static int ask(const char *q) { printf("ASK | %s\n", q); return 4; }
static int none(void) { puts("NONE | not an order"); return 1; }
static int asked;   /* the sentence is a question and not a polite request */
static int order(const char *cmd) {
    if (asked) return ask("Was that a question? Say it again without asking.");
    printf("CMD | %s\n", cmd); return 0;
}
/* does the sentence end in "?" (closing quotes, brackets and spaces after it do not count) */
static int ends_asking(const char *s) {
    size_t n = strlen(s);
    while (n && (isspace((unsigned char)s[n - 1]) || strchr("\"')]", s[n - 1]))) n--;
    return n && s[n - 1] == '?';
}

static char *trim(char *s) {
    while (isspace((unsigned char)*s)) s++;
    char *e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1])) *--e = 0;
    return s;
}

static int load_words(const char *path) {
    FILE *f = fopen(path, "r"); if (!f) return 0;
    char ln[256];
    while (fgets(ln, sizeof ln, f) && nw < MAXW) {
        char *col[4] = {0}, *p = ln, *tok; int n = 0;
        while (n < 4 && (tok = strsep(&p, "|"))) col[n++] = trim(tok);
        Word w = {0};
        if (n == 3 && !strcmp(col[0], "WORD")) {
            snprintf(w.mean, sizeof w.mean, "%s", col[2]);
        } else if (n == 4 && !strcmp(col[0], "NAME")) {
            w.team = !strcmp(col[2], "blue") ? BLUE : !strcmp(col[2], "orange") ? ORANGE : 0;
            if (!w.team) continue;
            snprintf(w.role, sizeof w.role, "%s", col[3]);
        } else continue;
        snprintf(w.heard, sizeof w.heard, "%s", col[1]);
        W[nw++] = w;
    }
    int ok = !ferror(f) && nw > 0; fclose(f); return ok;
}

static int load_events(const char *path) {
    FILE *f = fopen(path, "r"); if (!f) return 0;
    char ln[256];
    while (fgets(ln, sizeof ln, f) && nu < MAXU) {
        Unit u; char team[8]; int r, g, b;
        if (sscanf(ln, "%d %d %d %d %d rig:%7[a-z]_%15[a-z]_%d", &u.x, &u.y, &r, &g, &b, team, u.role, &u.id) != 8) continue;
        u.team = !strcmp(team, "blue") ? BLUE : !strcmp(team, "orange") ? ORANGE : 0;
        if (u.team) U[nu++] = u;
    }
    int ok = !ferror(f); fclose(f); return ok;
}

/* lower-case words; apostrophes (straight or curly) vanish; other punctuation separates. Returns the count, -1 = too long. */
static int split(const char *s, char t[MAXT][48]) {
    int n = 0, len = 0;
    for (const unsigned char *c = (const unsigned char *)s; ; c++) {
        if (*c == '\'') continue;
        if (c[0] == 0xE2 && c[1] == 0x80 && (c[2] == 0x98 || c[2] == 0x99)) { c += 2; continue; }
        if (*c && (isalnum(*c) || *c >= 128)) {
            if (n >= MAXT || len >= 47) return -1;
            t[n][len++] = (char)tolower(*c);
        } else {
            if (len) { t[n++][len] = 0; len = 0; }
            if (!*c) return n;
        }
    }
}

/* add v to a small set of distinct values */
static void put(int *set, int *n, int v) {
    for (int i = 0; i < *n; i++) if (set[i] == v) return;
    if (*n < MAXU) set[(*n)++] = v;
}

/* a named monster is team*256 + role index (the index of its first NAME row); find its unit on the board */
static const char *role_of(int key) { return W[(key >> 8) - 1].role; }
static int key_of(int row, int team) { return ((row + 1) << 8) | team; }
static int find(int key, const Unit **out) {
    int c = 0;
    for (int i = 0; i < nu; i++) if (U[i].team == (key & 255) && !strcmp(U[i].role, role_of(key))) { *out = &U[i]; c++; }
    return c;
}
static int resolve(int key, const Unit **out) {   /* 0 = found exactly one, else it has already asked */
    int c = find(key, out); char q[128];
    if (c == 1) return 0;
    if (c == 0) snprintf(q, sizeof q, "There is no %s on the board. Who do you mean?", role_of(key));
    else snprintf(q, sizeof q, "There is more than one %s. Which one?", role_of(key));
    return ask(q);
}
static int which(int a, int b) {
    char q[128]; snprintf(q, sizeof q, "Which one: %s or %s?", role_of(a), role_of(b)); return ask(q);
}

int main(int argc, char **argv) {
    if (argc != 4) { fprintf(stderr, "usage: tmojio_say_op <words.pdl> <events.txt> \"<heard text>\"\n"); return 2; }
    if (!load_words(argv[1])) { fprintf(stderr, "tmojio_say_op: cannot read words from %s\n", argv[1]); return 2; }
    if (!load_events(argv[2])) { fprintf(stderr, "tmojio_say_op: cannot read %s\n", argv[2]); return 2; }
    static char t[MAXT][48];
    int nt = split(argv[3], t); if (nt <= 0) return none();

    int unk = 0, neg = 0; char uw[48] = "";   /* words not in words.pdl */
    int last_to = 0;   /* the sentence ends in "to": maybe a misheard "two" */
    int boop = 0, move = 0, show = 0, end = 0, neu = 0, skills = 0, items = 0, autoplay = 0, byhand = 0, request = 0, with = 0, pending = 0, clash = 0;
    int dirs[MAXU], nd = 0, nums[MAXU], nn = 0, mine[MAXU], nm = 0, foes[MAXU], nf = 0, own[MAXU], no = 0;

    for (int i = 0; i < nt; ) {
        int hit = -1, len;
        for (len = 4; len > 0 && hit < 0; len--) {            /* longest phrase first */
            if (i + len > nt) continue;
            char ph[200]; int l = 0;
            for (int k = 0; k < len; k++) l += snprintf(ph + l, sizeof ph - (size_t)l, "%s%s", k ? " " : "", t[i + k]);
            for (int r = 0; r < nw; r++) if (!strcmp(W[r].heard, ph)) { hit = r; break; }
            if (hit >= 0) break;
        }
        if (hit < 0) {
            char *e; long v = strtol(t[i], &e, 10);           /* digits */
            if (*e) { if (!unk++) snprintf(uw, sizeof uw, "%s", t[i]); i++; continue; }
            put(nums, &nn, v > 99 ? 99 : (int)v); i++; continue;
        }
        i += len;
        Word *w = &W[hit];
        if (w->team) {                                        /* a name */
            int mask = 0, row = -1;
            for (int r = 0; r < nw; r++) if (W[r].team && !strcmp(W[r].heard, w->heard)) mask |= W[r].team;
            for (int r = 0; r < nw; r++) if (W[r].team && !strcmp(W[r].role, w->role)) { row = r; break; }
            int team = mask;
            if (pending) { if (!(mask & pending)) clash = 1; team = pending; }
            else if (mask == (BLUE | ORANGE)) team = (boop && !with) ? ORANGE : BLUE;
            int key = key_of(row, team);
            if (boop && !with && team == BLUE) put(own, &no, key);   /* "boop my leaf", "boop the dragon" */
            else if (team == BLUE) put(mine, &nm, key);
            else put(foes, &nf, key);
            pending = 0; with = 0;
            continue;
        }
        const char *m = w->mean; int v;
        if (!strcmp(m, "no")) neg = 1;
        else if (!strcmp(m, "to")) last_to = i == nt;
        else if (!strcmp(m, "move")) move = 1;
        else if (!strcmp(m, "boop")) boop = 1;
        else if (!strcmp(m, "show")) show = 1;
        else if (!strcmp(m, "end")) end = 1;
        else if (!strcmp(m, "new")) neu = 1;
        else if (!strcmp(m, "skills")) skills = 1;
        else if (!strcmp(m, "items")) items = 1;
        else if (!strcmp(m, "auto")) autoplay = 1;
        else if (!strcmp(m, "manual")) byhand = 1;
        else if (!strcmp(m, "with")) with = 1;
        else if (!strcmp(m, "request")) request = 1;
        else if (!strcmp(m, "up")) put(dirs, &nd, 0);
        else if (!strcmp(m, "down")) put(dirs, &nd, 1);
        else if (!strcmp(m, "left")) put(dirs, &nd, 2);
        else if (!strcmp(m, "right")) put(dirs, &nd, 3);
        else if (sscanf(m, "num %d", &v) == 1) put(nums, &nn, v);
        else if (!strcmp(m, "team blue")) pending = BLUE;
        else if (!strcmp(m, "team orange")) pending = ORANGE;
    }

    if (neg) return none();
    if (unk) {
        int named = nm || nf || no;
        if (unk > 3 || !named || !(nd || (boop && nf))) {
            if (unk <= 3 && ((named && (move || boop || nn)) || (nd && nn))) { printf("NONE | did not understand: %s\n", uw); return 1; }
            return none();
        }
    }
    asked = !request && ends_asking(argv[3]);
    int acts = boop || move || show || skills || items || nd || nm || nf || no;
    if (autoplay || byhand) {   /* who plays your team: only when the sentence is about nothing else */
        if (unk || acts || nn || end || neu || (autoplay && byhand)) return none();
        return order(autoplay ? "auto_on" : "auto_off");
    }
    if (end || neu) {
        if (end && neu) return ask("End your turn, or start a new game?");
        if (acts || nn) return ask(end ? "Do you want to end your turn?" : "Do you want a new game?");
        if (asked) return ask(end ? "Do you want to end your turn? Say end turn." : "Do you want a new game? Say new game.");
        return order(end ? "end" : "new");
    }
    if (!acts) return none();
    if (boop && !nm && !nf && !no) return none();   /* an attack word with no monster or enemy named is room talk */
    if (clash) return ask("Which monster do you mean?");

    const Unit *a = NULL, *f = NULL; int rc; char q[128];
    if (boop) {
        if (nd || nn) return ask("Boop or move? Say one.");
        if (nf > 1) return which(foes[0], foes[1]);
        if (nm > 1) return which(mine[0], mine[1]);
        if (!nf) return ask(no ? "That one is yours. Boop who?" : "Boop who?");
        if (no) return ask("That one is yours. Boop who?");
        if (nm && (rc = resolve(mine[0], &a))) return rc;
        if ((rc = resolve(foes[0], &f))) return rc;
        if (a) snprintf(q, sizeof q, "take_%d ; boop_%d", a->id, f->id);
        else snprintf(q, sizeof q, "boop_%d", f->id);
        return order(q);
    }
    if (nf) {
        if (nd) return ask("That one is not yours. Which of your monsters?");
        snprintf(q, sizeof q, "Do you want to boop the %s?", role_of(foes[0])); return ask(q);
    }
    if (nm > 1) return which(mine[0], mine[1]);
    if (nm && (rc = resolve(mine[0], &a))) return rc;
    char take[24] = ""; if (a) snprintf(take, sizeof take, "take_%d ; ", a->id);

    if (skills || items) {
        if ((skills && items) || nd || nn) return ask("What do you want to do? Say one thing.");
        snprintf(q, sizeof q, "%s%s", take, skills ? "cmd_skills" : "cmd_items"); return order(q);
    }
    if (show) {                                               /* looking never moves anybody */
        if (!a && !move) return ask("Show you what?");
        printf("CMD | %scmd_move\n", take); return 0;
    }
    if (nd > 1) return ask("Which way? Say one way.");
    if (nn > 1 || (nd && !nn && last_to)) return ask("How many squares?");
    if (!nd) {
        if (!move && !nn) { snprintf(q, sizeof q, "take_%d", a->id); return order(q); }   /* only a name is left */
        if (!a) return ask("Who should move, and which way?");
        snprintf(q, sizeof q, "Which way should %s go?", a->role); return ask(q);
    }
    if (!a) return ask("Who should move?");
    int n = nn ? nums[0] : 1;
    if (n < 1) return ask("How many squares?");
    static const int dx[4] = {0, 0, -1, 1}, dy[4] = {-1, 1, 0, 0};
    int x = a->x + dx[dirs[0]] * n, y = a->y + dy[dirs[0]] * n;
    if (x < 0 || x >= BOARD || y < 0 || y >= BOARD) return ask("That is off the board. Where to?");
    snprintf(q, sizeof q, "%shopto_%d_%d", take, x, y);
    return order(q);
}
