/* img_face - portraits for speakers that have none (img-hai, 2026-12-31). No model, no network, no weights.
 *
 *   img_face <recipe.pdl> <sprites_dir> <work_dir> <generator_cast_op>
 *
 * 1. Runs the house composer `generator_cast_op cast <recipe> <work_dir>/cast` (generator-hq). It draws each CAST row
 *    from parts: skin, hair style, hair, garment, trim, body, mark. The row grammar is the one in generator-hq's cast.pdl.
 * 2. For every CAST id in the recipe it copies <work_dir>/cast/<id>/face.png to <sprites_dir>/<id>.face.png.
 *    The copy uses O_EXCL: a face that already exists is KEPT, never overwritten.
 * 3. Checks the written PNG header: 144 x 144 (the portrait size the speaker windows use).
 *
 * Output: one line per id: WROTE <path> 144x144 | KEPT <path> (already there, untouched)
 * Exit: 0 ok; 2 usage, unreadable recipe or a recipe with no CAST row; 3 the composer refused the recipe or failed;
 *       4 a face is missing or not 144x144; 6 cannot write.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -Wno-format-truncation -O2 -o ops/+x/img_face.+x ops/img_face.c
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define PB 4096
#define MAXIDS 64

static int g_ids_n;
static char g_ids[MAXIDS][64];

static int idok(const char *s) {
    if (!*s || strlen(s) > 60) return 0;
    for (; *s; s++) if (!((*s >= 'a' && *s <= 'z') || (*s >= '0' && *s <= '9') || *s == '_' || *s == '-')) return 0;
    return 1;
}

/* read the CAST ids (field 2 of each CAST row, '|' separated, '#' lines ignored) */
static int read_ids(const char *recipe) {
    FILE *f = fopen(recipe, "r");
    char ln[1024];
    if (!f) return 2;
    while (fgets(ln, sizeof ln, f)) {
        char *p = ln, *fld[4];
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '#' || *p == '\n' || *p == 0) continue;
        if (strncmp(p, "CAST", 4) != 0) continue;
        int n = 0;
        for (char *tok = strtok(p, "|"); tok && n < 4; tok = strtok(NULL, "|")) fld[n++] = tok;
        if (n < 2) { fclose(f); return 2; }
        char id[128]; size_t k = 0;
        for (char *s = fld[1]; *s && k < sizeof id - 1; s++) if (*s != ' ' && *s != '\t' && *s != '\n' && *s != '\r') id[k++] = *s;
        id[k] = 0;
        if (!idok(id) || g_ids_n >= MAXIDS) { fclose(f); return 2; }
        snprintf(g_ids[g_ids_n++], sizeof g_ids[0], "%s", id);
    }
    fclose(f);
    return g_ids_n > 0 ? 0 : 2;
}

static int run_composer(const char *gen, const char *recipe, const char *outdir) {
    pid_t p = fork();
    if (p < 0) return -1;
    if (p == 0) {
        char *argv[] = { (char *)gen, "cast", (char *)recipe, (char *)outdir, NULL };
        execv(gen, argv);
        _exit(127);
    }
    int st = 0;
    if (waitpid(p, &st, 0) < 0) return -1;
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

/* PNG header: 8-byte signature, IHDR length, "IHDR", width (BE), height (BE) */
static int png_is_144(const char *path) {
    unsigned char h[24];
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    size_t n = fread(h, 1, sizeof h, f);
    fclose(f);
    if (n < sizeof h || memcmp(h, "\x89PNG\r\n\x1a\n", 8) != 0 || memcmp(h + 12, "IHDR", 4) != 0) return 0;
    unsigned w = ((unsigned)h[16] << 24) | ((unsigned)h[17] << 16) | ((unsigned)h[18] << 8) | h[19];
    unsigned hh = ((unsigned)h[20] << 24) | ((unsigned)h[21] << 16) | ((unsigned)h[22] << 8) | h[23];
    return w == 144 && hh == 144;
}

static int install_one(const char *src, const char *dst) {
    int in = open(src, O_RDONLY);
    if (in < 0) return 4;
    int out = open(dst, O_WRONLY | O_CREAT | O_EXCL, 0644);
    if (out < 0) { close(in); return errno == EEXIST ? 1 : 6; }   /* 1 = KEPT */
    char buf[8192];
    ssize_t r;
    while ((r = read(in, buf, sizeof buf)) > 0) {
        if (write(out, buf, (size_t)r) != r) { close(in); close(out); return 6; }
    }
    close(in);
    if (close(out) != 0) return 6;
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 5) { fprintf(stderr, "usage: img_face <recipe.pdl> <sprites_dir> <work_dir> <generator_cast_op>\n"); return 2; }
    const char *recipe = argv[1], *sprites = argv[2], *work = argv[3], *gen = argv[4];
    if (read_ids(recipe) != 0) { fprintf(stderr, "recipe unreadable or has no valid CAST row: %s\n", recipe); return 2; }

    mkdir(work, 0755);
    char outdir[PB];
    snprintf(outdir, sizeof outdir, "%s/cast", work);
    mkdir(outdir, 0755);
    int rc = run_composer(gen, recipe, outdir);
    if (rc != 0) { fprintf(stderr, "generator_cast_op failed (exit %d)\n", rc); return 3; }

    int bad = 0;
    for (int i = 0; i < g_ids_n; i++) {
        char src[PB], dst[PB];
        snprintf(src, sizeof src, "%s/%s/face.png", outdir, g_ids[i]);
        snprintf(dst, sizeof dst, "%s/%s.face.png", sprites, g_ids[i]);
        if (!png_is_144(src)) { fprintf(stderr, "MISSING OR NOT 144x144: %s\n", src); bad = 4; continue; }
        int r = install_one(src, dst);
        if (r == 0) printf("WROTE %s 144x144\n", dst);
        else if (r == 1) printf("KEPT %s (exists, not touched)\n", dst);
        else { fprintf(stderr, "cannot write %s (%s)\n", dst, strerror(errno)); bad = 6; }
    }
    return bad;
}
