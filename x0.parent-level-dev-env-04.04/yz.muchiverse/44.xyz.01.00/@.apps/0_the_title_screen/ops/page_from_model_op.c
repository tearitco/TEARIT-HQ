/*
 * page_from_model_op.c - put ONE model (a file of BOX/CYL/PRISM/SEG rows)
 * onto an existing flat page folder by calling three existing ops in order.
 *
 *   page_from_model_op <opsdir> <model.pdl> <tiles.pdl> <biomes_base.pdl> \
 *                      <page_dir> <cx> <cy> <scale|auto> <out_png>
 *
 * <opsdir> holds the executables geom_xform_op, geom_op and rmmc_biome_op.
 * They are run with fork/execv (never through a shell) and every exit status
 * is checked:
 *   1) geom_xform_op <model> t1.pdl 0 0 0 <scale> <cx> <cy> 0 ds_
 *   2) geom_op t1.pdl t1.biomes t1.geom3d.txt <tiles>
 *   3) t1.all = <biomes_base> + <tiles> + t1.biomes, with base_biomes_geom.pdl
 *      (the file of that name next to <biomes_base>) copied beside it
 *      (rmmc_biome_op reads it by relative path, so steps 4 and 6 run with
 *      the temp folder as the working directory)
 *   4) rmmc_biome_op t1.all <page_dir>        (repaints the page in place)
 *   5) t1.geom3d.txt -> <page_dir>/geom3d.txt
 *   6) rmmc_biome_op png <page_dir> <out_png> 4
 *
 * <scale> auto: rmmc_biome_op refuses heights above 35 levels, so the scales
 * 1.0 0.9 0.8 0.7 0.6 0.5 0.4 0.3 are tried in that order, each try running
 * steps 1 to 4 on a fresh copy of the page folder made in the temp folder (a
 * failed try leaves the real page untouched); the first that succeeds is
 * copied back, printed as "SCALE <value>" and kept.  A numeric scale is used
 * as given, no search.
 *
 * A private folder made with mkdtemp is used for all the intermediate files
 * and removed at the end.  The last line is "OK <geo rows>", where geo rows
 * is the number of lines starting with GEO in the copied geom3d.txt.
 *
 * Exit: 0 ok, 2 usage, 3 a step or a file operation failed.
 */

#define _POSIX_C_SOURCE 200809L
#if defined(__APPLE__)
#define _DARWIN_C_SOURCE 1      /* mkdtemp on Darwin */
#endif

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

static char g_tmp[PATH_MAX];
static int g_tmp_live;

/* ------------------------------------------------------------------ */
/* path helpers                                                        */
/* ------------------------------------------------------------------ */

static char *path_join(const char *a, const char *b)
{
    size_t la = strlen(a), lb = strlen(b);
    int slash = la > 0 && a[la - 1] != '/';
    char *r = malloc(la + (size_t)slash + lb + 1);
    if (!r)
        return NULL;
    memcpy(r, a, la);
    if (slash)
        r[la++] = '/';
    memcpy(r + la, b, lb + 1);
    return r;
}

static char *make_abs(const char *p)
{
    char cwd[PATH_MAX];
    if (p[0] == '/')
        return strdup(p);
    if (!getcwd(cwd, sizeof cwd))
        return NULL;
    return path_join(cwd, p);
}

static char *dir_of(const char *p)
{
    const char *s = strrchr(p, '/');
    if (!s)
        return strdup(".");
    if (s == p)
        return strdup("/");
    size_t n = (size_t)(s - p);
    char *r = malloc(n + 1);
    if (!r)
        return NULL;
    memcpy(r, p, n);
    r[n] = '\0';
    return r;
}

/* ------------------------------------------------------------------ */
/* files and folders                                                   */
/* ------------------------------------------------------------------ */

static void rm_tree(const char *p)
{
    struct stat st;
    if (lstat(p, &st) != 0)
        return;
    if (S_ISDIR(st.st_mode)) {
        DIR *d = opendir(p);
        if (d) {
            struct dirent *e;
            while ((e = readdir(d)) != NULL) {
                if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, ".."))
                    continue;
                char *c = path_join(p, e->d_name);
                if (c) {
                    rm_tree(c);
                    free(c);
                }
            }
            closedir(d);
        }
        rmdir(p);
    } else {
        unlink(p);
    }
}

static void cleanup_tmp(void)
{
    if (g_tmp_live) {
        rm_tree(g_tmp);
        g_tmp_live = 0;
    }
}

