/* planet_gen_op.c - the planet generator (owner 2026-12-21: "we will create a planet generator ... all planets may have different biomes based on their position near suns").
 *
 *   planet_gen_op <house> <book> gen <id>      write one planet page from its row in <book>/planets.pdl
 *   planet_gen_op <house> <book> list          print the ids in planets.pdl, one per line
 *
 * PRESET ROW (<book>/planets.pdl):   PLANET | id | kind | climate | au | seed | water | label
 *   kind     rock | gas | star | blackhole       (what the surface is made of)
 *   climate  auto | hot | desert | earthlike | cold | ice | <palette name>   (auto = from the distance to the star: equilibrium temperature Teq = 278 K / sqrt(au); >400 hot, >300 desert, >250 earthlike, >150 cold, else ice)
 *   au       distance to its star in AU (the position near the sun that picks the biome)
 *   seed     any integer (same seed = byte-identical page)
 *   water    0..1 fraction of the ball that is sea (rock planets); 0 = no sea
 * PALETTE ROWS (<book>/palettes.pdl):  PAL | name | tile 0..7 | r | g | b | height     colour 0..1 and height in cells per tile code; written to the page as cells.txt header rows gpal_<tile>=r,g,b,h (the engine reads them; a page with no gpal rows keeps the built-in biomes).
 * The page is the same kind of page as planet_charlie: a globe (200 x 200 cells, sea-level radius 92, cell x = 99.5 + lon/180*92, y = 99.5 - lat/90*92). Terrain = fractal value noise on the unit sphere (seeded, no libm noise): lowest `water` fraction is sea, top 8 % mountains, polar caps by latitude (temperature falls with sin^2 lat), forest and grass in the moist lowlands of an earthlike climate.
 * The Mothra base copy: a 7 x 7 flat pad at cell 64,73 (sea tile when the planet has sea, else the base land tile) and a ledger piece `mothra_base` added with place_piece_op (scale 0.0625, altitude 5) and projected with piece_scale_op, so the ledger stays the one authority.
 * REGISTRATION (idempotent, rows appended once): GAME desk rows in <book>/game.pdl and in the maps game.pdl (n_desks updated), a ROOM row in <book>/rooms.pdl.
 * Files copied from planet_charlie (the template page): cells.rgba extrusion.pdl map.txt view.pdl ship.txt stake.txt walker.txt; events.txt is written empty; camera.pdl is generated (FOLLOW mothra_base height 10).
 * Exit: 0 ok; 2 usage / unsafe id / unknown id; 3 a preset or palette row is invalid; 4 template or registry file missing; 5 a write failed; 6 a helper op failed.
 * Judge: jobs/planet_gen_judge.txt (hand values). Not built: Andromeda stars (STAR rows), per-planet size (every ball is radius 92), clouds, rings.
 * Build: gcc -std=gnu11 -O2 -Wall -Wextra -o ops/+x/planet_gen_op.+x ops/planet_gen_op.c -lm */
#define _GNU_SOURCE
#include <ctype.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define W 200
#define NPIX (W * W)
#define PB 4400
#define BASE_X 64
#define BASE_Y 73

static char g_house[PB], g_book[PB], g_maps[PB];

static int idok(const char *s) {
    size_t n = strlen(s);
    if (n == 0 || n > 40) {
        return 0;
    }
    for (; *s; s++) {
        if (!isalnum((unsigned char)*s) && *s != '_' && *s != '-') {
            return 0;
        }
    }
    return 1;
}

