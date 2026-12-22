/* piece_project_op: turns the LIVE pieces of a place_piece_op ledger into a
 * geometry file for the 3D engine (one ANCHOR group per live piece).
 *
 * Usage:
 *   piece_project_op <ledger> <models_dir> <latlon_tool> <N> <R> <scale_k> <out.txt>
 *
 * Ledger rows (see place_piece_op.c):
 *   PIECE | seq | id | model | lat | lon | yaw | scale
 *   GONE | seq | id
 * A piece is live when its id has a PIECE row and no later GONE row. Live
 * pieces are emitted in seq order. A PIECE row for an id that is already live
 * is a corrupt ledger.
 *
 * For each live piece the helper runs `<latlon_tool> <N> <R> to_cell <lat> <lon>`
 * and must print `CELL x y cx cy in=1`; cx and cy (the 4th and 5th numbers) are
 * the cell. The model file `<models_dir>/<model>.geom3d.txt` gives its GEO lines
 * (copied verbatim, in order) and an optional `# ORIGIN | ox | oy` line (default
 * 0 0; the last such line wins).
 *
 * Output:
 *   # piece_project_op (generated from the ledger; do not edit): ...
 *   ANCHOR | cx | cy | scale*scale_k | ox | oy [| alt: only when the piece has an altitude]
 *   GEO ... (that model's lines)
 *   ... and so on for each live piece ...
 *
 * The output goes to a temporary file beside out.txt that is renamed into
 * place only on success; a failure leaves no file and never changes out.txt.
 *
 * Exit codes: 0 ok; 1 ledger missing, unreadable or corrupt, or an I/O error
 * writing the output; 2 usage error, or N, R or scale_k not a number greater
 * than 0 (nothing written); 3 the helper failed or said in=0 for a live piece;
 * 4 a live piece's model file is missing, unreadable or has a malformed ORIGIN
 * line; 5 more than 16 live pieces (the engine takes at most 16 groups).
 */
#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#define HEADER_LINE "# piece_project_op (generated from the ledger; do not edit): ANCHOR rows then the model shapes"
#define MODEL_SUFFIX ".geom3d.txt"
#define TEXT_MAX 512

#define EXIT_OK 0
#define EXIT_IO 1
#define EXIT_USAGE 2
#define EXIT_HELPER 3
#define EXIT_MODEL 4
#define EXIT_TOO_MANY 5

#define MAX_GROUPS 16
#define ID_MAX 48
#define MODEL_MAX 64
#define FIELDS_MAX 9

struct piece {
    unsigned long seq;
    char *id;
    char *model;
    double lat;
    double lon;
    double scale;
    double alt;   /* altitude in cells, optional trailing PIECE field (2026-12-21); 0 = on the surface */
};

struct pieces {
    struct piece *v;
    size_t n;
    size_t cap;
};

static void usage(void)
{
    fputs("usage: piece_project_op <ledger> <models_dir> <latlon_tool> <N> <R> <scale_k> <out.txt>\n",
          stderr);
}

static void piece_free(struct piece *p)
{
    free(p->id);
    free(p->model);
    p->id = NULL;
    p->model = NULL;
}

static void pieces_free(struct pieces *P)
{
    size_t i;
    for (i = 0; i < P->n; i++) {
        piece_free(&P->v[i]);
    }
    free(P->v);
    P->v = NULL;
    P->n = 0;
    P->cap = 0;
}

/* Appends a live piece. On failure the caller still owns p. */
static int pieces_push(struct pieces *P, const struct piece *p)
{
    if (P->n == P->cap) {
        size_t ncap = (P->cap == 0) ? 16 : P->cap * 2;
        struct piece *nv = realloc(P->v, ncap * sizeof *nv);
        if (nv == NULL) {
            return -1;
        }
        P->v = nv;
        P->cap = ncap;
    }
    P->v[P->n] = *p;
    P->n++;
    return 0;
}

static long pieces_find(const struct pieces *P, const char *id)
{
    size_t i;
    for (i = 0; i < P->n; i++) {
        if (strcmp(P->v[i].id, id) == 0) {
            return (long)i;
        }
    }
    return -1;
}

