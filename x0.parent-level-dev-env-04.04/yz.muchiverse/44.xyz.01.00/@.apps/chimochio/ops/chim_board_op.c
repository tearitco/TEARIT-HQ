/*
 * chim_board_op -- print assertable counts for a Chimochio board dir.
 *
 * Usage: chim_board_op <mapdir>
 *
 * Parses (inside <mapdir>):
 *   cells.txt  header lines "width=<w>" / "height=<h>" (tile_px= ignored)
 *   map.txt    h rows of w glyphs; 'W' = wall, anything else walkable
 *   events.txt rows "x y r g b sheet charIndex direction frame"
 *              (9 whitespace-separated fields; blank lines skipped)
 *
 * Prints, in this order:
 *   BOARD | <w> | <h>
 *   WALLS | <count of W in map.txt>
 *   EVENTS | <count>
 *   DUPES | <events whose x,y already appeared on an earlier row>
 *   SHEET | <name> | <count>     (one per distinct sheet, strcmp-sorted)
 *   SEAT | NW | < quadrant count >   (split at x<w/2, y<h/2; 21/26 for 42x52)
 *   SEAT | NE | < quadrant count >
 *   SEAT | SW | < quadrant count >
 *   SEAT | SE | < quadrant count >
 *   WALKABLE | <count of non-W cells>
 *   FLOORLESS | <count of cells.txt tokens "0,0" (no floor tile)>
 *   WALLTILES | <count of cells.txt tokens with wall slot > 0 (3D dimension walls)>
 *
 * Exit 0 on parse ok; 2 (message to stderr) on missing/bad file,
 * wrong argument count, or a dimension mismatch.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LINE_CAP 8192
#define SHEET_CAP 64

typedef struct {
    int x, y;
    char sheet[SHEET_CAP];
} Event;

typedef struct {
    char name[SHEET_CAP];
    long count;
} SheetCount;

static void die2(const char *path, const char *msg)
{
    fprintf(stderr, "chim_board_op: %s: %s\n", path, msg);
    exit(2);
}

static FILE *open_in(const char *dir, const char *name, char *buf, size_t cap)
{
    size_t dlen = strlen(dir);
    int need_slash = (dlen > 0 && dir[dlen - 1] != '/');
    int n = snprintf(buf, cap, "%s%s%s", dir, need_slash ? "/" : "", name);
    if (n < 0 || (size_t)n >= cap) {
        fprintf(stderr, "chim_board_op: path too long: %s/%s\n", dir, name);
        exit(2);
    }
    FILE *f = fopen(buf, "r");
    if (!f) die2(buf, "cannot open (missing?)");
    return f;
}

static int cmp_sheet(const void *a, const void *b)
{
    return strcmp(((const SheetCount *)a)->name,
                  ((const SheetCount *)b)->name);
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: chim_board_op <mapdir>\n");
        return 2;
    }
    const char *dir = argv[1];
    char path[LINE_CAP];
    char line[LINE_CAP];

    /* --- cells.txt: width=/height= header --- */
    int w = -1, h = -1;
    FILE *f = open_in(dir, "cells.txt", path, sizeof path);
    while (fgets(line, sizeof line, f)) {
        if (w < 0 && strncmp(line, "width=", 6) == 0)
            w = atoi(line + 6);
        else if (h < 0 && strncmp(line, "height=", 7) == 0)
            h = atoi(line + 7);
        if (w > 0 && h > 0)
            break;
    }
    fclose(f);
    if (w <= 0 || h <= 0)
        die2(path, "cells.txt: missing/bad width=/height= header");

    /* --- cells.txt rows: count "0,0" (floorless) tokens --- */
    long floorless = 0, walltiles = 0;
    {
        int in_cells = 0; long crow2 = 0;
        FILE *cf = open_in(dir, "cells.txt", path, sizeof path);
        while (fgets(line, sizeof line, cf)) {
            if (!in_cells) { if (strncmp(line, "cells", 5) == 0) in_cells = 1; continue; }
            if (crow2 >= h) break;
            const char *q = line;
            for (int cx2 = 0; cx2 < w; cx2++) {
                while (*q == ' ' || *q == '\t') q++;
                const char *tok = q;
                while (*q && *q != ' ' && *q != '\t' && *q != '\n' && *q != '\r') q++;
                if ((size_t)(q - tok) == 3 && tok[0] == '0' && tok[1] == ',' && tok[2] == '0') floorless++;
                { const char *comma = memchr(tok, ',', (size_t)(q - tok));
                  if (comma && comma + 1 < q && !(comma + 1 == q - 1 && comma[1] == '0')) walltiles++; }
            }
            crow2++;
        }
        fclose(cf);
    }

    /* --- map.txt: h rows of w glyphs --- */
    long walls = 0, walkable = 0, rows = 0;
    f = open_in(dir, "map.txt", path, sizeof path);
    while (fgets(line, sizeof line, f)) {
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r'))
            line[--len] = '\0';
        if (len == 0)
            continue;
        if ((long)len != w) {
            fprintf(stderr, "chim_board_op: %s: row %ld has length %zu, want %d\n",
                    path, rows + 1, len, w);
            return 2;
        }
        for (size_t i = 0; i < len; i++) {
            if (line[i] == 'W')
                walls++;
            else
                walkable++;
        }
        rows++;
    }
    fclose(f);
    if (rows != h) {
        fprintf(stderr, "chim_board_op: %s: %ld rows, want %d\n", path, rows, h);
        return 2;
    }

    /* --- events.txt: "x y r g b sheet charIndex direction frame" --- */
    Event *ev = NULL;
    size_t nev = 0, evcap = 0;
    f = open_in(dir, "events.txt", path, sizeof path);
    long lineno = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        /* skip blank lines */
        const char *p = line;
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
        if (*p == '\0')
            continue;
        int x, y, r, g, b, ci, dirn, frame;
        char sheet[SHEET_CAP], extra;
        int got = sscanf(line, "%d %d %d %d %d %63s %d %d %d %c",
                         &x, &y, &r, &g, &b, sheet, &ci, &dirn, &frame, &extra);
        if (got != 9) {
            fprintf(stderr, "chim_board_op: %s:%ld: bad event row (want 9 fields)\n",
                    path, lineno);
            return 2;
        }
        (void)r; (void)g; (void)b; (void)ci; (void)dirn; (void)frame;
        if (x < 0 || x >= w || y < 0 || y >= h) {
            fprintf(stderr, "chim_board_op: %s:%ld: event (%d,%d) out of bounds %dx%d\n",
                    path, lineno, x, y, w, h);
            return 2;
        }
        if (nev == evcap) {
            evcap = evcap ? evcap * 2 : 128;
            ev = realloc(ev, evcap * sizeof *ev);
            if (!ev)
                die2(path, "out of memory");
        }
        ev[nev].x = x;
        ev[nev].y = y;
        snprintf(ev[nev].sheet, sizeof ev[nev].sheet, "%s", sheet);
        nev++;
    }
    fclose(f);

    /* dupes: events whose (x,y) already appeared on an earlier row */
    long dupes = 0;
    for (size_t i = 0; i < nev; i++)
        for (size_t j = 0; j < i; j++)
            if (ev[j].x == ev[i].x && ev[j].y == ev[i].y) {
                dupes++;
                break;
            }

    /* sheets: aggregate, then sort by name (strcmp) */
    SheetCount *sheets = NULL;
    size_t nsheet = 0, sheetcap = 0;
    for (size_t i = 0; i < nev; i++) {
        size_t k;
        for (k = 0; k < nsheet; k++)
            if (strcmp(sheets[k].name, ev[i].sheet) == 0)
                break;
        if (k == nsheet) {
            if (nsheet == sheetcap) {
                sheetcap = sheetcap ? sheetcap * 2 : 32;
                sheets = realloc(sheets, sheetcap * sizeof *sheets);
                if (!sheets)
                    die2("events.txt", "out of memory");
            }
            snprintf(sheets[k].name, sizeof sheets[k].name, "%s", ev[i].sheet);
            sheets[k].count = 0;
            nsheet++;
        }
        sheets[k].count++;
    }
    if (nsheet > 1)
        qsort(sheets, nsheet, sizeof *sheets, cmp_sheet);

    /* quadrant (seat) counts: split at w/2, h/2 (42x52 -> x<21, y<26) */
    long nw = 0, ne = 0, sw = 0, se = 0;
    for (size_t i = 0; i < nev; i++) {
        int east = ev[i].x >= w / 2;
        int south = ev[i].y >= h / 2;
        if (!east && !south) nw++;
        else if (east && !south) ne++;
        else if (!east && south) sw++;
        else se++;
    }

    printf("BOARD | %d | %d\n", w, h);
    printf("WALLS | %ld\n", walls);
    printf("EVENTS | %ld\n", (long)nev);
    printf("DUPES | %ld\n", dupes);
    for (size_t i = 0; i < nsheet; i++)
        printf("SHEET | %s | %ld\n", sheets[i].name, sheets[i].count);
    printf("SEAT | NW | %ld\n", nw);
    printf("SEAT | NE | %ld\n", ne);
    printf("SEAT | SW | %ld\n", sw);
    printf("SEAT | SE | %ld\n", se);
    printf("WALKABLE | %ld\n", walkable);
    printf("FLOORLESS | %ld\n", floorless);
    printf("WALLTILES | %ld\n", walltiles);

    free(ev);
    free(sheets);
    return 0;
}
