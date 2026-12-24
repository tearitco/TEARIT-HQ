/* chs_cut_op - Charleston building footprints + heights for the painter (2026-12-24).
 *
 *   usage: chs_cut_op <l18.geojson> <b3d.geojson> <osm.json> <out_bldg.pdl> <out_heights.json> <out_heights.tsv> [default_m [avg|agl]]
 *   stdout: footprints=<n> lidar=<n> osm_height=<n> osm_levels=<n> assumed=<n> extra_b3d=<n> extra_osm=<n> holes_skipped=<n>
 *   exit: 0 ok, 2 usage/unreadable input, 6 write failed
 *
 * Inputs (all fetched for ONE box, saved in @.apps/chs/data):
 *   l18.geojson  City of Charleston GIS, External/EAM_ASSETS/MapServer/18 "Buildings" (2017 outlines, no height field), outSR 4326.
 *   b3d.geojson  City of Charleston GIS, External/Applications/MapServer/14 "Buildings3D" (lidar: AVGHT_M, HGT_AGL, MAXHT_M ...), outSR 4326.
 *   osm.json     Overpass `out geom tags` answer (building ways with optional height / building:levels).
 * Footprints = every l18 polygon, then every Buildings3D polygon (>= 12 m2) whose centre lies in no l18 polygon, then every OSM building whose
 * centre lies in neither. Height per footprint, first that applies:
 *   LIDAR       area-weighted mean of AVGHT_M (or HGT_AGL with the 8th argument "agl"; the Charleston book uses agl) of the Buildings3D pieces whose centre lies in the footprint (or whose piece contains the footprint centre)
 *   OSM_HEIGHT  OSM `height` tag of an OSM building matched the same way
 *   OSM_LEVELS  OSM `building:levels` x 3 m (a stated rule, an ASSUMPTION about storey height)
 *   ASSUMED     default_m (default 9 = 3 storeys x 3 m), nothing was measured
 * out_heights.json is written in the record shape the shared painter already reads for its HEIGHTS row
 * ({"sf16_bldgid":"<id>","hgt_mediancm":"<cm>"}: the key names are the DataSF ones, the loader only looks for those two keys).
 * Holes (inner rings) are skipped: the painter has no hole support. MultiPolygon is not handled (none in these inputs; counted as skipped).
 * Build: gcc -std=gnu11 -O2 -Wall -Wextra -o chs_cut_op chs_cut_op.c -lm
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXP 4096
#define MAXV 2048

typedef struct {
    char id[48];
    int n;
    double *x, *y;          /* lon, lat; ring is closed (last = first) */
    double cx, cy, area;    /* centre (area centroid, vertex mean when degenerate), area m2 */
    double avg, agl;        /* Buildings3D */
    double hm; int lv;      /* OSM height (m, 0 none), levels (0 none) */
    int used;
} Poly;

static Poly L[MAXP], B[MAXP], O[MAXP];
static int nL, nB, nO, holes_skipped, multi_skipped;
static const double M_LAT = 110540.0;
static double m_lon = 93600.0;

static char *slurp(const char *p, long *n) {
    FILE *f = fopen(p, "rb"); if (!f) return NULL;
    fseek(f, 0, SEEK_END); long s = ftell(f); fseek(f, 0, SEEK_SET);
    if (s < 2 || s > 60000000) { fclose(f); return NULL; }
    char *b = malloc((size_t)s + 1); if (!b) { fclose(f); return NULL; }
    size_t r = fread(b, 1, (size_t)s, f); b[r] = 0; fclose(f); if (n) *n = (long)r; return b;
}

static void finish(Poly *p) {
    /* shoelace in metres around the first vertex */
    double a = 0, sx = 0, sy = 0;
    for (int i = 0; i + 1 < p->n; i++) {
        double x0 = (p->x[i] - p->x[0]) * m_lon, y0 = (p->y[i] - p->y[0]) * M_LAT;
        double x1 = (p->x[i + 1] - p->x[0]) * m_lon, y1 = (p->y[i + 1] - p->y[0]) * M_LAT;
        double c = x0 * y1 - x1 * y0; a += c; sx += (x0 + x1) * c; sy += (y0 + y1) * c;
    }
    a *= 0.5;
    if (fabs(a) > 1e-6) { p->cx = p->x[0] + sx / (6 * a) / m_lon; p->cy = p->y[0] + sy / (6 * a) / M_LAT; }
    else { double mx = 0, my = 0; for (int i = 0; i < p->n; i++) { mx += p->x[i]; my += p->y[i]; } p->cx = mx / p->n; p->cy = my / p->n; }
    p->area = fabs(a);
}

