/* page_camera_op: the arguments of a camera shot that looks at one placed piece
 * on a globe page.
 *
 * Usage:
 *   page_camera_op plan <camera.pdl> <ledger> <latlon_tool> <N> <R>
 *
 * Prints one line:
 *   shot <x> <y> <yaw> <pitch> <pan_x> <pan_y> <pan_z> <level>
 * x and y are the grid cell of the piece, yaw/pitch/pan come from the first
 * FOLLOW row of the camera file, level is the camera director's level for the
 * eye height above the surface.
 *
 * Camera file rows (fields separated by " | "; '#' lines and other rows are ignored):
 *   FOLLOW | <piece id> | <height> | <yaw> | <pitch> | <pan_x> | <pan_y> | <pan_z>
 *
 * Ledger: place_piece_op's append-only file.
 *   PIECE | <seq> | <id> | <model> | <lat> | <lon> | <yaw> | <scale> [| <alt>]
 *   GONE | <seq> | <id>
 * The piece must be live: a PIECE row with its id and no later GONE row.
 *
 * Exit codes: 0 ok; 1 camera file or ledger cannot be read, or the ledger is
 * corrupt; 2 usage error or a bad FOLLOW row (nothing printed); 3 the latlon
 * helper failed, the piece is off the globe, or the level is outside
 * -200..200; 4 no FOLLOW row, or the piece is not live (a missing ledger
 * counts as not live). Errors go to stderr, the shot line to stdout.
 */
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>

#define EXIT_OK 0
#define EXIT_IO 1
#define EXIT_USAGE 2
#define EXIT_FAIL 3
#define EXIT_NOT_LIVE 4

/* Camera director (camdir_op) measured rule: eye_y = EYE_BASE + EYE_PER_LEVEL * level. */
#define EYE_BASE 104.0
#define EYE_PER_LEVEL 2.0

/* Levels the camera director accepts. */
#define LEVEL_MIN (-200L)
#define LEVEL_MAX 200L

/* Angle limits of a FOLLOW row (degrees). */
#define YAW_MIN 0L
#define YAW_MAX 359L
#define PITCH_MIN (-90L)
#define PITCH_MAX 89L

/* Longest piece id, as place_piece_op allows it. */
#define ID_MAX 48

/* Most fields one row may hold; a longer row is invalid. */
#define FIELDS_MAX 64

/* Whole numbers above this magnitude are refused (they cannot be angles or cells). */
#define WHOLE_MAX 1e9

struct follow {
    char *id;
    double height;
    long yaw;
    long pitch;
    long pan_x;
    long pan_y;
    long pan_z;
};

struct placed {
    int live;
    char *lat;
    char *lon;
};

static void usage(void)
{
    fputs("usage: page_camera_op plan <camera.pdl> <ledger> <latlon_tool> <N> <R>\n", stderr);
}