static uint32_t hash3(int32_t x, int32_t y, int32_t z, uint32_t seed) {
    uint32_t h = seed ^ 0x9e3779b9u;
    h ^= (uint32_t)x * 0x85ebca6bu;
    h = (h << 13) | (h >> 19);
    h ^= (uint32_t)y * 0xc2b2ae35u;
    h = (h << 11) | (h >> 21);
    h ^= (uint32_t)z * 0x27d4eb2fu;
    h *= 0x165667b1u;
    h ^= h >> 15;
    h *= 0x85ebca6bu;
    h ^= h >> 13;
    return h;
}
static double lat3(int32_t x, int32_t y, int32_t z, uint32_t seed) {
    return (double)(hash3(x, y, z, seed) & 0xffffu) / 65535.0;
}
static double smooth(double t) {
    return t * t * (3.0 - 2.0 * t);
}
static double vnoise(double x, double y, double z, uint32_t seed) {
    int32_t ix = (int32_t)floor(x), iy = (int32_t)floor(y), iz = (int32_t)floor(z);
    double fx = smooth(x - ix), fy = smooth(y - iy), fz = smooth(z - iz);
    double c[2][2][2];
    for (int a = 0; a < 2; a++) {
        for (int b = 0; b < 2; b++) {
            for (int d = 0; d < 2; d++) {
                c[a][b][d] = lat3(ix + a, iy + b, iz + d, seed);
            }
        }
    }
    double x00 = c[0][0][0] + (c[1][0][0] - c[0][0][0]) * fx;
    double x10 = c[0][1][0] + (c[1][1][0] - c[0][1][0]) * fx;
    double x01 = c[0][0][1] + (c[1][0][1] - c[0][0][1]) * fx;
    double x11 = c[0][1][1] + (c[1][1][1] - c[0][1][1]) * fx;
    double y0 = x00 + (x10 - x00) * fy;
    double y1 = x01 + (x11 - x01) * fy;
    return y0 + (y1 - y0) * fz;
}
static double fbm(double x, double y, double z, uint32_t seed) {
    double sum = 0.0, amp = 0.5, f = 1.0, norm = 0.0;
    for (int o = 0; o < 5; o++) {
        sum += amp * vnoise(x * f, y * f, z * f, seed + (uint32_t)o * 101u);
        norm += amp;
        amp *= 0.5;
        f *= 2.0;
    }
    return sum / norm;
}

typedef struct {
    char id[48], kind[16], climate[24], label[96];
    double au, water;
    long seed;
} Preset;

static int field(char **p, char *out, size_t cap) {
    char *s = *p;
    while (*s == ' ') {
        s++;
    }
    char *e = strchr(s, '|');
    size_t n = e ? (size_t)(e - s) : strlen(s);
    while (n && (s[n - 1] == ' ' || s[n - 1] == '\n' || s[n - 1] == '\r')) {
        n--;
    }
    if (n >= cap) {
        return 0;
    }
    memcpy(out, s, n);
    out[n] = 0;
    *p = e ? e + 1 : s + strlen(s);
    return 1;
}
static int load_preset(const char *id, Preset *pr) {
    char path[PB], ln[512];
    snprintf(path, sizeof path, "%s/planets.pdl", g_book);
    FILE *f = fopen(path, "r");
    if (!f) {
        return 4;
    }
    int found = 0;
    while (fgets(ln, sizeof ln, f)) {
        if (strncmp(ln, "PLANET", 6) != 0) {
            continue;
        }
        char *p = ln;
        char tag[16], pid[48], au[32], seed[32], water[32];
        if (!field(&p, tag, sizeof tag) || !field(&p, pid, sizeof pid)) {
            continue;
        }
        if (strcmp(pid, id) != 0) {
            continue;
        }
        if (!field(&p, pr->kind, sizeof pr->kind) || !field(&p, pr->climate, sizeof pr->climate) || !field(&p, au, sizeof au) || !field(&p, seed, sizeof seed) || !field(&p, water, sizeof water)) {
            fclose(f);
            return 3;
        }
        pr->label[0] = 0;
        field(&p, pr->label, sizeof pr->label);
        char *e1, *e2, *e3;
        pr->au = strtod(au, &e1);
        pr->seed = strtol(seed, &e2, 10);
        pr->water = strtod(water, &e3);
        if (*e1 || *e2 || *e3 || pr->au < 0.0 || pr->au > 1e6 || pr->water < 0.0 || pr->water > 1.0) {
            fclose(f);
            return 3;
        }
        if (strcmp(pr->kind, "rock") && strcmp(pr->kind, "gas") && strcmp(pr->kind, "star") && strcmp(pr->kind, "blackhole")) {
            fclose(f);
            return 3;
        }
        snprintf(pr->id, sizeof pr->id, "%s", pid);
        found = 1;
        break;
    }
    fclose(f);
    return found ? 0 : 2;
}

static const char *climate_of(const Preset *pr) {
    if (strcmp(pr->climate, "auto") != 0) {
        return pr->climate;
    }
    if (!strcmp(pr->kind, "gas")) {
        return "jupiter";
    }
    if (!strcmp(pr->kind, "star")) {
        return "star";
    }
    if (!strcmp(pr->kind, "blackhole")) {
        return "blackhole";
    }
    double teq = pr->au > 0.0 ? 278.0 / sqrt(pr->au) : 9999.0;
    return teq > 400.0 ? "hot" : teq > 300.0 ? "desert" : teq > 250.0 ? "earthlike" : teq > 150.0 ? "cold" : "ice";
}