static void pieces_drop(struct pieces *P, size_t idx)
{
    piece_free(&P->v[idx]);
    memmove(&P->v[idx], &P->v[idx + 1], (P->n - idx - 1) * sizeof P->v[0]);
    P->n--;
}

/* Stable insertion sort by seq; the live array is small (at most a few dozen). */
static void pieces_sort_by_seq(struct pieces *P)
{
    size_t i;
    for (i = 1; i < P->n; i++) {
        size_t j = i;
        while (j > 0 && P->v[j - 1].seq > P->v[j].seq) {
            struct piece tmp = P->v[j - 1];
            P->v[j - 1] = P->v[j];
            P->v[j] = tmp;
            j--;
        }
    }
}

static char *xdup(const char *s)
{
    size_t n = strlen(s);
    char *out = malloc(n + 1);
    if (out != NULL) {
        memcpy(out, s, n + 1);
    }
    return out;
}

/* Removes a trailing CR and LF in place; returns the new length. */
static size_t strip_eol(char *s, size_t len)
{
    while (len > 0 && (s[len - 1] == '\n' || s[len - 1] == '\r')) {
        len--;
        s[len] = '\0';
    }
    return len;
}

/* Copy of s[0..len) without leading and trailing spaces and tabs; NULL on failure. */
static char *dup_trim(const char *s, size_t len)
{
    const char *a = s;
    const char *b = s + len;
    size_t n;
    char *out;
    while (a < b && (*a == ' ' || *a == '\t')) {
        a++;
    }
    while (b > a && (b[-1] == ' ' || b[-1] == '\t')) {
        b--;
    }
    n = (size_t)(b - a);
    out = malloc(n + 1);
    if (out == NULL) {
        return NULL;
    }
    memcpy(out, a, n);
    out[n] = '\0';
    return out;
}

static void free_fields(char **fields, int nf)
{
    int i;
    for (i = 0; i < nf; i++) {
        free(fields[i]);
    }
}

/* Splits line on '|' into trimmed copies. *nf counts the copies stored, so the
 * caller frees fields[0..*nf) on every path. Returns 0 on success, -1 on
 * allocation failure or when there are more than maxf fields. */
static int split_bar(const char *line, char **fields, int maxf, int *nf)
{
    const char *start = line;
    const char *p;
    *nf = 0;
    for (p = line; ; p++) {
        if (*p == '|' || *p == '\0') {
            char *f;
            if (*nf >= maxf) {
                return -1;
            }
            f = dup_trim(start, (size_t)(p - start));
            if (f == NULL) {
                return -1;
            }
            fields[*nf] = f;
            (*nf)++;
            if (*p == '\0') {
                break;
            }
            start = p + 1;
        }
    }
    return 0;
}

/* Whole-string finite number (strtod must consume everything). */
static int parse_double(const char *s, double *out)
{
    char *end = NULL;
    double v;
    if (s[0] == '\0' || isspace((unsigned char)s[0])) {
        return 0;
    }
    v = strtod(s, &end);
    if (end == s || *end != '\0' || !isfinite(v)) {
        return 0;
    }
    *out = v;
    return 1;
}

/* Whole-string unsigned decimal sequence number. */
static int parse_seq(const char *s, unsigned long *out)
{
    char *end = NULL;
    unsigned long v;
    if (!isdigit((unsigned char)s[0])) {
        return 0;
    }
    errno = 0;
    v = strtoul(s, &end, 10);
    if (errno != 0 || *end != '\0') {
        return 0;
    }
    *out = v;
    return 1;
}

/* Token of 1..maxlen characters from A-Z a-z 0-9 _ - (and . when allow_dot). */
static int valid_token(const char *s, size_t maxlen, int allow_dot)
{
    size_t i;
    size_t n = strlen(s);
    if (n == 0 || n > maxlen) {
        return 0;
    }
    for (i = 0; i < n; i++) {
        char c = s[i];
        int ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')
                 || c == '_' || c == '-' || (allow_dot && c == '.');
        if (!ok) {
            return 0;
        }
    }
    return 1;
}

