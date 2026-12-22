/* glb_core.c - reusable GLB (glTF 2.0 binary) reader.
 *
 * This file is not a standalone translation unit: it defines no main() and
 * every function here is static, so it is meant to be text-included:
 *
 *     #include "glb_core.c"
 *
 * It provides:
 *   1. a small JSON parser that turns text into a JV tree,
 *   2. glb_load(): reads a .glb file, parses its JSON chunk and keeps the
 *      optional BIN chunk in memory,
 *   3. glb_accessor(): expands one accessor into an array of floats.
 *
 * All functions are static and prefixed to keep them out of the way of the
 * including file.  Nothing here reads past the buffer it was given.
 */
#ifndef GLB_CORE_C_INCLUDED
#define GLB_CORE_C_INCLUDED

#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* JSON tree                                                          */
/* ------------------------------------------------------------------ */

typedef enum {
    JV_NULL,
    JV_BOOL,   /* num is 1 for true, 0 for false */
    JV_NUMBER,
    JV_STRING,
    JV_ARRAY,
    JV_OBJECT
} JVType;

typedef struct JV JV;

struct JV {
    JVType type;
    double num;      /* JV_NUMBER / JV_BOOL */
    char *str;       /* JV_STRING */
    JV **items;      /* JV_ARRAY / JV_OBJECT: values */
    char **keys;     /* JV_OBJECT: keys, parallel to items */
    int len;         /* number of children */
    int cap;         /* allocated slots in items/keys */
};

static JV *jv_new(JVType type) {
    JV *v = calloc(1, sizeof *v);
    if (v) v->type = type;
    return v;
}

static void jfree(JV *v) {
    int i;
    if (!v) return;
    for (i = 0; i < v->len; i++) {
        if (v->keys) free(v->keys[i]);
        jfree(v->items[i]);
    }
    free(v->keys);
    free(v->items);
    free(v->str);
    free(v);
}

/* Append a child (and, for objects, its key) to v.  Takes ownership of
 * both key and item only on success. */
static int jv_push(JV *v, char *key, JV *item) {
    if (v->len == v->cap) {
        int ncap = v->cap ? v->cap * 2 : 8;
        JV **items = realloc(v->items, (size_t)ncap * sizeof *items);
        if (!items) return 0;
        v->items = items;
        if (v->type == JV_OBJECT) {
            char **keys = realloc(v->keys, (size_t)ncap * sizeof *keys);
            if (!keys) return 0;
            v->keys = keys;
        }
        v->cap = ncap;
    }
    v->items[v->len] = item;
    if (v->type == JV_OBJECT) v->keys[v->len] = key;
    v->len++;
    return 1;
}

/* Look up key in an object; NULL when absent (or v is not an object). */
static JV *jget(JV *obj, const char *key) {
    int i;
    if (!obj || obj->type != JV_OBJECT || !key) return NULL;
    for (i = 0; i < obj->len; i++)
        if (strcmp(obj->keys[i], key) == 0) return obj->items[i];
    return NULL;
}

/* Element i of an array; NULL when out of range. */
static JV *jat(JV *arr, int i) {
    if (!arr || arr->type != JV_ARRAY || i < 0 || i >= arr->len) return NULL;
    return arr->items[i];
}

/* Length of an array or object, 0 for anything else. */
static int jlen(JV *v) {
    if (!v || (v->type != JV_ARRAY && v->type != JV_OBJECT)) return 0;
    return v->len;
}

/* Numeric value of v, or def when v is not a number. */
static double jnum(JV *v, double def) {
    if (v && v->type == JV_NUMBER) return v->num;
    return def;
}

/* String value of v, or NULL when v is not a string. */
static const char *jstr(JV *v) {
    if (v && v->type == JV_STRING) return v->str;
    return NULL;
}

/* ------------------------------------------------------------------ */
/* JSON parser (recursive descent, depth limited)                     */
/* ------------------------------------------------------------------ */

typedef struct {
    const char *s;
    size_t len;
    size_t pos;
    int depth;
    int err;
} JP;

static int jp_digit(char c) {
    return c >= '0' && c <= '9';
}

