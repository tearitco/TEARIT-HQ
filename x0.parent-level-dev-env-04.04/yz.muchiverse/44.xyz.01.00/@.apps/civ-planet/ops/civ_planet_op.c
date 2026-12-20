#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LINE_LIMIT 400
#define LINE_BUF 512
#define MAX_FIELDS 8

static int read_line(FILE *f, char *buf, size_t cap)
{
    size_t len;

    if (cap == 0 || fgets(buf, (int)cap, f) == NULL)
        return 0;
    len = strlen(buf);
    if (len > 0 && buf[len - 1] != '\n' && !feof(f)) {
        int ch;
        while ((ch = fgetc(f)) != EOF && ch != '\n') {
        }
    }
    while (len > 0 && (buf[len - 1] == '\n' || buf[len - 1] == '\r'))
        buf[--len] = '\0';
    return 1;
}

static void trim(char *s)
{
    size_t len = strlen(s);
    size_t start = 0;

    while (start < len && isspace((unsigned char)s[start]))
        start++;
    while (len > start && isspace((unsigned char)s[len - 1]))
        len--;
    if (start > 0)
        memmove(s, s + start, len - start);
    s[len - start] = '\0';
}

static int split_pipe(char *s, char *out[], int max)
{
    int n = 0;
    char *p = s;

    while (n < max) {
        char *bar = strchr(p, '|');
        if (bar != NULL)
            *bar = '\0';
        trim(p);
        out[n++] = p;
        if (bar == NULL)
            break;
        p = bar + 1;
    }
    return n;
}

static int parse_ll(const char *s, long long *out)
{
    char *end;
    long long v;

    if (s == NULL || *s == '\0')
        return 0;
    errno = 0;
    v = strtoll(s, &end, 10);
    if (errno != 0 || end == s || *end != '\0')
        return 0;
    *out = v;
    return 1;
}

static int parse_int(const char *s, int *out)
{
    long long v;

    if (!parse_ll(s, &v) || v < INT_MIN || v > INT_MAX)
        return 0;
    *out = (int)v;
    return 1;
}

static int parse_double(const char *s, double *out)
{
    char *end;
    double v;

    if (s == NULL || *s == '\0')
        return 0;
    errno = 0;
    v = strtod(s, &end);
    if (errno != 0 || end == s || *end != '\0')
        return 0;
    *out = v;
    return 1;
}

static int valid_player(const char *p)
{
    size_t n = strlen(p);
    size_t i;

    if (n < 1 || n > 24)
        return 0;
    for (i = 0; i < n; i++) {
        unsigned char c = (unsigned char)p[i];
        if (!isalnum(c) && c != '_')
            return 0;
    }
    return 1;
}

static int token_fields(const char *tok)
{
    int count = 0;
    const char *p = tok;

    for (;;) {
        const char *comma = strchr(p, ',');
        size_t len = comma ? (size_t)(comma - p) : strlen(p);
        size_t i;

        if (len == 0)
            return 0;
        for (i = 0; i < len; i++)
            if (!isdigit((unsigned char)p[i]))
                return 0;
        count++;
        if (comma == NULL)
            break;
        p = comma + 1;
    }
    return (count == 2 || count == 3) ? count : 0;
}

/* HAND FIX 2026-12-20: a real planet row is N tokens x up to 8 bytes (about 1,400 bytes at N=200); the worker draft used a 512-byte buffer and skipped lines over 400 bytes (my spec said so), which made every real row malformed. Cell rows get their own large buffer and are never skipped. */
#define CELL_LINE 32768
static int read_cells(const char *path, int n, int tx, int ty, int *land)
{
    FILE *f;
    static char line[CELL_LINE];
    int marker = 0;
    int row;

    f = fopen(path, "r");
    if (f == NULL)
        return 0;
    while (read_line(f, line, sizeof line)) {
        if (strlen(line) > LINE_LIMIT)
            continue;
        if (strcmp(line, "cells") == 0) {
            marker = 1;
            break;
        }
    }
    if (!marker) {
        fclose(f);
        return 0;
    }
    *land = 0;
    row = 0;
    while (row < n) {
        int col = 0;
        char *p;

        if (!read_line(f, line, sizeof line)) {
            fclose(f);
            return 0;
        }
        p = line;
        for (;;) {
            char *end;
            int fields;

            if (*p == '\0')
                break;
            end = strchr(p, ' ');
            if (end != NULL)
                *end = '\0';
            fields = token_fields(p);
            if (fields == 0 || col >= n) {
                fclose(f);
                return 0;
            }
            if (row == ty && col == tx)
                *land = (atoi(p) >= 2);   /* HAND FIX 2026-12-20: land = floor slot >= 2 (1 sea, 2 grass, 3 sand, 4 snow, 5 forest, 7 placed). The worker/spec rule "three fields = land" was WRONG: every on-disc tile has three fields (26612 of them = the whole disc). */
            col++;
            if (end == NULL)
                break;
            p = end + 1;
        }
        if (col != n) {
            fclose(f);
            return 0;
        }
        row++;
    }
    fclose(f);
    return 1;
}

