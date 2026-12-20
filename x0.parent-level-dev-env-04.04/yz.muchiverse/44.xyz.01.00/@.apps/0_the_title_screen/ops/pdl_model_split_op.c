#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <sys/stat.h>

typedef struct {
    char *text;
    int is_geom;
} Entry;

typedef struct {
    char *name;
    Entry *ents;
    size_t n, cap;
    size_t rows;
    double minz;
} Section;

static Section *sections;
static size_t nsections, section_cap;

static char **meta_rows;
static size_t nmeta, meta_cap;

static void die_oom(void)
{
    fprintf(stderr, "pdl_model_split_op: out of memory\n");
    exit(3);
}

static void *xmalloc(size_t n)
{
    void *p = malloc(n);
    if (!p)
        die_oom();
    return p;
}

static char *xstrdup(const char *s)
{
    size_t n = strlen(s) + 1;
    char *p = xmalloc(n);
    memcpy(p, s, n);
    return p;
}

static char *trim(char *s)
{
    while (*s && isspace((unsigned char)*s))
        s++;
    char *e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1]))
        e--;
    *e = '\0';
    return s;
}

static int split_fields(char *s, char **fields, int maxf)
{
    int n = 0;
    char *p = s;
    while (n < maxf) {
        char *bar = strchr(p, '|');
        if (bar)
            *bar = '\0';
        fields[n++] = trim(p);
        if (!bar)
            break;
        p = bar + 1;
    }
    return n;
}

static void first_field(const char *s, char *out, size_t outsz)
{
    const char *bar = strchr(s, '|');
    size_t len = bar ? (size_t)(bar - s) : strlen(s);
    const char *p = s;
    const char *e = s + len;
    while (p < e && isspace((unsigned char)*p))
        p++;
    while (e > p && isspace((unsigned char)e[-1]))
        e--;
    size_t l = (size_t)(e - p);
    if (l >= outsz)
        l = outsz - 1;
    memcpy(out, p, l);
    out[l] = '\0';
}

static int geom_kind(const char *s)
{
    if (!strcmp(s, "BOX") || !strcmp(s, "CYL") || !strcmp(s, "PRISM"))
        return 1;
    if (!strcmp(s, "SEG"))
        return 2;
    return 0;
}

static size_t new_section(const char *name)
{
    if (nsections == section_cap) {
        section_cap = section_cap ? section_cap * 2 : 8;
        sections = realloc(sections, section_cap * sizeof(*sections));
        if (!sections)
            die_oom();
    }
    Section *s = &sections[nsections];
    memset(s, 0, sizeof(*s));
    s->name = xstrdup(name);
    s->minz = 1e308;
    return nsections++;
}

static void add_entry(size_t si, char *text, int is_geom)
{
    Section *s = &sections[si];
    if (s->n == s->cap) {
        s->cap = s->cap ? s->cap * 2 : 16;
        s->ents = realloc(s->ents, s->cap * sizeof(*s->ents));
        if (!s->ents)
            die_oom();
    }
    s->ents[s->n].text = text;
    s->ents[s->n].is_geom = is_geom;
    s->n++;
    if (is_geom)
        s->rows++;
}

static void add_meta(char *row)
{
    if (nmeta == meta_cap) {
        meta_cap = meta_cap ? meta_cap * 2 : 16;
        meta_rows = realloc(meta_rows, meta_cap * sizeof(*meta_rows));
        if (!meta_rows)
            die_oom();
    }
    meta_rows[nmeta++] = row;
}

static char *join_path(const char *dir, const char *name)
{
    size_t d = strlen(dir), n = strlen(name);
    char *p = xmalloc(d + n + 2);
    memcpy(p, dir, d);
    if (d > 0 && dir[d - 1] != '/')
        p[d++] = '/';
    memcpy(p + d, name, n + 1);
    return p;
}

static char *meta_filename(const char *input)
{
    const char *base = strrchr(input, '/');
    base = base ? base + 1 : input;
    const char *dot = strrchr(base, '.');
    size_t blen = dot ? (size_t)(dot - base) : strlen(base);
    char *name = xmalloc(blen + sizeof(".meta.txt"));
    memcpy(name, base, blen);
    memcpy(name + blen, ".meta.txt", sizeof(".meta.txt"));
    return name;
}

static int write_meta(const char *outdir, const char *input)
{
    char *name = meta_filename(input);
    char *path = join_path(outdir, name);
    free(name);
    FILE *f = fopen(path, "wb");
    free(path);
    if (!f)
        return 3;
    for (size_t i = 0; i < nmeta; i++) {
        if (fprintf(f, "%s\n", meta_rows[i]) < 0) {
            fclose(f);
            return 3;
        }
    }
    if (ferror(f) || fclose(f) != 0)
        return 3;
    return 0;
}

