/* clip_shots_op - the ANIMATION SCRUBBER (2026-12-22, D267). Drafted by a free worker (opencode subq-savant, three drafts, all passed clip_judge), read line by line and installed by claude.
 * Photographs an animation frame by frame by telling the renderer what time it is (film_clock_op, the engine film clock): for each frame k it sets the clock to T0 + k*step_ms, forces a redraw (bv_keys ~) and takes the photo twice.
 * Usage: clip_shots_op <script.pdl> <outdir> [--dry]
 * Script rows (separator |): SESSION dir | WINDOW id | TOOLS dir (board_shot_op.+x, bv_keys.+x) | FILMCLOCK path | T0 ms | FROM file | key (real mode: T0 from `key=` of file) | CLIP name | count | step_ms | fps
 * Files: <outdir>/<name>_<kkkk>.png, <name>.ms (count*step_ms), <name>.fps. The film clock is CLEARED after every clip, even after a failed frame; if the run is KILLED run `film_clock_op <session> clear` yourself (a set clock freezes the board in time).
 * Exit 0 ok, 2 bad script or usage, 6 a command failed. Skill game-film-pov-and-tools; doc 16.game/ANIMATION-CAPTURE-FILM-CLOCK-AND-CLIP-TOOLS-2026-12-22.md.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/clip_shots_op.+x ops/clip_shots_op.c */
#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

typedef struct {
    char *name;
    long long t0;
    long long count;
    long long step_ms;
    long long fps;
} Clip;

typedef struct {
    char *session;
    char *window;
    char *tools;
    char *filmclock;
    const char *outdir;
    int dry;
    Clip *clips;
    size_t nclips;
    size_t cap;
} Job;

static char *xstrdup(const char *s)
{
    size_t n = strlen(s) + 1;
    char *p = malloc(n);
    if (p == NULL) {
        fprintf(stderr, "ERR out of memory\n");
        exit(2);
    }
    memcpy(p, s, n);
    return p;
}

static char *join2(const char *a, const char *b)
{
    size_t n = strlen(a) + strlen(b) + 2;
    char *p = malloc(n);
    if (p == NULL) {
        fprintf(stderr, "ERR out of memory\n");
        exit(2);
    }
    snprintf(p, n, "%s/%s", a, b);
    return p;
}

static char *trim(char *s)
{
    while (*s != '\0' && isspace((unsigned char)*s))
        s++;
    char *e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1]))
        *--e = '\0';
    return s;
}

static int split_fields(char *line, char **fields, int max)
{
    int n = 0;
    char *p = line;
    for (;;) {
        char *bar = strchr(p, '|');
        if (bar != NULL)
            *bar = '\0';
        char *f = trim(p);
        if (n < max)
            fields[n] = f;
        n++;
        if (bar == NULL)
            break;
        p = bar + 1;
    }
    return n;
}

static int parse_positive(const char *s, long long *out)
{
    if (*s == '\0')
        return 0;
    long long v = 0;
    for (const char *p = s; *p != '\0'; p++) {
        if (!isdigit((unsigned char)*p))
            return 0;
        int d = *p - '0';
        if (v > (LLONG_MAX - d) / 10)
            return 0;
        v = v * 10 + d;
    }
    if (v <= 0)
        return 0;
    *out = v;
    return 1;
}

static int valid_id(const char *s, size_t maxlen)
{
    size_t len = strlen(s);
    if (len < 1 || len > maxlen)
        return 0;
    for (const char *p = s; *p != '\0'; p++) {
        unsigned char c = (unsigned char)*p;
        if (!(isalnum(c) || c == '_' || c == '-'))
            return 0;
    }
    return 1;
}

static int read_t0_file(const char *file, const char *key, long long *out,
                        int lineno)
{
    FILE *fp = fopen(file, "r");
    if (fp == NULL) {
        fprintf(stderr, "ERR line %d: cannot open FROM file\n", lineno);
        return 0;
    }
    char *line = NULL;
    size_t linecap = 0;
    ssize_t len;
    size_t klen = strlen(key);
    int found = 0;
    long long val = 0;

    while ((len = getline(&line, &linecap, fp)) != -1) {
        (void)len;
        char *s = trim(line);
        if (strncmp(s, key, klen) == 0 && s[klen] == '=') {
            long long v;
            if (parse_positive(trim(s + klen + 1), &v)) {
                val = v;
                found = 1;
            }
        }
    }
    free(line);
    fclose(fp);
    if (!found) {
        fprintf(stderr, "ERR line %d: FROM key not found\n", lineno);
        return 0;
    }
    *out = val;
    return 1;
}

