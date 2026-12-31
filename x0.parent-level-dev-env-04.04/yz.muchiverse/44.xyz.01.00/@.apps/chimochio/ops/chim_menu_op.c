/*
 * chim_menu_op -- the Chimochio rows of the board's IN-GAME right-click menu.
 *
 * Usage:
 *   chim_menu_op <appdir> <mapdir> <ledger.pdl> <menudir> show <x> <y>
 *   chim_menu_op <appdir> <mapdir> <ledger.pdl> <menudir> do <x> <y> <action> [args]
 *     action: start <mode> | pass | resign <seat> | accept <id> <seat> |
 *             any other chim_play_op verb with its args
 *
 * Writes <menudir>/ctx_menu.chtpm (the markup the board's "ctx" overlay draws)
 * and <menudir>/ctx.txt (visible + position, CTX_AT_X / CTX_AT_Y canvas
 * pixels; unset = keep the old position). `do` runs the sibling chim_play_op
 * and rebuilds the menu with what happened in words (messages.pdl), so a
 * refused action says why and a won match names the winner.
 *
 * The rows come from the ledger: no ledger = Start game; a RESULT row = the
 * winner and Start new game (the old ledger is kept as <ledger>.<n>); else the
 * unit on the clicked cell, the selected unit (right-click one of your units,
 * then right-click where it should act), End turn and Resign.
 * RULE | menu_mode | <mode-id>  one Start row each. RULE | menu_crop | <name>.
 * <ledger>.sel holds the selected unit: a PREFERENCE, deletable.
 * No game rule lives here: every refusal comes from chim_play_op.
 * Exit 0 when the menu was written (refusals included), 2 on usage/file error.
 */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/wait.h>

#define LINE 4096
#define NAME 128
#define PATHB 4096
#define MAXU 512
#define MAXF 256
#define MAXO 64

typedef struct {
    char id[NAME], seat[8], sheet[64], ci[16];
    int x, y, sx, sy, dead, moved;
} Unit;
typedef struct { char unit[NAME], crop[64]; int x, y, on; } Farm;
typedef struct { char id[64], from[8], give[NAME], want[NAME]; int done; } Offer;

static Unit U[MAXU];
static Farm F[MAXF];
static Offer O[MAXO];
static int nU, nF, nO, used, turn_n;
static char seat[8], winner[16], out_why[32][48];
static const char *APP, *MAP, *LEDGER, *DIR_, *SELF;
static int care_page; /* the unit menu's second page: a board overlay is only so tall */
static int ask_resign; /* resigning ends the match, so it asks first (the row under the pointer changes after End turn) */

/* split a pipe row in place, fields trimmed */
static int split(char *s, char **f, int max)
{
    int n = 0;
    while (s && n < max) {
        char *bar = strchr(s, '|');
        if (bar)
            *bar = '\0';
        while (*s == ' ' || *s == '\t')
            s++;
        char *e = s + strlen(s);
        while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\n' || e[-1] == '\r'))
            *--e = '\0';
        f[n++] = s;
        s = bar ? bar + 1 : NULL;
    }
    return n;
}

static int pair(const char *s, int *x, int *y)
{
    return sscanf(s, "%d,%d", x, y) == 2;
}

static Unit *unit(const char *id)
{
    for (int i = 0; i < nU; i++)
        if (strcmp(U[i].id, id) == 0)
            return &U[i];
    return NULL;
}

static Unit *unit_at(int x, int y)
{
    for (int i = 0; i < nU; i++)
        if (!U[i].dead && U[i].x == x && U[i].y == y)
            return &U[i];
    return NULL;
}

