/* play_shots_op - play a script of game steps and photograph each step from several points of view (written 2026-12-22 by a free worker, opencode subq-savant, judged by play_judge; reviewed and fixed by claude:
 * a comment is only a line that STARTS with # (paths here contain #), and real mode waits 1.5 s after key presses before a photo).
 * Usage: play_shots_op <script.pdl> <outdir> [--dry]   (--dry prints every command as `RUN ...` and `DONE steps=S shots=N`, runs and sleeps nothing)
 * Script rows (separator |): SESSION dir | WINDOW id | TOOLS dir (board_shot_op.+x, bv_keys.+x) | DRYHOME level yaw | POV name top x y yaw pitch panx pany panz level | POV name first|third level yaw | STEP id | caption | command words | FACTS file | key,key
 * Every STEP runs its command, then for every POV sets the camera and takes the photo TWICE (the first draw shows the previous frame). Files: <outdir>/<step>_<pov>.png and steps.tsv (id, caption, facts).
 * Exit 0 ok, 2 bad script or usage, 6 a command failed. Skill game-film-pov-and-tools; harness case play_shots.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/play_shots_op.+x ops/play_shots_op.c */
#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

/* ------------------------------------------------------------------ */
/* data                                                               */
/* ------------------------------------------------------------------ */

typedef struct {
    char *name;
    int kind; /* 0 = top, 1 = first */
    char *nums[8];
    int level;
    int yaw;
} Pov;

typedef struct {
    char *id;
    char *caption;
    char **words;
    int nwords;
} Step;

typedef struct {
    char *session;
    char *window;
    char *tools;
    int dry_level;
    int dry_yaw;
    int once;
    Pov *povs;
    int npovs, capovs;
    Step *steps;
    int nsteps, capsteps;
    char *facts_file;
    char **facts_keys;
    int nfacts, capfacts;
} Script;

/* ------------------------------------------------------------------ */
/* small helpers                                                      */
/* ------------------------------------------------------------------ */

static void fail2(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    fputs("ERR ", stderr);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    va_end(ap);
    exit(2);
}

static char *trim(char *s) {
    while (*s && isspace((unsigned char)*s)) s++;
    char *e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1])) *--e = '\0';
    return s;
}

static int valid_name(const char *s) {
    size_t n = strlen(s);
    if (n < 1 || n > 40) return 0;
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        if (!(isalnum(c) || c == '_' || c == '-')) return 0;
    }
    return 1;
}

static char *path_join(const char *a, const char *b) {
    size_t la = strlen(a);
    int slash = !(la > 0 && a[la - 1] == '/');
    size_t need = la + (size_t)slash + strlen(b) + 1;
    char *r = malloc(need);
    snprintf(r, need, "%s%s%s", a, slash ? "/" : "", b);
    return r;
}

static char *make_png(const char *outdir, const char *id, const char *name) {
    size_t lo = strlen(outdir);
    int slash = !(lo > 0 && outdir[lo - 1] == '/');
    size_t need = lo + (size_t)slash + strlen(id) + 1 + strlen(name) + 4 + 1;
    char *r = malloc(need);
    snprintf(r, need, "%s%s%s_%s.png", outdir, slash ? "/" : "", id, name);
    return r;
}

static char **split_ws(const char *s, int *outn) {
    int cap = 4, n = 0;
    char **a = malloc((size_t)cap * sizeof(char *));
    const char *p = s;
    while (*p) {
        while (*p && isspace((unsigned char)*p)) p++;
        if (!*p) break;
        const char *start = p;
        while (*p && !isspace((unsigned char)*p)) p++;
        size_t l = (size_t)(p - start);
        char *t = malloc(l + 1);
        memcpy(t, start, l);
        t[l] = '\0';
        if (n == cap) {
            cap *= 2;
            a = realloc(a, (size_t)cap * sizeof(char *));
        }
        a[n++] = t;
    }
    *outn = n;
    return a;
}

static char **split_pipe(const char *line, int *outn) {
    char *copy = strdup(line);
    int cap = 8, n = 0;
    char **arr = malloc((size_t)cap * sizeof(char *));
    char *p = copy;
    for (;;) {
        char *bar = strchr(p, '|');
        if (bar) *bar = '\0';
        char *t = trim(p);
        if (n == cap) {
            cap *= 2;
            arr = realloc(arr, (size_t)cap * sizeof(char *));
        }
        arr[n++] = strdup(t);
        if (!bar) break;
        p = bar + 1;
    }
    free(copy);
    *outn = n;
    return arr;
}

static void gather_tokens(char **f, int nf, int start, char ***out, int *outn) {
    size_t len = 0;
    for (int i = start; i < nf; i++) len += strlen(f[i]) + 1;
    char *buf = malloc(len + 1);
    buf[0] = '\0';
    for (int i = start; i < nf; i++) {
        if (i > start) strcat(buf, " ");
        strcat(buf, f[i]);
    }
    char **toks = split_ws(buf, outn);
    free(buf);
    *out = toks;
}

