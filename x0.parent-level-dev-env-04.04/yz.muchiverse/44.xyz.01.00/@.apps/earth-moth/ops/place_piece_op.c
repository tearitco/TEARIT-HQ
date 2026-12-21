/* place_piece_op: append-only ledger of pieces placed at a latitude/longitude on a planet.
 *
 * Usage:
 *   place_piece_op add <ledger> <id> <model> <lat> <lon> <yaw> <scale> [alt]
 *   place_piece_op remove <ledger> <id>
 *   place_piece_op scale <ledger> <id> <factor>
 *   place_piece_op raise <ledger> <id> <delta>
 *   place_piece_op list <ledger>
 *   place_piece_op get <ledger> <id>
 *
 * alt is the altitude of the piece in the same units as the model (a number in
 * -50..1000, default 0). raise appends a GONE row for a live id and then a PIECE
 * row for the same id with alt = old alt + delta. scale appends a GONE row for a
 * live id and then a PIECE row for the same id with the same model, lat, lon,
 * yaw and alt and scale = old scale * factor.
 *
 * Ledger rows (fields separated by " | "):
 *   PIECE | <seq> | <id> | <model> | <lat> | <lon> | <yaw> | <scale> [| <alt>]
 *   GONE | <seq> | <id>
 * The trailing alt field is written only when alt != 0; a PIECE row without it
 * has alt 0. get and list print alt as one more token only when alt != 0.
 * <seq> is 1 + the number of PIECE and GONE rows already in the file.
 * A piece is live when its id has a PIECE row and no later GONE row.
 *
 * Exit codes: 0 ok; 1 I/O error or corrupt ledger; 2 usage error or invalid
 * input (nothing written); 3 add of an id that is already live; 4 get/remove/scale/raise
 * of an id that is not live, or the ledger is missing.
 */
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

#define HEADER_LINE "# place_piece_op ledger (append-only): PIECE rows add a piece, GONE rows remove it; never edited"

#define EXIT_OK 0
#define EXIT_IO 1
#define EXIT_USAGE 2
#define EXIT_LIVE 3
#define EXIT_NOT_LIVE 4

#define ID_MAX 48
#define MODEL_MAX 64
#define FIELDS_MAX 9
#define ALT_MIN (-50.0)
#define ALT_MAX 1000.0
#define NUM_MAX 400

struct piece {
    char *id;
    char *model;
    char *lat;
    char *lon;
    char *yaw;
    char *scale;
    double alt;
};

struct ledger {
    struct piece *live;
    size_t nlive;
    size_t caplive;
    size_t nrows;
};

static void usage(void)
{
    fputs("usage:\n"
          "  place_piece_op add <ledger> <id> <model> <lat> <lon> <yaw> <scale> [alt]\n"
          "  place_piece_op remove <ledger> <id>\n"
          "  place_piece_op scale <ledger> <id> <factor>\n"
          "  place_piece_op raise <ledger> <id> <delta>\n"
          "  place_piece_op list <ledger>\n"
          "  place_piece_op get <ledger> <id>\n",
          stderr);
}

static void piece_free(struct piece *p)
{
    free(p->id);
    free(p->model);
    free(p->lat);
    free(p->lon);
    free(p->yaw);
    free(p->scale);
}

static void ledger_free(struct ledger *L)
{
    size_t i;
    for (i = 0; i < L->nlive; i++) {
        piece_free(&L->live[i]);
    }
    free(L->live);
    L->live = NULL;
    L->nlive = 0;
    L->caplive = 0;
    L->nrows = 0;
}

/* Appends a live piece. On failure the caller still owns p. */
static int ledger_push(struct ledger *L, const struct piece *p)
{
    if (L->nlive == L->caplive) {
        size_t ncap = (L->caplive == 0) ? 16 : L->caplive * 2;
        struct piece *np = realloc(L->live, ncap * sizeof *np);
        if (np == NULL) {
            return -1;
        }
        L->live = np;
        L->caplive = ncap;
    }
    L->live[L->nlive] = *p;
    L->nlive++;
    return 0;
}

static long ledger_find(const struct ledger *L, const char *id)
{
    size_t i;
    for (i = 0; i < L->nlive; i++) {
        if (strcmp(L->live[i].id, id) == 0) {
            return (long)i;
        }
    }
    return -1;
}