static int load_palette(const char *name, char rows[8][96]) {
    char path[PB], ln[256];
    int got = 0;
    snprintf(path, sizeof path, "%s/palettes.pdl", g_book);
    FILE *f = fopen(path, "r");
    if (!f) {
        return -1;
    }
    for (int t = 0; t < 8; t++) {
        rows[t][0] = 0;
    }
    while (fgets(ln, sizeof ln, f)) {
        char nm[48], tl[8], r[16], g[16], b[16], h[16];
        char *p = ln;
        char tag[8];
        if (strncmp(ln, "PAL", 3) != 0 || !field(&p, tag, sizeof tag) || !field(&p, nm, sizeof nm) || strcmp(nm, name) != 0) {
            continue;
        }
        if (!field(&p, tl, sizeof tl) || !field(&p, r, sizeof r) || !field(&p, g, sizeof g) || !field(&p, b, sizeof b) || !field(&p, h, sizeof h)) {
            fclose(f);
            return -2;
        }
        int t = atoi(tl);
        if (t < 0 || t > 7) {
            fclose(f);
            return -2;
        }
        snprintf(rows[t], 96, "gpal_%d=%s,%s,%s,%s", t, r, g, b, h);
        got++;
    }
    fclose(f);
    return got;
}

static int cmpd(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return x < y ? -1 : x > y;
}

/* the tile of every cell; returns the number of disc cells; tiles[] = 0 outside the disc */
static int make_cells(const Preset *pr, const char *climate, unsigned char *tile, unsigned char *elev) {
    static double n1[NPIX], n2[NPIX], lat[NPIX];
    static double sorted[NPIX];
    int disc = 0;
    uint32_t seed = (uint32_t)pr->seed;
    int gas = !strcmp(pr->kind, "gas"), star = !strcmp(pr->kind, "star"), bh = !strcmp(pr->kind, "blackhole");
    int ice = !strcmp(climate, "ice"), hot = !strcmp(climate, "hot"), earth = !strcmp(climate, "earthlike");
    for (int y = 0; y < W; y++) {
        for (int x = 0; x < W; x++) {
            int i = y * W + x;
            double dx = x - 99.5, dy = y - 99.5;
            tile[i] = 0;
            elev[i] = 0;
            if (hypot(dx, dy) > 92.0) {
                continue;
            }
            double la = (99.5 - y) / 92.0 * 90.0, lo = (x - 99.5) / 92.0 * 180.0;
            double rl = la * M_PI / 180.0, ro = lo * M_PI / 180.0;
            double px = cos(rl) * cos(ro), py = sin(rl), pz = cos(rl) * sin(ro);
            lat[i] = la;
            n1[i] = fbm(px * 2.2 + 7.0, py * 2.2 + 7.0, pz * 2.2 + 7.0, seed);
            n2[i] = fbm(px * 3.1 + 31.0, py * 3.1 + 31.0, pz * 3.1 + 31.0, seed + 977u);
            sorted[disc++] = n1[i];
        }
    }
    qsort(sorted, (size_t)disc, sizeof sorted[0], cmpd);
    int sea_n = (int)floor(pr->water * disc + 0.5);
    double sea_t = (sea_n <= 0) ? -1.0 : sorted[sea_n - 1];
    double mnt_t = sorted[(int)(disc * 0.92)];
    for (int y = 0; y < W; y++) {
        for (int x = 0; x < W; x++) {
            int i = y * W + x;
            if (hypot(x - 99.5, y - 99.5) > 92.0) {
                continue;
            }
            double e = n1[i], la = fabs(lat[i]);
            int t;
            if (bh) {
                t = 1;
            } else if (star) {
                t = n2[i] > 0.62 ? 4 : n2[i] > 0.42 ? 3 : 2;
            } else if (gas) {
                int band = (int)floor((lat[i] + 90.0) / 180.0 * 13.0 + (n2[i] - 0.5) * 1.6);
                static const int order[6] = { 2, 3, 4, 5, 1, 7 };
                t = order[((band % 6) + 6) % 6];
            } else if (e <= sea_t && sea_n > 0) {
                t = 1;
            } else if (e >= mnt_t) {
                t = 7;
            } else if (ice) {
                t = n2[i] > 0.62 ? 5 : n2[i] > 0.5 ? 2 : 4;
            } else if (la > (earth ? 62.0 : 72.0) + (n2[i] - 0.5) * 14.0) {
                t = 4;
            } else if (sea_n > 0 && e <= sea_t + (mnt_t - sea_t) * 0.04) {
                t = 3;
            } else if (earth) {
                t = n2[i] > 0.56 ? 5 : 2;
            } else if (hot) {
                t = n2[i] > 0.58 ? 2 : n2[i] > 0.46 ? 5 : 3;
            } else {
                t = n2[i] > 0.6 ? 2 : 3;
            }
            tile[i] = (unsigned char)t;
            elev[i] = (unsigned char)(e * 99.0);
        }
    }
    /* the Mothra pad: 7 x 7 cells of one flat tile around the base cell */
    int has_sea = pr->water > 0.0 && !gas && !star && !bh;
    int pad = (bh || star || gas || has_sea) ? 1 : 3;
    for (int dy = -3; dy <= 3; dy++) {
        for (int dx = -3; dx <= 3; dx++) {
            int i = (BASE_Y + dy) * W + BASE_X + dx;
            if (tile[i] != 0) {
                tile[i] = (unsigned char)pad;
            }
        }
    }
    return disc;
}

