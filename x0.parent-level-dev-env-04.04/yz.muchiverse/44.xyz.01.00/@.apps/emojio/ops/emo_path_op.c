/*
 * emo_path_op.c - shortest walking route for a person on a city grid.
 *
 * Usage:
 *   emo_path_op <grid.txt> <x0> <y0> <x1> <y1>
 *
 * Grid format:
 *   One text row per line, every row the same width, at most 256x256 cells.
 *   Cell (x,y) is character x of row y (0-based, top-left origin).
 *   Passable: '.' (floor), 'R' (road), 'D' (door). All others block.
 *
 * Movement: 4 directions (up, right, down, left), cost 1 per step.
 * BFS with fixed neighbour order: up, right, down, left.
 * A cell's parent is the first cell that discovered it.
 *
 * Output (stdout):
 *   PATH <steps> x,y x,y ...   route from start to end inclusive
 *   NOPATH                     no route exists
 *
 * Exit codes:
 *   0  PATH printed
 *   1  NOPATH printed
 *   2  wrong number of arguments (usage to stderr)
 *   3  bad input (reason to stderr, nothing on stdout):
 *      unreadable/empty grid, ragged rows, row/grid > 256,
 *      non-decimal coordinate, coordinate outside grid,
 *      start or end cell not passable
 *
 * DRAFTED by a free worker (opencode iceman-free, Mac, 2026-12-28), read line by line by claude, accepted with no change; judged by job path (hand values from an awk oracle) and case emo_path.
 * A trailing blank line in the grid file is a ragged row (exit 3).
 * 2026-12-28: the search is the function emo_path_route (a pure function; claude refactored the worker draft so emojio_world_op can text-include it with -DEMO_PATH_LIB instead of forking per person per tick); behaviour unchanged, case emo_path re-run.
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <limits.h>

#define MAXD 256

static char g[MAXD][MAXD];
static signed short parx[MAXD][MAXD];
static signed short pary[MAXD][MAXD];
static unsigned char vis[MAXD][MAXD];
static unsigned short qx[MAXD * MAXD];
static unsigned short qy[MAXD * MAXD];

static int is_passable(char c) {
    return c == '.' || c == 'R' || c == 'D';
}

static int parse_uint(const char *s, int *out) {
    long v = 0;
    size_t i = 0;
    if (s == NULL || s[0] == '\0') {
        return 0;
    }
    while (s[i] != '\0') {
        if (!isdigit((unsigned char)s[i])) {
            return 0;
        }
        v = v * 10 + (s[i] - '0');
        if (v > INT_MAX) {
            return 0;
        }
        i++;
    }
    if (i == 0) {
        return 0;
    }
    *out = (int)v;
    return 1;
}

static void usage(const char *prog) {
    fprintf(stderr, "Usage: %s <grid.txt> <x0> <y0> <x1> <y1>\n", prog);
}

static void err3(const char *msg) {
    fprintf(stderr, "%s\n", msg);
}

/* The search itself, a pure function over the grid the caller put in g (width x height): the route from (x0,y0) to (x1,y1) written start to end into rx/ry, the number of cells returned, 0 when there is no route. The caller has checked the coordinates and that both cells are passable.
 * Text-included by emojio_world_op.c with -DEMO_PATH_LIB (no fork per person per tick, 2026-12-28); the command line below is the same function with a file reader and the printer. */