/* PIECE | seq | id | model | lat | lon | yaw | scale [| alt] */
static int piece_row(struct pieces *P, char **f, size_t nf)
{
    struct piece p;
    unsigned long seq = 0;
    double lat = 0.0;
    double lon = 0.0;
    double yaw = 0.0;
    double scale = 0.0;
    double alt = 0.0;

    if (!parse_seq(f[1], &seq) || !valid_token(f[2], ID_MAX, 0) || !valid_token(f[3], MODEL_MAX, 1)) {
        return -1;
    }
    if (!parse_double(f[4], &lat) || !parse_double(f[5], &lon) || !parse_double(f[6], &yaw)
        || !parse_double(f[7], &scale)) {
        return -1;
    }
    if (nf == 9 && !parse_double(f[8], &alt)) {
        return -1;
    }
    if (pieces_find(P, f[2]) >= 0) {
        return -1;
    }
    p.seq = seq;
    p.id = xdup(f[2]);
    p.model = xdup(f[3]);
    p.lat = lat;
    p.lon = lon;
    p.scale = scale;
    p.alt = alt;
    if (p.id == NULL || p.model == NULL) {
        piece_free(&p);
        return -1;
    }
    if (pieces_push(P, &p) != 0) {
        piece_free(&p);
        return -1;
    }
    return 0;
}

/* GONE | seq | id: removes the live piece with that id (no-op when none is live). */
static int gone_row(struct pieces *P, char **f)
{
    unsigned long seq = 0;
    long idx;

    if (!parse_seq(f[1], &seq) || !valid_token(f[2], ID_MAX, 0)) {
        return -1;
    }
    idx = pieces_find(P, f[2]);
    if (idx >= 0) {
        pieces_drop(P, (size_t)idx);
    }
    return 0;
}

/* Reads the whole ledger into the live pieces. Returns 0 on success, -1 when
 * the file cannot be opened, is corrupt, or an I/O error occurs. */
static int ledger_load(const char *path, struct pieces *P)
{
    FILE *f;
    char *line = NULL;
    size_t cap = 0;
    ssize_t got;
    int rc = 0;

    memset(P, 0, sizeof *P);
    f = fopen(path, "r");
    if (f == NULL) {
        return -1;
    }
    while ((got = getline(&line, &cap, f)) != -1) {
        char *fields[FIELDS_MAX];
        int nf = 0;
        int bad = 0;
        size_t len = strip_eol(line, (size_t)got);

        if (len == 0 || line[0] == '#') {
            continue;
        }
        if (split_bar(line, fields, FIELDS_MAX, &nf) != 0) {
            bad = 1;
        } else if ((nf == 8 || nf == 9) && strcmp(fields[0], "PIECE") == 0) {
            bad = piece_row(P, fields, nf) != 0;
        } else if (nf == 3 && strcmp(fields[0], "GONE") == 0) {
            bad = gone_row(P, fields) != 0;
        } else {
            bad = 1;
        }
        free_fields(fields, nf);
        if (bad) {
            rc = -1;
            break;
        }
    }
    if (rc == 0 && ferror(f)) {
        rc = -1;
    }
    if (fclose(f) != 0) {
        rc = -1;
    }
    free(line);
    if (rc != 0) {
        pieces_free(P);
    }
    return rc;
}

/* Parses a comment line that starts with '#'. Returns 0 for a comment that is
 * not an ORIGIN line, 1 for an ORIGIN line (values stored), -1 for a malformed
 * ORIGIN line. */
static int parse_origin(const char *line, double *ox, double *oy)
{
    const char *p = line + 1;
    char *fields[4];
    int nf = 0;
    int rc = -1;

    while (*p == ' ' || *p == '\t') {
        p++;
    }
    if (strncmp(p, "ORIGIN", 6) != 0) {
        return 0;
    }
    p += 6;
    while (*p == ' ' || *p == '\t') {
        p++;
    }
    if (*p != '|') {
        return 0;
    }
    if (split_bar(p, fields, 4, &nf) != 0) {
        free_fields(fields, nf);
        return -1;
    }
    if (nf == 3 && fields[0][0] == '\0') {
        if (parse_double(fields[1], ox) && parse_double(fields[2], oy)) {
            rc = 1;
        }
    }
    free_fields(fields, nf);
    return rc;
}