static int copy_file(const char *from, const char *to) {
    FILE *a = fopen(from, "rb");
    if (!a) {
        return 4;
    }
    FILE *b = fopen(to, "wb");
    if (!b) {
        fclose(a);
        return 5;
    }
    char buf[8192];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, a)) > 0) {
        if (fwrite(buf, 1, n, b) != n) {
            fclose(a);
            fclose(b);
            return 5;
        }
    }
    fclose(a);
    return fclose(b) == 0 ? 0 : 5;
}

static int read_all(const char *path, char **out, size_t *len) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        return 0;
    }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *b = malloc((size_t)n + 1);
    if (!b || fread(b, 1, (size_t)n, f) != (size_t)n) {
        fclose(f);
        free(b);
        return 0;
    }
    b[n] = 0;
    fclose(f);
    *out = b;
    *len = (size_t)n;
    return 1;
}

/* GAME rows: add desk_<n>_id / _label after the last desk label and bump n_desks (idempotent). */
static int register_game(const char *path, const char *id) {
    char *txt;
    size_t len;
    if (!read_all(path, &txt, &len)) {
        return 4;
    }
    char needle[128];
    snprintf(needle, sizeof needle, "| %s\n", id);
    char idrow[128];
    snprintf(idrow, sizeof idrow, "desk_");
    /* already registered? look for a desk_<n>_id row whose value is the id */
    for (char *p = txt; (p = strstr(p, "_id")) != NULL; p++) {
        char *eol = strchr(p, '\n');
        char *bar = strchr(p, '|');
        if (bar && eol && bar < eol) {
            char val[96];
            char *v = bar + 1;
            while (*v == ' ') {
                v++;
            }
            size_t n = (size_t)(eol - v);
            while (n && (v[n - 1] == ' ' || v[n - 1] == '\r')) {
                n--;
            }
            if (n < sizeof val) {
                memcpy(val, v, n);
                val[n] = 0;
                if (!strcmp(val, id)) {
                    free(txt);
                    return 0;
                }
            }
        }
    }
    int maxn = 0;
    char *lastlabel = NULL;
    for (char *p = txt; (p = strstr(p, "desk_")) != NULL; p++) {
        int n;
        if (sscanf(p, "desk_%d_label", &n) == 1) {
            if (n > maxn) {
                maxn = n;
            }
            lastlabel = p;
        }
    }
    if (maxn == 0 || !lastlabel) {
        free(txt);
        return 4;
    }
    char *eol = strchr(lastlabel, '\n');
    size_t head = eol ? (size_t)(eol - txt) + 1 : len;
    char *out = malloc(len + 400);
    if (!out) {
        free(txt);
        return 5;
    }
    size_t o = 0;
    memcpy(out, txt, head);
    o = head;
    if (head > 0 && out[head - 1] != '\n') {
        out[o++] = '\n';
    }
    o += (size_t)snprintf(out + o, 300, "GAME   | desk_%d_id  | %s\nGAME   | desk_%d_label| %s\n", maxn + 1, id, maxn + 1, id);
    memcpy(out + o, txt + head, len - head);
    o += len - head;
    out[o] = 0;
    /* n_desks line: replace its trailing number */
    char *nd = strstr(out, "n_desks");
    if (nd) {
        char *bar = strchr(nd, '|');
        char *ev = bar ? strchr(bar, '\n') : NULL;
        if (bar && ev) {
            char tail[4096];
            snprintf(tail, sizeof tail, "%s", ev);
            size_t keep = (size_t)(bar - out) + 1;
            o = keep;
            o += (size_t)snprintf(out + o, 40, " %d", maxn + 1);
            size_t tl = strlen(tail);
            memmove(out + o, tail, tl + 1);
        }
    }
    FILE *f = fopen(path, "wb");
    if (!f) {
        free(txt);
        free(out);
        return 5;
    }
    fputs(out, f);
    int rc = fclose(f) == 0 ? 0 : 5;
    free(txt);
    free(out);
    return rc;
}
static int register_room(const char *path, const char *id) {
    char *txt;
    size_t len;
    if (!read_all(path, &txt, &len)) {
        return 4;
    }
    char row[200];
    snprintf(row, sizeof row, "ROOM | %s | %s |", id, id);
    int have = strstr(txt, row) != NULL;
    free(txt);
    if (have) {
        return 0;
    }
    FILE *f = fopen(path, "ab");
    if (!f) {
        return 5;
    }
    fprintf(f, "ROOM | %s | %s | 1 | 4 | over | 24 | 17 | 24 | interior\n", id, id);
    return fclose(f) == 0 ? 0 : 5;
}

