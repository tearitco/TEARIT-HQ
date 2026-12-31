#pragma GCC diagnostic ignored "-Wformat-truncation"   /* rows longer than a field are cut to it on purpose (gcc 11 warns, gcc 13 does not) */
/* cursword_learn.c - Cursword's learning, text-included by cursword_op.c (it uses that file's helpers).
 * ROWS, append-only, in <data>/cursword/learn/ (0600), tab separated; archives rows.NNNNNN.txt then rows.txt:
 *   H <epoch> <line>                                  a chat line taken in
 *   P <epoch> <reply> <words> [<channel> <reply|->]...  what was said, and what each channel would have said
 *   R <epoch> <+1|-1>                                 reward for the last P
 *   N <epoch>                                         he said something else since: nothing to reward
 * Every weight and score is computed from these rows (learn.pdl gives the choices, seeds and channels). Nothing here can run a command. */
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <time.h>
#include "cursword_lstm.c"

typedef struct { char *text; long good, bad; int rotate; } Choice;
typedef struct { char id[24], kind[12], set[200], kase[48]; long gh, gt, br, bt; } Chan;
typedef struct { char *w; long *pos, *neg; } Word;                      /* per choice */
typedef struct { char *key; int c; long heard, good, bad; } Pair;        /* the same line (same words) and one reply */
typedef struct { char *words; int c, sign; } Rew;
typedef struct {
    Choice *ch; int nc; Chan *cn; int ncn; Word *wd; int nw; Pair *pr; int np; Rew *rw; int nr; long *postot;
    int last; long last_t; char *last_words, *last_key; char last_shadow[512]; long heard;
} Brain;

static char LDIR[1100];
static void *grow(void *p, size_t n) { void *q = realloc(p, n ? n : 1); if (!q) { fprintf(stderr, "cursword_op: out of memory\n"); exit(2); } return q; }
static int lrows(const char *kind, char *a, size_t an, int skip, char *b, size_t bn) {   /* the skip-th `KIND | a | b` row of learn.pdl */
    char p[P], l[1024]; snprintf(p, sizeof p, "%s/learn.pdl", APP); FILE *f = fopen(p, "r"); if (!f) return 0; int got = 0, n = 0;
    while (!got && next_row(f, kind, a, an, b, bn)) if (n++ == skip) got = 1;
    (void)l; fclose(f); return got;
}
static int lvalue(const char *kind, const char *key, char *o, size_t on) {
    char a[400], b[400]; for (int i = 0; lrows(kind, a, sizeof a, i, key ? b : NULL, sizeof b); i++) if (!key || !strcmp(a, key)) { snprintf(o, on, "%s", key ? b : a); return 1; }
    if (on) o[0] = 0;
    return 0;
}
static int learning(void) { char v[16]; return lvalue("LEARN", NULL, v, sizeof v) && !strcmp(v, "on"); }
static int lnum(const char *kind, const char *key, int dflt) { char v[32]; return lvalue(kind, key, v, sizeof v) && atoi(v) > 0 ? atoi(v) : dflt; }
static int lock_file(const char *name) {
    char p[P]; snprintf(p, sizeof p, "%s/%s", LDIR, name); int fd = open(p, O_CREAT | O_RDWR | O_CLOEXEC, 0600);
    if (fd >= 0) flock(fd, LOCK_EX);
    return fd;
}
/* append one row; at the cap the live file becomes the next archive. Nothing is ever removed. */
static void row_add(const char *fmt, ...) {
    int lk = lock_file("lock"); char p[P], a[P]; snprintf(p, sizeof p, "%s/rows.txt", LDIR); struct stat st;
    if (!stat(p, &st) && st.st_size >= lnum("CAP", "rows", 262144))
        for (int i = 1; i < 1000000; i++) { snprintf(a, sizeof a, "%s/rows.%06d.txt", LDIR, i); if (access(a, F_OK)) { if (rename(p, a)) perror(a); break; } }
    int fd = open(p, O_WRONLY | O_APPEND | O_CREAT, 0600); FILE *f = fd >= 0 ? fdopen(fd, "a") : NULL;
    if (f) { va_list v; va_start(v, fmt); vfprintf(f, fmt, v); va_end(v); fputc('\n', f); fclose(f); } else perror(p);
    if (lk >= 0) close(lk);
}