static int pip(double x, double y, const Poly *p) {
    int in = 0;
    for (int i = 0, j = p->n - 1; i < p->n; j = i++)
        if (((p->y[i] > y) != (p->y[j] > y)) && (x < (p->x[j] - p->x[i]) * (y - p->y[i]) / (p->y[j] - p->y[i] + 1e-30) + p->x[i])) in = !in;
    return in;
}

static double getnum(const char *chunk, const char *key, double dflt) {
    char k[64]; snprintf(k, sizeof k, "\"%s\":", key);
    const char *p = strstr(chunk, k); if (!p) return dflt; p += strlen(k);
    while (*p == ' ') p++;
    if (!strncmp(p, "null", 4)) return dflt;
    return strtod(p, NULL);
}

/* parse a GeoJSON FeatureCollection of single-ring Polygons */
static int parse_geojson(char *b, Poly *out, int *np, const char *prefix, int is_b3d) {
    char *p = b;
    while ((p = strstr(p, "{\"type\":\"Feature\"")) != NULL) {
        char *nx = strstr(p + 10, "{\"type\":\"Feature\""); char save = 0; if (nx) { save = *nx; *nx = 0; }
        char *co = strstr(p, "\"coordinates\":");
        int poly = strstr(p, "\"type\":\"Polygon\"") != NULL;
        if (co && poly && *np < MAXP) {
            Poly *q = &out[*np]; memset(q, 0, sizeof *q);
            q->x = malloc(sizeof(double) * MAXV); q->y = malloc(sizeof(double) * MAXV);
            char *c = co + 14; int depth = 0, ring = 0, got = 0; double pr[2]; int pn = 0;
            for (; *c; c++) {
                if (*c == '[') { depth++; if (depth == 3) pn = 0; }
                else if (*c == ']') {
                    if (depth == 3 && pn == 2 && ring == 0 && q->n < MAXV) { q->x[q->n] = pr[0]; q->y[q->n] = pr[1]; q->n++; }
                    if (depth == 2) { if (ring == 0) got = 1; else holes_skipped++; ring++; }
                    depth--; if (depth == 0) break;
                } else if ((*c >= '0' && *c <= '9') || *c == '-') {
                    char *e; double v = strtod(c, &e); if (depth == 3 && pn < 2) pr[pn++] = v; c = e - 1;
                }
            }
            (void)got;
            double oid = getnum(strstr(p, "\"properties\":") ? strstr(p, "\"properties\":") : p, "OBJECTID", 0);
            snprintf(q->id, sizeof q->id, "%s-%.0f", prefix, oid);
            if (q->n >= 4) {
                finish(q);
                if (is_b3d) { const char *pp = strstr(p, "\"properties\":"); q->avg = getnum(pp, "AVGHT_M", 0); q->agl = getnum(pp, "HGT_AGL", 0); }
                (*np)++;
            } else { free(q->x); free(q->y); }
        } else if (co && !poly) multi_skipped++;
        if (nx) *nx = save;
        p += 10;
    }
    return 0;
}

static double tagnum(const char *s) { /* "7", "7.5", "20 m", "65'" */
    double v = strtod(s, NULL); if (strchr(s, '\'') || strstr(s, "ft")) v *= 0.3048; return v;
}