static int write_section(const char *outdir, Section *s)
{
    if (s->rows == 0)
        return 0;
    char *path = join_path(outdir, s->name);
    FILE *f = fopen(path, "wb");
    free(path);
    if (!f)
        return 3;

    for (size_t i = 0; i < s->n; i++) {
        Entry *e = &s->ents[i];
        if (!e->is_geom) {
            if (fprintf(f, "%s\n", e->text) < 0) {
                fclose(f);
                return 3;
            }
            continue;
        }
        size_t len = strlen(e->text);
        if (len > 2000) {
            fclose(f);
            return 3;
        }
        char tmp[2001];
        memcpy(tmp, e->text, len + 1);
        char *fields[1024];
        int nf = split_fields(tmp, fields, 1024);
        int kind = nf > 0 ? geom_kind(fields[0]) : 0;
        for (int j = 0; j < nf; j++) {
            if (j > 0 && fputs(" | ", f) == EOF) {
                fclose(f);
                return 3;
            }
            if ((kind == 1 && (j == 2 || j == 3)) ||
                (kind == 2 && j == 2)) {
                double v = strtod(fields[j], NULL);
                if (fprintf(f, "%g", v - s->minz) < 0) {
                    fclose(f);
                    return 3;
                }
            } else {
                if (fputs(fields[j], f) == EOF) {
                    fclose(f);
                    return 3;
                }
            }
        }
        if (fputc('\n', f) == EOF) {
            fclose(f);
            return 3;
        }
    }
    if (ferror(f) || fclose(f) != 0)
        return 3;
    printf("FILE %s rows=%zu shift=%g\n", s->name, s->rows, s->minz);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "usage: pdl_model_split_op <in.pdl> <outdir>\n");
        return 2;
    }

    struct stat st;
    if (stat(argv[2], &st) != 0 || !S_ISDIR(st.st_mode))
        return 3;

    FILE *in = fopen(argv[1], "rb");
    if (!in)
        return 3;

    char buf[4096];
    long cur = -1;
    while (fgets(buf, sizeof(buf), in)) {
        size_t rawlen = strlen(buf);
        if (rawlen > 0 && buf[rawlen - 1] == '\n') {
            buf[--rawlen] = '\0';
            if (rawlen > 0 && buf[rawlen - 1] == '\r')
                buf[--rawlen] = '\0';
        } else if (!feof(in)) {
            fclose(in);
            return 3;
        }
        if (rawlen > 2000) {
            fclose(in);
            return 3;
        }

        char original[4096];
        memcpy(original, buf, rawlen + 1);

        char *t = trim(buf);
        if (*t == '\0')
            continue;

        if (t[0] == '#') {
            if (strncmp(t, "# FILE:", 7) == 0) {
                char *p = t + 7;
                while (*p && isspace((unsigned char)*p))
                    p++;
                char *e = p;
                while (*e && !isspace((unsigned char)*e))
                    e++;
                if (e == p) {
                    fclose(in);
                    return 3;
                }
                *e = '\0';
                if (strchr(p, '/') || strstr(p, "..")) {   /* hand fix: a section name may not leave the output folder */
                    fclose(in);
                    return 3;
                }
                cur = (long)new_section(p);
            } else if (cur >= 0) {
                add_entry((size_t)cur, xstrdup(t), 0);
            }
            continue;
        }

        char first[32];
        first_field(t, first, sizeof(first));
        int kind = geom_kind(first);
        if (kind && cur < 0) kind = 0;   /* hand fix: a geometry row before the first "# FILE:" is kept in the meta file, never dropped */
        if (kind) {
            if (cur >= 0) {
                char tmp[2001];
                size_t len = strlen(t);
                if (len > 2000) {
                    fclose(in);
                    return 3;
                }
                memcpy(tmp, t, len + 1);
                char *fields[1024];
                int nf = split_fields(tmp, fields, 1024);
                if (nf > 2) {
                    double z = strtod(fields[2], NULL);
                    if (z < sections[cur].minz)
                        sections[cur].minz = z;
                }
                add_entry((size_t)cur, xstrdup(t), 1);
            }
        } else {
            add_meta(xstrdup(original));
        }
    }
    if (ferror(in)) {
        fclose(in);
        return 3;
    }
    fclose(in);

    if (write_meta(argv[2], argv[1]) != 0)
        return 3;

    for (size_t i = 0; i < nsections; i++) {
        if (write_section(argv[2], &sections[i]) != 0)
            return 3;
    }

    return 0;
}