/* the words of a line without his name and the FILLER words, in order: "" for a bare "cursword" */
static void rest_words(const char *raw, char *out, size_t cap) {
    static char h[HEARD * 2], fill[420]; char a[200], want[260], v[400]; words(raw, h, sizeof h);
    FILE *f = rows(); while (next_row(f, "CALL", a, sizeof a, NULL, 0)) { words(a, want, sizeof want); char *at; if (strlen(want) <= 2) continue; while ((at = strstr(h, want))) memmove(at + 1, at + strlen(want), strlen(at + strlen(want)) + 1); } fclose(f);
    value("FILLER", NULL, v, sizeof v); words(v, fill, sizeof fill);
    size_t n = 0; char *keep = NULL; out[0] = 0;
    for (char *t = strtok_r(h, " ", &keep); t; t = strtok_r(NULL, " ", &keep)) {
        char w[HEARD]; snprintf(w, sizeof w, " %s ", t); if (strstr(fill, w) || n + strlen(t) + 2 >= cap) continue;
        n += (size_t)sprintf(out + n, "%s%s", n ? " " : "", t);
    }
}
static int cmp_str(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }
/* the words as a set: sorted, once each */
static char *key_of(const char *words_) {
    char *c = strdup(words_), *keep = NULL, **t = NULL; int n = 0;
    for (char *w = strtok_r(c, " ", &keep); w; w = strtok_r(NULL, " ", &keep)) { t = grow(t, (size_t)(n + 1) * sizeof *t); t[n++] = w; }
    if (n) qsort(t, (size_t)n, sizeof *t, cmp_str);
    char *o = grow(NULL, strlen(words_) + 1); size_t m = 0; o[0] = 0;
    for (int i = 0; i < n; i++) if (!i || strcmp(t[i], t[i - 1])) m += (size_t)sprintf(o + m, "%s%s", m ? " " : "", t[i]);
    free(t); free(c); return o;
}
static int choice_of(const Brain *b, const char *text) { for (int i = 0; i < b->nc; i++) if (!strcmp(b->ch[i].text, text)) return i; return -1; }
static void add_choice(Brain *b, const char *text, int rotate) {
    if (!text[0] || strchr(text, '\t') || choice_of(b, text) >= 0) return;
    b->ch = grow(b->ch, (size_t)(b->nc + 1) * sizeof *b->ch); b->ch[b->nc++] = (Choice){ strdup(text), 0, 0, rotate };
}
static Word *word_of(Brain *b, const char *w, int make) {
    for (int i = 0; i < b->nw; i++) if (!strcmp(b->wd[i].w, w)) return &b->wd[i];
    if (!make) return NULL;
    b->wd = grow(b->wd, (size_t)(b->nw + 1) * sizeof *b->wd);
    b->wd[b->nw] = (Word){ strdup(w), calloc((size_t)b->nc, sizeof(long)), calloc((size_t)b->nc, sizeof(long)) };
    return &b->wd[b->nw++];
}
static void count_words(Brain *b, const char *words_, int c, int sign) {
    char *s = strdup(words_), *keep = NULL;
    for (char *w = strtok_r(s, " ", &keep); w; w = strtok_r(NULL, " ", &keep)) { Word *x = word_of(b, w, 1); if (sign > 0) { x->pos[c]++; b->postot[c]++; } else x->neg[c]++; }
    free(s);
}
static Pair *pair_of(Brain *b, const char *key, int c, int make) {
    for (int i = 0; i < b->np; i++) if (b->pr[i].c == c && !strcmp(b->pr[i].key, key)) return &b->pr[i];
    if (!make) return NULL;
    b->pr = grow(b->pr, (size_t)(b->np + 1) * sizeof *b->pr); b->pr[b->np] = (Pair){ strdup(key), c, 0, 0, 0 }; return &b->pr[b->np++];
}
static void replay_row(Brain *b, char *l) {
    l[strcspn(l, "\n")] = 0; char *f[4 + 64]; int n = 0; char *s = l;
    while (n < 68) { f[n++] = s; char *t = strchr(s, '\t'); if (!t) break; *t = 0; s = t + 1; }
    if (n < 2) return;
    if (!strcmp(f[0], "H")) b->heard++;
    else if (!strcmp(f[0], "N")) b->last = -1;
    else if (!strcmp(f[0], "P") && n >= 4) {
        b->last = choice_of(b, f[2]); b->last_t = atol(f[1]); free(b->last_words); b->last_words = strdup(f[3]); free(b->last_key); b->last_key = key_of(f[3]);
        size_t m = 0; b->last_shadow[0] = 0;
        for (int i = 4; i + 1 < n && m + 1 < sizeof b->last_shadow; i += 2) m += (size_t)snprintf(b->last_shadow + m, sizeof b->last_shadow - m, "%s\t%s\n", f[i], f[i + 1]);
        if (b->last >= 0 && b->last_key[0]) pair_of(b, b->last_key, b->last, 1)->heard++;
    } else if (!strcmp(f[0], "R") && n >= 3 && b->last >= 0) {
        int c = b->last, sign = atoi(f[2]) > 0 ? 1 : -1;
        if (sign > 0) b->ch[c].good++; else b->ch[c].bad++;
        if (b->last_key[0]) { Pair *p = pair_of(b, b->last_key, c, 1); if (sign > 0) p->good++; else p->bad++; }
        count_words(b, b->last_words, c, sign);
        b->rw = grow(b->rw, (size_t)(b->nr + 1) * sizeof *b->rw); b->rw[b->nr++] = (Rew){ strdup(b->last_words), c, sign };
        /* score every channel's shadow pick against this reward */
        char copy[512], *keep = NULL; snprintf(copy, sizeof copy, "%s", b->last_shadow);
        for (char *x = strtok_r(copy, "\n", &keep); x; x = strtok_r(NULL, "\n", &keep)) {
            char *pick = strchr(x, '\t'); if (!pick) continue; *pick++ = 0; if (!strcmp(pick, "-")) continue;
            int same = !strcmp(pick, b->ch[c].text);
            for (int i = 0; i < b->ncn; i++) if (!strcmp(b->cn[i].id, x)) {
                if (sign > 0) { b->cn[i].gt++; b->cn[i].gh += same; } else { b->cn[i].bt++; b->cn[i].br += same; }
            }
        }
    }
}
static void load_brain(Brain *b) {
    memset(b, 0, sizeof *b); b->last = -1; b->last_words = strdup(""); b->last_key = strdup("");
    char a[400], v[400]; FILE *f = rows(); while (next_row(f, "REPLY", a, sizeof a, NULL, 0)) add_choice(b, a, 1); fclose(f);
    for (int i = 0; lrows("CHOICE", a, sizeof a, i, NULL, 0); i++) add_choice(b, a, 0);
    b->postot = calloc((size_t)b->nc + 1, sizeof(long));
    /* CHANNEL | id | kind | setting | case */
    char p[P], l[1024]; snprintf(p, sizeof p, "%s/learn.pdl", APP);
    if ((f = fopen(p, "r"))) {
        while (fgets(l, sizeof l, f)) {
            char *col[5]; int k = 0; char *s = l; if (l[0] == '#' || strncmp(l, "CHANNEL", 7)) continue;
            while (k < 5) { col[k++] = s; char *bar = strchr(s, '|'); if (!bar) break; *bar = 0; s = bar + 1; }
            if (k < 5 || b->ncn >= 32) continue;
            b->cn = grow(b->cn, (size_t)(b->ncn + 1) * sizeof *b->cn); Chan *c = &b->cn[b->ncn++]; memset(c, 0, sizeof *c);
            snprintf(c->id, sizeof c->id, "%s", trim(col[1])); snprintf(c->kind, sizeof c->kind, "%s", trim(col[2])); snprintf(c->set, sizeof c->set, "%s", trim(col[3])); snprintf(c->kase, sizeof c->kase, "%s", trim(col[4]));
        }
        fclose(f);
    }
    for (int i = 0; lrows("SEED", a, sizeof a, i, v, sizeof v); i++) { int c = choice_of(b, a); if (c >= 0) { char w[420]; words(v, w, sizeof w); count_words(b, w, c, 1); } }
    int lk = lock_file("lock"); char *line = NULL; size_t cap = 0;
    for (int i = 1; ; i++) {
        snprintf(p, sizeof p, "%s/rows.%06d.txt", LDIR, i); int live = access(p, F_OK) != 0; if (live) snprintf(p, sizeof p, "%s/rows.txt", LDIR);
        if ((f = fopen(p, "r"))) { while (getline(&line, &cap, f) > 0) replay_row(b, line); fclose(f); }
        if (live) break;
    }
    free(line); if (lk >= 0) close(lk);
}