static int make_tmp(void)
{
    const char *base = getenv("TMPDIR");
    if (!base || !*base)
        base = "/tmp";
    size_t len = strlen(base);
    while (len > 1 && base[len - 1] == '/')
        len--;
    int n = snprintf(g_tmp, sizeof g_tmp, "%.*s/page_from_model_op.XXXXXX",
                     (int)len, base);
    if (n < 0 || (size_t)n >= sizeof g_tmp) {
        fprintf(stderr, "page_from_model_op: temp path too long\n");
        return -1;
    }
    if (!mkdtemp(g_tmp)) {
        fprintf(stderr, "page_from_model_op: mkdtemp: %s\n", strerror(errno));
        return -1;
    }
    g_tmp_live = 1;
    atexit(cleanup_tmp);
    return 0;
}

static int copy_file(const char *src, const char *dst)
{
    int in = open(src, O_RDONLY);
    if (in < 0) {
        fprintf(stderr, "page_from_model_op: cannot open %s: %s\n", src, strerror(errno));
        return -1;
    }
    int out = open(dst, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (out < 0) {
        fprintf(stderr, "page_from_model_op: cannot create %s: %s\n", dst, strerror(errno));
        close(in);
        return -1;
    }
    int rc = 0;
    char buf[65536];
    while (rc == 0) {
        ssize_t n = read(in, buf, sizeof buf);
        if (n == 0)
            break;
        if (n < 0) {
            if (errno == EINTR)
                continue;
            fprintf(stderr, "page_from_model_op: read %s: %s\n", src, strerror(errno));
            rc = -1;
            break;
        }
        for (ssize_t off = 0; off < n;) {
            ssize_t w = write(out, buf + off, (size_t)(n - off));
            if (w < 0) {
                if (errno == EINTR)
                    continue;
                fprintf(stderr, "page_from_model_op: write %s: %s\n", dst, strerror(errno));
                rc = -1;
                break;
            }
            off += w;
        }
    }
    close(in);
    if (close(out) != 0 && rc == 0) {
        fprintf(stderr, "page_from_model_op: close %s: %s\n", dst, strerror(errno));
        rc = -1;
    }
    if (rc != 0)
        unlink(dst);
    return rc;
}

static int copy_tree(const char *src, const char *dst)
{
    struct stat st;
    if (stat(src, &st) != 0) {
        fprintf(stderr, "page_from_model_op: cannot read %s: %s\n", src, strerror(errno));
        return -1;
    }
    if (S_ISDIR(st.st_mode)) {
        if (mkdir(dst, 0755) != 0 && errno != EEXIST) {
            fprintf(stderr, "page_from_model_op: cannot create %s: %s\n", dst, strerror(errno));
            return -1;
        }
        DIR *d = opendir(src);
        if (!d) {
            fprintf(stderr, "page_from_model_op: cannot open %s: %s\n", src, strerror(errno));
            return -1;
        }
        int rc = 0;
        struct dirent *e;
        while ((e = readdir(d)) != NULL) {
            if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, ".."))
                continue;
            char *s = path_join(src, e->d_name);
            char *t = path_join(dst, e->d_name);
            if (!s || !t || copy_tree(s, t) != 0)
                rc = -1;
            free(s);
            free(t);
            if (rc != 0)
                break;
        }
        closedir(d);
        return rc;
    }
    if (S_ISREG(st.st_mode))
        return copy_file(src, dst);
    return 0;
}

static int append_file(int out, const char *src, const char *dstname)
{
    int in = open(src, O_RDONLY);
    if (in < 0) {
        fprintf(stderr, "page_from_model_op: cannot open %s: %s\n", src, strerror(errno));
        return -1;
    }
    int rc = 0;
    char buf[65536];
    while (rc == 0) {
        ssize_t n = read(in, buf, sizeof buf);
        if (n == 0)
            break;
        if (n < 0) {
            if (errno == EINTR)
                continue;
            fprintf(stderr, "page_from_model_op: read %s: %s\n", src, strerror(errno));
            rc = -1;
            break;
        }
        for (ssize_t off = 0; off < n;) {
            ssize_t w = write(out, buf + off, (size_t)(n - off));
            if (w < 0) {
                if (errno == EINTR)
                    continue;
                fprintf(stderr, "page_from_model_op: write %s: %s\n", dstname, strerror(errno));
                rc = -1;
                break;
            }
            off += w;
        }
    }
    close(in);
    return rc;
}