/* Parses the helper's first line `CELL x y cx cy in=1`. Returns 1 when the cell
 * is given and in=1, else 0. */
static int parse_cell(const char *line, long long *cx, long long *cy)
{
    char *copy;
    char *tok[8];
    size_t nt = 0;
    char *t;
    int ok = 0;

    copy = xdup(line);
    if (copy == NULL) {
        return 0;
    }
    for (t = strtok(copy, " \t\r\n"); t != NULL; t = strtok(NULL, " \t\r\n")) {
        if (nt == 8) {
            break;
        }
        tok[nt] = t;
        nt++;
    }
    if (nt == 6 && strcmp(tok[0], "CELL") == 0 && strcmp(tok[5], "in=1") == 0) {
        char *e1 = NULL;
        char *e2 = NULL;
        long long x;
        long long y;
        errno = 0;
        x = strtoll(tok[3], &e1, 10);
        y = strtoll(tok[4], &e2, 10);
        if (errno == 0 && e1 != tok[3] && *e1 == '\0' && e2 != tok[4] && *e2 == '\0') {
            *cx = x;
            *cy = y;
            ok = 1;
        }
    }
    free(copy);
    return ok;
}

/* Single-quotes s for the shell; NULL on allocation failure. */
static char *shell_quote(const char *s)
{
    size_t n = strlen(s);
    size_t i;
    size_t j = 0;
    char *out = malloc(n * 4 + 3);
    if (out == NULL) {
        return NULL;
    }
    out[j] = '\'';
    j++;
    for (i = 0; i < n; i++) {
        if (s[i] == '\'') {
            memcpy(out + j, "'\\''", 4);
            j += 4;
        } else {
            out[j] = s[i];
            j++;
        }
    }
    out[j] = '\'';
    j++;
    out[j] = '\0';
    return out;
}

/* Runs the helper for one lat/lon. Returns 0 with the cell, -1 on failure. */
static int cell_of(const char *tool, double n, double r, double lat, double lon,
                   long long *cx, long long *cy)
{
    char nb[TEXT_MAX];
    char rb[TEXT_MAX];
    char latb[TEXT_MAX];
    char lonb[TEXT_MAX];
    char *q;
    char *cmd;
    size_t cmdlen;
    FILE *p;
    char *line = NULL;
    size_t cap = 0;
    ssize_t got;
    int have = 0;
    int ok = 0;
    int status;

    snprintf(nb, sizeof nb, "%.17g", n);
    snprintf(rb, sizeof rb, "%.17g", r);
    snprintf(latb, sizeof latb, "%.17g", lat);
    snprintf(lonb, sizeof lonb, "%.17g", lon);
    q = shell_quote(tool);
    if (q == NULL) {
        return -1;
    }
    cmdlen = strlen(q) + strlen(nb) + strlen(rb) + strlen(latb) + strlen(lonb) + 64;
    cmd = malloc(cmdlen);
    if (cmd == NULL) {
        free(q);
        return -1;
    }
    snprintf(cmd, cmdlen, "%s %s %s to_cell %s %s", q, nb, rb, latb, lonb);
    free(q);
    p = popen(cmd, "r");
    free(cmd);
    if (p == NULL) {
        return -1;
    }
    while ((got = getline(&line, &cap, p)) != -1) {
        if (!have) {
            have = 1;
            ok = parse_cell(line, cx, cy);
        }
    }
    if (ferror(p)) {
        ok = 0;
    }
    status = pclose(p);
    free(line);
    if (status == -1 || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        return -1;
    }
    return ok ? 0 : -1;
}

/* Writes one ANCHOR row and the model's GEO lines to f and adds the GEO count
 * to *shapes. Returns EXIT_OK, EXIT_MODEL (missing, unreadable or malformed
 * model) or EXIT_IO (write failure). */