static void err_msg(const char *msg)
{
    fprintf(stderr, "page_camera_op: %s\n", msg);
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

/* A plain decimal number. Only digits, signs, a dot and exponent letters are
 * allowed, so the text is also safe to put in a shell command; the whole text
 * must parse and the value must be finite. */
static int parse_number(const char *s, double *out)
{
    const char *p;
    char *end = NULL;
    double v;
    int digit = 0;
    if (s[0] == '\0') {
        return 0;
    }
    for (p = s; *p != '\0'; p++) {
        if (*p >= '0' && *p <= '9') {
            digit = 1;
        } else if (strchr("+-.eE", *p) == NULL) {
            return 0;
        }
    }
    if (!digit) {
        return 0;
    }
    v = strtod(s, &end);
    if (end == s || *end != '\0' || !isfinite(v)) {
        return 0;
    }
    *out = v;
    return 1;
}

/* A whole number (a value with no fraction) within WHOLE_MAX. */
static int parse_whole(const char *s, long *out)
{
    double v;
    if (!parse_number(s, &v)) {
        return 0;
    }
    if (v != floor(v) || fabs(v) > WHOLE_MAX) {
        return 0;
    }
    *out = (long)v;
    return 1;
}

/* Piece id: 1..ID_MAX characters of A-Z a-z 0-9 _ - (place_piece_op's rule). */
static int valid_id(const char *s)
{
    size_t i;
    size_t n = strlen(s);
    if (n == 0 || n > ID_MAX) {
        return 0;
    }
    for (i = 0; i < n; i++) {
        char c = s[i];
        int ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')
                 || c == '_' || c == '-';
        if (!ok) {
            return 0;
        }
    }
    return 1;
}

/* Shell-quoted copy of s in single quotes; NULL on failure. */
static char *shell_quote(const char *s)
{
    size_t n = 2;
    const char *p;
    char *out;
    char *o;
    for (p = s; *p != '\0'; p++) {
        n += (*p == '\'') ? 4 : 1;
    }
    out = malloc(n + 1);
    if (out == NULL) {
        return NULL;
    }
    o = out;
    *o = '\'';
    o++;
    for (p = s; *p != '\0'; p++) {
        if (*p == '\'') {
            memcpy(o, "'\\''", 4);
            o += 4;
        } else {
            *o = *p;
            o++;
        }
    }
    *o = '\'';
    o++;
    *o = '\0';
    return out;
}

/* Validates the fields of a FOLLOW row (nf >= 8). On success fw owns the id
 * (fields[1] is moved out). Returns 0 or EXIT_USAGE. */
static int parse_follow_fields(char **fields, int nf, struct follow *fw)
{
    double h;
    long yaw;
    long pitch;
    long pan_x;
    long pan_y;
    long pan_z;

    if (nf < 8) {
        err_msg("a FOLLOW row needs 8 fields");
        return EXIT_USAGE;
    }
    if (!valid_id(fields[1])) {
        err_msg("FOLLOW piece id must be 1-48 characters of A-Z a-z 0-9 _ -");
        return EXIT_USAGE;
    }
    if (!parse_number(fields[2], &h) || !(h > 0.0)) {
        err_msg("FOLLOW height must be a number greater than 0");
        return EXIT_USAGE;
    }
    if (!parse_whole(fields[3], &yaw) || yaw < YAW_MIN || yaw > YAW_MAX) {
        err_msg("FOLLOW yaw must be a whole number in 0..359");
        return EXIT_USAGE;
    }
    if (!parse_whole(fields[4], &pitch) || pitch < PITCH_MIN || pitch > PITCH_MAX) {
        err_msg("FOLLOW pitch must be a whole number in -90..89");
        return EXIT_USAGE;
    }
    if (!parse_whole(fields[5], &pan_x)) {
        err_msg("FOLLOW pan_x must be a whole number");
        return EXIT_USAGE;
    }
    if (!parse_whole(fields[6], &pan_y)) {
        err_msg("FOLLOW pan_y must be a whole number");
        return EXIT_USAGE;
    }
    if (!parse_whole(fields[7], &pan_z)) {
        err_msg("FOLLOW pan_z must be a whole number");
        return EXIT_USAGE;
    }
    fw->id = fields[1];
    fields[1] = NULL;
    fw->height = h;
    fw->yaw = yaw;
    fw->pitch = pitch;
    fw->pan_x = pan_x;
    fw->pan_y = pan_y;
    fw->pan_z = pan_z;
    return 0;
}

/* Reads the first FOLLOW row of the camera file. Returns 0 found, EXIT_IO when
 * the file cannot be read, EXIT_USAGE for a bad row, EXIT_NOT_LIVE when there
 * is no FOLLOW row. */
static int read_follow(const char *path, struct follow *fw)
{
    FILE *f;
    char *line = NULL;
    size_t cap = 0;
    ssize_t got;
    int rc = EXIT_NOT_LIVE;

    f = fopen(path, "r");
    if (f == NULL) {
        return EXIT_IO;
    }
    while ((got = getline(&line, &cap, f)) != -1) {
        char *fields[FIELDS_MAX];
        int nf = 0;
        size_t len = (size_t)got;
        const char *s;

        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
            len--;
            line[len] = '\0';
        }
        s = line;
        while (*s == ' ' || *s == '\t') {
            s++;
        }
        if (*s == '\0' || *s == '#') {
            continue;
        }
        if (split_bar(s, fields, FIELDS_MAX, &nf) != 0) {
            free_fields(fields, nf);
            err_msg("a camera row has too many fields");
            rc = EXIT_USAGE;
            break;
        }
        if (strcmp(fields[0], "FOLLOW") != 0) {
            free_fields(fields, nf);
            continue;
        }
        rc = parse_follow_fields(fields, nf, fw);
        free_fields(fields, nf);
        break;
    }
    if (rc == EXIT_NOT_LIVE && ferror(f)) {
        rc = EXIT_IO;
    }
    if (fclose(f) != 0) {
        rc = EXIT_IO;
    }
    free(line);
    return rc;
}