static int concat_files(const char *dst, char *const *srcs, int n)
{
    int out = open(dst, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (out < 0) {
        fprintf(stderr, "page_from_model_op: cannot create %s: %s\n", dst, strerror(errno));
        return -1;
    }
    int rc = 0;
    for (int i = 0; i < n && rc == 0; i++)
        rc = append_file(out, srcs[i], dst);
    if (close(out) != 0 && rc == 0) {
        fprintf(stderr, "page_from_model_op: close %s: %s\n", dst, strerror(errno));
        rc = -1;
    }
    if (rc != 0)
        unlink(dst);
    return rc;
}

static long copy_count_geo(const char *src, const char *dst)
{
    FILE *in = fopen(src, "r");
    if (!in) {
        fprintf(stderr, "page_from_model_op: cannot open %s: %s\n", src, strerror(errno));
        return -1;
    }
    FILE *out = fopen(dst, "w");
    if (!out) {
        fprintf(stderr, "page_from_model_op: cannot create %s: %s\n", dst, strerror(errno));
        fclose(in);
        return -1;
    }
    long count = 0;
    char *line = NULL;
    size_t cap = 0;
    ssize_t n;
    int rc = 0;
    while ((n = getline(&line, &cap, in)) >= 0) {
        if (n >= 3 && memcmp(line, "GEO", 3) == 0)
            count++;
        if (fwrite(line, 1, (size_t)n, out) != (size_t)n) {
            fprintf(stderr, "page_from_model_op: write %s: %s\n", dst, strerror(errno));
            rc = -1;
            break;
        }
    }
    if (rc == 0 && ferror(in)) {
        fprintf(stderr, "page_from_model_op: read %s: %s\n", src, strerror(errno));
        rc = -1;
    }
    free(line);
    fclose(in);
    if (fclose(out) != 0 && rc == 0) {
        fprintf(stderr, "page_from_model_op: close %s: %s\n", dst, strerror(errno));
        rc = -1;
    }
    if (rc != 0) {
        unlink(dst);
        return -1;
    }
    return count;
}

/* ------------------------------------------------------------------ */
/* running the ops                                                     */
/* ------------------------------------------------------------------ */

static int run_op(const char *exe, char *const argv[], const char *workdir)
{
    pid_t pid = fork();
    if (pid < 0) {
        fprintf(stderr, "page_from_model_op: fork: %s\n", strerror(errno));
        return -1;
    }
    if (pid == 0) {
        if (workdir && chdir(workdir) != 0) {
            fprintf(stderr, "page_from_model_op: chdir %s: %s\n", workdir, strerror(errno));
            _exit(126);
        }
        execv(exe, argv);
        fprintf(stderr, "page_from_model_op: exec %s: %s\n", exe, strerror(errno));
        _exit(127);
    }
    int status;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR) {
            fprintf(stderr, "page_from_model_op: waitpid: %s\n", strerror(errno));
            return -1;
        }
    }
    if (!WIFEXITED(status))
        return -1;
    return WEXITSTATUS(status);
}

static int step_run(int num, const char *what, const char *exe,
                    char *const argv[], const char *workdir)
{
    int rc = run_op(exe, argv, workdir);
    if (rc == 0)
        return 0;
    if (rc > 0)
        fprintf(stderr, "page_from_model_op: step %d (%s) failed (exit %d)\n",
                num, what, rc);
    else
        fprintf(stderr, "page_from_model_op: step %d (%s) failed\n", num, what);
    return -1;
}

/* ------------------------------------------------------------------ */
/* the pipeline                                                        */
/* ------------------------------------------------------------------ */

struct ctx {
    char *model;
    char *tiles;
    char *biomes_base;
    char *geom_base;
    char *page;
    char *cx;
    char *cy;
    char *exe_xform;
    char *exe_geom;
    char *exe_biome;
    char *t1pdl;
    char *t1biomes;
    char *t1geom;
    char *t1all;
};

static int steps_1_to_3(const struct ctx *c, char *scale)
{
    char *av1[] = { c->exe_xform, c->model, c->t1pdl, "0", "0", "0",
                    scale, c->cx, c->cy, "0", "ds_", NULL };
    if (step_run(1, "geom_xform_op", c->exe_xform, av1, g_tmp) != 0)
        return -1;

    char *av2[] = { c->exe_geom, c->t1pdl, c->t1biomes, c->t1geom, c->tiles, NULL };
    if (step_run(2, "geom_op", c->exe_geom, av2, g_tmp) != 0)
        return -1;

    char *srcs[] = { c->biomes_base, c->tiles, c->t1biomes };
    if (concat_files(c->t1all, srcs, 3) != 0) {
        fprintf(stderr, "page_from_model_op: step 3 (concatenate biomes) failed\n");
        return -1;
    }
    char *base_dst = path_join(g_tmp, "base_biomes_geom.pdl");
    int rc = base_dst ? copy_file(c->geom_base, base_dst) : -1;
    free(base_dst);
    if (rc != 0) {
        fprintf(stderr, "page_from_model_op: step 3 (copy base_biomes_geom.pdl) failed\n");
        return -1;
    }
    return 0;
}

static int step_4(const struct ctx *c, char *page)
{
    char *av[] = { c->exe_biome, c->t1all, page, NULL };
    return step_run(4, "rmmc_biome_op", c->exe_biome, av, g_tmp);
}