static int emit_model(FILE *f, const char *path, long long cx, long long cy, double scale, double alt,
                      size_t *shapes)
{
    FILE *m;
    char *line = NULL;
    size_t cap = 0;
    ssize_t got;
    double ox = 0.0;
    double oy = 0.0;
    size_t count = 0;
    int rc = EXIT_OK;

    m = fopen(path, "r");
    if (m == NULL) {
        return EXIT_MODEL;
    }
    while (rc == EXIT_OK && (got = getline(&line, &cap, m)) != -1) {
        size_t len = strip_eol(line, (size_t)got);
        if (len > 0 && line[0] == '#' && parse_origin(line, &ox, &oy) < 0) {
            rc = EXIT_MODEL;
        }
    }
    if (rc == EXIT_OK && ferror(m)) {
        rc = EXIT_MODEL;
    }
    if (rc == EXIT_OK) {   /* ORIGIN SHIFT (2026-12-21, owner: move the frontier onto its tile): an optional file <model>.shift holding two numbers (dx dy, in source cells) moves the group's origin, so the model's centre lands that far from the anchor cell; the data, not the C, says where a copy sits. */
        char shp[PATH_MAX + 8]; FILE *sh; double sdx = 0.0, sdy = 0.0;
        snprintf(shp, sizeof shp, "%s.shift", path);
        sh = fopen(shp, "r");
        if (sh != NULL) { if (fscanf(sh, "%lf %lf", &sdx, &sdy) == 2) { ox += sdx; oy += sdy; } fclose(sh); }
    }
    if (rc == EXIT_OK) {
        char scale_s[TEXT_MAX];
        snprintf(scale_s, sizeof scale_s, "%.4f", scale);
        int wr;
        if (alt != 0.0) {
            wr = fprintf(f, "ANCHOR | %lld | %lld | %s | %g | %g | %.4f\n", cx, cy, scale_s, ox, oy, alt);
        } else {
            wr = fprintf(f, "ANCHOR | %lld | %lld | %s | %g | %g\n", cx, cy, scale_s, ox, oy);
        }
        if (wr < 0) {
            rc = EXIT_IO;
        }
    }
    if (rc == EXIT_OK && fseek(m, 0L, SEEK_SET) != 0) {
        rc = EXIT_MODEL;
    }
    while (rc == EXIT_OK && (got = getline(&line, &cap, m)) != -1) {
        size_t len = strip_eol(line, (size_t)got);
        if (len >= 3 && strncmp(line, "GEO", 3) == 0) {
            if (fwrite(line, 1, len, f) != len || fputc('\n', f) == EOF) {
                rc = EXIT_IO;
            } else {
                count++;
            }
        }
    }
    if (rc == EXIT_OK && ferror(m)) {
        rc = EXIT_MODEL;
    }
    if (fclose(m) != 0 && rc == EXIT_OK) {
        rc = EXIT_MODEL;
    }
    free(line);
    if (rc == EXIT_OK) {
        *shapes += count;
    }
    return rc;
}

/* Builds the whole output in a temporary file beside out_path and renames it
 * into place only when every piece succeeded. */