/* ---- the channels: each fills score[0..nc), returns 0 when it has no opinion ------------------------------------ */
static int flat(const double *s, int n) { for (int i = 1; i < n; i++) if (fabs(s[i] - s[0]) > 1e-9) return 0; return 1; }
/* naive Bayes: how often each reply was rewarded, times how likely these words are under it, over (1 + how often they were punished under it) */
static void score_nb(Brain *b, const char *words_, double alpha, double *s) {
    for (int c = 0; c < b->nc; c++) s[c] = log((b->ch[c].good + 1.0) / (b->ch[c].good + b->ch[c].bad + 2.0));
    char *t = strdup(words_), *keep = NULL;
    for (char *w = strtok_r(t, " ", &keep); w; w = strtok_r(NULL, " ", &keep)) {
        Word *x = word_of(b, w, 0); if (!x) continue;
        for (int c = 0; c < b->nc; c++) s[c] += log((x->pos[c] + alpha) / (b->postot[c] + alpha * b->nw)) - log(1.0 + x->neg[c]);
    }
    free(t);
}
/* repetition: this same line. Each time a reply was given to it counts a little, a reward counts a lot */
static double rep_weight(const Pair *p) { return p ? (1.0 + p->good + 0.2 * p->heard) / (2.0 + p->good + p->bad + 0.2 * p->heard) : 0.5; }
static void score_rep(Brain *b, const char *words_, double *s) {
    char *k = key_of(words_); for (int c = 0; c < b->nc; c++) s[c] = k[0] ? rep_weight(pair_of(b, k, c, 0)) : 0.5; free(k);
}
/* hai-cli's counter formula (hai_chat_core.c weight_of), one count per reply */
static void score_hai(Brain *b, double *s) { for (int c = 0; c < b->nc; c++) s[c] = (b->ch[c].good + 1.0) / (b->ch[c].good + b->ch[c].bad + 2.0); }
static uint32_t cfg_hash(Brain *b) { uint32_t h = 2166136261u; for (int i = 0; i < b->nc; i++) h = fnv("|", fnv(b->ch[i].text, h)); return h; }
/* bring the cached weights up to the reward rows. 0 = no rewards yet */
static int lstm_ready(Brain *b, Lstm *m) {
    if (!b->nr || !lstm_new(m, b->nc)) return 0;
    char p[P], t[P]; snprintf(p, sizeof p, "%s/lstm.w", LDIR); uint32_t done = 0, cfg = cfg_hash(b);
    FILE *f = fopen(p, "rb"); LHead h;
    if (f) {
        if (fread(&h, sizeof h, 1, f) == 1 && h.magic == 0x4d545343u && h.cfg == cfg && h.n == m->n && h.len == m->len && h.rows <= (uint32_t)b->nr) {
            float *q = malloc((size_t)m->len * sizeof *q);
            if (q && fread(q, sizeof *q, (size_t)m->len, f) == (size_t)m->len) { memcpy(m->p, q, (size_t)m->len * sizeof *q); done = h.rows; }
            free(q);
        }
        fclose(f);
    }
    if (done == (uint32_t)b->nr) return 1;
    if (nice(10) == -1) { /* stays at its own priority */ }
    for (uint32_t r = done; r < (uint32_t)b->nr; r++) for (int k = 0; k < LSTM_STEPS; k++) {
        lstm_step(m, b->rw[r].words, b->rw[r].c, b->rw[r].sign, 0.25f);
        if (r) { uint32_t o = (r * 2654435761u + (uint32_t)k * 40503u) % r; lstm_step(m, b->rw[o].words, b->rw[o].c, b->rw[o].sign, 0.25f); }   /* rehearsal of an earlier one */
    }
    snprintf(t, sizeof t, "%s/lstm.w.%ld", LDIR, (long)getpid()); int fd = open(t, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd >= 0 && (f = fdopen(fd, "wb"))) {
        h = (LHead){ 0x4d545343u, cfg, (uint32_t)b->nr, m->n, m->len }; fwrite(&h, sizeof h, 1, f); fwrite(m->p, sizeof(float), (size_t)m->len, f); fclose(f); rename(t, p);
    }
    return 1;
}
static int score_lstm(Brain *b, const char *words_, double *s) {
    Lstm m = {0}; if (!lstm_ready(b, &m)) { free(m.p); return 0; }
    int id[LSTM_T]; int T = lstm_ids(words_, id); LStep *st = calloc((size_t)T, sizeof *st); float *pr = calloc((size_t)b->nc, sizeof *pr);
    if (st && pr) { lstm_forward(&m, id, T, st, pr); for (int c = 0; c < b->nc; c++) s[c] = pr[c]; }
    free(st); free(pr); free(m.p); return 1;
}
/* any program as a channel: it sees the learn folder, the replies and the words, and prints "index score" lines */
static int score_cmd(Brain *b, const Chan *c, const char *words_, double *s) {
    char bin[P]; snprintf(bin, sizeof bin, "%s/%s", HOUSE, c->set); if (!runnable(bin)) return 0;
    char *w = strdup(words_), *keep = NULL, **a = grow(NULL, (size_t)(b->nc + 80) * sizeof *a), count[16]; int n = 0;
    snprintf(count, sizeof count, "%d", b->nc); a[n++] = bin; a[n++] = LDIR; a[n++] = count; for (int i = 0; i < b->nc; i++) a[n++] = b->ch[i].text;
    for (char *x = strtok_r(w, " ", &keep); x && n < b->nc + 78; x = strtok_r(NULL, " ", &keep)) a[n++] = x;
    a[n] = NULL; static char out[8192]; int ok = run_model(a, "", LDIR, lnum("LIMIT", "cmd", 2), out, sizeof out), got = 0;
    for (int i = 0; i < b->nc; i++) s[i] = 0;
    for (char *l = ok ? out : NULL; l && *l; l = strchr(l, '\n'), l = l ? l + 1 : l) { int i; double v; if (sscanf(l, "%d %lf", &i, &v) == 2 && i >= 0 && i < b->nc) { s[i] = v; got = 1; } }
    free(a); free(w); return got;
}
static int score_of(Brain *b, const Chan *c, const char *words_, double *s) {
    if (!strcmp(c->kind, "nb")) score_nb(b, words_, atof(c->set) > 0 ? atof(c->set) : 1.0, s);
    else if (!strcmp(c->kind, "rep")) score_rep(b, words_, s);
    else if (!strcmp(c->kind, "hai")) score_hai(b, s);
    else if (!strcmp(c->kind, "lstm")) { if (!score_lstm(b, words_, s)) return 0; }
    else if (!strcmp(c->kind, "cmd")) { if (!score_cmd(b, c, words_, s)) return 0; }
    else return 0;
    return !flat(s, b->nc);
}
/* the best reply by these scores; equal bests take turns */
static int best(const double *s, int n, long turn) {
    double top = -1e300; int k = 0; for (int i = 0; i < n; i++) if (s[i] > top) top = s[i];
    for (int i = 0; i < n; i++) if (s[i] > top - 1e-9) k++;
    if (!k) return -1;
    int want = (int)(turn % k); for (int i = 0; i < n; i++) if (s[i] > top - 1e-9 && !want--) return i;
    return -1;
}
/* choose what to say to this sentence and record every channel's choice. NULL = learning is off or nothing to choose. turn = fixed replies so far */
static const char *learn_pick(const char *sentence, long turn) {
    if (!learning()) return NULL;
    static char out[200]; static char w[HEARD]; rest_words(sentence, w, sizeof w);
    Brain b; load_brain(&b); if (!b.nc) return NULL;
    double *s = grow(NULL, (size_t)b.nc * sizeof *s); char lead[24], shadow[2048]; size_t m = 0; shadow[0] = 0; lvalue("LEAD", NULL, lead, sizeof lead);
    int pick = -1, rot = 0; for (int i = 0; i < b.nc; i++) rot += b.ch[i].rotate;
    for (int k = 0; k < b.ncn; k++) {
        int c = score_of(&b, &b.cn[k], w, s) ? best(s, b.nc, turn) : -1;
        if (c >= 0 && !strcmp(b.cn[k].id, lead)) pick = c;
        if (m + 1 < sizeof shadow) m += (size_t)snprintf(shadow + m, sizeof shadow - m, "\t%s\t%s", b.cn[k].id, c >= 0 ? b.ch[c].text : "-");
    }
    if (pick < 0 && rot) { int want = (int)(turn % rot); for (int i = 0; i < b.nc; i++) if (b.ch[i].rotate && !want--) { pick = i; break; } }   /* no opinion: the fixed replies in turn, as before */
    free(s); if (pick < 0) return NULL;
    row_add("P\t%ld\t%s\t%s%s", (long)time(NULL), b.ch[pick].text, w, shadow);
    snprintf(out, sizeof out, "%s", b.ch[pick].text); return out;
}

