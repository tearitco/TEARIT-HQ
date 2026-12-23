/* rig_expand_op <clips.pdl> <rig.pdl> [--check]: expands the shared clip library (D274) into a rig by bone ROLES: writes the generated block between "# BEGIN rig_expand (generated)" and "# END rig_expand"
 * (ANIM + TRACK rows, ROLE-mapped, pos_* scaled by SCALE). Exit 0 ok, 1 --check differs (prints DIFF), 2 usage / file / no SKELETON, 3 USES clip missing, 4 clip class != rig SKELETON.
 * Drafted by the free worker opencode/subq-savant-1.4-free (jobs rig_mac and rig_jb, judge rig_judge, 2026-12-23); I read every line, added the exit 3/4 messages and the case rig_expand_op. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

typedef struct {
    char **items;
    size_t n, cap;
} StrVec;

typedef struct {
    char *id;
    char *cls;
    char *ms;
    int loop;
} Clip;

typedef struct {
    Clip *items;
    size_t n, cap;
} ClipVec;

typedef struct {
    char *clip;
    char *role;
    char *prop;
    char *t_ms;
    double value;
    char *easing;
} Trackr;

typedef struct {
    Trackr *items;
    size_t n, cap;
} TrackrVec;

typedef struct {
    char *role;
    char *part;
} Role;

typedef struct {
    Role *items;
    size_t n, cap;
} RoleVec;

typedef struct {
    char *data;
    size_t len, cap;
} Buf;

static void *xmalloc(size_t n)
{
    void *p = malloc(n ? n : 1);
    if (!p) {
        fputs("ERR out of memory\n", stderr);
        exit(2);
    }
    return p;
}

static void *xrealloc(void *p, size_t n)
{
    void *q = realloc(p, n ? n : 1);
    if (!q) {
        fputs("ERR out of memory\n", stderr);
        exit(2);
    }
    return q;
}

static char *xstrndup(const char *s, size_t n)
{
    char *p = xmalloc(n + 1);
    memcpy(p, s, n);
    p[n] = '\0';
    return p;
}

static char *xstrdup(const char *s)
{
    return xstrndup(s, strlen(s));
}

static void sv_push(StrVec *v, char *s)
{
    if (v->n == v->cap) {
        v->cap = v->cap ? v->cap * 2 : 8;
        v->items = xrealloc(v->items, v->cap * sizeof(char *));
    }
    v->items[v->n++] = s;
}

static void clip_push(ClipVec *v, Clip c)
{
    if (v->n == v->cap) {
        v->cap = v->cap ? v->cap * 2 : 8;
        v->items = xrealloc(v->items, v->cap * sizeof(Clip));
    }
    v->items[v->n++] = c;
}

static void trackr_push(TrackrVec *v, Trackr t)
{
    if (v->n == v->cap) {
        v->cap = v->cap ? v->cap * 2 : 8;
        v->items = xrealloc(v->items, v->cap * sizeof(Trackr));
    }
    v->items[v->n++] = t;
}

static void role_push(RoleVec *v, char *role, char *part)
{
    if (v->n == v->cap) {
        v->cap = v->cap ? v->cap * 2 : 8;
        v->items = xrealloc(v->items, v->cap * sizeof(Role));
    }
    v->items[v->n].role = role;
    v->items[v->n].part = part;
    v->n++;
}

static void buf_reserve(Buf *b, size_t extra)
{
    if (b->len + extra + 1 > b->cap) {
        size_t nc = b->cap ? b->cap : 64;
        while (nc < b->len + extra + 1)
            nc *= 2;
        b->data = xrealloc(b->data, nc);
        b->cap = nc;
    }
}

static void buf_append(Buf *b, const char *s, size_t n)
{
    buf_reserve(b, n);
    memcpy(b->data + b->len, s, n);
    b->len += n;
    b->data[b->len] = '\0';
}

static void buf_puts(Buf *b, const char *s)
{
    buf_append(b, s, strlen(s));
}

static void buf_putc(Buf *b, char c)
{
    buf_append(b, &c, 1);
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

static int line_equals(const char *s, const char *marker)
{
    while (*s && isspace((unsigned char)*s))
        s++;
    size_t n = strlen(marker);
    if (strncmp(s, marker, n) != 0)
        return 0;
    s += n;
    while (*s && isspace((unsigned char)*s))
        s++;
    return *s == '\0';
}

static char **split_fields(char *line, int *count)
{
    char **fields = NULL;
    int n = 0, cap = 0;
    char *p = line;

    for (;;) {
        char *bar = strchr(p, '|');
        if (bar)
            *bar = '\0';
        char *f = trim(p);
        if (n == cap) {
            cap = cap ? cap * 2 : 8;
            fields = xrealloc(fields, (size_t)cap * sizeof(char *));
        }
        fields[n++] = f;
        if (!bar)
            break;
        p = bar + 1;
    }
    *count = n;
    return fields;
}

static char *read_file(const char *path, size_t *out_len)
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
    char *buf = xmalloc((size_t)sz + 1);
    size_t rd = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    buf[rd] = '\0';
    *out_len = rd;
    return buf;
}

static void read_lines(const char *path, StrVec *lines, int *final_nl)
{
    size_t len = 0;
    char *buf = read_file(path, &len);
    if (!buf) {
        fprintf(stderr, "ERR cannot open %s\n", path);
        exit(2);
    }
    size_t start = 0;
    for (size_t i = 0; i < len; i++) {
        if (buf[i] == '\n') {
            sv_push(lines, xstrndup(buf + start, i - start));
            start = i + 1;
        }
    }
    if (start < len)
        sv_push(lines, xstrndup(buf + start, len - start));
    if (final_nl)
        *final_nl = (len > 0 && buf[len - 1] == '\n');
    free(buf);
}

static void parse_clips(const char *path, ClipVec *clips, TrackrVec *tracks)
{
    StrVec lines = {0};
    read_lines(path, &lines, NULL);

    for (size_t i = 0; i < lines.n; i++) {
        char *copy = xstrdup(lines.items[i]);
        char *t = trim(copy);
        if (*t == '\0' || *t == '#') {
            free(copy);
            continue;
        }
        int nf = 0;
        char **f = split_fields(copy, &nf);
        if (nf > 0) {
            if (strcmp(f[0], "CLIP") == 0 && nf >= 5) {
                Clip c;
                memset(&c, 0, sizeof c);
                c.id = xstrdup(f[1]);
                c.cls = xstrdup(f[2]);
                c.ms = xstrdup(f[3]);
                c.loop = (strcmp(f[4], "yes") == 0);
                clip_push(clips, c);
            } else if (strcmp(f[0], "TRACKR") == 0 && nf >= 7) {
                Trackr tr;
                memset(&tr, 0, sizeof tr);
                tr.clip = xstrdup(f[1]);
                tr.role = xstrdup(f[2]);
                tr.prop = xstrdup(f[3]);
                tr.t_ms = xstrdup(f[4]);
                tr.value = strtod(f[5], NULL);
                tr.easing = xstrdup(f[6]);
                trackr_push(tracks, tr);
            }
        }
        free(f);
        free(copy);
    }
}

static void add_tokens(StrVec *v, const char *s)
{
    while (*s) {
        while (*s && isspace((unsigned char)*s))
            s++;
        if (!*s)
            break;
        const char *start = s;
        while (*s && !isspace((unsigned char)*s))
            s++;
        sv_push(v, xstrndup(start, (size_t)(s - start)));
    }
}

static void parse_rig_lines(StrVec *lines, char **skel, StrVec *uses,
                            RoleVec *roles, StrVec *parts, double *scale)
{
    for (size_t i = 0; i < lines->n; i++) {
        char *copy = xstrdup(lines->items[i]);
        char *t = trim(copy);
        if (*t == '\0' || *t == '#') {
            free(copy);
            continue;
        }
        int nf = 0;
        char **f = split_fields(copy, &nf);
        if (nf > 0) {
            if (strcmp(f[0], "SKELETON") == 0) {
                if (nf >= 2 && !*skel)
                    *skel = xstrdup(f[1]);
            } else if (strcmp(f[0], "ROLE") == 0) {
                if (nf >= 3)
                    role_push(roles, xstrdup(f[1]), xstrdup(f[2]));
            } else if (strcmp(f[0], "USES") == 0) {
                if (nf >= 2)
                    add_tokens(uses, f[1]);
            } else if (strcmp(f[0], "SCALE") == 0) {
                if (nf >= 2)
                    *scale = strtod(f[1], NULL);
            } else if (strcmp(f[0], "PART") == 0) {
                if (nf >= 2)
                    sv_push(parts, xstrdup(f[1]));
            }
        }
        free(f);
        free(copy);
    }
}

static Clip *find_clip(ClipVec *clips, const char *id)
{
    for (size_t i = 0; i < clips->n; i++)
        if (strcmp(clips->items[i].id, id) == 0)
            return &clips->items[i];
    return NULL;
}

static const char *role_part(const char *role, RoleVec *roles)
{
    for (size_t i = 0; i < roles->n; i++)
        if (strcmp(roles->items[i].role, role) == 0)
            return roles->items[i].part;
    return role;
}

static int part_exists(StrVec *parts, const char *p)
{
    for (size_t i = 0; i < parts->n; i++)
        if (strcmp(parts->items[i], p) == 0)
            return 1;
    return 0;
}

static int is_pos(const char *p)
{
    return strcmp(p, "pos_x") == 0 || strcmp(p, "pos_y") == 0 ||
           strcmp(p, "pos_z") == 0;
}

static char *join_parts(const char *const *fields, size_t n)
{
    Buf b = {0};
    for (size_t i = 0; i < n; i++) {
        if (i)
            buf_puts(&b, " | ");
        buf_puts(&b, fields[i]);
    }
    if (!b.data)
        return xstrdup("");
    return b.data;
}

static char *fmt_g(double v)
{
    char tmp[64];
    snprintf(tmp, sizeof tmp, "%g", v);
    return xstrdup(tmp);
}

static char *build_output(StrVec *lines, int final_nl, StrVec *block,
                          size_t *out_len)
{
    int have_begin = 0, have_end = 0;
    size_t b = 0, e = 0;

    for (size_t i = 0; i < lines->n; i++) {
        if (!have_begin) {
            if (line_equals(lines->items[i], "# BEGIN rig_expand (generated)")) {
                b = i;
                have_begin = 1;
            }
        } else if (line_equals(lines->items[i], "# END rig_expand")) {
            e = i;
            have_end = 1;
            break;
        }
    }

    Buf out = {0};
    if (have_begin && have_end) {
        for (size_t i = 0; i < b; i++) {
            buf_puts(&out, lines->items[i]);
            buf_putc(&out, '\n');
        }
        for (size_t i = 0; i < block->n; i++) {
            buf_puts(&out, block->items[i]);
            buf_putc(&out, '\n');
        }
        for (size_t i = e + 1; i < lines->n; i++) {
            buf_puts(&out, lines->items[i]);
            if (i + 1 < lines->n || final_nl)
                buf_putc(&out, '\n');
        }
    } else {
        for (size_t i = 0; i < lines->n; i++) {
            buf_puts(&out, lines->items[i]);
            buf_putc(&out, '\n');
        }
        for (size_t i = 0; i < block->n; i++) {
            buf_puts(&out, block->items[i]);
            buf_putc(&out, '\n');
        }
    }

    if (!out.data)
        out.data = xstrdup("");
    *out_len = out.len;
    return out.data;
}

int main(int argc, char **argv)
{
    int check = 0;

    if (argc < 3 || argc > 4) {
        fputs("ERR usage: rig_expand_op <clips.pdl> <rig.pdl> [--check]\n",
              stderr);
        return 2;
    }
    if (argc == 4) {
        if (strcmp(argv[3], "--check") != 0) {
            fputs("ERR usage: rig_expand_op <clips.pdl> <rig.pdl> [--check]\n",
                  stderr);
            return 2;
        }
        check = 1;
    }

    const char *clips_path = argv[1];
    const char *rig_path = argv[2];

    ClipVec clips = {0};
    TrackrVec tracks = {0};
    parse_clips(clips_path, &clips, &tracks);

    StrVec riglines = {0};
    int rig_final_nl = 0;
    read_lines(rig_path, &riglines, &rig_final_nl);

    char *skel = NULL;
    StrVec uses = {0};
    RoleVec roles = {0};
    StrVec parts = {0};
    double scale = 1.0;

    parse_rig_lines(&riglines, &skel, &uses, &roles, &parts, &scale);

    if (!skel) {
        fputs("ERR rig has no SKELETON row\n", stderr);
        return 2;
    }

    StrVec block = {0};
    sv_push(&block, xstrdup("# BEGIN rig_expand (generated)"));

    size_t clip_count = 0, track_count = 0, skipped = 0;

    for (size_t u = 0; u < uses.n; u++) {
        const char *uid = uses.items[u];
        Clip *cp = find_clip(&clips, uid);
        if (!cp) {
            fprintf(stderr, "ERR clip %s is in USES but not in the clip library\n", uid);
            return 3;
        }
        if (strcmp(cp->cls, skel) != 0) {
            fprintf(stderr, "ERR clip %s is class %s but the rig skeleton is %s\n", uid, cp->cls, skel);
            return 4;
        }

        clip_count++;

        const char *anim[4];
        anim[0] = "ANIM";
        anim[1] = uid;
        anim[2] = cp->ms;
        anim[3] = cp->loop ? "loop" : "once";
        sv_push(&block, join_parts(anim, 4));

        for (size_t k = 0; k < tracks.n; k++) {
            Trackr *tr = &tracks.items[k];
            if (strcmp(tr->clip, uid) != 0)
                continue;
            const char *part = role_part(tr->role, &roles);
            if (!part_exists(&parts, part)) {
                skipped++;
                continue;
            }
            double val = tr->value;
            if (is_pos(tr->prop))
                val *= scale;
            char *vs = fmt_g(val);
            const char *row[7];
            row[0] = "TRACK";
            row[1] = uid;
            row[2] = part;
            row[3] = tr->prop;
            row[4] = tr->t_ms;
            row[5] = vs;
            row[6] = tr->easing;
            sv_push(&block, join_parts(row, 7));
            track_count++;
        }
    }

    sv_push(&block, xstrdup("# END rig_expand"));

    size_t outlen = 0;
    char *output = build_output(&riglines, rig_final_nl, &block, &outlen);

    if (check) {
        size_t origlen = 0;
        char *orig = read_file(rig_path, &origlen);
        if (!orig) {
            fprintf(stderr, "ERR cannot open %s\n", rig_path);
            return 2;
        }
        int same = (origlen == outlen) &&
                   (outlen == 0 || memcmp(orig, output, outlen) == 0);
        free(orig);
        if (!same) {
            fputs("DIFF\n", stdout);
            return 1;
        }
        return 0;
    }

    size_t plen = strlen(rig_path);
    char *partpath = xmalloc(plen + 6);
    memcpy(partpath, rig_path, plen);
    memcpy(partpath + plen, ".part", 6);

    FILE *f = fopen(partpath, "wb");
    if (!f) {
        fprintf(stderr, "ERR cannot write %s\n", partpath);
        return 2;
    }
    if (outlen > 0 && fwrite(output, 1, outlen, f) != outlen) {
        fclose(f);
        remove(partpath);
        fputs("ERR write failed\n", stderr);
        return 2;
    }
    if (fclose(f) != 0) {
        remove(partpath);
        fputs("ERR write failed\n", stderr);
        return 2;
    }
    if (rename(partpath, rig_path) != 0) {
        remove(partpath);
        fputs("ERR rename failed\n", stderr);
        return 2;
    }

    printf("EXPANDED %s clips=%zu tracks=%zu skipped=%zu\n", rig_path,
           clip_count, track_count, skipped);
    return 0;
}