static void add_pov(Script *s, Pov p) {
    if (s->npovs == s->capovs) {
        s->capovs = s->capovs ? s->capovs * 2 : 8;
        s->povs = realloc(s->povs, (size_t)s->capovs * sizeof(Pov));
    }
    s->povs[s->npovs++] = p;
}

static void add_step(Script *s, Step st) {
    if (s->nsteps == s->capsteps) {
        s->capsteps = s->capsteps ? s->capsteps * 2 : 8;
        s->steps = realloc(s->steps, (size_t)s->capsteps * sizeof(Step));
    }
    s->steps[s->nsteps++] = st;
}

static void add_fact_keys(Script *s, const char *field) {
    char *copy = strdup(field);
    char *p = copy;
    for (;;) {
        char *comma = strchr(p, ',');
        if (comma) *comma = '\0';
        char *t = trim(p);
        if (*t) {
            if (s->nfacts == s->capfacts) {
                s->capfacts = s->capfacts ? s->capfacts * 2 : 8;
                s->facts_keys =
                    realloc(s->facts_keys, (size_t)s->capfacts * sizeof(char *));
            }
            s->facts_keys[s->nfacts++] = strdup(t);
        }
        if (!comma) break;
        p = comma + 1;
    }
    free(copy);
}

/* ------------------------------------------------------------------ */
/* script parsing                                                     */
/* ------------------------------------------------------------------ */

static void parse_script(const char *path, Script *s) {
    FILE *fp = fopen(path, "r");
    if (!fp) fail2("cannot open script '%s'", path);

    char *line = NULL;
    size_t cap = 0;
    while (getline(&line, &cap, fp) >= 0) {
        char *lead = line; while (*lead && isspace((unsigned char)*lead)) lead++;
        if (*lead == '#') continue;
        char *t = trim(line);
        if (!*t) continue;

        int nf = 0;
        char **f = split_pipe(t, &nf);
        const char *kind = f[0];

        if (!strcmp(kind, "SESSION")) {
            if (nf < 2 || f[1][0] == '\0') fail2("SESSION needs a directory");
            free(s->session);
            s->session = strdup(f[1]);
        } else if (!strcmp(kind, "WINDOW")) {
            if (nf < 2) fail2("WINDOW needs an id");
            if (!valid_name(f[1])) fail2("bad WINDOW id '%s'", f[1]);
            free(s->window);
            s->window = strdup(f[1]);
        } else if (!strcmp(kind, "TOOLS")) {
            if (nf < 2 || f[1][0] == '\0') fail2("TOOLS needs a directory");
            free(s->tools);
            s->tools = strdup(f[1]);
        } else if (!strcmp(kind, "ONCE")) {
            s->once = 1;
        } else if (!strcmp(kind, "DRYHOME")) {
            if (nf < 3) fail2("DRYHOME needs level and yaw");
            s->dry_level = atoi(f[1]);
            s->dry_yaw = atoi(f[2]);
        } else if (!strcmp(kind, "POV")) {
            if (nf < 3) fail2("POV needs a name and a kind");
            if (!valid_name(f[1])) fail2("bad POV name '%s'", f[1]);
            Pov p;
            memset(&p, 0, sizeof p);
            p.name = strdup(f[1]);
            if (!strcmp(f[2], "top")) {
                p.kind = 0;
                char **toks;
                int nt;
                gather_tokens(f, nf, 3, &toks, &nt);
                if (nt < 8) fail2("POV top needs 8 numbers");
                for (int i = 0; i < 8; i++) p.nums[i] = strdup(toks[i]);
                p.level = atoi(p.nums[7]);
                p.yaw = atoi(p.nums[2]);
            } else if (!strcmp(f[2], "first") || !strcmp(f[2], "third")) {
                p.kind = !strcmp(f[2], "third") ? 2 : 1;   /* 1 first person (key y), 2 third person over the shoulder (key u) */
                char **toks;
                int nt;
                gather_tokens(f, nf, 3, &toks, &nt);
                if (nt < 2) fail2("POV first needs level and yaw");
                p.level = atoi(toks[0]);
                p.yaw = atoi(toks[1]);
            } else {
                fail2("unknown POV kind '%s'", f[2]);
            }
            add_pov(s, p);
        } else if (!strcmp(kind, "STEP")) {
            if (nf < 3) fail2("STEP needs an id and a caption");
            if (!valid_name(f[1])) fail2("bad STEP id '%s'", f[1]);
            Step st;
            st.id = strdup(f[1]);
            st.caption = strdup(f[2]);
            gather_tokens(f, nf, 3, &st.words, &st.nwords);
            add_step(s, st);
        } else if (!strcmp(kind, "FACTS")) {
            if (nf < 2) fail2("FACTS needs a file");
            free(s->facts_file);
            s->facts_file = strdup(f[1]);
            if (nf >= 3) add_fact_keys(s, f[2]);
        } else {
            fail2("unknown row kind '%s'", kind);
        }
    }
    free(line);
    fclose(fp);
}