static int parse_script(Job *job, const char *path)
{
    FILE *fp = fopen(path, "r");
    if (fp == NULL) {
        fprintf(stderr, "ERR cannot open script\n");
        return 2;
    }
    char *line = NULL;
    size_t linecap = 0;
    ssize_t len;
    int lineno = 0;
    long long cur_t0 = 0;
    int have_t0 = 0;
    int rc = 0;

    while ((len = getline(&line, &linecap, fp)) != -1) {
        (void)len;
        lineno++;
        char *t = line;
        while (*t != '\0' && isspace((unsigned char)*t))
            t++;
        if (*t == '\0' || *t == '#')
            continue;

        char *fields[8];
        int nf = split_fields(line, fields, 8);
        const char *kind = fields[0];

        if (strcmp(kind, "SESSION") == 0) {
            if (nf != 2 || fields[1][0] == '\0')
                goto badrow;
            free(job->session);
            job->session = xstrdup(fields[1]);
        } else if (strcmp(kind, "WINDOW") == 0) {
            if (nf != 2 || !valid_id(fields[1], 40))
                goto badrow;
            free(job->window);
            job->window = xstrdup(fields[1]);
        } else if (strcmp(kind, "TOOLS") == 0) {
            if (nf != 2 || fields[1][0] == '\0')
                goto badrow;
            free(job->tools);
            job->tools = xstrdup(fields[1]);
        } else if (strcmp(kind, "FILMCLOCK") == 0) {
            if (nf != 2 || fields[1][0] == '\0')
                goto badrow;
            free(job->filmclock);
            job->filmclock = xstrdup(fields[1]);
        } else if (strcmp(kind, "T0") == 0) {
            long long v;
            if (nf != 2 || !parse_positive(fields[1], &v))
                goto badrow;
            cur_t0 = v;
            have_t0 = 1;
        } else if (strcmp(kind, "FROM") == 0) {
            if (nf != 3 || fields[1][0] == '\0' || fields[2][0] == '\0')
                goto badrow;
            if (!job->dry) {
                long long v;
                if (!read_t0_file(fields[1], fields[2], &v, lineno)) {
                    rc = 2;
                    goto done;
                }
                cur_t0 = v;
                have_t0 = 1;
            }
        } else if (strcmp(kind, "CLIP") == 0) {
            long long cnt, step, fps;
            if (nf != 5)
                goto badrow;
            if (!valid_id(fields[1], 40))
                goto badrow;
            if (!parse_positive(fields[2], &cnt) ||
                !parse_positive(fields[3], &step) ||
                !parse_positive(fields[4], &fps))
                goto badrow;
            if (!have_t0) {
                fprintf(stderr, "ERR line %d: CLIP without T0\n", lineno);
                rc = 2;
                goto done;
            }
            if (job->nclips == job->cap) {
                size_t ncap = job->cap ? job->cap * 2 : 8;
                Clip *nc = realloc(job->clips, ncap * sizeof *nc);
                if (nc == NULL) {
                    fprintf(stderr, "ERR out of memory\n");
                    rc = 2;
                    goto done;
                }
                job->clips = nc;
                job->cap = ncap;
            }
            Clip *c = &job->clips[job->nclips++];
            c->name = xstrdup(fields[1]);
            c->t0 = cur_t0;
            c->count = cnt;
            c->step_ms = step;
            c->fps = fps;
        } else {
            fprintf(stderr, "ERR line %d: unknown row\n", lineno);
            rc = 2;
            goto done;
        }
        continue;
badrow:
        fprintf(stderr, "ERR line %d: bad row\n", lineno);
        rc = 2;
        goto done;
    }

    if (job->session == NULL || job->window == NULL || job->tools == NULL ||
        job->filmclock == NULL || job->nclips == 0) {
        fprintf(stderr, "ERR incomplete script\n");
        rc = 2;
    }

done:
    free(line);
    fclose(fp);
    return rc;
}

static void print_run(char *const argv[])
{
    fputs("RUN", stdout);
    for (int i = 0; argv[i] != NULL; i++)
        printf(" %s", argv[i]);
    putchar('\n');
    fflush(stdout);
}

static int do_cmd(int dry, char *const argv[])
{
    print_run(argv);
    if (dry)
        return 1;

    pid_t pid = fork();
    if (pid < 0)
        return 0;
    if (pid == 0) {
        execvp(argv[0], argv);
        _exit(127);
    }

    int status = 0;
    pid_t r;
    do {
        r = waitpid(pid, &status, 0);
    } while (r < 0 && errno == EINTR);

    if (r < 0)
        return 0;
    if (WIFEXITED(status) && WEXITSTATUS(status) == 0)
        return 1;
    return 0;
}