static void jp_ws(JP *p) {
    while (p->pos < p->len) {
        char c = p->s[p->pos];
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') p->pos++;
        else break;
    }
}

static int jp_reserve(char **buf, size_t *cap, size_t need) {
    char *nb;
    size_t ncap = *cap;
    if (need <= ncap) return 1;
    while (ncap < need) ncap *= 2;
    nb = realloc(*buf, ncap);
    if (!nb) return 0;
    *buf = nb;
    *cap = ncap;
    return 1;
}

static int jp_put(char **buf, size_t *len, size_t *cap, unsigned ch) {
    if (!jp_reserve(buf, cap, *len + 2)) return 0;
    (*buf)[(*len)++] = (char)ch;
    return 1;
}

static int jp_put_utf8(char **buf, size_t *len, size_t *cap, unsigned cp) {
    unsigned char tmp[4];
    size_t n;
    if (cp < 0x80) {
        tmp[0] = (unsigned char)cp;
        n = 1;
    } else if (cp < 0x800) {
        tmp[0] = (unsigned char)(0xC0 | (cp >> 6));
        tmp[1] = (unsigned char)(0x80 | (cp & 0x3F));
        n = 2;
    } else if (cp < 0x10000) {
        tmp[0] = (unsigned char)(0xE0 | (cp >> 12));
        tmp[1] = (unsigned char)(0x80 | ((cp >> 6) & 0x3F));
        tmp[2] = (unsigned char)(0x80 | (cp & 0x3F));
        n = 3;
    } else {
        tmp[0] = (unsigned char)(0xF0 | (cp >> 18));
        tmp[1] = (unsigned char)(0x80 | ((cp >> 12) & 0x3F));
        tmp[2] = (unsigned char)(0x80 | ((cp >> 6) & 0x3F));
        tmp[3] = (unsigned char)(0x80 | (cp & 0x3F));
        n = 4;
    }
    if (!jp_reserve(buf, cap, *len + n + 1)) return 0;
    memcpy(*buf + *len, tmp, n);
    *len += n;
    return 1;
}