/* ---- the hands: take, reward, why, scores, weights -------------------------------------------------------------- */
static void take_line(const char *raw) {
    if (!learning()) return;
    static char l[HEARD]; snprintf(l, sizeof l, "%s", raw); for (char *c = l; *c; c++) if ((unsigned char)*c < 32) *c = ' ';
    if (l[strspn(l, " ")]) row_add("H\t%ld\t%s", (long)time(NULL), l);
}
static void lsay(const char *key, const char *a, const char *b) {
    char t[400], o[900]; size_t n = 0; const char *arg = a; if (!lvalue("SAYS", key, t, sizeof t)) return;
    for (const char *p = t; *p && n + 1 < sizeof o; ) {
        if (p[0] == '{' && p[1] == '}') { n += (size_t)snprintf(o + n, sizeof o - n, "%s", arg ? arg : ""); if (n >= sizeof o) n = sizeof o - 1; arg = b; p += 2; }
        else o[n++] = *p++;
    }
    o[n] = 0; say(o);
}
static void reward(int sign) {
    Brain b; load_brain(&b);
    if (b.last < 0 || time(NULL) - b.last_t > lnum("LIMIT", "reward", 600)) { lsay("nothing", NULL, NULL); return; }
    row_add("R\t%ld\t%s", (long)time(NULL), sign > 0 ? "+1" : "-1");
    char name[200]; snprintf(name, sizeof name, "%s", b.ch[b.last].text); size_t n = strlen(name); if (n && strchr(".?!", name[n - 1])) name[n - 1] = 0;
    lsay(sign > 0 ? "thanks_good" : "thanks_bad", name, NULL);
    Brain after; load_brain(&after); Lstm m = {0}; lstm_ready(&after, &m); free(m.p);      /* train now, in this bounded step, not later */
}
/* why: the numbers behind the last reply. full = every channel, to the terminal */
static void why(int full) {
    Brain b; load_brain(&b);
    if (b.last < 0) { lsay("no_why", NULL, NULL); return; }
    Choice *c = &b.ch[b.last]; Pair *p = b.last_key[0] ? pair_of(&b, b.last_key, b.last, 0) : NULL;
    double *s = grow(NULL, (size_t)b.nc * sizeof *s); char lead[24], text[400]; lvalue("LEAD", NULL, lead, sizeof lead);
    snprintf(text, sizeof text, "Good %ld, bad %ld, weight %.2f. This line: %ld times, weight %.2f. Lead is %s.", c->good, c->bad, (c->good + 1.0) / (c->good + c->bad + 2.0), p ? p->heard : 0, rep_weight(p), lead);
    lsay("why", c->text, text);
    if (full) {
        printf("words: %s\n", b.last_words[0] ? b.last_words : "(only his name)");
        for (int k = 0; k < b.ncn; k++) {
            if (!score_of(&b, &b.cn[k], b.last_words, s)) { printf("%s | no opinion\n", b.cn[k].id); continue; }
            int top = best(s, b.nc, 0); printf("%s | said-reply %.4f | would say %s %.4f\n", b.cn[k].id, s[b.last], b.ch[top].text, s[top]);
        }
        char *w = strdup(b.last_words), *keep = NULL;
        for (char *t = strtok_r(w, " ", &keep); t; t = strtok_r(NULL, " ", &keep)) { Word *x = word_of(&b, t, 0); if (x) printf("word %s | under this reply: rewarded %ld, punished %ld\n", t, x->pos[b.last], x->neg[b.last]); }
        free(w);
    }
    free(s);
}
/* every channel side by side, on the same rewards */
static void scores(int spoken) {
    Brain b; load_brain(&b); char lead[24], line[900]; size_t n = 0; lvalue("LEAD", NULL, lead, sizeof lead); line[0] = 0;
    if (!spoken) printf("channel | role | kind | agreed with good | repeated a bad | case\n");
    for (int k = 0; k < b.ncn; k++) {
        Chan *c = &b.cn[k];
        if (!spoken) printf("%s | %s | %s | %ld of %ld | %ld of %ld | %s\n", c->id, strcmp(c->id, lead) ? "shadow" : "lead", c->kind, c->gh, c->gt, c->br, c->bt, c->kase);
        else if (n + 1 < sizeof line) n += (size_t)snprintf(line + n, sizeof line - n, "%s%s %ld of %ld", n ? ", " : "", c->id, c->gh, c->gt);
    }
    if (spoken) say(line);
}
/* every weight, in one fixed order, under a digest of them: two replays of the same rows print the same bytes */
static void weights(void) {
    Brain b; load_brain(&b); char *body = NULL; size_t len = 0; FILE *o = open_memstream(&body, &len); if (!o) return;
    for (int c = 0; c < b.nc; c++) fprintf(o, "reply %s | good %ld bad %ld weight %.6f\n", b.ch[c].text, b.ch[c].good, b.ch[c].bad, (b.ch[c].good + 1.0) / (b.ch[c].good + b.ch[c].bad + 2.0));
    for (int i = 0; i < b.np; i++) fprintf(o, "rep %s | %s | heard %ld good %ld bad %ld weight %.6f\n", b.pr[i].key, b.ch[b.pr[i].c].text, b.pr[i].heard, b.pr[i].good, b.pr[i].bad, rep_weight(&b.pr[i]));
    for (int i = 0; i < b.nw; i++) for (int c = 0; c < b.nc; c++) if (b.wd[i].pos[c] || b.wd[i].neg[c]) fprintf(o, "nb %s | %s | +%ld -%ld\n", b.wd[i].w, b.ch[c].text, b.wd[i].pos[c], b.wd[i].neg[c]);
    Lstm m = {0};
    if (lstm_ready(&b, &m)) { uint32_t h = 2166136261u; const unsigned char *x = (const unsigned char *)m.p; for (size_t i = 0; i < (size_t)m.len * sizeof(float); i++) h = (h ^ x[i]) * 16777619u; fprintf(o, "lstm %d numbers | hash %08x\n", m.len, h); }
    free(m.p); fclose(o);
    printf("digest %08x\n%s", fnv(body, 2166136261u), body); free(body);
}
/* bench <train> <test>: lines `reply<TAB>words`. Every channel learns the train lines as good rewards (in memory; no row is written), then answers
 * the test lines it has not seen. Right = the reply the line names. A channel with no opinion counts as not right. */
