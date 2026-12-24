/*
 * osm_feat_op.c - Overpass JSON (out geom tags;) -> two plain text outputs.
 *
 *   usage: osm_feat_op <in.json> <out_feat.pdl> <out_poi.tsv>
 *   stdout: ways=<n> feat_rows=<n> pois=<n>
 *   exit:   0 ok, 2 usage or unreadable/not-Overpass input, 6 write failed
 *
 * Reads the JSON with a small depth-aware scanner (strings, {} and [] only;
 * no general JSON tree is built). Only the keys this op needs are kept:
 * element type/id/lat/lon, geometry[] lat/lon, and the tags listed in
 * Elem below. Output rows are written to <path>.tmp and renamed at the end.
 */
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXK 64      /* longest key kept (longer keys are truncated) */
#define MAXDEPTH 32  /* JSON nesting limit; deeper input is refused */

enum { EXIT_OK = 0, EXIT_USAGE = 2, EXIT_WRITE = 6 };
enum { K_ROAD, K_SIDEWALK, K_CROSSING, K_PATH };

static const char *const KIND_NAME[] = {"road", "sidewalk", "crossing", "path"};

/* One open container on the scanner stack. */
typedef struct {
    char kind;        /* '{' object or '[' array */
    char key[MAXK];   /* key this container sits under in its parent */
    char pkey[MAXK];  /* last key read inside this object */
    int has_lat, has_lon;
    double lat, lon;  /* only used for point objects inside "geometry" */
} Frame;

/* One top-level element of "elements" (a node or a way). */
typedef struct {
    char *type;
    int has_id;
    long long id;
    int has_lat, has_lon;
    double lat, lon;
    char *name, *amenity, *shop, *highway, *natural_v;
    char *lanes, *oneway, *footway;
    double *gx, *gy; /* geometry vertices, lon and lat */
    size_t gn, gcap;
} Elem;

static FILE *g_feat, *g_poi;
static size_t g_ways, g_feat_rows, g_pois;

/* ---------- small helpers ---------- */

static void die_oom(void) {
    fputs("osm_feat_op: out of memory\n", stderr);
    exit(EXIT_USAGE);
}

static char *xdup(const char *s) {
    size_t n = strlen(s);
    char *d = malloc(n + 1);
    if (!d) die_oom();
    memcpy(d, s, n + 1);
    return d;
}

static char *xcat(const char *a, const char *b) {
    size_t na = strlen(a), nb = strlen(b);
    char *d = malloc(na + nb + 1);
    if (!d) die_oom();
    memcpy(d, a, na);
    memcpy(d + na, b, nb + 1);
    return d;
}

static void setstr(char **dst, const char *src) {
    free(*dst);
    *dst = xdup(src);
}

static void copykey(char *dst, const char *src) {
    size_t n = strlen(src);
    if (n >= MAXK) n = MAXK - 1;
    memcpy(dst, src, n);
    dst[n] = '\0';
}

/* Copy with control characters and '|' turned into spaces (row/TSV safety). */
static char *clean_copy(const char *s) {
    char *d = xdup(s);
    char *q;
    for (q = d; *q; q++) {
        unsigned char c = (unsigned char)*q;
        if (c < 0x20 || c == 0x7f || c == '|') *q = ' ';
    }
    return d;
}

static int is_delim(char c) {
    return c == ',' || c == ':' || c == ']' || c == '}' || c == '[' || c == '{' ||
           c == '"' || isspace((unsigned char)c);
}

/* ---------- JSON string decoding ---------- */