/* ------------------------------------------------------------------ */
/* running commands                                                   */
/* ------------------------------------------------------------------ */

static void msleep(long ms) {
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (ms % 1000) * 1000000L;
    while (nanosleep(&ts, &ts) < 0 && errno == EINTR) {
    }
}

static int run_cmd(char **argv, int dry) {
    fputs("RUN", stdout);
    for (int i = 0; argv[i]; i++) printf(" %s", argv[i]);
    fputc('\n', stdout);
    fflush(stdout);
    if (dry) return 0;

    pid_t pid = fork();
    if (pid < 0) return -1;
    if (pid == 0) {
        execvp(argv[0], argv);
        _exit(127);
    }
    int status = 0;
    pid_t w;
    do {
        w = waitpid(pid, &status, 0);
    } while (w < 0 && errno == EINTR);
    if (w < 0) return -1;
    if (WIFEXITED(status) && WEXITSTATUS(status) == 0) return 0;
    return 1;
}

static void do_run(char **argv, int dry) {
    if (run_cmd(argv, dry) != 0) {
        fputs("ERR command failed\n", stderr);
        exit(6);
    }
}

static char *repeat_char(char ch, int n) {
    char *r = malloc((size_t)n + 1);
    memset(r, ch, (size_t)n);
    r[n] = '\0';
    return r;
}

/* ------------------------------------------------------------------ */
/* state + facts                                                      */
/* ------------------------------------------------------------------ */

static void read_state(const char *session, int *level, int *yaw) {
    char *path = path_join(session, "pieces/system/bv_state.txt");
    FILE *fp = fopen(path, "r");
    free(path);
    if (!fp) return;
    char *line = NULL;
    size_t cap = 0;
    while (getline(&line, &cap, fp) >= 0) {
        char *t = trim(line);
        if (!*t) continue;
        char *eq = strchr(t, '=');
        if (!eq) continue;
        *eq = '\0';
        char *k = trim(t);
        char *v = trim(eq + 1);
        if (!strcmp(k, "cam_z_level")) *level = atoi(v);
        else if (!strcmp(k, "cam_yaw")) *yaw = atoi(v);
    }
    free(line);
    fclose(fp);
}

static char *build_facts(const char *file, char **keys, int nkeys) {
    size_t cap = 64, len = 0;
    char *out = malloc(cap);
    out[0] = '\0';
    if (!file || nkeys == 0) return out;

    FILE *fp = fopen(file, "r");
    if (!fp) return out;

    char **k = NULL, **v = NULL;
    int np = 0, cp = 0;
    char *line = NULL;
    size_t lc = 0;
    while (getline(&line, &lc, fp) >= 0) {
        char *t = trim(line);
        if (!*t) continue;
        char *eq = strchr(t, '=');
        if (!eq) continue;
        *eq = '\0';
        char *kk = trim(t);
        char *vv = trim(eq + 1);
        if (np == cp) {
            cp = cp ? cp * 2 : 8;
            k = realloc(k, (size_t)cp * sizeof(char *));
            v = realloc(v, (size_t)cp * sizeof(char *));
        }
        k[np] = strdup(kk);
        v[np] = strdup(vv);
        np++;
    }
    free(line);
    fclose(fp);

    for (int i = 0; i < nkeys; i++) {
        for (int j = 0; j < np; j++) {
            if (!strcmp(keys[i], k[j])) {
                size_t add = strlen(keys[i]) + 1 + strlen(v[j]);
                size_t extra = (len > 0 ? 1 : 0) + add + 1;
                while (len + extra > cap) cap *= 2;
                out = realloc(out, cap);
                if (len > 0) out[len++] = ' ';
                int w = sprintf(out + len, "%s=%s", keys[i], v[j]);
                len += (size_t)w;
                break;
            }
        }
    }

    for (int j = 0; j < np; j++) {
        free(k[j]);
        free(v[j]);
    }
    free(k);
    free(v);
    return out;
}

/* ------------------------------------------------------------------ */
/* main                                                               */
/* ------------------------------------------------------------------ */