static int emo_path_route(int width, int height, int x0, int y0, int x1, int y1, int *rx, int *ry) {
    int head = 0, tail = 0, y, x, i, n = 0;
    const int dx[4] = {0, 1, 0, -1};
    const int dy[4] = {-1, 0, 1, 0};
    memset(vis, 0, sizeof(vis));
    for (y = 0; y < height; y++) {
        for (x = 0; x < width; x++) {
            parx[y][x] = -1;
            pary[y][x] = -1;
        }
    }
    vis[y0][x0] = 1;
    qx[tail] = (unsigned short)x0;
    qy[tail] = (unsigned short)y0;
    tail++;
    while (head < tail) {
        int cx = (int)qx[head];
        int cy = (int)qy[head];
        head++;
        if (cx == x1 && cy == y1) {
            break;
        }
        for (i = 0; i < 4; i++) {
            int nx = cx + dx[i];
            int ny = cy + dy[i];
            if (nx < 0 || nx >= width || ny < 0 || ny >= height) {
                continue;
            }
            if (vis[ny][nx]) {
                continue;
            }
            if (!is_passable(g[ny][nx])) {
                continue;
            }
            vis[ny][nx] = 1;
            parx[ny][nx] = (signed short)cx;
            pary[ny][nx] = (signed short)cy;
            qx[tail] = (unsigned short)nx;
            qy[tail] = (unsigned short)ny;
            tail++;
        }
    }
    if (!vis[y1][x1]) {
        return 0;
    }
    {
        int cx = x1;
        int cy = y1;
        while (1) {
            rx[n] = cx;
            ry[n] = cy;
            n++;
            if (cx == x0 && cy == y0) {
                break;
            }
            {
                int pcx = (int)parx[cy][cx];
                int pcy = (int)pary[cy][cx];
                cx = pcx;
                cy = pcy;
            }
            if (cx < 0 || cy < 0) {
                return 0;   /* cannot happen: every visited cell has a parent */
            }
        }
    }
    for (i = 0; i < n / 2; i++) {   /* end to start becomes start to end */
        int tx = rx[i], ty = ry[i];
        rx[i] = rx[n - 1 - i];
        ry[i] = ry[n - 1 - i];
        rx[n - 1 - i] = tx;
        ry[n - 1 - i] = ty;
    }
    return n;
}

#ifndef EMO_PATH_LIB
int main(int argc, char **argv) {
    FILE *fp;
    char buf[1024];
    int width = -1;
    int height = 0;
    int x0, y0, x1, y1;
    int i;

    if (argc != 6) {
        usage(argv[0]);
        return 2;
    }

    if (!parse_uint(argv[2], &x0) || !parse_uint(argv[3], &y0) ||
        !parse_uint(argv[4], &x1) || !parse_uint(argv[5], &y1)) {
        err3("bad coordinate: not a plain decimal integer");
        return 3;
    }

    fp = fopen(argv[1], "r");
    if (fp == NULL) {
        err3("bad input: cannot read grid file");
        return 3;
    }

    while (fgets(buf, sizeof(buf), fp) != NULL) {
        size_t len = strlen(buf);
        int truncated = 0;
        if (len > 0 && buf[len - 1] != '\n' && len == sizeof(buf) - 1) {
            /* buffer filled without newline: line is too long for buffer */
            truncated = 1;
        }
        while (len > 0 && (buf[len - 1] == '\n' || buf[len - 1] == '\r')) {
            buf[len - 1] = '\0';
            len--;
        }
        if (truncated) {
            /* consume rest of the overlong line */
            int ch;
            while ((ch = fgetc(fp)) != EOF && ch != '\n') {
            }
            fclose(fp);
            err3("bad input: row wider than 256");
            return 3;
        }
        if ((int)len > MAXD) {
            fclose(fp);
            err3("bad input: row wider than 256");
            return 3;
        }
        if (height >= MAXD) {
            fclose(fp);
            err3("bad input: grid taller than 256");
            return 3;
        }
        if (width == -1) {
            width = (int)len;
            if (width == 0) {
                fclose(fp);
                err3("bad input: empty row");
                return 3;
            }
        } else {
            if ((int)len != width) {
                fclose(fp);
                err3("bad input: ragged rows");
                return 3;
            }
        }
        for (i = 0; i < width; i++) {
            g[height][i] = buf[i];
        }
        height++;
    }

    if (ferror(fp)) {
        fclose(fp);
        err3("bad input: error reading grid file");
        return 3;
    }
    fclose(fp);

    if (height == 0 || width <= 0) {
        err3("bad input: empty grid");
        return 3;
    }
    if (width > MAXD || height > MAXD) {
        err3("bad input: grid larger than 256");
        return 3;
    }

    if (x0 < 0 || x0 >= width || x1 < 0 || x1 >= width ||
        y0 < 0 || y0 >= height || y1 < 0 || y1 >= height) {
        err3("bad input: coordinate outside grid");
        return 3;
    }
    if (!is_passable(g[y0][x0])) {
        err3("bad input: start cell not passable");
        return 3;
    }
    if (!is_passable(g[y1][x1])) {
        err3("bad input: end cell not passable");
        return 3;
    }

    {
        static int rx[MAXD * MAXD];
        static int ry[MAXD * MAXD];
        int n = emo_path_route(width, height, x0, y0, x1, y1, rx, ry);
        if (n == 0) {
            printf("NOPATH\n");
            return 1;
        }
        printf("PATH %d", n - 1);
        for (i = 0; i < n; i++) {
            printf(" %d,%d", rx[i], ry[i]);
        }
        printf("\n");
        return 0;
    }
}
#endif