static int write_output(const struct pieces *P, const char *models, const char *tool, double n,
                        double r, double k, const char *out_path, size_t *shapes)
{
    char *tmp;
    size_t tmplen = strlen(out_path) + 64;
    FILE *f;
    size_t i;
    int rc = EXIT_OK;

    tmp = malloc(tmplen);
    if (tmp == NULL) {
        return EXIT_IO;
    }
    snprintf(tmp, tmplen, "%s.tmp.%ld", out_path, (long)getpid());
    f = fopen(tmp, "w");
    if (f == NULL) {
        fprintf(stderr, "piece_project_op: cannot create %s\n", tmp);
        free(tmp);
        return EXIT_IO;
    }
    if (fprintf(f, "%s\n", HEADER_LINE) < 0) {
        rc = EXIT_IO;
    }
    /* free-space shapes (2026-12-21, owner: the planets sit near Earth on the SAME page): <models>/space.free.txt, if present, is copied verbatim (its GEO rows are in page cell space, not anchored to the globe: they come before the first ANCHOR row). Data lives in the file, so a re-projection never drops them. */
    if (rc == EXIT_OK) {
        size_t sl = strlen(models) + 24;
        char *sp = malloc(sl);
        FILE *sf;
        char sln[512];
        if (sp == NULL) {
            rc = EXIT_IO;
        } else {
            snprintf(sp, sl, "%s/space.free.txt", models);
            sf = fopen(sp, "r");
            while (sf != NULL && fgets(sln, sizeof sln, sf) != NULL) {
                if ((strncmp(sln, "GEO", 3) == 0 || strncmp(sln, "ANCHOR", 6) == 0) && fputs(sln, f) < 0) {      /* 2026-12-21: the body copies are ANCHOR groups now (space_bodies_op), keep their ANCHOR rows */
                    rc = EXIT_IO;
                }
            }
            if (sf != NULL) {
                fclose(sf);
            }
            free(sp);
        }
    }
    for (i = 0; rc == EXIT_OK && i < P->n; i++) {
        const struct piece *p = &P->v[i];
        long long cx = 0;
        long long cy = 0;
        size_t pathlen = strlen(models) + strlen(p->model) + strlen(MODEL_SUFFIX) + 2;
        char *path;
        int r2;

        if (cell_of(tool, n, r, p->lat, p->lon, &cx, &cy) != 0) {
            fprintf(stderr, "piece_project_op: helper failed or in=0 for piece %s\n", p->id);
            rc = EXIT_HELPER;
            break;
        }
        path = malloc(pathlen);
        if (path == NULL) {
            rc = EXIT_IO;
            break;
        }
        snprintf(path, pathlen, "%s/%s%s", models, p->model, MODEL_SUFFIX);
        r2 = emit_model(f, path, cx, cy, p->scale * k, p->alt, shapes);
        if (r2 == EXIT_MODEL) {
            fprintf(stderr, "piece_project_op: model file missing, unreadable or malformed: %s\n",
                    path);
        }
        free(path);
        if (r2 != EXIT_OK) {
            rc = r2;
            break;
        }
    }
    if (fclose(f) != 0 && rc == EXIT_OK) {
        rc = EXIT_IO;
    }
    if (rc == EXIT_OK && rename(tmp, out_path) != 0) {
        fprintf(stderr, "piece_project_op: cannot rename %s to %s\n", tmp, out_path);
        rc = EXIT_IO;
    }
    if (rc != EXIT_OK) {
        remove(tmp);
    }
    free(tmp);
    return rc;
}

int main(int argc, char **argv)
{
    double n = 0.0;
    double r = 0.0;
    double k = 0.0;
    struct pieces P;
    size_t npieces;
    size_t shapes = 0;
    int rc;

    if (argc != 8) {
        usage();
        return EXIT_USAGE;
    }
    if (!parse_double(argv[4], &n) || !(n > 0.0)) {
        fputs("piece_project_op: N must be a number greater than 0\n", stderr);
        return EXIT_USAGE;
    }
    if (!parse_double(argv[5], &r) || !(r > 0.0)) {
        fputs("piece_project_op: R must be a number greater than 0\n", stderr);
        return EXIT_USAGE;
    }
    if (!parse_double(argv[6], &k) || !(k > 0.0)) {
        fputs("piece_project_op: scale_k must be a number greater than 0\n", stderr);
        return EXIT_USAGE;
    }
    if (ledger_load(argv[1], &P) != 0) {
        fprintf(stderr, "piece_project_op: cannot read ledger %s (missing or corrupt)\n", argv[1]);
        return EXIT_IO;
    }
    if (P.n > MAX_GROUPS) {
        fprintf(stderr, "piece_project_op: %zu live pieces; the engine takes at most %d groups\n",
                P.n, MAX_GROUPS);
        pieces_free(&P);
        return EXIT_TOO_MANY;
    }
    pieces_sort_by_seq(&P);
    npieces = P.n;
    rc = write_output(&P, argv[2], argv[3], n, r, k, argv[7], &shapes);
    pieces_free(&P);
    if (rc != EXIT_OK) {
        return rc;
    }
    if (printf("project pieces=%zu shapes=%zu\n", npieces, shapes) < 0) {
        return EXIT_IO;
    }
    return EXIT_OK;
}