static void bench_learn(Brain *b, const char *words_, int c) {
    char *k = key_of(words_); b->ch[c].good++; if (k[0]) { Pair *p = pair_of(b, k, c, 1); p->good++; p->heard++; } free(k);
    count_words(b, words_, c, 1); b->rw = grow(b->rw, (size_t)(b->nr + 1) * sizeof *b->rw); b->rw[b->nr++] = (Rew){ strdup(words_), c, 1 };
}
static int bench(const char *train, const char *test) {
    Brain b; load_brain(&b); if (b.nr) { fprintf(stderr, "cursword_op: bench wants an empty data folder (set AVANTASY_DATA)\n"); return 2; }
    char l[1024]; int ntr = 0; FILE *f = fopen(train, "r"); if (!f) { perror(train); return 2; }
    while (fgets(l, sizeof l, f)) { l[strcspn(l, "\n")] = 0; char *t = strchr(l, '\t'); if (!t) continue; *t++ = 0; int c = choice_of(&b, l); if (c >= 0) { bench_learn(&b, t, c); ntr++; } }
    fclose(f);
    double *s = grow(NULL, (size_t)b.nc * sizeof *s); clock_t c0 = clock(); Lstm m = {0}; lstm_ready(&b, &m); double train_ms = (double)(clock() - c0) * 1000.0 / CLOCKS_PER_SEC;
    char p[P]; struct stat st; snprintf(p, sizeof p, "%s/lstm.w", LDIR); long bytes = stat(p, &st) ? 0 : (long)st.st_size;
    printf("trained on %d lines\n", ntr);
    for (int k = 0; k < b.ncn; k++) {
        int right = 0, n = 0; if (!(f = fopen(test, "r"))) { perror(test); return 2; }
        while (fgets(l, sizeof l, f)) { l[strcspn(l, "\n")] = 0; char *t = strchr(l, '\t'); if (!t) continue; *t++ = 0; int want = choice_of(&b, l); if (want < 0) continue; n++; if (score_of(&b, &b.cn[k], t, s) && best(s, b.nc, 0) == want) right++; }
        fclose(f); printf("%s | right %d of %d\n", b.cn[k].id, right, n);
    }
    printf("lstm %d numbers, weights file %ld bytes\n", m.len, bytes); fprintf(stderr, "lstm training cpu %.0f ms\n", train_ms);
    free(s); free(m.p); return 0;
}
