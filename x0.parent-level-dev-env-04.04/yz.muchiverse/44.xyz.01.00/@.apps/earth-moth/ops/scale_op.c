/* scale_op: convert between ladder rungs and resolve frame positions (D255 option 6, stage S0).
 * Usage:
 *   scale_op convert <ladder> <value> <from_rung> <to_rung>        prints value * metres(from) / metres(to)
 *   scale_op resolve <ladder> <frames> <frame> <x> <y> <z>         prints ROOT x y z (the point in the root frame)
 *   scale_op back    <ladder> <frames> <frame> <x> <y> <z>         prints the LOCAL x y z of a root point in that frame
 * Numbers print with "%.10g". Exit: 0 ok, 2 bad usage or number, 3 unknown rung, 4 unknown frame or file missing, 5 frame parent loop. */
#define _DEFAULT_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXR 32
#define MAXF 64
typedef struct { char name[48]; double m; } Rung;
typedef struct { char id[48], parent[48], rung[48]; double p[3], l[3]; } Frame;
static Rung R[MAXR]; static int nr;
static Frame F[MAXF]; static int nf;

/* Split a line on `|` into trimmed fields (in place). Returns the field count; only the first max are stored. */
static int split_fields(char *line, char *out[], int max) {
    int n = 0;
    char *s = line;
    for (;;) {
        char *bar = strchr(s, '|');
        if (bar) *bar = '\0';
        while (*s == ' ' || *s == '\t') s++;
        size_t len = strlen(s);
        while (len > 0 && (s[len - 1] == ' ' || s[len - 1] == '\t' || s[len - 1] == '\r' || s[len - 1] == '\n'))
            s[--len] = '\0';
        if (n < max) out[n] = s;
        n++;
        if (!bar) break;
        s = bar + 1;
    }
    return n;
}

/* Read the ladder file: lines `RUNG | name | metres_per_unit` (fields separated by `|`, trim spaces, skip lines starting with #). Return 0 ok, 4 file missing. */
static int load_ladder(const char *path) {
    FILE *fp = fopen(path, "r");
    char line[512];
    if (!fp) return 4;
    nr = 0;
    while (fgets(line, sizeof line, fp)) {
        char *f[4];
        char *s = line;
        while (*s == ' ' || *s == '\t') s++;
        if (*s == '#' || *s == '\0' || *s == '\n') continue;
        if (split_fields(s, f, 4) != 3 || strcmp(f[0], "RUNG") != 0) continue;
        char *end = NULL;
        double m = strtod(f[2], &end);
        if (end == f[2] || *end) continue;
        if (nr >= MAXR) break;
        snprintf(R[nr].name, sizeof R[nr].name, "%s", f[1]);
        R[nr].m = m;
        nr++;
    }
    fclose(fp);
    return 0;
}
/* Read the frames file: lines `FRAME | id | parent | rung | parent_x | parent_y | parent_z | local_x | local_y | local_z`. Return 0 ok, 4 file missing. */
static int load_frames(const char *path) {
    FILE *fp = fopen(path, "r");
    char line[512];
    if (!fp) return 4;
    nf = 0;
    while (fgets(line, sizeof line, fp)) {
        char *f[10];
        char *s = line;
        while (*s == ' ' || *s == '\t') s++;
        if (*s == '#' || *s == '\0' || *s == '\n') continue;
        if (split_fields(s, f, 10) != 10 || strcmp(f[0], "FRAME") != 0) continue;
        if (nf >= MAXF) break;
        Frame *fr = &F[nf];
        snprintf(fr->id, sizeof fr->id, "%s", f[1]);
        snprintf(fr->parent, sizeof fr->parent, "%s", f[2]);
        snprintf(fr->rung, sizeof fr->rung, "%s", f[3]);
        int bad = 0;
        for (int a = 0; a < 6 && !bad; a++) {
            char *end = NULL;
            double v = strtod(f[4 + a], &end);
            if (end == f[4 + a] || *end) { bad = 1; break; }
            if (a < 3) fr->p[a] = v; else fr->l[a - 3] = v;
        }
        if (!bad) nf++;
    }
    fclose(fp);
    return 0;
}
/* Metres per unit of a rung by name; set *ok = 0 and return 0 when unknown. */
static double rung_m(const char *name, int *ok) {
    *ok = 0;
    for (int i = 0; i < nr; i++)
        if (strcmp(R[i].name, name) == 0) { *ok = 1; return R[i].m; }
    return 0;
}
/* Frame index by id, -1 when unknown. */
static int frame_index(const char *id) {
    for (int i = 0; i < nf; i++)
        if (strcmp(F[i].id, id) == 0) return i;
    return -1;
}
/* Resolve the local point (x,y,z) of frame index fi to the ROOT frame: walk parents; at each step the point becomes
 *   parent_point + (p - local_point) * (metres(frame rung) / metres(parent frame rung)). The root frame has parent "-". Return 0 ok, 3 unknown rung, 5 when the walk exceeds MAXF steps (a loop). */
