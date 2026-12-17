#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

static double *verts_x = NULL;
static double *verts_y = NULL;
static double *verts_z = NULL;
static size_t vert_count = 0;
static size_t vert_cap = 0;

static long *face_a = NULL;
static long *face_b = NULL;
static long *face_c = NULL;
static size_t face_count = 0;
static size_t face_cap = 0;

static void add_vert(double x, double y, double z) {
    if (vert_count == vert_cap) {
        size_t ncap = vert_cap ? vert_cap * 2 : 16;
        double *nx = realloc(verts_x, ncap * sizeof(double));
        double *ny = realloc(verts_y, ncap * sizeof(double));
        double *nz = realloc(verts_z, ncap * sizeof(double));
        if (!nx || !ny || !nz) {
            free(nx); free(ny); free(nz);
            fprintf(stderr, "out of memory\n");
            exit(1);
        }
        verts_x = nx; verts_y = ny; verts_z = nz;
        vert_cap = ncap;
    }
    verts_x[vert_count] = x;
    verts_y[vert_count] = y;
    verts_z[vert_count] = z;
    vert_count++;
}

static void add_face(long a, long b, long c) {
    if (face_count == face_cap) {
        size_t ncap = face_cap ? face_cap * 2 : 16;
        long *na = realloc(face_a, ncap * sizeof(long));
        long *nb = realloc(face_b, ncap * sizeof(long));
        long *nc = realloc(face_c, ncap * sizeof(long));
        if (!na || !nb || !nc) {
            free(na); free(nb); free(nc);
            fprintf(stderr, "out of memory\n");
            exit(1);
        }
        face_a = na; face_b = nb; face_c = nc;
        face_cap = ncap;
    }
    face_a[face_count] = a;
    face_b[face_count] = b;
    face_c[face_count] = c;
    face_count++;
}

static int is_skip_prefix(const char *p) {
    if (*p == '#') return 1;
    if (p[0] == 'v' && p[1] == 't') return 1;
    if (p[0] == 'v' && p[1] == 'n') return 1;
    if (p[0] == 'o') return 1;
    if (p[0] == 'g') return 1;
    if (p[0] == 's') return 1;
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: %s <input.obj> <output.pdl>\n", argv[0]);
        return 1;
    }
    const char *in_path = argv[1];
    const char *out_path = argv[2];

    FILE *in = fopen(in_path, "r");
    if (!in) {
        perror("fopen input");
        return 1;
    }

    char *line = NULL;
    size_t cap = 0;
    ssize_t len;

    /* Pass 1: collect vertices. */
    while ((len = getline(&line, &cap, in)) != -1) {
        while (len > 0 && (line[len-1] == '\n' || line[len-1] == '\r'))
            line[--len] = '\0';
        char *p = line;
        while (*p && isspace((unsigned char)*p)) p++;
        if (*p == '\0') continue;
        if (is_skip_prefix(p)) continue;
        if (p[0] == 'v' && p[1] == ' ') {
            double x, y, z;
            if (sscanf(p + 1, " %lf %lf %lf", &x, &y, &z) == 3)
                add_vert(x, y, z);
        }
    }
    free(line); line = NULL; cap = 0;
    fclose(in);

    /* Pass 2: validate faces and store them. */
    in = fopen(in_path, "r");
    if (!in) {
        perror("fopen input");
        return 1;
    }

    int ok = 1;
    while ((len = getline(&line, &cap, in)) != -1) {
        while (len > 0 && (line[len-1] == '\n' || line[len-1] == '\r'))
            line[--len] = '\0';
        char *p = line;
        while (*p && isspace((unsigned char)*p)) p++;
        if (*p == '\0') continue;
        if (is_skip_prefix(p)) continue;
        if (p[0] == 'v' && p[1] == ' ') continue;
        if (p[0] == 'f' && p[1] == ' ') {
            char *save = NULL;
            char *t1 = strtok_r(p + 1, " \t", &save);
            char *t2 = strtok_r(NULL, " \t", &save);
            char *t3 = strtok_r(NULL, " \t", &save);
            if (!t1 || !t2 || !t3) continue;
            char *end = NULL;
            long a = strtol(t1, &end, 10);
            long b = strtol(t2, &end, 10);
            long c = strtol(t3, &end, 10);
            if (a < 1 || a > (long)vert_count ||
                b < 1 || b > (long)vert_count ||
                c < 1 || c > (long)vert_count) {
                ok = 0;
                break;
            }
            add_face(a, b, c);
        }
    }
    free(line);
    fclose(in);

    if (!ok) {
        fprintf(stderr, "invalid face index\n");
        return 2;
    }

    FILE *out = fopen(out_path, "w");
    if (!out) {
        perror("fopen output");
        return 1;
    }
    for (size_t i = 0; i < vert_count; i++)
        fprintf(out, "VERT | %g | %g | %g\n", verts_x[i], verts_y[i], verts_z[i]);
    for (size_t i = 0; i < face_count; i++)
        fprintf(out, "FACE | %ld | %ld | %ld\n", face_a[i], face_b[i], face_c[i]);
    fclose(out);

    printf("verts %zu faces %zu\n", vert_count, face_count);
    return 0;
}