/* OSM Overpass pretty JSON (one key per line): building ways with geometry */
static void parse_osm(char *b) {
    char *save = NULL, *line = strtok_r(b, "\n", &save);
    int isway = 0, ingeom = 0, isbld = 0; long long id = 0; double hm = 0; int lv = 0; Poly cur; memset(&cur, 0, sizeof cur);
    for (; line; line = strtok_r(NULL, "\n", &save)) {
        if (line[0] == '{') { isway = 0; ingeom = 0; isbld = 0; id = 0; hm = 0; lv = 0; if (cur.x) { free(cur.x); free(cur.y); } memset(&cur, 0, sizeof cur); continue; }
        if (line[0] == '}') {
            if (isway && isbld && cur.n >= 4 && nO < MAXP) {
                Poly *q = &O[nO]; *q = cur; snprintf(q->id, sizeof q->id, "OSM-%lld", id); q->hm = hm; q->lv = lv; finish(q); nO++; memset(&cur, 0, sizeof cur);
            }
            continue;
        }
        const char *t = line; while (*t == ' ') t++;
        if (!strncmp(t, "\"type\": \"way\"", 13)) { isway = 1; cur.x = malloc(sizeof(double) * MAXV); cur.y = malloc(sizeof(double) * MAXV); cur.n = 0; }
        else if (line[2] == '"' && !strncmp(t, "\"id\":", 5) && line[3] == 'i') id = strtoll(t + 5, NULL, 10);
        else if (!strncmp(t, "\"geometry\":", 11)) ingeom = 1;
        else if (!strncmp(t, "\"tags\":", 7)) ingeom = 0;
        else if (ingeom && !strncmp(t, "{ \"lat\":", 8)) { const char *lo = strstr(t, "\"lon\":"); if (lo && cur.x && cur.n < MAXV) { cur.y[cur.n] = strtod(t + 8, NULL); cur.x[cur.n] = strtod(lo + 6, NULL); cur.n++; } }   /* Overpass prints each geometry point inline: { "lat": a, "lon": b } */
        else if (!strncmp(t, "\"building\":", 11)) isbld = 1;
        else if (!strncmp(t, "\"height\":", 9)) { const char *q = strchr(t + 9, '"'); if (q) hm = tagnum(q + 1); }
        else if (!strncmp(t, "\"building:levels\":", 18)) { const char *q = strchr(t + 18, '"'); if (q) lv = (int)tagnum(q + 1); }
    }
}