static int hex4(const char *r, const char *q, unsigned long *out) {
    unsigned long v = 0;
    int i;
    if (q - r < 4) return 0;
    for (i = 0; i < 4; i++) {
        char c = r[i];
        unsigned d;
        if (c >= '0' && c <= '9') d = (unsigned)(c - '0');
        else if (c >= 'a' && c <= 'f') d = (unsigned)(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') d = (unsigned)(c - 'A' + 10);
        else return 0;
        v = v * 16 + d;
    }
    *out = v;
    return 1;
}

static size_t utf8_put(unsigned long cp, char *o) {
    if (cp < 0x80) {
        o[0] = (char)cp;
        return 1;
    }
    if (cp < 0x800) {
        o[0] = (char)(0xC0 | (cp >> 6));
        o[1] = (char)(0x80 | (cp & 0x3F));
        return 2;
    }
    if (cp < 0x10000) {
        o[0] = (char)(0xE0 | (cp >> 12));
        o[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
        o[2] = (char)(0x80 | (cp & 0x3F));
        return 3;
    }
    o[0] = (char)(0xF0 | (cp >> 18));
    o[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
    o[2] = (char)(0x80 | ((cp >> 6) & 0x3F));
    o[3] = (char)(0x80 | (cp & 0x3F));
    return 4;
}

/* *pp points at an opening quote. Returns a malloc'd decoded string and moves
 * *pp past the closing quote (or to end when the string is unterminated). */
static char *read_string(const char **pp, const char *end) {
    const char *p = *pp + 1;
    const char *q = p;
    const char *r;
    size_t raw, o = 0;
    char *out;

    while (q < end && *q != '"') {
        if (*q == '\\' && q + 1 < end) q++;
        q++;
    }
    raw = (size_t)(q - p);
    out = malloc(raw + 1);
    if (!out) die_oom();

    for (r = p; r < q;) {
        char c;
        if (*r != '\\') {
            out[o++] = *r++;
            continue;
        }
        r++;
        if (r >= q) break;
        c = *r++;
        switch (c) {
        case 'n': out[o++] = '\n'; break;
        case 't': out[o++] = '\t'; break;
        case 'r': out[o++] = '\r'; break;
        case 'b': out[o++] = '\b'; break;
        case 'f': out[o++] = '\f'; break;
        case 'u': {
            unsigned long cp, lo;
            if (!hex4(r, q, &cp)) {
                out[o++] = '?';
                break;
            }
            r += 4;
            if (cp >= 0xD800 && cp <= 0xDBFF && r + 6 <= q && r[0] == '\\' && r[1] == 'u' &&
                hex4(r + 2, q, &lo) && lo >= 0xDC00 && lo <= 0xDFFF) {
                cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                r += 6;
            }
            o += utf8_put(cp, out + o);
            break;
        }
        default:
            /* \" \\ \/ and anything else: the character itself */
            out[o++] = c;
            break;
        }
    }
    out[o] = '\0';
    *pp = (q < end) ? q + 1 : q;
    return out;
}

/* ---------- element collection ---------- */

static Elem *elem_new(void) {
    Elem *e = calloc(1, sizeof *e);
    if (!e) die_oom();
    return e;
}

static void elem_free(Elem *e) {
    free(e->type);
    free(e->name);
    free(e->amenity);
    free(e->shop);
    free(e->highway);
    free(e->natural_v);
    free(e->lanes);
    free(e->oneway);
    free(e->footway);
    free(e->gx);
    free(e->gy);
    free(e);
}

static void elem_push_point(Elem *e, double lon, double lat) {
    if (e->gn == e->gcap) {
        size_t nc = e->gcap ? e->gcap * 2 : 16;
        double *nx = realloc(e->gx, nc * sizeof *nx);
        double *ny;
        if (!nx) die_oom();
        e->gx = nx;
        ny = realloc(e->gy, nc * sizeof *ny);
        if (!ny) die_oom();
        e->gy = ny;
        e->gcap = nc;
    }
    e->gx[e->gn] = lon;
    e->gy[e->gn] = lat;
    e->gn++;
}

/* True when the stack is [root {, "elements" [, element {, ...]. */
static int is_elem_ctx(const Frame *st, size_t sp) {
    return sp >= 3 && st[1].kind == '[' && strcmp(st[1].key, "elements") == 0;
}

/* A scalar (string when is_str, else number/literal) for key st[sp-1].pkey. */
static void on_value(Frame *st, size_t sp, const char *val, int is_str, Elem *e) {
    Frame *top;
    if (!e || !is_elem_ctx(st, sp)) return;
    top = &st[sp - 1];
    if (top->kind != '{') return;

    if (sp == 3) { /* element level */
        if (is_str) {
            if (strcmp(top->pkey, "type") == 0) setstr(&e->type, val);
        } else if (strcmp(top->pkey, "id") == 0) {
            e->has_id = 1;
            e->id = strtoll(val, NULL, 10);
        } else if (strcmp(top->pkey, "lat") == 0) {
            e->has_lat = 1;
            e->lat = strtod(val, NULL);
        } else if (strcmp(top->pkey, "lon") == 0) {
            e->has_lon = 1;
            e->lon = strtod(val, NULL);
        }
    } else if (sp == 4 && is_str && strcmp(st[3].key, "tags") == 0) { /* tags */
        const char *k = top->pkey;
        if (strcmp(k, "name") == 0) setstr(&e->name, val);
        else if (strcmp(k, "amenity") == 0) setstr(&e->amenity, val);
        else if (strcmp(k, "shop") == 0) setstr(&e->shop, val);
        else if (strcmp(k, "highway") == 0) setstr(&e->highway, val);
        else if (strcmp(k, "natural") == 0) setstr(&e->natural_v, val);
        else if (strcmp(k, "lanes") == 0) setstr(&e->lanes, val);
        else if (strcmp(k, "oneway") == 0) setstr(&e->oneway, val);
        else if (strcmp(k, "footway") == 0) setstr(&e->footway, val);
    } else if (sp == 5 && !is_str && st[3].kind == '[' && strcmp(st[3].key, "geometry") == 0) {
        /* geometry point: {"lat":..,"lon":..} */
        if (strcmp(top->pkey, "lat") == 0) {
            top->has_lat = 1;
            top->lat = strtod(val, NULL);
        } else if (strcmp(top->pkey, "lon") == 0) {
            top->has_lon = 1;
            top->lon = strtod(val, NULL);
        }
    }
}

/* ---------- classification and output ---------- */

static int is_road_class(const char *h) {
    static const char *const roads[] = {"primary", "secondary", "tertiary", "residential",
                                        "unclassified", "service", "living_street",
                                        "trunk", "motorway", NULL};
    int i;
    for (i = 0; roads[i]; i++)
        if (strcmp(h, roads[i]) == 0) return 1;
    return 0;
}

/* Order: road classes (and their _link ramps) -> crossing -> sidewalk -> path. */
static int classify(const Elem *e) {
    const char *h = e->highway;
    size_t n = strlen(h);
    if (is_road_class(h)) return K_ROAD;
    if (n > 5 && strcmp(h + n - 5, "_link") == 0 && n - 5 < MAXK) {
        char base[MAXK];
        memcpy(base, h, n - 5);
        base[n - 5] = '\0';
        if (is_road_class(base)) return K_ROAD;
    }
    if (strcmp(h, "crossing") == 0 || (e->footway && strcmp(e->footway, "crossing") == 0))
        return K_CROSSING;
    if (strcmp(h, "footway") == 0 && e->footway && strcmp(e->footway, "sidewalk") == 0)
        return K_SIDEWALK;
    return K_PATH;
}

static long lanes_of(const Elem *e) {
    const char *s = e->lanes;
    if (!s) return 0;
    while (*s == ' ') s++;
    if (*s < '0' || *s > '9') return 0;
    return strtol(s, NULL, 10);
}

static int oneway_yes(const Elem *e) {
    return e->oneway && (strcmp(e->oneway, "yes") == 0 || strcmp(e->oneway, "1") == 0 ||
                         strcmp(e->oneway, "-1") == 0);
}

static void emit_way(const Elem *e) {
    int kind = classify(e);
    char *name;
    size_t i;

    if (e->name && e->name[0]) {
        name = clean_copy(e->name);
    } else {
        char buf[32];
        sprintf(buf, "way%lld", e->has_id ? e->id : 0LL);
        name = xdup(buf);
    }
    if (kind == K_ROAD)
        fprintf(g_feat, "# ROADMETA | %s | lanes=%ld | oneway=%s\n", name, lanes_of(e),
                oneway_yes(e) ? "yes" : "no");
    for (i = 0; i < e->gn; i++) {
        fprintf(g_feat, "FEAT | %s | %s | line | 0 | %.7f | %.7f\n", KIND_NAME[kind], name,
                e->gx[i], e->gy[i]);
        g_feat_rows++;
    }
    free(name);
    g_ways++;
}

static void emit_poi(const char *kind, const char *type, const Elem *e, double lon, double lat) {
    char *nm = (e->name && e->name[0]) ? clean_copy(e->name) : xdup("-");
    char *ty = clean_copy(type);
    fprintf(g_poi, "%s\t%s\t%s\t%.7f\t%.7f\n", kind, ty, nm, lon, lat);
    free(nm);
    free(ty);
    g_pois++;
}

/* Called once per element, when its object closes. */
static void finalize(Elem *e) {
    int is_way = e->type && strcmp(e->type, "way") == 0;
    int is_node = e->type && strcmp(e->type, "node") == 0;
    double plon = 0.0, plat = 0.0;
    int have = 0;

    if (is_way && e->highway && e->gn > 0) emit_way(e);

    if (is_node && e->has_lat && e->has_lon) {
        have = 1;
        plon = e->lon;
        plat = e->lat;
    } else if (is_way && e->gn > 0) {
        have = 1;
        plon = e->gx[0];
        plat = e->gy[0];
    }
    if (have) {
        if (e->amenity) emit_poi("amenity", e->amenity, e, plon, plat);
        if (e->shop) emit_poi("shop", e->shop, e, plon, plat);
        if (is_node && e->natural_v && strcmp(e->natural_v, "tree") == 0)
            emit_poi("tree", "tree", e, plon, plat);
        if (is_node && e->highway &&
            (strcmp(e->highway, "street_lamp") == 0 ||
             strcmp(e->highway, "traffic_signals") == 0 || strcmp(e->highway, "crossing") == 0))
            emit_poi("highway", e->highway, e, plon, plat);
    }
    elem_free(e);
}

/* ---------- scanner ---------- */

/* Returns 0 on success, 2 when nesting is too deep to scan. */
static int scan(const char *s, size_t n) {
    const char *p = s, *end = s + n;
    Frame st[MAXDEPTH];
    size_t sp = 0;
    Elem *cur = NULL;

    while (p < end) {
        unsigned char c = (unsigned char)*p;

        if (c == '"') {
            char *str = read_string(&p, end);
            const char *q = p;
            while (q < end && isspace((unsigned char)*q)) q++;
            if (sp > 0 && st[sp - 1].kind == '{' && q < end && *q == ':') {
                copykey(st[sp - 1].pkey, str); /* a key */
                p = q + 1;
            } else {
                on_value(st, sp, str, 1, cur); /* a string value */
            }
            free(str);
            continue;
        }

        if (c == '{' || c == '[') {
            Frame *f;
            if (sp >= MAXDEPTH) return 2;
            f = &st[sp];
            memset(f, 0, sizeof *f);
            f->kind = (char)c;
            if (sp > 0) copykey(f->key, st[sp - 1].kind == '{' ? st[sp - 1].pkey : "");
            if (c == '{' && sp == 2 && st[1].kind == '[' && strcmp(st[1].key, "elements") == 0 &&
                !cur)
                cur = elem_new();
            sp++;
            p++;
            continue;
        }

        if (c == '}' || c == ']') {
            if (sp == 0) {
                p++;
                continue;
            }
            /* a closing geometry point: keep it */
            if (cur && c == '}' && sp == 5 && st[3].kind == '[' &&
                strcmp(st[3].key, "geometry") == 0 && st[4].has_lat && st[4].has_lon &&
                is_elem_ctx(st, sp))
                elem_push_point(cur, st[4].lon, st[4].lat);
            /* the element itself closes: finish it */
            if (cur && c == '}' && sp == 3 && is_elem_ctx(st, sp)) {
                finalize(cur);
                cur = NULL;
            }
            sp--;
            p++;
            continue;
        }

        if (c == ',' || c == ':' || isspace(c)) {
            p++;
            continue;
        }

        /* number, true, false, null */
        {
            char tok[64];
            size_t k = 0;
            while (p < end && !is_delim(*p)) {
                if (k < sizeof tok - 1) tok[k++] = *p;
                p++;
            }
            tok[k] = '\0';
            on_value(st, sp, tok, 0, cur);
        }
    }
    if (cur) finalize(cur);
    return 0;
}

/* ---------- file handling ---------- */

/* True when the text holds a key "elements" whose value starts with '['. */
static int has_elements_array(const char *s) {
    const char *p = s;
    while ((p = strstr(p, "\"elements\"")) != NULL) {
        const char *q = p + strlen("\"elements\"");
        while (isspace((unsigned char)*q)) q++;
        if (*q == ':') {
            q++;
            while (isspace((unsigned char)*q)) q++;
            if (*q == '[') return 1;
        }
        p++;
    }
    return 0;
}

/* Reads the whole file, NUL-terminated. Returns NULL on any read error. */
static char *read_all(const char *path, size_t *len) {
    FILE *f = fopen(path, "rb");
    size_t cap = 1 << 16, n = 0;
    char *b;
    int bad;

    if (!f) return NULL;
    b = malloc(cap);
    if (!b) {
        fclose(f);
        return NULL;
    }
    for (;;) {
        size_t r;
        if (n + 1 >= cap) {
            char *nb;
            cap *= 2;
            nb = realloc(b, cap);
            if (!nb) {
                free(b);
                fclose(f);
                return NULL;
            }
            b = nb;
        }
        r = fread(b + n, 1, cap - 1 - n, f);
        n += r;
        if (r == 0) break;
    }
    bad = ferror(f);
    fclose(f);
    if (bad) {
        free(b);
        return NULL;
    }
    b[n] = '\0';
    *len = n;
    return b;
}

int main(int argc, char **argv) {
    char *buf, *feat_tmp, *poi_tmp;
    size_t len = 0;
    int rc;
    int write_bad;

    if (argc != 4) {
        fputs("usage: osm_feat_op <in.json> <out_feat.pdl> <out_poi.tsv>\n", stderr);
        return EXIT_USAGE;
    }
    buf = read_all(argv[1], &len);
    if (!buf) {
        fprintf(stderr, "osm_feat_op: cannot read %s: %s\n", argv[1], strerror(errno));
        return EXIT_USAGE;
    }
    if (!has_elements_array(buf)) {
        fprintf(stderr, "osm_feat_op: %s has no \"elements\" array (not an Overpass answer)\n",
                argv[1]);
        free(buf);
        return EXIT_USAGE;
    }

    feat_tmp = xcat(argv[2], ".tmp");
    poi_tmp = xcat(argv[3], ".tmp");
    g_feat = fopen(feat_tmp, "w");
    if (!g_feat) {
        fprintf(stderr, "osm_feat_op: cannot write %s: %s\n", feat_tmp, strerror(errno));
        free(buf); free(feat_tmp); free(poi_tmp);
        return EXIT_WRITE;
    }
    g_poi = fopen(poi_tmp, "w");
    if (!g_poi) {
        fprintf(stderr, "osm_feat_op: cannot write %s: %s\n", poi_tmp, strerror(errno));
        fclose(g_feat);
        remove(feat_tmp);
        free(buf); free(feat_tmp); free(poi_tmp);
        return EXIT_WRITE;
    }

    rc = scan(buf, len);
    free(buf);
    if (rc != EXIT_OK) {
        fputs("osm_feat_op: JSON nested too deeply\n", stderr);
        fclose(g_feat);
        fclose(g_poi);
        remove(feat_tmp);
        remove(poi_tmp);
        free(feat_tmp); free(poi_tmp);
        return EXIT_USAGE;
    }

    write_bad = ferror(g_feat) || ferror(g_poi);
    if (fclose(g_feat) != 0) write_bad = 1;
    g_feat = NULL;
    if (fclose(g_poi) != 0) write_bad = 1;
    g_poi = NULL;
    if (write_bad || rename(feat_tmp, argv[2]) != 0 || rename(poi_tmp, argv[3]) != 0) {
        fprintf(stderr, "osm_feat_op: write failed (%s)\n", strerror(errno));
        remove(feat_tmp);
        remove(poi_tmp);
        free(feat_tmp); free(poi_tmp);
        return EXIT_WRITE;
    }
    free(feat_tmp);
    free(poi_tmp);

    printf("ways=%zu feat_rows=%zu pois=%zu\n", g_ways, g_feat_rows, g_pois);
    return EXIT_OK;
}