static void ledger_drop(struct ledger *L, size_t idx)
{
    piece_free(&L->live[idx]);
    memmove(&L->live[idx], &L->live[idx + 1], (L->nlive - idx - 1) * sizeof L->live[0]);
    L->nlive--;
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

/* Whole-argument number check (strtod must consume everything). */
static int parse_number(const char *s, double *out)
{
    char *end = NULL;
    double v;
    if (s[0] == '\0' || isspace((unsigned char)s[0])) {
        return 0;
    }
    v = strtod(s, &end);
    if (end == s || *end != '\0') {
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

/* Fixed-point text; a value that rounds to zero is printed without a minus sign. */
static void fmt_fixed(double v, int prec, char *out, size_t cap)
{
    snprintf(out, cap, "%.*f", prec, v);
    if (out[0] == '-') {
        const char *p;
        int zero = 1;
        for (p = out + 1; *p != '\0'; p++) {
            if (*p != '0' && *p != '.') {
                zero = 0;
                break;
            }
        }
        if (zero) {
            memmove(out, out + 1, strlen(out));
        }
    }
}

/* True when v is a legal altitude (NaN is not). */
static int alt_ok(double v)
{
    return v >= ALT_MIN && v <= ALT_MAX;
}

/* Writes one PIECE row. The trailing alt field is written only when alt != 0.
 * Returns 0 on success, -1 on a write error. */
static int write_piece_row(FILE *f, size_t seq, const char *id, const char *model,
                           const char *lat, const char *lon, const char *yaw,
                           const char *scale, double alt)
{
    char alt_s[NUM_MAX];
    int rc;
    if (alt == 0.0) {
        rc = fprintf(f, "PIECE | %zu | %s | %s | %s | %s | %s | %s\n",
                     seq, id, model, lat, lon, yaw, scale);
    } else {
        fmt_fixed(alt, 4, alt_s, sizeof alt_s);
        rc = fprintf(f, "PIECE | %zu | %s | %s | %s | %s | %s | %s | %s\n",
                     seq, id, model, lat, lon, yaw, scale, alt_s);
    }
    return rc < 0 ? -1 : 0;
}

/* One listing line for a live piece. The altitude token is printed only when alt != 0. */
static void print_piece(const struct piece *p)
{
    char alt_s[NUM_MAX];
    if (p->alt == 0.0) {
        printf("%s %s %s %s %s %s\n", p->id, p->model, p->lat, p->lon, p->yaw, p->scale);
    } else {
        fmt_fixed(p->alt, 4, alt_s, sizeof alt_s);
        printf("%s %s %s %s %s %s %s\n", p->id, p->model, p->lat, p->lon, p->yaw, p->scale,
               alt_s);
    }
}

/* Reads the whole ledger. *exists is 0 when the file is missing (not an error).
 * Returns 0 on success, -1 on I/O error or a corrupt row. */
static int ledger_load(const char *path, struct ledger *L, int *exists)
{
    FILE *f;
    char *line = NULL;
    size_t cap = 0;
    ssize_t got;
    int rc = 0;

    memset(L, 0, sizeof *L);
    f = fopen(path, "r");
    if (f == NULL) {
        if (errno == ENOENT) {
            *exists = 0;
            return 0;
        }
        return -1;
    }
    *exists = 1;
    while ((got = getline(&line, &cap, f)) != -1) {
        char *fields[FIELDS_MAX];
        int nf = 0;
        size_t len = (size_t)got;

        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
            len--;
            line[len] = '\0';
        }
        if (len == 0 || line[0] == '#') {
            continue;
        }
        if (split_bar(line, fields, FIELDS_MAX, &nf) != 0) {
            free_fields(fields, nf);
            rc = -1;
            break;
        }
        if ((nf == 8 || nf == 9) && strcmp(fields[0], "PIECE") == 0) {
            struct piece p;
            double alt = 0.0;
            if (nf == 9 && !parse_number(fields[8], &alt)) {
                free_fields(fields, nf);
                rc = -1;
                break;
            }
            p.id = fields[2];
            p.model = fields[3];
            p.lat = fields[4];
            p.lon = fields[5];
            p.yaw = fields[6];
            p.scale = fields[7];
            p.alt = alt;
            L->nrows++;
            free(fields[0]);
            free(fields[1]);
            if (nf == 9) {
                free(fields[8]);
            }
            if (ledger_push(L, &p) != 0) {
                piece_free(&p);
                rc = -1;
                break;
            }
        } else if (nf == 3 && strcmp(fields[0], "GONE") == 0) {
            long idx;
            L->nrows++;
            idx = ledger_find(L, fields[2]);
            if (idx >= 0) {
                ledger_drop(L, (size_t)idx);
            }
            free(fields[0]);
            free(fields[1]);
            free(fields[2]);
        } else {
            free_fields(fields, nf);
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
        ledger_free(L);
    }
    return rc;
}

/* Validates the add arguments: id, model, lat, lon, yaw, scale and the optional alt
 * (nargs is 6 or 7; alt stays 0 when it is absent). */
static int check_add_args(char **a, int nargs, double *lat, double *lon, double *yaw,
                          double *scale, double *alt)
{
    if (!valid_token(a[0], ID_MAX, 0)) {
        fputs("place_piece_op: id must be 1-48 characters of A-Z a-z 0-9 _ -\n", stderr);
        return 0;
    }
    if (!valid_token(a[1], MODEL_MAX, 1)) {
        fputs("place_piece_op: model must be 1-64 characters of A-Z a-z 0-9 _ . -\n", stderr);
        return 0;
    }
    if (!parse_number(a[2], lat) || !(*lat >= -90.0 && *lat <= 90.0)) {
        fputs("place_piece_op: lat must be a number in -90..90\n", stderr);
        return 0;
    }
    if (!parse_number(a[3], lon) || !(*lon >= -180.0 && *lon <= 180.0)) {
        fputs("place_piece_op: lon must be a number in -180..180\n", stderr);
        return 0;
    }
    if (!parse_number(a[4], yaw) || !(*yaw >= 0.0 && *yaw <= 360.0)) {
        fputs("place_piece_op: yaw must be a number in 0..360\n", stderr);
        return 0;
    }
    if (!parse_number(a[5], scale) || !(*scale > 0.0 && *scale <= 1000000.0)) {
        fputs("place_piece_op: scale must be a number greater than 0 and at most 1000000\n", stderr);
        return 0;
    }
    if (nargs == 7 && (!parse_number(a[6], alt) || !alt_ok(*alt))) {
        fputs("place_piece_op: alt must be a number in -50..1000\n", stderr);
        return 0;
    }
    return 1;
}

/* args = id, model, lat, lon, yaw, scale [, alt]; nargs is 6 or 7 */
static int cmd_add(const char *path, char **args, int nargs)
{
    double lat = 0.0;
    double lon = 0.0;
    double yaw = 0.0;
    double scale = 0.0;
    double alt = 0.0;
    char lat_s[64];
    char lon_s[64];
    char yaw_s[64];
    char scale_s[64];
    struct ledger L;
    int exists = 0;
    size_t seq;
    FILE *f;
    int ok = 1;

    if (!check_add_args(args, nargs, &lat, &lon, &yaw, &scale, &alt)) {
        return EXIT_USAGE;
    }
    if (ledger_load(path, &L, &exists) != 0) {
        fprintf(stderr, "place_piece_op: cannot read ledger %s\n", path);
        return EXIT_IO;
    }
    if (ledger_find(&L, args[0]) >= 0) {
        fprintf(stderr, "place_piece_op: id %s is already live\n", args[0]);
        ledger_free(&L);
        return EXIT_LIVE;
    }
    seq = L.nrows + 1;
    ledger_free(&L);

    fmt_fixed(lat, 4, lat_s, sizeof lat_s);
    fmt_fixed(lon, 4, lon_s, sizeof lon_s);
    fmt_fixed(yaw, 1, yaw_s, sizeof yaw_s);
    fmt_fixed(scale, 4, scale_s, sizeof scale_s);

    f = fopen(path, "a");
    if (f == NULL) {
        fprintf(stderr, "place_piece_op: cannot open ledger %s for append\n", path);
        return EXIT_IO;
    }
    if (!exists) {
        if (fprintf(f, "%s\n", HEADER_LINE) < 0) {
            ok = 0;
        }
    }
    if (write_piece_row(f, seq, args[0], args[1], lat_s, lon_s, yaw_s, scale_s, alt) != 0) {
        ok = 0;
    }
    if (fclose(f) != 0) {
        ok = 0;
    }
    if (!ok) {
        fprintf(stderr, "place_piece_op: write to %s failed\n", path);
        return EXIT_IO;
    }
    printf("added %zu %s\n", seq, args[0]);
    return EXIT_OK;
}

static int cmd_remove(const char *path, const char *id)
{
    struct ledger L;
    int exists = 0;
    size_t seq;
    FILE *f;
    int ok = 1;

    if (!valid_token(id, ID_MAX, 0)) {
        fputs("place_piece_op: id must be 1-48 characters of A-Z a-z 0-9 _ -\n", stderr);
        return EXIT_USAGE;
    }
    if (ledger_load(path, &L, &exists) != 0) {
        fprintf(stderr, "place_piece_op: cannot read ledger %s\n", path);
        return EXIT_IO;
    }
    if (!exists) {
        fprintf(stderr, "place_piece_op: ledger %s does not exist\n", path);
        return EXIT_NOT_LIVE;
    }
    if (ledger_find(&L, id) < 0) {
        fprintf(stderr, "place_piece_op: id %s is not live\n", id);
        ledger_free(&L);
        return EXIT_NOT_LIVE;
    }
    seq = L.nrows + 1;
    ledger_free(&L);

    f = fopen(path, "a");
    if (f == NULL) {
        fprintf(stderr, "place_piece_op: cannot open ledger %s for append\n", path);
        return EXIT_IO;
    }
    if (fprintf(f, "GONE | %zu | %s\n", seq, id) < 0) {
        ok = 0;
    }
    if (fclose(f) != 0) {
        ok = 0;
    }
    if (!ok) {
        fprintf(stderr, "place_piece_op: write to %s failed\n", path);
        return EXIT_IO;
    }
    printf("removed %zu %s\n", seq, id);
    return EXIT_OK;
}

/* args = id, factor. Appends GONE then PIECE (same model, lat, lon, yaw). */
static int cmd_scale(const char *path, const char *id, const char *factor_s)
{
    struct ledger L;
    int exists = 0;
    long idx;
    struct piece *p;
    double factor = 0.0;
    double old_scale = 0.0;
    double new_scale = 0.0;
    double rounded = 0.0;
    char scale_s[64];
    size_t seq;
    FILE *f;
    int ok = 1;

    if (!valid_token(id, ID_MAX, 0)) {
        fputs("place_piece_op: id must be 1-48 characters of A-Z a-z 0-9 _ -\n", stderr);
        return EXIT_USAGE;
    }
    if (!parse_number(factor_s, &factor) || !(factor > 0.0)) {
        fputs("place_piece_op: factor must be a number greater than 0\n", stderr);
        return EXIT_USAGE;
    }
    if (ledger_load(path, &L, &exists) != 0) {
        fprintf(stderr, "place_piece_op: cannot read ledger %s\n", path);
        return EXIT_IO;
    }
    if (!exists) {
        fprintf(stderr, "place_piece_op: ledger %s does not exist\n", path);
        return EXIT_NOT_LIVE;
    }
    idx = ledger_find(&L, id);
    if (idx < 0) {
        fprintf(stderr, "place_piece_op: id %s is not live\n", id);
        ledger_free(&L);
        return EXIT_NOT_LIVE;
    }
    p = &L.live[idx];
    if (!parse_number(p->scale, &old_scale)) {
        fprintf(stderr, "place_piece_op: ledger %s has a corrupt scale for %s\n", path, id);
        ledger_free(&L);
        return EXIT_IO;
    }
    new_scale = old_scale * factor;
    fmt_fixed(new_scale, 4, scale_s, sizeof scale_s);
    if (!(new_scale > 0.0 && new_scale <= 1000000.0) || !parse_number(scale_s, &rounded)
        || !(rounded > 0.0)) {
        fputs("place_piece_op: new scale must be greater than 0 and at most 1000000\n", stderr);
        ledger_free(&L);
        return EXIT_USAGE;
    }
    seq = L.nrows + 1;

    f = fopen(path, "a");
    if (f == NULL) {
        fprintf(stderr, "place_piece_op: cannot open ledger %s for append\n", path);
        ledger_free(&L);
        return EXIT_IO;
    }
    if (fprintf(f, "GONE | %zu | %s\n", seq, id) < 0) {
        ok = 0;
    }
    if (write_piece_row(f, seq + 1, id, p->model, p->lat, p->lon, p->yaw, scale_s, p->alt) != 0) {
        ok = 0;
    }
    if (fclose(f) != 0) {
        ok = 0;
    }
    ledger_free(&L);
    if (!ok) {
        fprintf(stderr, "place_piece_op: write to %s failed\n", path);
        return EXIT_IO;
    }
    printf("scaled %zu %s %s\n", seq + 1, id, scale_s);
    return EXIT_OK;
}

static int cmd_list(const char *path)
{
    struct ledger L;
    int exists = 0;
    size_t i;

    if (ledger_load(path, &L, &exists) != 0) {
        fprintf(stderr, "place_piece_op: cannot read ledger %s\n", path);
        return EXIT_IO;
    }
    for (i = 0; i < L.nlive; i++) {
        print_piece(&L.live[i]);
    }
    ledger_free(&L);
    return EXIT_OK;
}

static int cmd_get(const char *path, const char *id)
{
    struct ledger L;
    int exists = 0;
    long idx;

    if (!valid_token(id, ID_MAX, 0)) {
        fputs("place_piece_op: id must be 1-48 characters of A-Z a-z 0-9 _ -\n", stderr);
        return EXIT_USAGE;
    }
    if (ledger_load(path, &L, &exists) != 0) {
        fprintf(stderr, "place_piece_op: cannot read ledger %s\n", path);
        return EXIT_IO;
    }
    if (!exists) {
        fprintf(stderr, "place_piece_op: ledger %s does not exist\n", path);
        return EXIT_NOT_LIVE;
    }
    idx = ledger_find(&L, id);
    if (idx < 0) {
        fprintf(stderr, "place_piece_op: id %s is not live\n", id);
        ledger_free(&L);
        return EXIT_NOT_LIVE;
    }
    print_piece(&L.live[idx]);
    ledger_free(&L);
    return EXIT_OK;
}

/* args = id, delta. Appends GONE then PIECE (same model, lat, lon, yaw, scale) with
 * alt = old alt + delta. */
static int cmd_raise(const char *path, const char *id, const char *delta_s)
{
    struct ledger L;
    int exists = 0;
    long idx;
    struct piece *p;
    double delta = 0.0;
    double new_alt = 0.0;
    char alt_s[NUM_MAX];
    size_t seq;
    FILE *f;
    int ok = 1;

    if (!valid_token(id, ID_MAX, 0)) {
        fputs("place_piece_op: id must be 1-48 characters of A-Z a-z 0-9 _ -\n", stderr);
        return EXIT_USAGE;
    }
    if (!parse_number(delta_s, &delta)) {
        fputs("place_piece_op: delta must be a number\n", stderr);
        return EXIT_USAGE;
    }
    if (ledger_load(path, &L, &exists) != 0) {
        fprintf(stderr, "place_piece_op: cannot read ledger %s\n", path);
        return EXIT_IO;
    }
    if (!exists) {
        fprintf(stderr, "place_piece_op: ledger %s does not exist\n", path);
        return EXIT_NOT_LIVE;
    }
    idx = ledger_find(&L, id);
    if (idx < 0) {
        fprintf(stderr, "place_piece_op: id %s is not live\n", id);
        ledger_free(&L);
        return EXIT_NOT_LIVE;
    }
    p = &L.live[idx];
    new_alt = p->alt + delta;
    if (!alt_ok(new_alt)) {
        fputs("place_piece_op: new alt must be a number in -50..1000\n", stderr);
        ledger_free(&L);
        return EXIT_USAGE;
    }
    seq = L.nrows + 1;
    fmt_fixed(new_alt, 4, alt_s, sizeof alt_s);

    f = fopen(path, "a");
    if (f == NULL) {
        fprintf(stderr, "place_piece_op: cannot open ledger %s for append\n", path);
        ledger_free(&L);
        return EXIT_IO;
    }
    if (fprintf(f, "GONE | %zu | %s\n", seq, id) < 0) {
        ok = 0;
    }
    if (write_piece_row(f, seq + 1, id, p->model, p->lat, p->lon, p->yaw, p->scale, new_alt) != 0) {
        ok = 0;
    }
    if (fclose(f) != 0) {
        ok = 0;
    }
    ledger_free(&L);
    if (!ok) {
        fprintf(stderr, "place_piece_op: write to %s failed\n", path);
        return EXIT_IO;
    }
    printf("raised %zu %s %s\n", seq + 1, id, alt_s);
    return EXIT_OK;
}

int main(int argc, char **argv)
{
    const char *cmd;

    if (argc < 3) {
        usage();
        return EXIT_USAGE;
    }
    cmd = argv[1];
    if (strcmp(cmd, "add") == 0) {
        if (argc != 9 && argc != 10) {
            usage();
            return EXIT_USAGE;
        }
        return cmd_add(argv[2], argv + 3, argc - 3);
    }
    if (strcmp(cmd, "remove") == 0) {
        if (argc != 4) {
            usage();
            return EXIT_USAGE;
        }
        return cmd_remove(argv[2], argv[3]);
    }
    if (strcmp(cmd, "scale") == 0) {
        if (argc != 5) {
            usage();
            return EXIT_USAGE;
        }
        return cmd_scale(argv[2], argv[3], argv[4]);
    }
    if (strcmp(cmd, "raise") == 0) {
        if (argc != 5) {
            usage();
            return EXIT_USAGE;
        }
        return cmd_raise(argv[2], argv[3], argv[4]);
    }
    if (strcmp(cmd, "list") == 0) {
        if (argc != 3) {
            usage();
            return EXIT_USAGE;
        }
        return cmd_list(argv[2]);
    }
    if (strcmp(cmd, "get") == 0) {
        if (argc != 4) {
            usage();
            return EXIT_USAGE;
        }
        return cmd_get(argv[2], argv[3]);
    }
    usage();
    return EXIT_USAGE;
}