/* Read exactly four hex digits (advances only on success). */
static int jp_hex4(JP *p, unsigned *out) {
    unsigned v = 0;
    size_t i;
    if (p->pos + 4 > p->len) return 0;
    for (i = 0; i < 4; i++) {
        char c = p->s[p->pos + i];
        v <<= 4;
        if (c >= '0' && c <= '9') v |= (unsigned)(c - '0');
        else if (c >= 'a' && c <= 'f') v |= (unsigned)(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') v |= (unsigned)(c - 'A' + 10);
        else return 0;
    }
    p->pos += 4;
    *out = v;
    return 1;
}

/* Parse a JSON string at p->pos (which must point at '"').
 * Returns a malloc'd NUL-terminated UTF-8 buffer, or NULL on error. */
static char *jp_string(JP *p) {
    size_t cap = 16;
    size_t len = 0;
    char *buf;

    if (p->pos >= p->len || p->s[p->pos] != '"') {
        p->err = 1;
        return NULL;
    }
    p->pos++;
    buf = malloc(cap);
    if (!buf) {
        p->err = 1;
        return NULL;
    }
    while (p->pos < p->len) {
        unsigned char c = (unsigned char)p->s[p->pos++];
        if (c == '"') {
            buf[len] = '\0';
            return buf;
        }
        if (c == '\\') {
            unsigned cp;
            char e;
            if (p->pos >= p->len) break;
            e = p->s[p->pos++];
            switch (e) {
            case '"': cp = '"'; break;
            case '\\': cp = '\\'; break;
            case '/': cp = '/'; break;
            case 'b': cp = '\b'; break;
            case 'f': cp = '\f'; break;
            case 'n': cp = '\n'; break;
            case 'r': cp = '\r'; break;
            case 't': cp = '\t'; break;
            case 'u':
                if (!jp_hex4(p, &cp)) goto fail;
                /* Combine a surrogate pair when both halves are present. */
                if (cp >= 0xD800 && cp <= 0xDBFF && p->pos + 6 <= p->len &&
                    p->s[p->pos] == '\\' && p->s[p->pos + 1] == 'u') {
                    size_t save = p->pos;
                    unsigned lo;
                    p->pos += 2;
                    if (jp_hex4(p, &lo) && lo >= 0xDC00 && lo <= 0xDFFF)
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                    else
                        p->pos = save;
                }
                break;
            default:
                goto fail;
            }
            if (!jp_put_utf8(&buf, &len, &cap, cp)) goto fail;
            continue;
        }
        if (c < 0x20) goto fail; /* raw control character */
        if (!jp_put(&buf, &len, &cap, c)) goto fail;
    }
fail:
    free(buf);
    p->err = 1;
    return NULL;
}

static JV *jp_number(JP *p) {
    size_t start = p->pos;
    size_t i = p->pos;
    char *tok;
    char *end;
    double d;
    JV *v;

    if (i < p->len && p->s[i] == '-') i++;
    if (i >= p->len) {
        p->err = 1;
        return NULL;
    }
    if (p->s[i] == '0') {
        i++;
    } else if (p->s[i] >= '1' && p->s[i] <= '9') {
        while (i < p->len && jp_digit(p->s[i])) i++;
    } else {
        p->err = 1;
        return NULL;
    }
    if (i < p->len && p->s[i] == '.') {
        i++;
        if (i >= p->len || !jp_digit(p->s[i])) {
            p->err = 1;
            return NULL;
        }
        while (i < p->len && jp_digit(p->s[i])) i++;
    }
    if (i < p->len && (p->s[i] == 'e' || p->s[i] == 'E')) {
        i++;
        if (i < p->len && (p->s[i] == '+' || p->s[i] == '-')) i++;
        if (i >= p->len || !jp_digit(p->s[i])) {
            p->err = 1;
            return NULL;
        }
        while (i < p->len && jp_digit(p->s[i])) i++;
    }
    tok = malloc(i - start + 1);
    if (!tok) {
        p->err = 1;
        return NULL;
    }
    memcpy(tok, p->s + start, i - start);
    tok[i - start] = '\0';
    errno = 0;
    d = strtod(tok, &end);
    if (end != tok + (i - start)) {
        free(tok);
        p->err = 1;
        return NULL;
    }
    free(tok);
    v = jv_new(JV_NUMBER);
    if (!v) {
        p->err = 1;
        return NULL;
    }
    v->num = d;
    p->pos = i;
    return v;
}

static JV *jp_value(JP *p);

static JV *jp_array(JP *p) {
    JV *arr;

    if (p->depth >= 64) {
        p->err = 1;
        return NULL;
    }
    p->depth++;
    arr = jv_new(JV_ARRAY);
    if (!arr) {
        p->depth--;
        p->err = 1;
        return NULL;
    }
    p->pos++; /* '[' */
    jp_ws(p);
    if (p->pos < p->len && p->s[p->pos] == ']') {
        p->pos++;
        p->depth--;
        return arr;
    }
    for (;;) {
        JV *val = jp_value(p);
        if (!val) {
            jfree(arr);
            p->depth--;
            return NULL;
        }
        if (!jv_push(arr, NULL, val)) {
            jfree(val);
            jfree(arr);
            p->depth--;
            p->err = 1;
            return NULL;
        }
        jp_ws(p);
        if (p->pos >= p->len) {
            jfree(arr);
            p->depth--;
            p->err = 1;
            return NULL;
        }
        if (p->s[p->pos] == ',') {
            p->pos++;
            continue;
        }
        if (p->s[p->pos] == ']') {
            p->pos++;
            p->depth--;
            return arr;
        }
        jfree(arr);
        p->depth--;
        p->err = 1;
        return NULL;
    }
}

static JV *jp_object(JP *p) {
    JV *obj;

    if (p->depth >= 64) {
        p->err = 1;
        return NULL;
    }
    p->depth++;
    obj = jv_new(JV_OBJECT);
    if (!obj) {
        p->depth--;
        p->err = 1;
        return NULL;
    }
    p->pos++; /* '{' */
    jp_ws(p);
    if (p->pos < p->len && p->s[p->pos] == '}') {
        p->pos++;
        p->depth--;
        return obj;
    }
    for (;;) {
        char *key;
        JV *val;

        jp_ws(p);
        key = jp_string(p);
        if (!key) {
            jfree(obj);
            p->depth--;
            return NULL;
        }
        jp_ws(p);
        if (p->pos >= p->len || p->s[p->pos] != ':') {
            free(key);
            jfree(obj);
            p->depth--;
            p->err = 1;
            return NULL;
        }
        p->pos++;
        val = jp_value(p);
        if (!val) {
            free(key);
            jfree(obj);
            p->depth--;
            return NULL;
        }
        if (!jv_push(obj, key, val)) {
            free(key);
            jfree(val);
            jfree(obj);
            p->depth--;
            p->err = 1;
            return NULL;
        }
        jp_ws(p);
        if (p->pos >= p->len) {
            jfree(obj);
            p->depth--;
            p->err = 1;
            return NULL;
        }
        if (p->s[p->pos] == ',') {
            p->pos++;
            continue;
        }
        if (p->s[p->pos] == '}') {
            p->pos++;
            p->depth--;
            return obj;
        }
        jfree(obj);
        p->depth--;
        p->err = 1;
        return NULL;
    }
}

static JV *jp_value(JP *p) {
    char c;
    JV *v;

    jp_ws(p);
    if (p->err || p->pos >= p->len) {
        p->err = 1;
        return NULL;
    }
    c = p->s[p->pos];
    if (c == '{') return jp_object(p);
    if (c == '[') return jp_array(p);
    if (c == '"') {
        char *s = jp_string(p);
        if (!s) return NULL;
        v = jv_new(JV_STRING);
        if (!v) {
            free(s);
            p->err = 1;
            return NULL;
        }
        v->str = s;
        return v;
    }
    if (c == 't' && p->pos + 4 <= p->len && memcmp(p->s + p->pos, "true", 4) == 0) {
        p->pos += 4;
        v = jv_new(JV_BOOL);
        if (!v) {
            p->err = 1;
            return NULL;
        }
        v->num = 1.0;
        return v;
    }
    if (c == 'f' && p->pos + 5 <= p->len && memcmp(p->s + p->pos, "false", 5) == 0) {
        p->pos += 5;
        v = jv_new(JV_BOOL);
        if (!v) {
            p->err = 1;
            return NULL;
        }
        v->num = 0.0;
        return v;
    }
    if (c == 'n' && p->pos + 4 <= p->len && memcmp(p->s + p->pos, "null", 4) == 0) {
        p->pos += 4;
        v = jv_new(JV_NULL);
        if (!v) {
            p->err = 1;
            return NULL;
        }
        return v;
    }
    if (c == '-' || jp_digit(c)) return jp_number(p);
    p->err = 1;
    return NULL;
}

/* Parse exactly one JSON value spanning [text, text+len) (trailing
 * whitespace allowed).  Returns NULL on malformed input. */
static JV *json_parse(const char *text, size_t len) {
    JP p;
    JV *v;

    p.s = text;
    p.len = len;
    p.pos = 0;
    p.depth = 0;
    p.err = 0;
    v = jp_value(&p);
    if (!v) return NULL;
    jp_ws(&p);
    if (p.err || p.pos != p.len) {
        jfree(v);
        return NULL;
    }
    return v;
}

/* ------------------------------------------------------------------ */
/* GLB container                                                      */
/* ------------------------------------------------------------------ */

typedef struct {
    JV *root;            /* parsed JSON chunk */
    unsigned char *bin;  /* BIN chunk payload (points into file), or NULL */
    size_t bin_len;
    unsigned char *file; /* whole file; owns bin */
    size_t file_len;
} Glb;

static void glb_free(Glb *g) {
    if (!g) return;
    jfree(g->root);
    free(g->file);
    memset(g, 0, sizeof *g);
}

/* Little-endian reads straight from bytes. */
static uint32_t glb_u32(const unsigned char *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint16_t glb_u16(const unsigned char *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

#define GLB_MAGIC 0x46546C67u  /* "glTF" */
#define GLB_JSON  0x4E4F534Au  /* "JSON" */
#define GLB_BIN   0x004E4942u  /* "BIN\0" */

/* Load path into g.  Returns 0 on success, nonzero on any problem
 * (unreadable file, short file, bad magic/version/length, bad chunk,
 * malformed JSON).  On failure g is left empty. */
static int glb_load(const char *path, Glb *g) {
    FILE *f;
    long sz;
    unsigned char *data;
    uint32_t json_len;
    size_t off;
    char *text;
    JV *root;

    if (!g || !path) return -1;
    memset(g, 0, sizeof *g);

    f = fopen(path, "rb");
    if (!f) return -1;
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return -1;
    }
    sz = ftell(f);
    if (sz < 0 || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return -1;
    }
    data = malloc(sz > 0 ? (size_t)sz : 1);
    if (!data) {
        fclose(f);
        return -1;
    }
    if (sz > 0 && fread(data, 1, (size_t)sz, f) != (size_t)sz) {
        free(data);
        fclose(f);
        return -1;
    }
    fclose(f);

    /* 12 byte header: magic, version 2, total length == file size. */
    if ((size_t)sz < 12 || glb_u32(data) != GLB_MAGIC || glb_u32(data + 4) != 2 ||
        (size_t)glb_u32(data + 8) != (size_t)sz) {
        free(data);
        return -1;
    }

    /* First chunk must be the JSON chunk. */
    if ((size_t)sz < 20) {
        free(data);
        return -1;
    }
    json_len = glb_u32(data + 12);
    if (glb_u32(data + 16) != GLB_JSON || (size_t)json_len > (size_t)sz - 20) {
        free(data);
        return -1;
    }

    /* Parse the JSON chunk (a NUL-terminated copy makes strtod easy). */
    text = malloc((size_t)json_len + 1);
    if (!text) {
        free(data);
        return -1;
    }
    memcpy(text, data + 20, json_len);
    text[json_len] = '\0';
    root = json_parse(text, json_len);
    free(text);
    if (!root) {
        free(data);
        return -1;
    }

    g->root = root;
    g->file = data;
    g->file_len = (size_t)sz;

    /* Remaining chunks: remember the first BIN chunk, skip unknown ones. */
    off = 20 + (size_t)json_len;
    while (off + 8 <= (size_t)sz) {
        uint32_t clen = glb_u32(data + off);
        uint32_t ctype = glb_u32(data + off + 4);
        if ((size_t)clen > (size_t)sz - off - 8) {
            glb_free(g);
            return -1;
        }
        if (ctype == GLB_BIN && !g->bin) {
            g->bin = data + off + 8;
            g->bin_len = clen;
        }
        off += 8 + (size_t)clen;
    }
    if (off != (size_t)sz) {
        glb_free(g);
        return -1;
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/* Accessors                                                          */
/* ------------------------------------------------------------------ */

static int glb_type_ncomp(const char *type) {
    if (!type) return 0;
    if (strcmp(type, "SCALAR") == 0) return 1;
    if (strcmp(type, "VEC2") == 0) return 2;
    if (strcmp(type, "VEC3") == 0) return 3;
    if (strcmp(type, "VEC4") == 0) return 4;
    if (strcmp(type, "MAT2") == 0) return 4;
    if (strcmp(type, "MAT3") == 0) return 9;
    if (strcmp(type, "MAT4") == 0) return 16;
    return 0;
}

static int glb_comp_size(int component_type) {
    switch (component_type) {
    case 5120: /* BYTE */
    case 5121: /* UNSIGNED_BYTE */
        return 1;
    case 5122: /* SHORT */
    case 5123: /* UNSIGNED_SHORT */
        return 2;
    case 5125: /* UNSIGNED_INT */
    case 5126: /* FLOAT */
        return 4;
    default:
        return 0;
    }
}

/* Non-negative integer value of a JSON number, used for indices,
 * offsets, strides and counts.  Rejects negatives and absurd sizes. */
static int glb_size(JV *v, size_t *out) {
    double d;
    if (!v || v->type != JV_NUMBER) return 0;
    d = v->num;
    if (!(d >= 0.0) || d > (double)(SIZE_MAX / 2)) return 0;
    *out = (size_t)d;
    return 1;
}

static int glb_int(JV *v, int *out) {
    size_t x;
    if (!glb_size(v, &x) || x > (size_t)INT_MAX) return 0;
    *out = (int)x;
    return 1;
}

/* Read accessor idx into a freshly malloc'd float array of
 * count*ncomp values (component values converted to float, no
 * normalisation).  Sets *count and *ncomp on success.  Returns NULL on
 * any problem: bad index, missing bufferView, unknown type/component
 * type, or data outside the BIN chunk. */
static float *glb_accessor(const Glb *g, int idx, int *count, int *ncomp) {
    JV *acc;
    JV *bv;
    JV *node;
    int nc;
    int cs;
    int n;
    int component;
    int bvi;
    size_t bv_off = 0;
    size_t acc_off = 0;
    size_t given_stride = 0;
    size_t base;
    size_t stride;
    size_t elemsz;
    size_t need;
    size_t total;
    size_t bin_len;
    float *out;

    if (count) *count = 0;
    if (ncomp) *ncomp = 0;
    if (!g || !g->root || idx < 0) return NULL;

    acc = jat(jget(g->root, "accessors"), idx);
    if (!acc) return NULL;

    node = jget(acc, "bufferView");
    if (!glb_int(node, &bvi)) return NULL;
    bv = jat(jget(g->root, "bufferViews"), bvi);
    if (!bv) return NULL;

    if (!glb_int(jget(acc, "componentType"), &component)) return NULL;
    cs = glb_comp_size(component);
    if (cs <= 0) return NULL;
    if (!glb_int(jget(acc, "count"), &n) || n < 0) return NULL;
    nc = glb_type_ncomp(jstr(jget(acc, "type")));
    if (nc <= 0) return NULL;

    if ((node = jget(bv, "byteOffset")) != NULL && !glb_size(node, &bv_off)) return NULL;
    if ((node = jget(acc, "byteOffset")) != NULL && !glb_size(node, &acc_off)) return NULL;
    if ((node = jget(bv, "byteStride")) != NULL && !glb_size(node, &given_stride)) return NULL;
    stride = given_stride ? given_stride : (size_t)nc * (size_t)cs;

    if (acc_off > SIZE_MAX - bv_off) return NULL;
    base = bv_off + acc_off;
    elemsz = (size_t)nc * (size_t)cs;
    bin_len = g->bin ? g->bin_len : 0;

    if (n > 0) {
        size_t last = (size_t)(n - 1);
        if (last > (SIZE_MAX - elemsz) / stride) return NULL;
        need = last * stride + elemsz;
        if (!g->bin || base > bin_len || need > bin_len - base) return NULL;
    } else if (base > bin_len) {
        return NULL;
    }

    total = (size_t)n * (size_t)nc;
    out = malloc((total ? total : 1) * sizeof *out);
    if (!out) return NULL;

    {
        int i;
        for (i = 0; i < n; i++) {
            const unsigned char *row = g->bin + base + (size_t)i * stride;
            int k;
            for (k = 0; k < nc; k++) {
                const unsigned char *q = row + (size_t)k * (size_t)cs;
                float val;
                switch (component) {
                case 5126: {
                    uint32_t bits = glb_u32(q);
                    memcpy(&val, &bits, sizeof val);
                    break;
                }
                case 5125: val = (float)glb_u32(q); break;
                case 5123: val = (float)glb_u16(q); break;
                case 5121: val = (float)q[0]; break;
                case 5122: val = (float)(int16_t)glb_u16(q); break;
                case 5120: val = (float)(int8_t)q[0]; break;
                default: free(out); return NULL; /* unreachable */
                }
                out[(size_t)i * (size_t)nc + (size_t)k] = val;
            }
        }
    }
    if (count) *count = n;
    if (ncomp) *ncomp = nc;
    return out;
}

#endif /* GLB_CORE_C_INCLUDED */