/* replay what the menu shows; returns 0 when there is no match yet */
static int replay(void)
{
    nU = nF = nO = used = turn_n = 0;
    seat[0] = winner[0] = '\0';
    memset(out_why, 0, sizeof out_why);
    FILE *f = fopen(LEDGER, "r");
    if (!f)
        return 0;
    char line[LINE], *v[16];
    int rows = 0;
    while (fgets(line, sizeof line, f)) {
        int n = split(line, v, 16);
        Unit *u;
        rows++;
        if (n >= 7 && !strcmp(v[0], "SPAWN")) {
            u = unit(v[1]);
            if (!u && nU < MAXU) {
                u = &U[nU++];
                memset(u, 0, sizeof *u);
                snprintf(u->id, sizeof u->id, "%s", v[1]);
            }
            if (!u)
                continue;
            snprintf(u->seat, sizeof u->seat, "%s", v[2]);
            snprintf(u->sheet, sizeof u->sheet, "%s", v[3]);
            snprintf(u->ci, sizeof u->ci, "%s", v[4]);
            u->sx = atoi(v[5]);
            u->sy = atoi(v[6]);
            if (!u->moved) {
                u->x = u->sx;
                u->y = u->sy;
            }
        } else if (n >= 4 && !strcmp(v[0], "MOVE") && (u = unit(v[1]))) {
            if (pair(v[3], &u->x, &u->y))
                u->moved = 1;
            used += !strcmp(u->seat, seat);
        } else if (n >= 4 && !strcmp(v[0], "CAPTURE")) {
            if ((u = unit(v[3])))
                u->dead = 1;
            if ((u = unit(v[1])))
                used += !strcmp(u->seat, seat);
        } else if (n >= 2 && !strcmp(v[0], "REVIVE") && (u = unit(v[1]))) {
            u->dead = 0;
        } else if (n >= 2 && (!strcmp(v[0], "SKILL") || !strcmp(v[0], "DEFEND")) && (u = unit(v[1]))) {
            used += !strcmp(u->seat, seat);
        } else if (n >= 3 && !strcmp(v[0], "TURN")) {
            turn_n = atoi(v[1]);
            snprintf(seat, sizeof seat, "%s", v[2]);
            used = 0;
        } else if (n >= 3 && !strcmp(v[0], "OUT") && v[1][0] == 'P') {
            int p = atoi(v[1] + 1);
            if (p > 0 && p < 32)
                snprintf(out_why[p], sizeof out_why[p], "%s", n >= 4 ? v[3] : v[2]);
        } else if (n >= 3 && !strcmp(v[0], "RESULT")) {
            snprintf(winner, sizeof winner, "%s", v[2]);
        } else if (n >= 6 && !strcmp(v[0], "FARM") && nF < MAXF) {
            Farm *m = &F[nF++];
            snprintf(m->unit, sizeof m->unit, "%s", v[1]);
            snprintf(m->crop, sizeof m->crop, "%s", v[3]);
            m->on = pair(v[2], &m->x, &m->y);
        } else if (n >= 5 && !strcmp(v[0], "HARVEST")) {
            int x, y;
            if (pair(v[2], &x, &y))
                for (int i = 0; i < nF; i++)
                    if (F[i].x == x && F[i].y == y)
                        F[i].on = 0;
        } else if (n >= 6 && !strcmp(v[0], "OFFER") && nO < MAXO) {
            Offer *o = &O[nO++];
            memset(o, 0, sizeof *o);
            snprintf(o->id, sizeof o->id, "%s", v[1]);
            snprintf(o->from, sizeof o->from, "%s", !strncmp(v[2], "from ", 5) ? v[2] + 5 : v[2]);
            snprintf(o->give, sizeof o->give, "%s", v[4]);
            snprintf(o->want, sizeof o->want, "%s", n >= 7 ? v[6] : v[5]);
        } else if (n >= 2 && !strcmp(v[0], "TRADE")) {
            for (int i = 0; i < nO; i++)
                if (!strcmp(O[i].id, v[1]))
                    O[i].done = 1;
        }
    }
    fclose(f);
    return rows > 0;
}