int main(int argc, char **argv) {
    const char *script = NULL;
    const char *outdir = NULL;
    int dry = 0;

    if (argc == 3) {
        script = argv[1];
        outdir = argv[2];
    } else if (argc == 4) {
        if (!strcmp(argv[3], "--dry")) {
            dry = 1;
            script = argv[1];
            outdir = argv[2];
        } else if (!strcmp(argv[1], "--dry")) {
            dry = 1;
            script = argv[2];
            outdir = argv[3];
        } else {
            fail2("usage: play_shots_op <script.pdl> <outdir> [--dry]");
        }
    } else {
        fail2("usage: play_shots_op <script.pdl> <outdir> [--dry]");
    }

    Script s;
    memset(&s, 0, sizeof s);
    s.dry_level = 3;
    s.dry_yaw = 180;

    parse_script(script, &s);

    if (!s.session) fail2("missing SESSION");
    if (!s.window) fail2("missing WINDOW");
    if (!s.tools) fail2("missing TOOLS");
    if (s.npovs == 0) fail2("no POV");
    if (s.nsteps == 0) fail2("no STEP");

    FILE *tsv = NULL;
    if (!dry) {
        if (mkdir(outdir, 0777) != 0 && errno != EEXIST)
            fail2("cannot create outdir '%s'", outdir);
        char *tp = path_join(outdir, "steps.tsv");
        tsv = fopen(tp, "a");
        if (!tsv) fail2("cannot open '%s'", tp);
        free(tp);
    }

    char *shot_tool = path_join(s.tools, "board_shot_op.+x");
    char *bv_tool = path_join(s.tools, "bv_keys.+x");

    int assumed_level = s.dry_level;
    int assumed_yaw = s.dry_yaw;
    int shots = 0;

    for (int si = 0; si < s.nsteps; si++) {
        Step *st = &s.steps[si];

        if (st->nwords > 0) {
            char **av = malloc(((size_t)st->nwords + 1) * sizeof(char *));
            for (int i = 0; i < st->nwords; i++) av[i] = st->words[i];
            av[st->nwords] = NULL;
            do_run(av, dry);
            free(av);
            if (!dry) msleep(600);
        }

        for (int pi = 0; pi < s.npovs; pi++) {
            Pov *pv = &s.povs[pi];
            int setup = !(s.once && si > 0);   /* ONCE row: the camera is set before step 1 and never touched again (owner 2026-12-22: no POV change at every step) */
            char *png = make_png(outdir, st->id, pv->name);

            if (pv->kind == 0) {
                char *av[16];
                int k = 0;
                av[k++] = shot_tool;
                av[k++] = s.session;
                av[k++] = s.window;
                av[k++] = png;
                av[k++] = (char *)"shot";
                for (int j = 0; j < 8; j++) av[k++] = pv->nums[j];
                av[k] = NULL;
                if (setup) do_run(av, dry);

                if (!dry) msleep(1500);
                char *now[6] = {shot_tool, s.session, s.window, png,
                                (char *)"now", NULL};
                do_run(now, dry);
                if (!dry) msleep(800);
                do_run(now, dry);

                assumed_level = pv->level;
                assumed_yaw = pv->yaw;
            } else {
              if (setup) {
                char *f_av[4] = {bv_tool, s.session, (char *)"f", NULL};
                do_run(f_av, dry);
                assumed_level = s.dry_level;
                assumed_yaw = s.dry_yaw;
                if (!dry) read_state(s.session, &assumed_level, &assumed_yaw);

                char *y_av[4] = {bv_tool, s.session, (char *)(pv->kind == 2 ? "u" : "y"), NULL};
                do_run(y_av, dry);
                if (!dry) read_state(s.session, &assumed_level, &assumed_yaw);

                int d = pv->level - assumed_level;
                if (d != 0) {
                    int cnt = d > 0 ? d : -d;
                    char *press = repeat_char(d > 0 ? 'c' : 'v', cnt);
                    char *av[4] = {bv_tool, s.session, press, NULL};
                    do_run(av, dry);
                    free(press);
                }
                assumed_level = pv->level;

                int diff = ((pv->yaw - assumed_yaw) % 360 + 360) % 360;
                if (diff > 180) diff -= 360;
                int presses = (diff < 0 ? -diff : diff) / 10;
                if (presses > 0) {
                    char *press = repeat_char(diff > 0 ? 'e' : 'q', presses);
                    char *av[4] = {bv_tool, s.session, press, NULL};
                    do_run(av, dry);
                    free(press);
                }
                assumed_yaw = pv->yaw;
              }

                if (!dry) msleep(1500);
                char *now[6] = {shot_tool, s.session, s.window, png,
                                (char *)"now", NULL};
                do_run(now, dry);
                if (!dry) msleep(800);
                do_run(now, dry);
            }
            shots++;
            free(png);
        }

        if (!dry) {
            char *facts = build_facts(s.facts_file, s.facts_keys, s.nfacts);
            fprintf(tsv, "%s\t%s\t%s\n", st->id, st->caption, facts);
            free(facts);
        }
    }

    if (dry) printf("DONE steps=%d shots=%d\n", s.nsteps, shots);
    if (tsv) fclose(tsv);
    return 0;
}