static void msleep(long ms)
{
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (ms % 1000) * 1000000L;
    while (nanosleep(&ts, &ts) == -1 && errno == EINTR)
        ;
}

static int write_meta(const char *outdir, const char *name, const char *ext,
                      long long val)
{
    size_t n = strlen(outdir) + strlen(name) + strlen(ext) + 3;
    char *path = malloc(n);
    if (path == NULL)
        return 0;
    snprintf(path, n, "%s/%s.%s", outdir, name, ext);
    FILE *fp = fopen(path, "w");
    int ok = 0;
    if (fp != NULL) {
        int w = fprintf(fp, "%lld\n", val);
        int c = fclose(fp);
        ok = (w >= 0 && c == 0);
    }
    free(path);
    return ok;
}

int main(int argc, char **argv)
{
    Job job;
    memset(&job, 0, sizeof job);

    if (argc < 3 || argc > 4) {
        fprintf(stderr, "ERR usage\n");
        return 2;
    }
    if (argc == 4) {
        if (strcmp(argv[3], "--dry") != 0) {
            fprintf(stderr, "ERR usage\n");
            return 2;
        }
        job.dry = 1;
    }
    job.outdir = argv[2];

    int rc = parse_script(&job, argv[1]);
    if (rc != 0)
        return rc;

    if (!job.dry) {
        struct stat st;
        if (stat(job.outdir, &st) != 0) {
            if (mkdir(job.outdir, 0777) != 0) {
                fprintf(stderr, "ERR cannot create outdir\n");
                return 2;
            }
        }
    }

    char *bvkeys = join2(job.tools, "bv_keys.+x");
    char *shot = join2(job.tools, "board_shot_op.+x");

    long long frames = 0;
    int status = 0;

    for (size_t ci = 0; ci < job.nclips && status == 0; ci++) {
        Clip *c = &job.clips[ci];
        int failed = 0;

        for (long long k = 0; k < c->count; k++) {
            char tbuf[32];
            snprintf(tbuf, sizeof tbuf, "%lld", c->t0 + k * c->step_ms);

            char *setargv[] = { job.filmclock, job.session, "set", tbuf, NULL };
            if (!do_cmd(job.dry, setargv)) {
                failed = 1;
                break;
            }

            char *keyargv[] = { bvkeys, job.session, "~", NULL };
            if (!do_cmd(job.dry, keyargv)) {
                failed = 1;
                break;
            }
            if (!job.dry)
                msleep(1200);

            size_t need = strlen(job.outdir) + strlen(c->name) + 32;
            char *png = malloc(need);
            if (png == NULL) {
                fprintf(stderr, "ERR out of memory\n");
                return 2;
            }
            snprintf(png, need, "%s/%s_%04lld.png", job.outdir, c->name, k);

            char *shotargv[] = { shot, job.session, job.window, png, "now",
                                 NULL };
            /* board_shot_op exits non-zero with "SHOT stale" when the frame is byte-identical to the previous one; in a scrub two nearby clock values can legitimately draw the same pose, and the PNG IS still written.
             * So a photo command only FAILS the clip when its PNG does not exist afterwards (found 2026-12-22: a walk clip stopped at frame 10 on a stale-but-valid frame). */
            (void)do_cmd(job.dry, shotargv);
            if (!job.dry && access(png, R_OK) != 0) {
                free(png);
                failed = 1;
                break;
            }
            if (!job.dry)
                msleep(600);
            (void)do_cmd(job.dry, shotargv);
            if (!job.dry && access(png, R_OK) != 0) {
                free(png);
                failed = 1;
                break;
            }
            free(png);
        }

        char *clearargv[] = { job.filmclock, job.session, "clear", NULL };
        if (!do_cmd(job.dry, clearargv))
            failed = 1;

        if (failed) {
            status = 6;
            break;
        }

        if (!job.dry) {
            if (!write_meta(job.outdir, c->name, "ms",
                            c->count * c->step_ms) ||
                !write_meta(job.outdir, c->name, "fps", c->fps)) {
                status = 6;
                break;
            }
        }

        frames += c->count;
    }

    if (job.dry)
        printf("DONE clips=%zu frames=%lld\n", job.nclips, frames);

    free(bvkeys);
    free(shot);
    return status;
}