/* first RULE | <key> | value (nth match) */
static int rule(const char *key, int nth, char *out, size_t cap)
{
    char path[PATHB], line[LINE], *v[8];
    snprintf(path, sizeof path, "%s/rules.pdl", APP);
    FILE *f = fopen(path, "r");
    int found = 0;
    while (f && !found && fgets(line, sizeof line, f))
        if (split(line, v, 8) >= 3 && !strcmp(v[0], "RULE") && !strcmp(v[1], key) && nth-- == 0) {
            snprintf(out, cap, "%s", v[2]);
            found = 1;
        }
    if (f)
        fclose(f);
    return found;
}

/* <file>: <tag> | <key> | <words> */
static int lookup(const char *file, const char *tag, const char *key, char *out, size_t cap)
{
    char path[PATHB], line[LINE], *v[8];
    snprintf(path, sizeof path, "%s/%s", APP, file);
    FILE *f = fopen(path, "r");
    int found = 0;
    while (f && !found && fgets(line, sizeof line, f))
        if (split(line, v, 8) >= 3 && !strcmp(v[0], tag) && !strcmp(v[1], key)) {
            snprintf(out, cap, "%s", v[2]);
            found = 1;
        }
    if (f)
        fclose(f);
    return found;
}

static long long now_ms(void)
{
    const char *fixed = getenv("CHIM_NOW_MS");
    struct timespec t;
    if (fixed && *fixed)
        return atoll(fixed);
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (long long)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

/* run a sibling op, stdout into out; exit code */
static int run(const char *op, char *const args[], char *out, size_t cap)
{
    char path[PATHB];
    const char *slash = strrchr(SELF, '/');
    snprintf(path, sizeof path, "%.*s/%s", slash ? (int)(slash - SELF) : 1, slash ? SELF : ".", op);
    int fd[2], status = 0;
    size_t len = 0;
    ssize_t r;
    char chunk[4096];
    out[0] = '\0';
    if (pipe(fd) != 0)
        return 2;
    pid_t pid = fork();
    if (pid == 0) {
        close(fd[0]);
        dup2(fd[1], STDOUT_FILENO);
        close(fd[1]);
        char *a[32];
        int i = 0;
        for (; args[i] && i < 31; i++)
            a[i] = args[i];
        a[i] = NULL;
        a[0] = path; /* the sibling finds its own siblings from argv[0] */
        execv(path, a);
        _exit(127);
    }
    close(fd[1]);
    while ((r = read(fd[0], chunk, sizeof chunk)) > 0) {
        size_t k = (size_t)r < cap - 1 - len ? (size_t)r : cap - 1 - len;
        memcpy(out + len, chunk, k);
        len += k;
    }
    out[len] = '\0';
    close(fd[0]);
    if (pid < 0 || waitpid(pid, &status, 0) < 0 || !WIFEXITED(status))
        return 2;
    return WEXITSTATUS(status);
}

static void esc(FILE *f, const char *s)
{
    for (; *s; s++) {
        if (*s == '&') fputs("&amp;", f);
        else if (*s == '<') fputs("&lt;", f);
        else if (*s == '>') fputs("&gt;", f);
        else if (*s == '"') fputs("&quot;", f);
        else fputc(*s, f);
    }
}

static void text(FILE *f, const char *s)
{
    fputs("    <text label=\"", f);
    esc(f, s);
    fputs("\" />\n", f);
}

/* a row that runs `do <x> <y> a b c d e` (NULL ends) */
static void row(FILE *f, const char *label, int x, int y, const char *a, const char *b,
                const char *c, const char *d, const char *e)
{
    const char *args[] = {a, b, c, d, e};
    fputs("    <item label=\"", f);
    esc(f, label);
    fprintf(f, "\" action=\"sh -c 'exec &quot;%s&quot; &quot;%s&quot; &quot;%s&quot; &quot;%s&quot; &quot;%s&quot; do %d %d",
            SELF, APP, MAP, LEDGER, DIR_, x, y);
    for (int i = 0; i < 5 && args[i]; i++)
        fprintf(f, " &quot;%s&quot;", args[i]);
    fputs("'\"/>\n", f);
}

static void start_rows(FILE *f, int x, int y, const char *what)
{
    char mode[64], label[128], line[256], path[PATHB], *v[10];
    for (int i = 0; rule("menu_mode", i, mode, sizeof mode); i++) {
        snprintf(label, sizeof label, "%s", mode);
        snprintf(path, sizeof path, "%s/modes.pdl", APP);
        FILE *m = fopen(path, "r");
        char l[LINE];
        while (m && fgets(l, sizeof l, m))
            if (split(l, v, 10) >= 3 && !strcmp(v[0], "MODE") && !strcmp(v[1], mode))
                snprintf(label, sizeof label, "%s", v[2]);
        if (m)
            fclose(m);
        char *t = strstr(label, " TO-TEST");
        if (t)
            *t = '\0';
        snprintf(line, sizeof line, "%s: %s", what, label);
        row(f, line, x, y, "start", mode, NULL, NULL, NULL);
    }
}

static void winner_line(char *out, size_t cap)
{
    const char *how = "";
    for (int p = 1; p < 32; p++) {
        if (!strcmp(out_why[p], "flag_fall")) how = " - the other side ran out of time";
        if (!strcmp(out_why[p], "resigned")) how = " - the other side resigned";
    }
    if (!strcmp(winner, "draw"))
        snprintf(out, cap, "GAME OVER - a draw");
    else
        snprintf(out, cap, "%s WINS THE MATCH%s", winner, how);
}

static void unit_header(FILE *f, const Unit *u)
{
    char line[LINE], path[PATHB], sprite[PATHB] = "", label[NAME + 16];
    int x, y, r, g, b, dir, frame;
    char sheet[64], ci[16];
    snprintf(path, sizeof path, "%s/events.txt", MAP);
    FILE *e = fopen(path, "r");
    while (e && fgets(line, sizeof line, e))
        if (sscanf(line, "%d %d %d %d %d %63s %15s %d %d", &x, &y, &r, &g, &b, sheet, ci, &dir, &frame) == 9 &&
            x == u->sx && y == u->sy && !strcmp(sheet, u->sheet)) {
            snprintf(sprite, sizeof sprite, "%s/sprites/%s_%s_%d_%d.png", APP, sheet, ci, dir, frame);
            break;
        }
    if (e)
        fclose(e);
    snprintf(label, sizeof label, "%s (%s)", u->id, u->seat);
    if (sprite[0] && access(sprite, R_OK) == 0) {
        fputs("    <item label=\"", f);
        esc(f, label);
        fprintf(f, "\" class=\"sprite-inline sprite-big\" sprite=\"%s\" action=\"void\"/>\n", sprite);
    } else {
        text(f, label);
    }
}

/* the clicked unit's derived numbers, as the old menu showed them: one row per op that answers (a refusal prints no row) */
static void unit_stats(FILE *f, const char *id, int all)
{
    char rules[PATHB], classes[PATHB], out[1024];
    snprintf(rules, sizeof rules, "%s/rules.pdl", APP);
    snprintf(classes, sizeof classes, "%s/data/classes.pdl", APP);
    char *const xp[] = {(char *)"chim_xp_op", classes, rules, (char *)LEDGER, (char *)"show", (char *)id, NULL};
    char *const needs[] = {(char *)"chim_life_op", rules, (char *)LEDGER, (char *)"needs", (char *)id, NULL};
    char *const soul[] = {(char *)"chim_soul_op", rules, (char *)LEDGER, (char *)"balance", (char *)id, NULL};
    char *const crime[] = {(char *)"chim_soul_op", rules, (char *)LEDGER, (char *)"crime", (char *)id, NULL};
    const struct { const char *op, *tag; char *const *args; } q[] = {
        {"chim_xp_op.+x", "XP", xp}, {"chim_life_op.+x", "NEEDS", needs},
        {"chim_soul_op.+x", "SOUL", soul}, {"chim_soul_op.+x", "CRIME", crime}};
    for (size_t i = 0; i < sizeof q / sizeof *q; i++)
        if ((all || !strcmp(q[i].tag, "NEEDS")) && run(q[i].op, q[i].args, out, sizeof out) == 0 && !strncmp(out, q[i].tag, strlen(q[i].tag))) {
            out[strcspn(out, "\r\n")] = '\0';
            text(f, out);
        }
}

static int build(int x, int y, const char *msg)
{
    char path[PATHB], tmp[PATHB], line[512], sel[NAME] = "", crop[64] = "";
    int have = replay();
    snprintf(path, sizeof path, "%s/ctx_menu.chtpm", DIR_);
    snprintf(tmp, sizeof tmp, "%s/ctx_menu.chtpm.tmp", DIR_);
    FILE *f = fopen(tmp, "w");
    if (!f) {
        perror(tmp);
        return 2;
    }
    fputs("<window class=\"entity-menu\">\n  <page name=\"main\">\n", f);
    text(f, "Chimochio");
    if (winner[0]) {
        winner_line(line, sizeof line);
        text(f, line);
    }
    if (msg && *msg) {
        /* one row per " / " part, so long reasons stay inside the menu */
        char copy[1024], *p, *q;
        snprintf(copy, sizeof copy, "%s", msg);
        for (p = copy; p; p = q) {
            q = strstr(p, " / ");
            if (q) {
                *q = '\0';
                q += 3;
            }
            text(f, p);
        }
    }
    if (have && !winner[0] && ask_resign) {
        snprintf(line, sizeof line, "%s gives up? This ends the match.", seat);
        text(f, line);
        snprintf(line, sizeof line, "Yes, resign %s", seat);
        row(f, line, x, y, "resign", seat, NULL, NULL, NULL);
        /* Back sits where the Resign row was: a double click cannot resign */
        row(f, "Back", x, y, "back", NULL, NULL, NULL, NULL);
        goto closing;
    }
    if (!have) {
        text(f, "No match yet.");
        start_rows(f, x, y, "Start game");
    } else if (winner[0]) {
        start_rows(f, x, y, "Start new game");
    } else {
        char per[16] = "0";
        rule("actions_per_turn", 0, per, sizeof per);
        int left = atoi(per) - used;
        if (atoi(per) > 0)
            snprintf(line, sizeof line, "Turn %d: %s to play, %d action%s left", turn_n, seat,
                     left > 0 ? left : 0, left == 1 ? "" : "s");
        else
            snprintf(line, sizeof line, "Turn %d: %s to play", turn_n, seat);
        text(f, line);

        char now[32], clk[1024], tl[256] = "";
        snprintf(now, sizeof now, "%lld", now_ms());
        char *const ca[] = {(char *)"chim_clock_op", (char *)LEDGER, now, NULL};
        if (run("chim_clock_op.+x", ca, clk, sizeof clk) == 0) {
            char *save = NULL, *v[5];
            for (char *l = strtok_r(clk, "\n", &save); l; l = strtok_r(NULL, "\n", &save)) {
                int n = split(l, v, 5);
                char *ms = n >= 3 ? strstr(v[n - 1], "remaining_ms=") : NULL;
                if (!ms)
                    continue;
                long long s = atoll(ms + 13) / 1000;
                if (s < 0)
                    s = 0;
                size_t at = strlen(tl);
                snprintf(tl + at, sizeof tl - at, "%s%s %lld:%02lld", at ? "   " : "Time left: ", v[1], s / 60, s % 60);
            }
            if (tl[0])
                text(f, tl);
        }

        snprintf(path, sizeof path, "%s.sel", LEDGER);
        Unit *here = unit_at(x, y);
        if (here && !strcmp(here->seat, seat)) {
            FILE *s = fopen(path, "w");
            if (s) {
                fprintf(s, "%s\n", here->id);
                fclose(s);
            }
        }
        FILE *s = fopen(path, "r");
        if (s) {
            if (fgets(sel, sizeof sel, s))
                sel[strcspn(sel, "\r\n")] = '\0';
            fclose(s);
        }
        Unit *me = unit(sel);
        if (me && (me->dead || strcmp(me->seat, seat)))
            me = NULL;
        char cx[16], cy[16];
        snprintf(cx, sizeof cx, "%d", x);
        snprintf(cy, sizeof cy, "%d", y);
        if (!rule("menu_crop", 0, crop, sizeof crop))
            snprintf(crop, sizeof crop, "wheat");

        if (here && here == me && !care_page) {
            unit_header(f, here);
            unit_stats(f, here->id, 0);
            text(f, "Right-click a square to act there.");
            row(f, "Defend", x, y, "defend", me->id, NULL, NULL, NULL);
            row(f, "Care: eat, drink, sleep, farm...", x, y, "care-page", NULL, NULL, NULL, NULL);
        } else if (here && here == me) {
            text(f, me->id);
            unit_stats(f, me->id, 1);
            snprintf(line, sizeof line, "Eat %s", crop);
            row(f, line, x, y, "eat", me->id, crop, NULL, NULL);
            row(f, "Drink", x, y, "drink", me->id, NULL, NULL, NULL);
            row(f, "Sleep", x, y, "sleep", me->id, NULL, NULL, NULL);
            snprintf(line, sizeof line, "Plant %s here", crop);
            row(f, line, x, y, "plant", me->id, cx, cy, crop);
            for (int i = 0; i < nF; i++)
                if (F[i].on && !strcmp(F[i].unit, me->id)) {
                    char fx[16], fy[16];
                    snprintf(fx, sizeof fx, "%d", F[i].x);
                    snprintf(fy, sizeof fy, "%d", F[i].y);
                    snprintf(line, sizeof line, "Harvest %s at %d,%d", F[i].crop, F[i].x, F[i].y);
                    row(f, line, x, y, "harvest", me->id, fx, fy, NULL);
                }
            row(f, "Back", x, y, "back", NULL, NULL, NULL, NULL);
        } else if (here && strcmp(here->seat, seat)) {
            unit_header(f, here);
            unit_stats(f, here->id, 0);
            if (me) {
                snprintf(line, sizeof line, "Capture with %s", me->id);
                row(f, line, x, y, "capture", me->id, here->id, NULL, NULL);
                snprintf(line, sizeof line, "Skill: bolt from %s", me->id);
                row(f, line, x, y, "skill", me->id, "bolt", cx, cy);
                char id[32], give[NAME + 16], want[NAME + 16];
                snprintf(id, sizeof id, "t%d", nO + 1);
                snprintf(give, sizeof give, "unit:%s:1", me->id);
                snprintf(want, sizeof want, "unit:%s:1", here->id);
                snprintf(line, sizeof line, "Offer trade: %s for this one", me->id);
                row(f, line, x, y, "offer", id, seat, give, want);
            } else {
                text(f, "Right-click one of your units first.");
            }
        } else if (!here) {
            if (me) {
                snprintf(line, sizeof line, "Move %s here", me->id);
                row(f, line, x, y, "move", me->id, cx, cy, NULL);
            } else {
                text(f, "Right-click one of your units to pick it.");
            }
        }
        for (int i = 0; i < nO; i++)
            if (!O[i].done && strcmp(O[i].from, seat)) {
                snprintf(line, sizeof line, "Accept %s: get %s for %s", O[i].id, O[i].give, O[i].want);
                row(f, line, x, y, "accept", O[i].id, seat, NULL, NULL);
            }
        if (care_page && here && here == me)
            goto closing;
        row(f, "End turn", x, y, "pass", NULL, NULL, NULL, NULL);
        snprintf(line, sizeof line, "Resign %s", seat);
        row(f, line, x, y, "ask-resign", NULL, NULL, NULL, NULL);
    }
closing:
    /* close = hide the overlay, never the board window */
    fprintf(f, "    <item label=\"Close\" action=\"sh -c 'printf ctx_visible=0 &gt; &quot;%s/ctx.txt&quot;'\"/>\n", DIR_);
    fputs("  </page>\n</window>\n", f);
    fclose(f);
    snprintf(path, sizeof path, "%s/ctx_menu.chtpm", DIR_);
    if (rename(tmp, path) != 0) {
        perror(path);
        return 2;
    }

    /* ctx.txt: visible, at the click (or where it was) */
    char ax[32] = "", ay[32] = "", l[128];
    snprintf(path, sizeof path, "%s/ctx.txt", DIR_);
    FILE *c = fopen(path, "r");
    while (c && fgets(l, sizeof l, c)) {
        l[strcspn(l, "\r\n")] = '\0';
        if (!strncmp(l, "ctx_x=", 6)) snprintf(ax, sizeof ax, "%s", l + 6);
        if (!strncmp(l, "ctx_y=", 6)) snprintf(ay, sizeof ay, "%s", l + 6);
    }
    if (c)
        fclose(c);
    if (getenv("CTX_AT_X")) snprintf(ax, sizeof ax, "%s", getenv("CTX_AT_X"));
    if (getenv("CTX_AT_Y")) snprintf(ay, sizeof ay, "%s", getenv("CTX_AT_Y"));
    snprintf(tmp, sizeof tmp, "%s/ctx.txt.tmp", DIR_);
    c = fopen(tmp, "w");
    if (!c)
        return 2;
    fputs("ctx_visible=1\n", c);
    if (ax[0])
        fprintf(c, "ctx_x=%s\nctx_y=%s\n", ax, ay[0] ? ay : "0");
    fclose(c);
    return rename(tmp, path) == 0 ? 0 : 2;
}

/* turn chim_play_op's output into the words the player reads */
static void words(const char *out, int code, char *msg, size_t cap)
{
    char copy[8192], w[256] = "", *save = NULL;
    int drained = 0, have = 0;
    snprintf(copy, sizeof copy, "%s", out);
    msg[0] = '\0';
    for (char *l = strtok_r(copy, "\n", &save); l; l = strtok_r(NULL, "\n", &save)) {
        char one[512], *v[6];
        snprintf(one, sizeof one, "%s", l);
        int n = split(one, v, 6);
        if (n >= 2 && !strcmp(v[0], "REFUSE")) {
            if (have++)
                continue; /* the first reason is the one to read */
            if (!lookup("messages.pdl", "TEXT", v[1], w, sizeof w))
                snprintf(w, sizeof w, "Refused: %s", v[1]);
            size_t at = strlen(msg);
            snprintf(msg + at, cap - at, "%sNot allowed. / %s%s%s", at ? " / " : "", w,
                     n >= 3 ? " / " : "", n >= 3 ? v[2] : "");
        } else if (n >= 1 && !strcmp(v[0], "NEEDDRAINED")) {
            drained++;
        } else if (n >= 2 && !strcmp(v[0], "FLAGFALL")) {
            size_t at = strlen(msg);
            snprintf(msg + at, cap - at, "%s%s ran out of time.", at ? " / " : "", v[1]);
        } else if (n >= 3 && !strcmp(v[0], "TURN")) {
            size_t at = strlen(msg);
            snprintf(msg + at, cap - at, "%sTurn ended: %s to play.", at ? " / " : "", v[2]);
        } else if (n >= 2 && (!strcmp(v[0], "STARTED") || !strcmp(v[0], "MOVED") || !strcmp(v[0], "CAPTURED") ||
                              !strcmp(v[0], "DEFENDED") || !strcmp(v[0], "ATE") || !strcmp(v[0], "DRANK") ||
                              !strcmp(v[0], "SLEPT") || !strcmp(v[0], "PLANTED") || !strcmp(v[0], "HARVESTED") ||
                              !strcmp(v[0], "SKILLED") || !strcmp(v[0], "OFFERED") || !strcmp(v[0], "TRADED"))) {
            size_t at = strlen(msg);
            if (!strcmp(v[0], "STARTED"))
                snprintf(msg + at, cap - at, "%sGame started.", at ? " / " : "");
            else
                snprintf(msg + at, cap - at, "%s%s: %s", at ? " / " : "", v[0], v[1]);
        }
    }
    if (drained) {
        size_t at = strlen(msg);
        snprintf(msg + at, cap - at, "%s%d units lost health (hungry, thirsty or tired).", at ? " / " : "", drained);
    }
    if (!msg[0] && code != 0)
        snprintf(msg, cap, "That did not work (code %d).", code);
}

static int do_action(int argc, char **argv, int x, int y)
{
    static char out[65536];
    char msg[1024] = "";
    char *args[24];
    int n = 0, code;
    args[n++] = (char *)"chim_play_op";
    args[n++] = (char *)APP;
    args[n++] = (char *)MAP;
    args[n++] = (char *)LEDGER;
    for (int i = 0; i < argc && n < 22; i++)
        args[n++] = argv[i];
    args[n] = NULL;

    if (!strcmp(argv[0], "start")) {
        replay();
        if (winner[0]) { /* keep the finished match, never delete it */
            char old[PATHB];
            for (int k = 1; k < 100000; k++) {
                snprintf(old, sizeof old, "%s.%d", LEDGER, k);
                if (access(old, F_OK) != 0) {
                    if (rename(LEDGER, old) != 0)
                        perror(old);
                    break;
                }
            }
        }
        char sel[PATHB];
        snprintf(sel, sizeof sel, "%s.sel", LEDGER);
        unlink(sel);
    }
    code = run("chim_play_op.+x", args, out, sizeof out);
    fputs(out, stdout);
    words(out, code, msg, sizeof msg);
    /* accept is only half a trade: carry it out at once */
    if (!strcmp(argv[0], "accept") && code == 0 && argc >= 2) {
        args[4] = (char *)"execute";
        args[5] = argv[1];
        args[6] = NULL;
        code = run("chim_play_op.+x", args, out, sizeof out);
        fputs(out, stdout);
        words(out, code, msg, sizeof msg);
    }
    if (!strcmp(argv[0], "pass") || !strcmp(argv[0], "start")) {
        char sel[PATHB];
        snprintf(sel, sizeof sel, "%s.sel", LEDGER);
        unlink(sel);
    }
    return build(x, y, msg);
}

int main(int argc, char **argv)
{
    int is_show = argc == 8 && !strcmp(argv[5], "show");
    int is_do = argc >= 9 && !strcmp(argv[5], "do");
    if (!is_show && !is_do) {
        fprintf(stderr, "usage: chim_menu_op <appdir> <mapdir> <ledger> <menudir> show <x> <y> | do <x> <y> <action> [args]\n");
        return 2;
    }
    SELF = argv[0];
    APP = argv[1];
    MAP = argv[2];
    LEDGER = argv[3];
    DIR_ = argv[4];
    int x = atoi(argv[6]), y = atoi(argv[7]);
    char parent[PATHB];
    snprintf(parent, sizeof parent, "%s", LEDGER);
    char *slash = strrchr(parent, '/');
    if (slash) {
        *slash = '\0';
        mkdir(parent, 0755);
    }
    if (is_show)
        return build(x, y, "");
    if (!strcmp(argv[8], "care-page") || !strcmp(argv[8], "ask-resign") || !strcmp(argv[8], "back")) { /* a page turn, no game action */
        care_page = argv[8][0] == 'c';
        ask_resign = argv[8][0] == 'a';
        return build(x, y, "");
    }
    return do_action(argc - 8, argv + 8, x, y);
}