static int read_citygap(const char *path, long long *gap)
{
    FILE *f;
    char line[LINE_BUF];
    int ok = 0;

    f = fopen(path, "r");
    if (f == NULL)
        return 0;
    while (read_line(f, line, sizeof line)) {
        char *fields[MAX_FIELDS];
        int nf;

        if (strlen(line) > LINE_LIMIT)
            continue;
        nf = split_pipe(line, fields, MAX_FIELDS);
        if (nf >= 3 && strcmp(fields[0], "RULE") == 0 &&
            strcmp(fields[1], "citygap") == 0) {
            ok = parse_ll(fields[2], gap);
            break;
        }
    }
    fclose(f);
    return ok;
}

static int parse_city_line(char *line, char *player, size_t pcap,
                           long long *x, long long *y)
{
    char *fields[MAX_FIELDS];
    int nf;
    size_t plen;

    /* civ_op output: "unit id civN kind x y ..." and "city id civN x y ..." (civ_op units | cities) */
    if (strncmp(line, "unit ", 5) == 0 || strncmp(line, "city ", 5) == 0) {
        char id[64], kind[64];
        int civ;
        if (line[0] == 'u' ? sscanf(line, "unit %63s civ%d %63s %lld %lld", id, &civ, kind, x, y) == 5
                              : sscanf(line, "city %63s civ%d %lld %lld", id, &civ, x, y) == 4) {
            snprintf(player, pcap, "civ%d", civ);
            return 1;
        }
        return 0;
    }
    if (strncmp(line, "CITY |", 6) != 0)
        return 0;
    nf = split_pipe(line, fields, MAX_FIELDS);
    if (nf < 4)
        return 0;
    if (!parse_ll(fields[2], x) || !parse_ll(fields[3], y))
        return 0;
    plen = strlen(fields[1]);
    if (plen >= pcap)
        plen = pcap - 1;
    memcpy(player, fields[1], plen);
    player[plen] = '\0';
    return 1;
}

static int ledger_has_near(const char *path, int x, int y, long long gap)
{
    FILE *f;
    char line[LINE_BUF];
    int near = 0;

    f = fopen(path, "r");
    if (f == NULL)
        return 0;
    while (!near && read_line(f, line, sizeof line)) {
        char player[LINE_BUF];
        long long cx, cy;
        __int128 dx, dy, dist;

        if (strlen(line) > LINE_LIMIT)
            continue;
        if (!parse_city_line(line, player, sizeof player, &cx, &cy))
            continue;
        dx = (__int128)cx - (__int128)x;
        dy = (__int128)cy - (__int128)y;
        if (dx < 0)
            dx = -dx;
        if (dy < 0)
            dy = -dy;
        dist = dx + dy;
        if (dist < (__int128)gap)
            near = 1;
    }
    fclose(f);
    return near;
}

static int cmd_cities(const char *path)
{
    FILE *f;
    char line[LINE_BUF];
    long long count = 0;

    f = fopen(path, "r");
    if (f != NULL) {
        while (read_line(f, line, sizeof line)) {
            char player[LINE_BUF];
            long long x, y;

            if (strlen(line) > LINE_LIMIT)
                continue;
            if (!parse_city_line(line, player, sizeof player, &x, &y))
                continue;
            printf("CITY %s %lld %lld\n", player, x, y);
            count++;
        }
        fclose(f);
    }
    printf("n=%lld\n", count);
    return 0;
}