int main(int argc, char **argv) {
    if (argc < 7) { fprintf(stderr, "usage: chs_cut_op <l18.geojson> <b3d.geojson> <osm.json> <out_bldg.pdl> <out_heights.json> <out_heights.tsv> [default_m [avg|agl]]\n"); return 2; }
    double dflt = argc > 7 ? atof(argv[7]) : 9.0;
    int use_agl = argc > 8 && !strcmp(argv[8], "agl");   /* 8th argument: "agl" = use HGT_AGL (roof top above ground) instead of AVGHT_M */
    char *a = slurp(argv[1], NULL), *b = slurp(argv[2], NULL), *c = slurp(argv[3], NULL);
    if (!a || !b || !c) { fprintf(stderr, "chs_cut_op: cannot read an input\n"); return 2; }
    m_lon = 111320.0 * cos(32.7778 * 3.141592653589793 / 180.0);
    parse_geojson(a, L, &nL, "L18", 0);
    parse_geojson(b, B, &nB, "B3D", 1);
    parse_osm(c);

    /* footprint list: indexes into three arrays */
    Poly *F[3 * MAXP]; int nF = 0, extra_b = 0, extra_o = 0;
    for (int i = 0; i < nL; i++) F[nF++] = &L[i];
    for (int i = 0; i < nB; i++) {
        if (B[i].area < 12) continue;
        int in = 0; for (int j = 0; j < nL && !in; j++) if (pip(B[i].cx, B[i].cy, &L[j])) in = 1;
        if (!in) { F[nF++] = &B[i]; B[i].used = 1; extra_b++; }
    }
    for (int i = 0; i < nO; i++) {
        if (O[i].area < 12) continue;
        int in = 0;
        for (int j = 0; j < nL && !in; j++) if (pip(O[i].cx, O[i].cy, &L[j])) in = 1;
        for (int j = 0; j < nB && !in; j++) if (B[j].area >= 12 && pip(O[i].cx, O[i].cy, &B[j])) in = 1;
        if (!in) { F[nF++] = &O[i]; O[i].used = 1; extra_o++; }
    }

    FILE *fb = fopen(argv[4], "w"), *fj = fopen(argv[5], "w"), *ft = fopen(argv[6], "w");
    if (!fb || !fj || !ft) { fprintf(stderr, "chs_cut_op: cannot write\n"); return 6; }
    fprintf(fb, "# building footprints (chs_cut_op): name = id (L18 = city EAM layer 18, B3D = city Buildings3D, OSM = OpenStreetMap)\n");
    fprintf(fj, "[\n");
    fprintf(ft, "# id\tsource\theight_m\tlidar_avght_m\tlidar_hgt_agl_m\tosm_height_m\tosm_levels\tdetail\n");
    int nlid = 0, nh = 0, nl = 0, nas = 0, first = 1;
    for (int i = 0; i < nF; i++) {
        Poly *f = F[i];
        double hsum = 0, asum = 0, aglsum = 0; int pieces = 0;
        double h = 0; const char *src = "ASSUMED"; char det[160] = "no measurement";
        double ohm = 0; int olv = 0;   /* OSM tags of the building matched to this footprint, kept for the cross-check column even when lidar wins */
        if (f->id[0] == 'O') { ohm = f->hm; olv = f->lv; }
        else for (int j = 0; j < nO; j++) if (pip(O[j].cx, O[j].cy, f) || pip(f->cx, f->cy, &O[j])) { if (O[j].hm > 0) ohm = O[j].hm; if (O[j].lv > 0) olv = O[j].lv; }
        for (int j = 0; j < nB; j++) {
            if (&B[j] == f || B[j].area < 4 || B[j].avg <= 0) continue;
            if (pip(B[j].cx, B[j].cy, f) || pip(f->cx, f->cy, &B[j])) { hsum += B[j].avg * B[j].area; aglsum += B[j].agl * B[j].area; asum += B[j].area; pieces++; }
        }
        if (f->id[0] == 'B' && f->avg > 0) { hsum = f->avg * f->area; aglsum = f->agl * f->area; asum = f->area; pieces = 1; }   /* a Buildings3D footprint measures itself */
        double lavg = asum > 0 ? hsum / asum : 0, lagl = asum > 0 ? aglsum / asum : 0;
        if (pieces > 0 && asum > 0) { h = use_agl ? lagl : lavg; src = "LIDAR"; snprintf(det, sizeof det, "%s area-weighted over %d Buildings3D piece(s)", use_agl ? "HGT_AGL" : "AVGHT_M", pieces); nlid++; }
        else if (ohm > 0) { h = ohm; src = "OSM_HEIGHT"; snprintf(det, sizeof det, "OSM height tag"); nh++; }
        else if (olv > 0) { h = olv * 3.0; src = "OSM_LEVELS"; snprintf(det, sizeof det, "OSM building:levels=%d x 3 m (storey height ASSUMED)", olv); nl++; }
        else { h = dflt; nas++; snprintf(det, sizeof det, "default %.1f m = %.0f storeys x 3 m (ASSUMED)", dflt, dflt / 3.0); }
        if (h < 2) h = 2;
        for (int k = 0; k < f->n; k++) fprintf(fb, "FEAT | building | %s | polygon | 0 | %.7f | %.7f\n", f->id, f->x[k], f->y[k]);
        fprintf(fj, "%s{\"sf16_bldgid\":\"%s\",\"hgt_mediancm\":\"%d\",\"src\":\"%s\"}", first ? "" : ",\n", f->id, (int)(h * 100.0 + 0.5), src); first = 0;
        fprintf(ft, "%s\t%s\t%.2f\t%.2f\t%.2f\t%.2f\t%d\t%s\n", f->id, src, h, lavg, lagl, ohm, olv, det);
    }
    fprintf(fj, "\n]\n");
    int bad = ferror(fb) || ferror(fj) || ferror(ft);
    fclose(fb); fclose(fj); fclose(ft);
    if (bad) return 6;
    printf("l18=%d b3d=%d osm=%d footprints=%d lidar=%d osm_height=%d osm_levels=%d assumed=%d extra_b3d=%d extra_osm=%d holes_skipped=%d multi_skipped=%d\n",
           nL, nB, nO, nF, nlid, nh, nl, nas, extra_b, extra_o, holes_skipped, multi_skipped);
    return 0;
}