static int run_helper(const char *a0, char *const argv[]) {
    pid_t c = fork();
    if (c == 0) {
        if (!freopen("/dev/null", "w", stdout)) {
            _exit(126);
        }
        execv(a0, argv);
        _exit(127);
    }
    int st = 0;
    waitpid(c, &st, 0);
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

static int gen(const char *id) {
    Preset pr;
    int rc = load_preset(id, &pr);
    if (rc != 0) {
        fprintf(stderr, "planet_gen_op: preset %s: %s\n", id, rc == 2 ? "not in planets.pdl" : rc == 4 ? "planets.pdl missing" : "invalid row");
        return rc == 2 ? 2 : rc == 4 ? 4 : 3;
    }
    const char *climate = climate_of(&pr);
    char rows[8][96];
    int np = load_palette(climate, rows);
    if (np < 0) {
        fprintf(stderr, "planet_gen_op: palettes.pdl missing or invalid\n");
        return np == -1 ? 4 : 3;
    }
    if (np == 0) {
        fprintf(stderr, "planet_gen_op: no PAL rows for %s\n", climate);
        return 3;
    }
    static unsigned char tile[NPIX], elev[NPIX];
    int disc = make_cells(&pr, climate, tile, elev);
    char dir[PB], tpl[PB], a[PB], b[PB];
    snprintf(dir, sizeof dir, "%s/%s", g_maps, id);
    snprintf(tpl, sizeof tpl, "%s/planet_charlie", g_maps);
    if (access(tpl, R_OK) != 0) {
        fprintf(stderr, "planet_gen_op: template page planet_charlie missing\n");
        return 4;
    }
    mkdir(dir, 0755);
    static const char *copy[] = { "cells.rgba", "extrusion.pdl", "map.txt", "view.pdl", "ship.txt", "stake.txt", "walker.txt" };
    for (size_t i = 0; i < sizeof copy / sizeof copy[0]; i++) {
        snprintf(a, sizeof a, "%s/%s", tpl, copy[i]);
        snprintf(b, sizeof b, "%s/%s", dir, copy[i]);
        int r = copy_file(a, b);
        if (r) {
            fprintf(stderr, "planet_gen_op: cannot copy %s\n", copy[i]);
            return r;
        }
    }
    snprintf(b, sizeof b, "%s/events.txt", dir);
    FILE *f = fopen(b, "w");
    if (!f) {
        return 5;
    }
    fclose(f);
    snprintf(b, sizeof b, "%s/cells.txt", dir);
    f = fopen(b, "w");
    if (!f) {
        return 5;
    }
    fprintf(f, "width=%d\nheight=%d\ntile_px=16\natlas_cols=8\natlas_tiles=8\nevent_lift=1\nglobe=1\n", W, W);
    for (int t = 0; t < 8; t++) {
        if (rows[t][0]) {
            fprintf(f, "%s\n", rows[t]);
        }
    }
    fputs("cells\n", f);
    for (int y = 0; y < W; y++) {
        for (int x = 0; x < W; x++) {
            int i = y * W + x;
            if (tile[i]) {
                fprintf(f, "%d,6,%d%c", tile[i], elev[i], x == W - 1 ? '\n' : ' ');
            } else {
                fprintf(f, "0,0%c", x == W - 1 ? '\n' : ' ');
            }
        }
    }
    if (fclose(f) != 0) {
        return 5;
    }
    snprintf(b, sizeof b, "%s/cells.marker", dir);
    f = fopen(b, "ab");
    if (f) {
        fputc('x', f);
        fclose(f);
    }
    snprintf(b, sizeof b, "%s/camera.pdl", dir);
    f = fopen(b, "w");
    if (!f) {
        return 5;
    }
    fprintf(f, "# %s (generated by planet_gen_op from planets.pdl: kind %s, climate %s, %.3f au from its star, seed %ld, water %.2f). First camera: straight down at the Mothra base.\nGLOBE | %d | 92\nFOLLOW | mothra_base | 10 | 180 | -89 | 0 | 0 | 0\nPROJECT | 1.0\n", pr.label[0] ? pr.label : id, pr.kind, climate, pr.au, pr.seed, pr.water, W);
    fclose(f);
    char gp[PB], gp2[PB], rp[PB];
    snprintf(gp, sizeof gp, "%s/game.pdl", g_book);
    snprintf(gp2, sizeof gp2, "%s/game.pdl", g_maps);
    snprintf(rp, sizeof rp, "%s/rooms.pdl", g_book);
    if ((rc = register_game(gp, id)) != 0 || (rc = register_game(gp2, id)) != 0 || (rc = register_room(rp, id)) != 0) {
        fprintf(stderr, "planet_gen_op: registration failed (%d)\n", rc);
        return rc;
    }
    /* the Mothra base copy through the ledger ops (one authority); skipped when the ledger already has it */
    char led[PB], pp[PB], ps[PB];
    snprintf(led, sizeof led, "%s/pieces.pdl", dir);
    snprintf(pp, sizeof pp, "%s/ops/+x/place_piece_op.+x", g_book);
    snprintf(ps, sizeof ps, "%s/ops/+x/piece_scale_op.+x", g_book);
    if (access(led, F_OK) != 0) {
        char *av[] = { pp, "add", led, "mothra_base", "mothra_base", "25.5", "-70.4", "0", "0.0625", "5", NULL };
        if (run_helper(pp, av) != 0) {
            fprintf(stderr, "planet_gen_op: place_piece_op add failed\n");
            return 6;
        }
    }
    {
        char *av[] = { ps, g_house, (char *)(strrchr(g_book, '/') ? strrchr(g_book, '/') + 1 : g_book), (char *)id, "mothra_base", "1", NULL };
        if (run_helper(ps, av) != 0) {
            fprintf(stderr, "planet_gen_op: piece_scale_op (projection) failed\n");
            return 6;
        }
    }
    printf("generated %s climate=%s disc=%d\n", id, climate, disc);
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 4) {
        fprintf(stderr, "usage: planet_gen_op <house> <book dir> gen <id> | list\n");
        return 2;
    }
    snprintf(g_house, sizeof g_house, "%s", argv[1]);
    snprintf(g_book, sizeof g_book, "%s", argv[2]);
    const char *book = strrchr(g_book, '/') ? strrchr(g_book, '/') + 1 : g_book;
    snprintf(g_maps, sizeof g_maps, "%s/%s-pchq/pieces/system/maps/%s", g_book, book, book);
    if (!strcmp(argv[3], "list")) {
        char path[PB], ln[512];
        snprintf(path, sizeof path, "%s/planets.pdl", g_book);
        FILE *f = fopen(path, "r");
        if (!f) {
            return 4;
        }
        while (fgets(ln, sizeof ln, f)) {
            char *p = ln, tag[16], pid[48];
            if (!strncmp(ln, "PLANET", 6) && field(&p, tag, sizeof tag) && field(&p, pid, sizeof pid)) {
                printf("%s\n", pid);
            }
        }
        fclose(f);
        return 0;
    }
    if (!strcmp(argv[3], "gen") && argc == 5) {
        if (!idok(argv[4])) {
            fprintf(stderr, "planet_gen_op: unsafe id\n");
            return 2;
        }
        return gen(argv[4]);
    }
    fprintf(stderr, "usage: planet_gen_op <house> <book dir> gen <id> | list\n");
    return 2;
}