static int cmd_found(int argc, char **argv)
{
    const char *cells_path, *rules_path, *ledger_path, *player;
    int n, x, y;
    double r, c;
    long long gap;
    int land = 0;
    FILE *f;

    if (argc != 10)
        return 2;
    cells_path = argv[2];
    rules_path = argv[5];
    ledger_path = argv[6];
    player = argv[7];
    if (!parse_int(argv[3], &n) || n < 1)
        return 2;
    if (!parse_double(argv[4], &r))
        return 2;
    if (!parse_int(argv[8], &x) || !parse_int(argv[9], &y))
        return 2;
    if (!read_cells(cells_path, n, x, y, &land))
        return 2;
    if (!valid_player(player))
        return 2;
    if (x < 0 || x >= n || y < 0 || y >= n)
        return 2;
    if (!read_citygap(rules_path, &gap))
        return 2;
    c = (n - 1) / 2.0;
    if (hypot((double)x - c, c - (double)y) > r) {
        printf("fail off\n");
        return 3;
    }
    if (!land) {
        printf("fail sea\n");
        return 4;
    }
    if (ledger_has_near(ledger_path, x, y, gap)) {
        printf("fail gap\n");
        return 5;
    }
    f = fopen(ledger_path, "a");
    if (f == NULL)
        return 2;
    fprintf(f, "CITY | %s | %d | %d\n", player, x, y);
    if (fclose(f) != 0)
        return 2;
    printf("FOUND %s %d %d\n", player, x, y);
    return 0;
}

/* project (2026-12-20, hand-written, the page the owner sees): copy <cells.txt> to <out> and set the floor slot of every CITY tile of <ledger> to <slot>
 * (the globe draws a slot as a coloured tile; 7 = the pink raised pillar). A projection: safe to delete, rewritten byte for byte from the ledger.
 * usage: civ_planet_op project <cells.txt> <N> <ledger> <out_cells.txt> <slot>   -> `PROJECT <cities marked>`; exit 2 bad input, 3 a city outside the grid */
static int cmd_project(int argc, char **argv)
{
    static char rows[256][CELL_LINE];
    char head[64][LINE_BUF];
    int n, slot, nh = 0, i, marked = 0;
    FILE *f, *o;
    char line[LINE_BUF];
    if (argc != 7 || !parse_int(argv[3], &n) || !parse_int(argv[6], &slot) || n < 1 || n > 256 || slot < 0 || slot > 99)
        return 2;
    f = fopen(argv[2], "r");
    if (!f)
        return 2;
    for (;;) {
        if (!read_line(f, line, sizeof line) || nh >= 63) { fclose(f); return 2; }
        snprintf(head[nh++], LINE_BUF, "%s", line);
        if (strcmp(line, "cells") == 0)
            break;
    }
    for (i = 0; i < n; i++)
        if (!read_line(f, rows[i], CELL_LINE)) { fclose(f); return 2; }
    fclose(f);
    f = fopen(argv[4], "r");
    while (f && read_line(f, line, sizeof line)) {
        char player[LINE_BUF];
        long long cx, cy;
        char *p, *q;
        int col = 0;
        static char tmp[CELL_LINE];
        size_t used = 0;
        if (!parse_city_line(line, player, sizeof player, &cx, &cy))
            continue;
        if (cx < 0 || cy < 0 || cx >= n || cy >= n) { fclose(f); return 3; }
        tmp[0] = 0;
        for (p = rows[cy]; *p; col++) {
            size_t tl;
            q = strchr(p, ' ');
            tl = q ? (size_t)(q - p) : strlen(p);
            if (col == cx) {
                char *comma = memchr(p, ',', tl);
                int w = snprintf(tmp + used, sizeof tmp - used, "%s%d%.*s", used ? " " : "", slot, (int)(comma ? tl - (size_t)(comma - p) : 0), comma ? comma : "");
                if (w < 0 || (size_t)w >= sizeof tmp - used) { fclose(f); return 2; }
                used += (size_t)w;
            } else {
                int w = snprintf(tmp + used, sizeof tmp - used, "%s%.*s", used ? " " : "", (int)tl, p);
                if (w < 0 || (size_t)w >= sizeof tmp - used) { fclose(f); return 2; }
                used += (size_t)w;
            }
            p = q ? q + 1 : p + tl;
        }
        memcpy(rows[cy], tmp, used + 1);
        marked++;
    }
    if (f)
        fclose(f);
    o = fopen(argv[5], "w");
    if (!o)
        return 2;
    for (i = 0; i < nh; i++)
        fprintf(o, "%s\n", head[i]);
    for (i = 0; i < n; i++)
        fprintf(o, "%s\n", rows[i]);
    if (fclose(o) != 0)
        return 2;
    printf("PROJECT %d\n", marked);
    return 0;
}