/* Finds the piece id in the ledger. Frees nothing on entry. Returns 0 when the
 * ledger was read (pl->live says whether the piece is live), EXIT_IO when it
 * cannot be read or is corrupt, EXIT_NOT_LIVE when the ledger does not exist. */
static int read_piece(const char *path, const char *id, struct placed *pl)
{
    FILE *f;
    char *line = NULL;
    size_t cap = 0;
    ssize_t got;
    int rc = 0;

    pl->live = 0;
    pl->lat = NULL;
    pl->lon = NULL;
    f = fopen(path, "r");
    if (f == NULL) {
        if (errno == ENOENT) {
            return EXIT_NOT_LIVE;
        }
        return EXIT_IO;
    }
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
            rc = EXIT_IO;
            break;
        }
        if ((nf == 8 || nf == 9) && strcmp(fields[0], "PIECE") == 0) {   /* the optional 9th field is the altitude (2026-12-21); the camera does not need it */
            if (strcmp(fields[2], id) == 0) {
                free(pl->lat);
                free(pl->lon);
                pl->lat = fields[4];
                pl->lon = fields[5];
                fields[4] = NULL;
                fields[5] = NULL;
                pl->live = 1;
            }
            free_fields(fields, nf);
        } else if (nf == 3 && strcmp(fields[0], "GONE") == 0) {
            if (strcmp(fields[2], id) == 0) {
                pl->live = 0;
            }
            free_fields(fields, nf);
        } else {
            free_fields(fields, nf);
            rc = EXIT_IO;
            break;
        }
    }
    if (rc == 0 && ferror(f)) {
        rc = EXIT_IO;
    }
    if (fclose(f) != 0) {
        rc = EXIT_IO;
    }
    free(line);
    if (rc != 0) {
        free(pl->lat);
        free(pl->lon);
        pl->lat = NULL;
        pl->lon = NULL;
        pl->live = 0;
    }
    return rc;
}

/* Runs the helper "<tool> <N> <R> to_cell <lat> <lon>" and reads its
 * "CELL fx fy ix iy in=1" line. Returns 0 when the helper succeeded, the
 * piece is inside the globe and the cell is known; EXIT_FAIL otherwise. */
static int helper_cell(const char *tool, const char *n_text, const char *r_text,
                       const char *lat, const char *lon, long *ix, long *iy)
{
    char *quoted;
    char *cmd;
    int len;
    FILE *p;
    char line[256];
    int status;
    int in = -1;
    int got = 0;

    quoted = shell_quote(tool);
    if (quoted == NULL) {
        return EXIT_FAIL;
    }
    len = snprintf(NULL, 0, "%s %s %s to_cell %s %s", quoted, n_text, r_text, lat, lon);
    cmd = malloc((size_t)len + 1);
    if (cmd == NULL) {
        free(quoted);
        return EXIT_FAIL;
    }
    snprintf(cmd, (size_t)len + 1, "%s %s %s to_cell %s %s", quoted, n_text, r_text, lat, lon);
    free(quoted);

    p = popen(cmd, "r");
    free(cmd);
    if (p == NULL) {
        err_msg("cannot run the latlon helper");
        return EXIT_FAIL;
    }
    if (fgets(line, sizeof line, p) != NULL) {
        if (sscanf(line, "CELL %*s %*s %ld %ld in=%d", ix, iy, &in) == 3) {
            got = 1;
        }
    }
    status = pclose(p);
    if (status == -1 || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        err_msg("the latlon helper failed");
        return EXIT_FAIL;
    }
    if (!got) {
        err_msg("the latlon helper printed no CELL line");
        return EXIT_FAIL;
    }
    if (in != 1) {
        err_msg("the piece is not on the globe (in=0)");
        return EXIT_FAIL;
    }
    return 0;
}

