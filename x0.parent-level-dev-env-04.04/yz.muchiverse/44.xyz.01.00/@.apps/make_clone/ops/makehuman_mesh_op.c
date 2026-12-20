#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <ctype.h>

static char *read_whole(const char *path, size_t *len)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return NULL;
    }
    long sz = ftell(f);
    if (sz < 0) {
        fclose(f);
        return NULL;
    }
    if (fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return NULL;
    }
    char *buf = malloc((size_t)sz + 1);
    if (!buf) {
        fclose(f);
        return NULL;
    }
    size_t got = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    buf[got] = '\0';
    if (len)
        *len = got;
    return buf;
}

static double *parse_vertices(const char *json, size_t *out_n)
{
    const char *key = "\"vertices\":[";
    const char *p = strstr(json, key);
    if (!p) {
        *out_n = 0;
        return NULL;
    }
    p += strlen(key);

    size_t cap = 1024, n = 0;
    double *v = malloc(cap * sizeof *v);
    if (!v)
        return NULL;

    while (*p && *p != ']') {
        if (*p == ',' || isspace((unsigned char)*p)) {
            p++;
            continue;
        }
        char *end;
        double d = strtod(p, &end);
        if (end == p)
            break;
        if (n == cap) {
            cap *= 2;
            double *nv = realloc(v, cap * sizeof *v);
            if (!nv) {
                free(v);
                return NULL;
            }
            v = nv;
        }
        v[n++] = d;
        p = end;
    }
    *out_n = n;
    return v;
}

typedef struct {
    int idx[4];
} Face;

static Face *parse_body_faces(const char *json, size_t *out_n)
{
    const char *key = "\"faces\":[";
    const char *p = strstr(json, key);
    if (!p) {
        *out_n = 0;
        return NULL;
    }
    p += strlen(key);

    size_t cap = 64, n = 0;
    Face *faces = malloc(cap * sizeof *faces);
    if (!faces)
        return NULL;

    while (*p && *p != ']') {
        if (*p == ',' || isspace((unsigned char)*p)) {
            p++;
            continue;
        }
        long vals[10];
        int k;
        for (k = 0; k < 10; k++) {
            while (*p == ',' || isspace((unsigned char)*p))
                p++;
            if (*p == ']' || *p == '\0')
                break;
            char *end;
            long val = strtol(p, &end, 10);
            if (end == p)
                break;
            vals[k] = val;
            p = end;
        }
        if (k != 10)
            break;
        if (vals[0] != 11) {
            fprintf(stderr, "error: unsupported face type\n");
            exit(2);
        }
        if (vals[5] == 0) {
            if (n == cap) {
                cap *= 2;
                Face *nf = realloc(faces, cap * sizeof *faces);
                if (!nf) {
                    free(faces);
                    return NULL;
                }
                faces = nf;
            }
            faces[n].idx[0] = (int)vals[1];
            faces[n].idx[1] = (int)vals[2];
            faces[n].idx[2] = (int)vals[3];
            faces[n].idx[3] = (int)vals[4];
            n++;
        }
    }
    *out_n = n;
    return faces;
}

int main(int argc, char **argv)
{
    if (argc != 5 || strcmp(argv[1], "obj") != 0) {
        fprintf(stderr, "usage: makehuman_mesh_op obj <json> <delta> <out.obj>\n");
        return 2;
    }

    const char *json_path = argv[2];
    const char *delta_path = argv[3];
    const char *out_path = argv[4];

    char *json = read_whole(json_path, NULL);
    if (!json) {
        fprintf(stderr, "error: cannot read json\n");
        return 2;
    }

    size_t ncoords = 0;
    double *verts = parse_vertices(json, &ncoords);
    if (!verts) {
        fprintf(stderr, "error: cannot read json\n");
        free(json);
        return 2;
    }
    size_t vcount = ncoords / 3;

    size_t nfaces = 0;
    Face *faces = parse_body_faces(json, &nfaces);
    free(json);
    if (!faces && nfaces != 0) {
        free(verts);
        return 2;
    }

    float *delta = NULL;
    if (strcmp(delta_path, "-") != 0) {
        size_t dlen = 0;
        char *dbuf = read_whole(delta_path, &dlen);
        if (!dbuf) {
            fprintf(stderr, "error: cannot read delta\n");
            free(verts);
            free(faces);
            return 2;
        }
        size_t nfloats = vcount * 3;
        if (dlen != nfloats * 4) {
            fprintf(stderr, "error: bad delta size\n");
            free(dbuf);
            free(verts);
            free(faces);
            return 2;
        }
        delta = malloc(nfloats * sizeof *delta);
        if (!delta) {
            free(dbuf);
            free(verts);
            free(faces);
            return 2;
        }
        for (size_t i = 0; i < nfloats; i++) {
            const unsigned char *b = (const unsigned char *)dbuf + i * 4;
            uint32_t u = (uint32_t)b[0]
                       | ((uint32_t)b[1] << 8)
                       | ((uint32_t)b[2] << 16)
                       | ((uint32_t)b[3] << 24);
            float f;
            memcpy(&f, &u, sizeof f);
            delta[i] = f;
        }
        free(dbuf);
    }

    unsigned char *used = calloc(vcount ? vcount : 1, 1);
    int *map = calloc(vcount ? vcount : 1, sizeof *map);
    if (!used || !map) {
        free(verts);
        free(faces);
        free(delta);
        free(used);
        free(map);
        return 2;
    }

    for (size_t i = 0; i < nfaces; i++) {
        for (int j = 0; j < 4; j++) {
            int idx = faces[i].idx[j];
            if (idx < 0 || (size_t)idx >= vcount) {
                fprintf(stderr, "error: bad face index\n");
                free(verts);
                free(faces);
                free(delta);
                free(used);
                free(map);
                return 2;
            }
            used[idx] = 1;
        }
    }

    int next = 1;
    for (size_t i = 0; i < vcount; i++)
        if (used[i])
            map[i] = next++;

    int written = next - 1;

    FILE *out = fopen(out_path, "w");
    if (!out) {
        fprintf(stderr, "error: cannot write output\n");
        free(verts);
        free(faces);
        free(delta);
        free(used);
        free(map);
        return 2;
    }

    fprintf(out, "# makehuman body mesh vertices=%d faces=%zu\n", written, nfaces);
    for (size_t i = 0; i < vcount; i++) {
        if (!used[i])
            continue;
        double x = verts[3 * i];
        double y = verts[3 * i + 1];
        double z = verts[3 * i + 2];
        if (delta) {
            x += (double)delta[3 * i];
            y += (double)delta[3 * i + 1];
            z += (double)delta[3 * i + 2];
        }
        fprintf(out, "v %.5f %.5f %.5f\n", x, y, z);
    }
    for (size_t i = 0; i < nfaces; i++) {
        fprintf(out, "f %d %d %d %d\n",
                map[faces[i].idx[0]], map[faces[i].idx[1]],
                map[faces[i].idx[2]], map[faces[i].idx[3]]);
    }
    fclose(out);

    printf("mesh vertices=%d faces=%zu\n", written, nfaces);

    free(verts);
    free(faces);
    free(delta);
    free(used);
    free(map);
    return 0;
}