/* events <points.txt> <events.txt>: the SAME piece rows civ_op project writes for the 2D desk (settler = item:settler cube, warrior etc. = block pillar, city = tree:2:0:1 tower), coloured by civ, so the globe shows the 2D units extruded */
static int cmd_events(int argc, char **argv)  /* [frame] = 1: the second walk frame (_b) of settler/warrior/phalanx, so units step between turns */
{
    /* events <points.txt> <events.txt>: one event row per unit and city of a civ_op turn, as the game's SPRITE pieces (2026-12-20): `x y 255 255 255 civ<N>_<kind> 0 0 0`, drawn by the engine from shared/brixels/civ<N>_<kind>-front.txt and extruded like every other sprite. settler/warrior/phalanx/legion by unit kind; a city by size: 1-2 small, 3-5 mid, 6+ large. Other kinds (apollo and parts) are skipped until they have art. */
    FILE *f, *o;
    char line[LINE_BUF], nb[96];
    int frame = argc == 5 ? atoi(argv[4]) : 0;
    int n = 0;
    if ((argc != 4 && argc != 5) || !(f = fopen(argv[2], "r")))
        return 2;
    if (!(o = fopen(argv[3], "w"))) { fclose(f); return 2; }
    while (read_line(f, line, sizeof line)) {
        char id[64], kind[64], who[LINE_BUF];
        long long x, y;
        int civ, isunit = strncmp(line, "unit ", 5) == 0;
        const char *name = NULL;
        if (!parse_city_line(line, who, sizeof who, &x, &y) || sscanf(who, "civ%d", &civ) != 1 || civ < 1 || civ > 4)
            continue;
        if (isunit) {
            if (sscanf(line, "unit %63s civ%*d %63s", id, kind) != 2) continue;
            if (!strcmp(kind, "settler") || !strcmp(kind, "warrior") || !strcmp(kind, "phalanx") || !strcmp(kind, "legion")) name = kind;
        } else {
            const char *sz = strstr(line, "size=");
            int size = sz ? atoi(sz + 5) : 1;
            name = size >= 6 ? "city_large" : size >= 3 ? "city_mid" : "city_small";
        }
        if (!name) continue;
        if (frame == 1 && isunit && (!strcmp(name, "settler") || !strcmp(name, "warrior") || !strcmp(name, "phalanx"))) { snprintf(nb, sizeof nb, "%s_b", name); name = nb; }
        fprintf(o, "%lld %lld 255 255 255 civ%d_%s 0 0 0\n", x, y, civ, name);
        n++;
    }
    fclose(f);
    if (fclose(o) != 0) return 2;
    printf("EVENTS %d\n", n);
    return 0;
}