static int run_auto(const struct ctx *c)
{
    static char *const scales[] = {
        "1.0", "0.9", "0.8", "0.7", "0.6", "0.5", "0.4", "0.3"
    };
    for (size_t i = 0; i < sizeof scales / sizeof scales[0]; i++) {
        char *trydir = path_join(g_tmp, "try");
        char *trypage = trydir ? path_join(trydir, "page") : NULL;
        int ok = 0;
        if (trydir && trypage) {
            rm_tree(trydir);
            if (mkdir(trydir, 0755) == 0
                && copy_tree(c->page, trypage) == 0
                && steps_1_to_3(c, scales[i]) == 0
                && step_4(c, trypage) == 0)
                ok = 1;
        }
        if (ok) {
            if (copy_tree(trypage, c->page) != 0) {
                fprintf(stderr, "page_from_model_op: cannot copy the painted page back\n");
                free(trypage);
                free(trydir);
                return -1;
            }
            printf("SCALE %s\n", scales[i]);
            free(trypage);
            free(trydir);
            return 0;
        }
        fprintf(stderr, "page_from_model_op: scale %s failed, trying the next\n", scales[i]);
        free(trypage);
        free(trydir);
    }
    fprintf(stderr, "page_from_model_op: no scale worked\n");
    return -1;
}

int main(int argc, char **argv)
{
    if (argc != 10) {
        fprintf(stderr,
                "usage: page_from_model_op <opsdir> <model.pdl> <tiles.pdl> "
                "<biomes_base.pdl> <page_dir> <cx> <cy> <scale|auto> <out_png>\n");
        return 2;
    }

    char *cx = argv[6], *cy = argv[7], *scale = argv[8];
    char *end;
    errno = 0;
    (void)strtol(cx, &end, 10);
    if (errno != 0 || *end != '\0' || end == cx) {
        fprintf(stderr, "page_from_model_op: bad cx: %s\n", cx);
        return 2;
    }
    errno = 0;
    (void)strtol(cy, &end, 10);
    if (errno != 0 || *end != '\0' || end == cy) {
        fprintf(stderr, "page_from_model_op: bad cy: %s\n", cy);
        return 2;
    }
    int is_auto = strcmp(scale, "auto") == 0;
    if (!is_auto) {
        errno = 0;
        (void)strtod(scale, &end);
        if (errno != 0 || *end != '\0' || end == scale) {
            fprintf(stderr, "page_from_model_op: bad scale: %s\n", scale);
            return 2;
        }
    }

    if (make_tmp() != 0)
        return 3;

    struct ctx c;
    memset(&c, 0, sizeof c);
    c.cx = cx;
    c.cy = cy;
    char *opsdir = make_abs(argv[1]);
    c.model = make_abs(argv[2]);
    c.tiles = make_abs(argv[3]);
    c.biomes_base = make_abs(argv[4]);
    c.page = make_abs(argv[5]);
    char *out_png = make_abs(argv[9]);
    char *geomdir = c.biomes_base ? dir_of(c.biomes_base) : NULL;
    c.geom_base = geomdir ? path_join(geomdir, "base_biomes_geom.pdl") : NULL;
    free(geomdir);
    c.exe_xform = opsdir ? path_join(opsdir, "geom_xform_op") : NULL;
    c.exe_geom = opsdir ? path_join(opsdir, "geom_op") : NULL;
    c.exe_biome = opsdir ? path_join(opsdir, "rmmc_biome_op") : NULL;
    free(opsdir);
    c.t1pdl = path_join(g_tmp, "t1.pdl");
    c.t1biomes = path_join(g_tmp, "t1.biomes");
    c.t1geom = path_join(g_tmp, "t1.geom3d.txt");
    c.t1all = path_join(g_tmp, "t1.all");

    if (!c.model || !c.tiles || !c.biomes_base || !c.geom_base || !c.page
        || !out_png || !c.exe_xform || !c.exe_geom || !c.exe_biome
        || !c.t1pdl || !c.t1biomes || !c.t1geom || !c.t1all) {
        fprintf(stderr, "page_from_model_op: out of memory\n");
        return 3;
    }

    int rc;
    if (is_auto) {
        rc = run_auto(&c);
    } else {
        rc = steps_1_to_3(&c, scale);
        if (rc == 0)
            rc = step_4(&c, c.page);
    }
    if (rc != 0)
        return 3;

    char *geo_dst = path_join(c.page, "geom3d.txt");
    long geo = geo_dst ? copy_count_geo(c.t1geom, geo_dst) : -1;
    free(geo_dst);
    if (geo < 0) {
        fprintf(stderr, "page_from_model_op: step 5 (copy geom3d.txt) failed\n");
        return 3;
    }

    char *av6[] = { c.exe_biome, "png", c.page, out_png, "4", NULL };
    if (step_run(6, "rmmc_biome_op png", c.exe_biome, av6, g_tmp) != 0)
        return 3;

    printf("OK %ld\n", geo);
    return 0;
}