static void placed_free(struct placed *pl)
{
    free(pl->lat);
    free(pl->lon);
    pl->lat = NULL;
    pl->lon = NULL;
}

static int plan(const char *camera_path, const char *ledger_path, const char *tool,
                const char *n_text, const char *r_text, double n, double r)
{
    struct follow fw;
    struct placed pl;
    long ix = 0;
    long iy = 0;
    double cx;
    double ex;
    double ez;
    double d2;
    double surface_y;
    double eye_y;
    double level_f;
    long level;
    double lat_check;
    double lon_check;
    int rc;

    memset(&fw, 0, sizeof fw);
    memset(&pl, 0, sizeof pl);

    rc = read_follow(camera_path, &fw);
    if (rc == EXIT_IO) {
        err_msg("cannot read the camera file");
        goto done;
    }
    if (rc == EXIT_USAGE) {
        goto done;
    }
    if (rc == EXIT_NOT_LIVE) {
        err_msg("the camera file has no FOLLOW row");
        goto done;
    }

    rc = read_piece(ledger_path, fw.id, &pl);
    if (rc == EXIT_NOT_LIVE) {
        fprintf(stderr, "page_camera_op: piece %s is not live (no ledger)\n", fw.id);
        rc = EXIT_NOT_LIVE;
        goto done;
    }
    if (rc == EXIT_IO) {
        err_msg("cannot read the ledger or the ledger is corrupt");
        goto done;
    }
    if (!pl.live) {
        fprintf(stderr, "page_camera_op: piece %s is not live\n", fw.id);
        rc = EXIT_NOT_LIVE;
        goto done;
    }
    if (!parse_number(pl.lat, &lat_check) || !parse_number(pl.lon, &lon_check)) {
        err_msg("the ledger row of the piece has a bad lat or lon");
        rc = EXIT_IO;
        goto done;
    }

    rc = helper_cell(tool, n_text, r_text, pl.lat, pl.lon, &ix, &iy);
    if (rc != 0) {
        goto done;
    }

    /* Globe centre in the page: cx = cz = (N-1)/2, sphere top at y 0, centre at y -R.
     * The piece stands at the centre of its cell. */
    cx = (n - 1.0) / 2.0;
    ex = (double)ix + 0.5 - cx;
    ez = (double)iy + 0.5 - cx;
    d2 = ex * ex + ez * ez;
    if (!(d2 < r * r)) {
        err_msg("the piece cell is off the sphere (d2 >= R*R)");
        rc = EXIT_FAIL;
        goto done;
    }
    surface_y = -r + sqrt(r * r - d2);
    eye_y = surface_y + fw.height;
    level_f = (eye_y - EYE_BASE) / EYE_PER_LEVEL;
    if (!isfinite(level_f) || level_f < (double)LEVEL_MIN - 0.5 || level_f > (double)LEVEL_MAX + 0.5) {
        err_msg("the level is outside -200..200");
        rc = EXIT_FAIL;
        goto done;
    }
    level = lround(level_f);
    if (level < LEVEL_MIN || level > LEVEL_MAX) {
        err_msg("the level is outside -200..200");
        rc = EXIT_FAIL;
        goto done;
    }

    printf("shot %ld %ld %ld %ld %ld %ld %ld %ld\n", ix, iy, fw.yaw, fw.pitch,
           fw.pan_x, fw.pan_y, fw.pan_z, level);
    rc = EXIT_OK;

done:
    free(fw.id);
    placed_free(&pl);
    return rc;
}

int main(int argc, char **argv)
{
    double n = 0.0;
    double r = 0.0;

    if (argc != 7 || strcmp(argv[1], "plan") != 0) {
        usage();
        return EXIT_USAGE;
    }
    if (!parse_number(argv[5], &n) || !(n > 0.0)) {
        err_msg("N must be a number greater than 0");
        return EXIT_USAGE;
    }
    if (!parse_number(argv[6], &r) || !(r > 0.0)) {
        err_msg("R must be a number greater than 0");
        return EXIT_USAGE;
    }
    return plan(argv[2], argv[3], argv[4], argv[5], argv[6], n, r);
}