static int to_root(int fi, double p[3]) {
    int steps = 0;
    while (strcmp(F[fi].parent, "-") != 0) {
        if (++steps > MAXF) return 5;
        int pi = frame_index(F[fi].parent);
        if (pi < 0) return 4;
        int ok_f = 0, ok_p = 0;
        double mf = rung_m(F[fi].rung, &ok_f);
        double mp = rung_m(F[pi].rung, &ok_p);
        if (!ok_f || !ok_p) return 3;
        double k = mf / mp;
        for (int a = 0; a < 3; a++)
            p[a] = F[fi].p[a] + (p[a] - F[fi].l[a]) * k;
        fi = pi;
    }
    return 0;
}
/* The inverse: a ROOT point to the local point of frame fi (compute the chain from root down). Return as to_root. */
static int from_root(int fi, double p[3]) {
    int chain[MAXF];
    int n = 0, cur = fi;
    while (strcmp(F[cur].parent, "-") != 0) {
        if (n >= MAXF) return 5;
        int pi = frame_index(F[cur].parent);
        if (pi < 0) return 4;
        chain[n++] = cur;
        cur = pi;
    }
    /* p is now a point of frame `par` (the root); walk back down the chain */
    int par = cur;
    for (int j = n - 1; j >= 0; j--) {
        int f = chain[j];
        int ok_f = 0, ok_p = 0;
        double mf = rung_m(F[f].rung, &ok_f);
        double mp = rung_m(F[par].rung, &ok_p);
        if (!ok_f || !ok_p) return 3;
        double k = mp / mf;
        for (int a = 0; a < 3; a++)
            p[a] = F[f].l[a] + (p[a] - F[f].p[a]) * k;
        par = f;
    }
    return 0;
}

static int parse_num(const char *s, double *out) {
    char *end = NULL;
    *out = strtod(s, &end);
    return end != s && *end == '\0';
}

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: scale_op convert|resolve|back ...\n"); return 2; }
    const char *verb = argv[1];

    if (strcmp(verb, "convert") == 0) {
        if (argc != 6) { fprintf(stderr, "usage: scale_op convert <ladder> <value> <from_rung> <to_rung>\n"); return 2; }
        int rc = load_ladder(argv[2]);
        if (rc) return rc;
        double v;
        if (!parse_num(argv[3], &v)) return 2;
        int ok_from = 0, ok_to = 0;
        double mf = rung_m(argv[4], &ok_from);
        double mt = rung_m(argv[5], &ok_to);
        if (!ok_from || !ok_to) return 3;
        printf("%.10g\n", v * mf / mt);
        return 0;
    }

    if (strcmp(verb, "resolve") == 0 || strcmp(verb, "back") == 0) {
        if (argc != 8) { fprintf(stderr, "usage: scale_op %s <ladder> <frames> <frame> <x> <y> <z>\n", verb); return 2; }
        int rc = load_ladder(argv[2]);
        if (rc) return rc;
        rc = load_frames(argv[3]);
        if (rc) return rc;
        int fi = frame_index(argv[4]);
        if (fi < 0) return 4;
        double p[3];
        for (int a = 0; a < 3; a++)
            if (!parse_num(argv[5 + a], &p[a])) return 2;
        if (strcmp(verb, "resolve") == 0) {
            rc = to_root(fi, p);
            if (rc) return rc;
            printf("ROOT %.10g %.10g %.10g\n", p[0], p[1], p[2]);
        } else {
            rc = from_root(fi, p);
            if (rc) return rc;
            printf("LOCAL %.10g %.10g %.10g\n", p[0], p[1], p[2]);
        }
        return 0;
    }

    fprintf(stderr, "scale_op: unknown verb '%s'\n", verb);
    return 2;
}