/* buttons <points.txt> <out.txt>: the jump-bar rows of a played turn (2026-12-20, owner: every planet's game reuses the jump sidebar for its entities). One line per city then per unit: `BTN | <label> | <x> | <y>`, label like "city c1 blue 106,52 s2" / "unit u1 settler blue 106,51". A PROJECTION of civ_op units|cities, safe to delete. The earth-moth driver turns each row into a `> label` button that runs `earth_moth_op goto_cell x y`. */
static int cmd_buttons(int argc, char **argv)
{
    FILE *f, *o;
    char line[LINE_BUF];
    int pass, n = 0;
    static const char *civname[5] = { "?", "blue", "red", "gold", "violet" };
    if (argc != 4 || !(o = fopen(argv[3], "w")))
        return 2;
    for (pass = 0; pass < 2; pass++) {
        if (!(f = fopen(argv[2], "r"))) { fclose(o); return 2; }
        while (read_line(f, line, sizeof line)) {
            char id[64], kind[64], who[LINE_BUF];
            long long x, y;
            int civ, isunit = strncmp(line, "unit ", 5) == 0;
            if ((pass == 0) == isunit)
                continue;
            if (!parse_city_line(line, who, sizeof who, &x, &y) || sscanf(who, "civ%d", &civ) != 1 || civ < 1 || civ > 4)
                continue;
            if (isunit) {
                if (sscanf(line, "unit %63s civ%*d %63s", id, kind) != 2) continue;
                fprintf(o, "BTN | unit %s %s %s %lld,%lld | %lld | %lld\n", id, kind, civname[civ], x, y, x, y);
            } else {
                const char *sz = strstr(line, "size=");
                if (sscanf(line, "city %63s", id) != 1) continue;
                fprintf(o, "BTN | city %s %s %lld,%lld s%d | %lld | %lld\n", id, civname[civ], x, y, sz ? atoi(sz + 5) : 1, x, y);
            }
            n++;
        }
        fclose(f);
    }
    if (fclose(o) != 0) return 2;
    printf("BUTTONS %d\n", n);
    return 0;
}

/* statebar <id> <points.txt> <out.txt> (2026-12-20): what the left bar offers for the jumped-to entity (STATE MODE). Reads the civ_op units|cities lines of <points.txt>; writes `ACT | <label> | <civ_op verb and args>` rows: a unit gets found (settlers only), fortify and move n/e/s/w; a city gets build settler/warrior/phalanx/legion. The driver turns each row into a button that runs civ_op, then refreshes the page. Prints `STATE <kind> <id> <rows>`; rc3 when the id is not in the file, rc2 bad input. A PROJECTION: the game's own refusals still apply when a button runs. */
static int cmd_statebar(int argc, char **argv)
{
    FILE *f, *o;
    char line[LINE_BUF], id[64], kind[64], want[64];
    int rows = 0, isunit = 0, found = 0;
    if (argc != 5 || strlen(argv[2]) > 40 || !(f = fopen(argv[3], "r")))
        return 2;
    snprintf(want, sizeof want, "%s", argv[2]);
    kind[0] = 0;
    while (read_line(f, line, sizeof line)) {
        if (strncmp(line, "unit ", 5) == 0 && sscanf(line, "unit %63s civ%*d %63s", id, kind) == 2 && !strcmp(id, want)) { isunit = 1; found = 1; break; }
        if (strncmp(line, "city ", 5) == 0 && sscanf(line, "city %63s", id) == 1 && !strcmp(id, want)) { isunit = 0; found = 1; break; }
    }
    fclose(f);
    if (!found)
        return 3;
    if (!(o = fopen(argv[4], "w")))
        return 2;
    if (isunit) {
        static const char *dir[4] = { "n", "e", "s", "w" }, *dn[4] = { "north", "east", "south", "west" };
        int i;
        if (!strcmp(kind, "settler")) { fprintf(o, "ACT | found a city here | found %s\n", want); rows++; }
        fprintf(o, "ACT | fortify | fortify %s\n", want); rows++;
        for (i = 0; i < 4; i++) { fprintf(o, "ACT | move %s | move %s %s\n", dn[i], want, dir[i]); rows++; }
    } else {
        static const char *k[4] = { "settler", "warrior", "phalanx", "legion" };
        int i;
        for (i = 0; i < 4; i++) { fprintf(o, "ACT | build %s | build %s %s\n", k[i], want, k[i]); rows++; }
    }
    if (fclose(o) != 0)
        return 2;
    printf("STATE %s %s %d\n", isunit ? "unit" : "city", want, rows);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2)
        return 2;
    if (strcmp(argv[1], "cities") == 0) {
        if (argc != 3)
            return 2;
        return cmd_cities(argv[2]);
    }
    if (strcmp(argv[1], "statebar") == 0)
        return cmd_statebar(argc, argv);
    if (strcmp(argv[1], "buttons") == 0)
        return cmd_buttons(argc, argv);
    if (strcmp(argv[1], "events") == 0)
        return cmd_events(argc, argv);
    if (strcmp(argv[1], "project") == 0)
        return cmd_project(argc, argv);
    if (strcmp(argv[1], "found") == 0)
        return cmd_found(argc, argv);
    return 2;
}
