/* cursword_op: Cursword as a finite state machine whose transitions are the commands of his event pages (events/called, one page per state).
 *   cursword_op hear              a sentence is waiting in <data>/cursword/heard: run the page of the current state (and of THROUGH states after it)
 *   cursword_op spoken            the listener finished playing the reply: the same, with the input "spoken"
 *   cursword_op confirm <id>      typed at a terminal: run the row of commands.pdl that a spoken line asked for and may not run by itself
 *   cursword_op take                  only events/heard calls this: keep the chat line (see cursword_learn.c)
 *   cursword_op good|no|why|scores|weights|replay     reward the last reply; show what is behind it; every channel; every weight
 *   cursword_op use-table <name>      switch the FSM table (called = the event pages, else tables/<name>.pdl)
 *   cursword_op row <from> <heard> <to> <do>   ONE transition row; only the event pages call this. The first row of a page that holds wins.
 *   cursword_op use events|hai|haiku           switch the brain by hand
 *   cursword_op which | state | table          which brain; the current state; every row as FROM | heard | TO | action
 * <data> = $AVANTASY_DATA or ~/.local/share/house-listener (as before).
 * out: <data>/cursword/say = what to speak, absent = silence. <data>/cursword/ledger.txt is append-only; state and brain are DERIVED from it:
 *      epoch|state|from|to|heard-column|action   epoch|brain|name   epoch|called|name|reply (a fixed reply)   epoch|model|name|chars-or-fail
 *      epoch|command|row id|how it ended     (never the words that were heard)
 * The files above never hold the words. With LEARN on (learn.pdl) every chat line IS kept, in <data>/cursword/learn/ (0600, archived at a cap, never trimmed).
 * Brains: events = the REPLY rows. hai = `hai_chat turn <data> <ledger> <sentence>` of the hai package, with a throwaway ledger.
 *         haiku = the claude CLI, model haiku, no tools, safe mode, in a fresh /tmp folder; we give it the ROLE row and the sentence on stdin. THE CLI ADDS ITS OWN: account email,
 *                 date, OS, that folder. No flag tried removes them, so a reply with an email address or a home path in it is not spoken.
 * One call at a time (flock); a busy second call does nothing and exits 3. Exit 0 done, 2 could not do the job, 3 busy. */
#define _GNU_SOURCE
#include <ctype.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define HEARD 4096
#define P 2048
static char HOUSE[900], APP[1024], DIR_[1024], LED[1100], SAY[1100], TURN[1100], FIRED[1100];

/* " lower case words one space apart " so that strstr matches whole words only */
static void words(const char *in, char *out, size_t cap) {
    size_t n = 0; out[n++] = ' ';
    for (; *in && n + 2 < cap; in++) {
        if (isalnum((unsigned char)*in)) out[n++] = (char)tolower((unsigned char)*in);
        else if (out[n - 1] != ' ') out[n++] = ' ';
    }
    if (out[n - 1] != ' ') out[n++] = ' ';
    out[n] = 0;
}
static char *trim(char *s) { while (*s == ' ' || *s == '\t') s++; size_t n = strlen(s); while (n && strchr(" \t\r\n", s[n - 1])) s[--n] = 0; return s; }
/* the next `KIND | a | b` row of cursword.pdl; b is "" for a two-column row */
static int next_row(FILE *f, const char *kind, char *a, size_t an, char *b, size_t bn) {
    char l[1024];
    while (fgets(l, sizeof l, f)) {
        char *bar = strchr(l, '|'); if (l[0] == '#' || !bar) continue; *bar = 0;
        if (strcmp(trim(l), kind)) continue;
        char *x = bar + 1, *y = b ? strchr(x, '|') : NULL; if (y) *y++ = 0;
        snprintf(a, an, "%s", trim(x)); if (b) snprintf(b, bn, "%s", y ? trim(y) : "");
        return 1;
    }
    return 0;
}
static FILE *rows(void) { char p[P]; snprintf(p, sizeof p, "%s/cursword.pdl", APP); FILE *f = fopen(p, "r"); if (!f) { fprintf(stderr, "cursword_op: no %s\n", p); exit(2); } return f; }
/* the value of `KIND | key | value`; with key NULL, of `KIND | value` */
static int value(const char *kind, const char *key, char *o, size_t n) {
    FILE *f = rows(); char a[1000], b[1000]; int got = 0;
    while (!got && next_row(f, kind, a, sizeof a, key ? b : NULL, sizeof b)) if (!key || !strcmp(a, key)) { snprintf(o, n, "%s", key ? b : a); got = 1; }
    fclose(f); if (!got && n) o[0] = 0; return got;
}
static int number(const char *kind, const char *key, int dflt) { char v[32]; return value(kind, key, v, sizeof v) && atoi(v) > 0 ? atoi(v) : dflt; }

static void ledger(const char *fmt, const char *a, const char *b, const char *c, const char *d) {
    FILE *f = fopen(LED, "a"); if (!f) { perror(LED); exit(2); }
    fprintf(f, "%ld|", (long)time(NULL)); fprintf(f, fmt, a, b, c, d); fputc('\n', f); fclose(f);
}
/* current state = the TO of the last state row, unless it has waited longer than its WAIT row; brain = the last brain row */
static void derive(char *state, size_t sn, char *brain, size_t bn) {
    char l[1024], f1[32], f2[32], f3[32]; long t, since = 0; snprintf(state, sn, "idle"); if (!value("BRAIN", NULL, brain, bn)) snprintf(brain, bn, "events");
    FILE *f = fopen(LED, "r"); if (!f) return;
    while (fgets(l, sizeof l, f)) {
        f1[0] = f2[0] = f3[0] = 0; if (sscanf(l, "%ld|%31[^|\n]|%31[^|\n]|%31[^|\n]", &t, f1, f2, f3) < 3) continue;
        if (!strcmp(f1, "state")) { snprintf(state, sn, "%s", f3); since = t; }
        else if (!strcmp(f1, "brain")) snprintf(brain, bn, "%s", f2);
    }
    fclose(f);
    int wait = number("WAIT", state, 0); if (wait && time(NULL) - since > wait) snprintf(state, sn, "idle");
}
static void say(const char *text) { FILE *f = fopen(SAY, "w"); if (!f) { perror(SAY); exit(2); } fputs(text, f); fclose(f); printf("%s\n", text); }
static void says(const char *key) { char t[400]; if (value("SAYS", key, t, sizeof t)) say(t); }
static const char *learn_pick(const char *sentence, long turn);
static const char *SENTENCE = "";
static void fixed_reply(const char *name) {
    static char reply[64][200]; char a[200]; int nr = 0; long calls = 0; char l[1024];
    FILE *f = rows(); while (nr < 64 && next_row(f, "REPLY", a, sizeof a, NULL, 0)) strcpy(reply[nr++], a); fclose(f);
    if (!nr) return;
    if ((f = fopen(LED, "r"))) { while (fgets(l, sizeof l, f)) { char *bar = strchr(l, '|'); if (bar && !strncmp(bar, "|called|", 8)) calls++; }   /* the reply rows, not the state rows that name the state "called" */ fclose(f); }
    const char *r = learn_pick(SENTENCE, calls); if (!r) r = reply[calls % nr];
    ledger("called|%s|%s", name, r, "", ""); say(r);
}

/* ---- the models ------------------------------------------------------------------------------------------------ */
static int runnable(const char *p) { struct stat st; return p[0] && !stat(p, &st) && S_ISREG(st.st_mode) && !access(p, X_OK); }
/* where the program of a model is: $CURSWORD_HAI / $CURSWORD_CLAUDE, else the usual place */
static int model_bin(const char *brain, char *o, size_t n) {
    const char *home = getenv("HOME"); if (!home) home = ".";
    if (!strcmp(brain, "haiku")) {
        const char *e = getenv("CURSWORD_CLAUDE"); if (e && *e) { snprintf(o, n, "%s", e); return runnable(o); }
        snprintf(o, n, "%s/.local/bin/claude", home); if (runnable(o)) return 1;
        snprintf(o, n, "/usr/local/bin/claude"); return runnable(o);
    }
    const char *e = getenv("CURSWORD_HAI"); if (e && *e) { snprintf(o, n, "%s/ops/hai_chat", e); return runnable(o); }
    /* the house row HAI_HOME of &.hq-apps/hai-cli/hai_home.pdl, else the folder its button.sh falls back to */
    char p[P], a[900], b[900]; snprintf(p, sizeof p, "%s/&.hq-apps/hai-cli/hai_home.pdl", HOUSE); FILE *f = fopen(p, "r");
    if (f) { int got = next_row(f, "HAI_HOME", a, sizeof a, NULL, 0); fclose(f); (void)b; if (got) { snprintf(o, n, "%s/ops/hai_chat", a); if (runnable(o)) return 1; } }
    snprintf(o, n, "%s/.local/share/harnecient-hai/ops/hai_chat", home); return runnable(o);
}
/* run argv with `in` on stdin, in folder cwd, at most `secs`; its stdout goes to out. 1 = exit 0 in time */
static int run_model(char *const argv[], const char *in, const char *cwd, int secs, char *out, size_t cap) {
    int to[2], from[2]; out[0] = 0;
    if (pipe2(to, O_CLOEXEC) || pipe2(from, O_CLOEXEC)) return 0;
    pid_t pid = fork(); if (pid < 0) return 0;
    if (pid == 0) {
        setpgid(0, 0); dup2(to[0], 0); dup2(from[1], 1); int z = open("/dev/null", O_WRONLY); if (z >= 0) dup2(z, 2);
        if (chdir(cwd)) _exit(126);
        setenv("CLAUDE_CODE_DISABLE_AUTO_MEMORY", "1", 1); execv(argv[0], argv); _exit(127);
    }
    close(to[0]); close(from[1]);
    if (in[0] && write(to[1], in, strlen(in)) < 0) { /* it did not read: the exit code tells */ }
    close(to[1]);
    fcntl(from[0], F_SETFL, O_NONBLOCK);
    size_t n = 0; int st = 0, done = 0; struct timespec a, now; clock_gettime(CLOCK_MONOTONIC, &a);
    while (!done) {
        fd_set r; FD_ZERO(&r); FD_SET(from[0], &r); struct timeval tv = {0, 100000};
        int got = select(from[0] + 1, &r, NULL, NULL, &tv);
        if (got > 0) { char b[512]; ssize_t k = read(from[0], b, sizeof b); if (k > 0) { if (n + (size_t)k < cap) { memcpy(out + n, b, (size_t)k); n += (size_t)k; } continue; } if (k == 0) usleep(20000); }
        if (waitpid(pid, &st, WNOHANG) == pid) done = 1;
        clock_gettime(CLOCK_MONOTONIC, &now);
        if (!done && now.tv_sec - a.tv_sec >= secs) { kill(-pid, SIGKILL); waitpid(pid, &st, 0); close(from[0]); return 0; }
    }
    { char b[512]; ssize_t k; while ((k = read(from[0], b, sizeof b)) > 0) if (n + (size_t)k < cap) { memcpy(out + n, b, (size_t)k); n += (size_t)k; } }
    close(from[0]); out[n] = 0;
    return WIFEXITED(st) && WEXITSTATUS(st) == 0;
}
/* one spoken line: printable, one space apart, at most 300 */
static void one_line(char *s) {
    size_t m = 0; for (const unsigned char *c = (const unsigned char *)s; *c && m < 300; c++) {
        if (*c <= ' ') { if (m && s[m - 1] != ' ') s[m++] = ' '; } else s[m++] = (char)*c;
    }
    while (m && s[m - 1] == ' ') m--;
    s[m] = 0;
}
/* hai learns words, so it is not handed his name: every CALL phrase is cut out of the sentence (capitals ignored) */
static void cut_names(const char *in, char *out, size_t cap) {
    char a[200]; snprintf(out, cap, "%s", in); FILE *f = rows(); char *at;
    while (next_row(f, "CALL", a, sizeof a, NULL, 0)) while (a[0] && (at = strcasestr(out, a))) memmove(at, at + strlen(a), strlen(at + strlen(a)) + 1);
    fclose(f); while (*out && !isalnum((unsigned char)*out)) memmove(out, out + 1, strlen(out));
    size_t n = strlen(out); while (n && strchr(" ,.;:!?", out[n - 1])) out[--n] = 0;
}
static void ask_model(const char *brain, const char *sentence) {
    char bin[P], cwd[1100], out[8192], key[40]; int ok = 0;
    if (!model_bin(brain, bin, sizeof bin)) { snprintf(key, sizeof key, "missing_%s", brain); ledger("model|%s|%s", brain, "missing", "", ""); says(key); return; }
    /* a sentence must never read as a command: hai takes "/teach ..." from a line that starts with "/" */
    while (*sentence && !isalnum((unsigned char)*sentence)) sentence++;
    snprintf(cwd, sizeof cwd, "%s/empty", DIR_); mkdir(cwd, 0700);
    if (!strcmp(brain, "haiku")) {
        char role[1000]; value("ROLE", NULL, role, sizeof role);
        char *a[] = { bin, "-p", "--model", "haiku", "--tools", "", "--safe-mode", "--strict-mcp-config", "--no-session-persistence", "--disable-slash-commands", "--system-prompt", role, NULL };
        /* the CLI tells the model its working folder: a fresh one with no user name in it */
        char away[] = "/tmp/cursword.XXXXXX"; if (!mkdtemp(away)) return;
        ok = run_model(a, sentence, away, number("LIMIT", "haiku", 30), out, sizeof out); rmdir(away);
    } else {
        char data[P], tmp[P]; snprintf(data, sizeof data, "%s", bin); char *cut = strstr(data, "/ops/hai_chat"); if (cut) *cut = 0; strncat(data, "/chat/data", sizeof data - strlen(data) - 1);
        snprintf(tmp, sizeof tmp, "%s/hai_turn.ledger", cwd); remove(tmp);
        static char plain[HEARD]; cut_names(sentence, plain, sizeof plain);
        char *a[] = { bin, "turn", data, tmp, plain, NULL };
        ok = run_model(a, "", cwd, number("LIMIT", "hai", 10), out, sizeof out); remove(tmp);
        out[strcspn(out, "\n")] = 0;                                     /* the reply is the first line; "why:" lines follow */
        char *conf = strstr(out, " (confidence "); if (conf) *conf = 0;
    }
    one_line(out);
    if (ok && (strchr(out, '@') || strstr(out, "/home/") || strcasestr(out, " dot edu") || strcasestr(out, " dot com"))) { ledger("model|%s|%s", brain, "withheld", "", ""); says("withheld"); return; }
    if (!ok || !out[0]) { snprintf(key, sizeof key, "failed_%s", brain); ledger("model|%s|%s", brain, "failed", "", ""); says(key); return; }
    char n[16]; snprintf(n, sizeof n, "%zu", strlen(out)); ledger("model|%s|%s", brain, n, "", ""); say(out);
}

/* ---- commands: "cursword, <do something>" -----------------------------------------------------------------------
 * The allow list is commands.pdl (RUN rows). Speech only SELECTS a row: the program, its arguments and the case name come from the row, never from the sentence.
 * Words are first turned into concepts by &.widgits/concept-bank/data/words/command_words.pdl (NODE + SYNONYM rows). A row is chosen when the sentence's words are
 * exactly the row's words. The harness behavior bank may also name a listed test; the work-intent bank only says "I know that job"; neither can add to the list. */
#define TOK 32
typedef struct { char w[TOK][48]; int n, over; } Words;
typedef struct { char id[48], cls[16], kind[16], target[64], words[200]; } Cmd;

static int has(const Words *t, const char *w) { for (int i = 0; i < t->n; i++) if (!strcmp(t->w[i], w)) return 1; return 0; }
/* the different words of s; over = there were more than TOK of them */
static void split(const char *s, Words *t) {
    static char c[HEARD * 2]; char *keep; snprintf(c, sizeof c, "%s", s); t->n = t->over = 0;
    for (char *x = strtok_r(c, " ", &keep); x; x = strtok_r(NULL, " ", &keep)) {
        if (has(t, x)) continue;
        if (t->n == TOK || strlen(x) >= sizeof t->w[0]) { t->over = 1; continue; }
        strcpy(t->w[t->n++], x);
    }
}
/* every " from " in the " one spaced " string becomes " to " */
static void swap(char *s, size_t cap, const char *from, const char *to) {
    size_t fl = strlen(from), tl = strlen(to); char *at = s;
    if (!strcmp(from, to)) return;
    while ((at = strstr(at, from))) { if (strlen(s) - fl + tl + 1 > cap) return; memmove(at + tl, at + fl, strlen(at + fl) + 1); memcpy(at, to, tl); at += tl - 1; }
}
/* the concept bank's word nodes: every SYNONYM phrase is heard as its NODE name */
static void concepts(char *s, size_t cap) {
    char p[P], l[512], node[64] = "", from[200]; snprintf(p, sizeof p, "%s/&.widgits/concept-bank/data/words/command_words.pdl", HOUSE);
    FILE *f = fopen(p, "r"); if (!f) return;
    while (fgets(l, sizeof l, f)) {
        char *bar = strchr(l, '|'); if (l[0] == '#' || !bar) continue; *bar++ = 0; char *more = strchr(bar, '|'); if (more) *more = 0;
        if (!strcmp(trim(l), "NODE")) words(trim(bar), node, sizeof node);
        else if (!strcmp(trim(l), "SYNONYM") && node[0]) { words(trim(bar), from, sizeof from); if (strlen(from) > 2) swap(s, cap, from, node); }
    }
    fclose(f);
}
static FILE *cmd_rows(void) { char p[P]; snprintf(p, sizeof p, "%s/commands.pdl", APP); return fopen(p, "r"); }
/* the words of every `KIND | ...` row of commands.pdl */
static void cmd_list(const char *kind, Words *t) {
    char all[2048] = " ", a[400]; FILE *f = cmd_rows();
    if (f) { while (next_row(f, kind, a, sizeof a, NULL, 0)) { strncat(all, " ", sizeof all - strlen(all) - 1); strncat(all, a, sizeof all - strlen(all) - 1); } fclose(f); }
    split(all, t);
}
static int next_cmd(FILE *f, Cmd *c) {
    char l[1024];
    while (fgets(l, sizeof l, f)) {
        char *col[6], *s = l; int k = 0; if (l[0] == '#' || strncmp(l, "RUN", 3)) continue;
        while (k < 6) { col[k++] = s; char *bar = strchr(s, '|'); if (!bar) break; *bar = 0; s = bar + 1; }
        if (k < 6 || strcmp(trim(col[0]), "RUN")) continue;
        snprintf(c->id, sizeof c->id, "%s", trim(col[1])); snprintf(c->cls, sizeof c->cls, "%s", trim(col[2])); snprintf(c->kind, sizeof c->kind, "%s", trim(col[3]));
        snprintf(c->target, sizeof c->target, "%s", trim(col[4])); snprintf(c->words, sizeof c->words, "%s", trim(col[5]));
        return 1;
    }
    return 0;
}
/* the row with this id, or (id NULL) the row whose words are exactly these words (order and repeats do not matter) */
static int find_cmd(const Words *t, const char *id, Cmd *c) {
    FILE *f = cmd_rows(); int got = 0; if (!f) return 0;
    while (!got && next_cmd(f, c)) {
        if (id) { got = !strcmp(c->id, id); continue; }
        char w[260]; Words r; words(c->words, w, sizeof w); split(w, &r);
        got = !t->over && r.n > 0 && r.n == t->n; for (int i = 0; got && i < r.n; i++) got = has(t, r.w[i]);
    }
    fclose(f); return got;
}
/* the words of the order in a sentence that STARTS with his name; 0 = it does not start with his name */
static int command_words(const char *raw, Words *t) {
    static char s[HEARD * 2], rest[HEARD * 2]; char a[200], want[260], v[400], w[420]; Words fill, drop, all; words(raw, s, sizeof s); t->n = t->over = 0;
    value("FILLER", NULL, v, sizeof v); words(v, w, sizeof w); split(w, &fill);
    char *at = s;
    for (int more = 1; more; ) { more = 0; for (int i = 0; i < fill.n; i++) { size_t n = strlen(fill.w[i]); if (!strncmp(at + 1, fill.w[i], n) && at[n + 1] == ' ') { at += n + 1; more = 1; } } }
    size_t named = 0; FILE *f = rows();
    while (next_row(f, "CALL", a, sizeof a, NULL, 0)) { words(a, want, sizeof want); if (strlen(want) > 2 && !strncmp(at, want, strlen(want))) { named = strlen(want) - 1; break; } }
    fclose(f); if (!named) return 0;
    snprintf(rest, sizeof rest, "%s", at + named);
    concepts(rest, sizeof rest);
    split(rest, &all); cmd_list("DROP", &drop);
    for (int i = 0; i < all.n; i++) if (!has(&fill, all.w[i]) && !has(&drop, all.w[i])) strcpy(t->w[t->n++], all.w[i]);
    t->over = all.over;          /* words that did not fit were not read, so no row can be chosen */
    return 1;
}
/* is it an order (and not talk for the brain)? its first word is a VERB of commands.pdl, or it is word for word a listed row */
static int is_command(const char *raw) {
    Words t, verbs; Cmd c; if (!command_words(raw, &t) || !t.n) return 0;
    cmd_list("VERB", &verbs);
    return has(&verbs, t.w[0]) || find_cmd(&t, NULL, &c);
}
/* a SAYS row with each {} filled, in order, by a and b */
static void tell(const char *key, const char *a, const char *b) {
    char t[400], o[600]; size_t n = 0; const char *arg = a; if (!value("SAYS", key, t, sizeof t)) return;
    for (const char *p = t; *p && n + 1 < sizeof o; ) {
        if (p[0] == '{' && p[1] == '}') { n += (size_t)snprintf(o + n, sizeof o - n, "%s", arg ? arg : ""); if (n >= sizeof o) n = sizeof o - 1; arg = b; p += 2; }
        else o[n++] = *p++;
    }
    o[n] = 0; say(o);
}
/* a case or chip name from a row: letters, digits, _ and - only */
static int plain_name(const char *s) { if (!*s || *s == '-') return 0; for (; *s; s++) if (!isalnum((unsigned char)*s) && *s != '_' && *s != '-') return 0; return 1; }
static const char *run_case(const Cmd *c) {
    char op[P], ver[P], dir[1100], cf[P], vp[P], out[4096], l[1024], res[512] = "", title[64];
    snprintf(title, sizeof title, "%s", c->target); for (char *p = title; *p; p++) if (*p == '_') *p = ' ';
    snprintf(dir, sizeof dir, "%s/&.widgits/_shared-lib/harness", HOUSE);
    snprintf(op, sizeof op, "%s/ops/+x/harness_case_op.+x", dir); snprintf(ver, sizeof ver, "%s/ops/+x/harness_verdict_op.+x", dir);
    if (!plain_name(c->target) || !runnable(op) || !runnable(ver)) { tell("no_harness", title, NULL); return "no-harness"; }
    snprintf(cf, sizeof cf, "%s/cases/%s.pdl", dir, c->target);
    FILE *f = fopen(cf, "r"); if (!f) { tell("no_case", title, NULL); return "no-case"; }
    while (fgets(l, sizeof l, f)) { char *bar = strchr(l, '|'); if (!bar) continue; *bar = 0; if (!strcmp(trim(l), "RESULTS")) { snprintf(res, sizeof res, "%s", trim(bar + 1)); break; } }
    fclose(f);
    if (!res[0]) { tell("no_case", title, NULL); return "no-case"; }
    snprintf(vp, sizeof vp, "%s/cases/%s.verdict.txt", dir, res); remove(vp);      /* never read the verdict of an older run */
    { char rd[P]; snprintf(rd, sizeof rd, "%s/results", dir); mkdir(rd, 0755); }              /* a fresh clone has no results folder */
    char *run[] = { op, cf, NULL }, *judge[] = { ver, cf, NULL };
    run_model(run, "", dir, number("LIMIT", "case", 300), out, sizeof out);   /* its exit code says nothing about PASS: the verdict file does */
    run_model(judge, "", dir, 30, out, sizeof out);
    int pass = 0, fail = 0; char verdict[16] = "";
    if ((f = fopen(vp, "r"))) { if (fgets(l, sizeof l, f) && sscanf(l, "VERDICT|%15[A-Z]|passed=%d|failed=%d", verdict, &pass, &fail) < 1) verdict[0] = 0; fclose(f); }
    char count[48];
    if (!strcmp(verdict, "PASS") && pass > 0 && !fail) { snprintf(count, sizeof count, "%d", pass); tell("passed", title, count); return "pass"; }
    if (!strcmp(verdict, "FAIL")) { snprintf(count, sizeof count, "%d of %d", fail, pass + fail); tell("failed", title, count); return "fail"; }
    if (!strcmp(verdict, "SKIP")) { tell("skipped", title, NULL); return "skip"; }
    tell("unfinished", title, NULL); return "unfinished";
}
static int window_alive(const char *pkg) {
    char p[P]; long pid = 0; snprintf(p, sizeof p, "%s/state/renderer.pid", pkg); FILE *f = fopen(p, "r"); if (!f) return 0;
    if (fscanf(f, "%ld", &pid) != 1) pid = 0;
    fclose(f); return pid > 1 && !kill((pid_t)pid, 0);
}
static int screen_has(const char *pkg, const char *want, int ms) {
    char p[P]; static char b[16384]; snprintf(p, sizeof p, "%s/state/screen.txt", pkg);
    for (int t = 0; t <= ms; t += 50) {
        FILE *f = fopen(p, "r"); if (f) { size_t n = fread(b, 1, sizeof b - 1, f); b[n] = 0; fclose(f); if (strstr(b, want)) return 1; }
        usleep(50000);
    }
    return 0;
}
static void halo_ctl(const char *bin, const char *pkg, const char *verb) {
    char out[512]; char *a[] = { (char *)bin, "ctl", (char *)pkg, (char *)verb, NULL }; run_model(a, "", HOUSE, 5, out, sizeof out);
}
/* kind halo: open the window (if it is not open) and stamp the row's chip; kind halo_ctl: one verb to the open window */
static const char *run_halo(const Cmd *c) {
    char bin[P], pkg[1100], out[2048], cmd[96], want[96], p[P];
    snprintf(bin, sizeof bin, "%s/@.apps/halo-ez/ops/+x/halo_ez.+x", HOUSE); snprintf(pkg, sizeof pkg, "%s/@.apps/halo-ez", HOUSE);
    if (!runnable(bin)) { tell("no_halo", NULL, NULL); return "not-built"; }
    int wait = number("LIMIT", "open", 8) * 1000;
    if (!strcmp(c->kind, "halo_ctl")) {
        if (strcmp(c->target, "CLEAR") || !window_alive(pkg)) { tell("halo_closed", NULL, NULL); return "closed"; }
        halo_ctl(bin, pkg, "CLEAR");
        if (!screen_has(pkg, "chip=empty", wait)) { tell("halo_closed", NULL, NULL); return "no-answer"; }
        tell("halo_cleared", NULL, NULL); return "done";
    }
    if (!window_alive(pkg)) {
        snprintf(p, sizeof p, "%s/state/screen.txt", pkg); remove(p);      /* so that a new screen proves the new window */
        char *a[] = { bin, "open", HOUSE, NULL };
        if (!run_model(a, "", HOUSE, 10, out, sizeof out)) { tell("halo_failed", NULL, NULL); return "did-not-open"; }
    }
    if (!screen_has(pkg, "chip=", wait) || !window_alive(pkg)) { tell("halo_failed", NULL, NULL); return "did-not-open"; }
    if (!strcmp(c->target, "-")) { tell("halo_open", NULL, NULL); return "done"; }
    if (!plain_name(c->target)) { tell("halo_nostamp", c->target, NULL); return "bad-row"; }
    snprintf(cmd, sizeof cmd, "HAND %s", c->target); halo_ctl(bin, pkg, cmd); halo_ctl(bin, pkg, "STAMP");
    snprintf(want, sizeof want, "chip=%s ", c->target);
    if (!screen_has(pkg, want, wait)) { tell("halo_nostamp", c->target, NULL); return "no-stamp"; }
    tell("halo_stamped", c->target, NULL); return "done";
}
/* may a spoken line run this row by itself? open/view windows and harness tests only; everything else (any other class or kind) waits for typing */
static int spoken_ok(const Cmd *c) {
    if (!strcmp(c->kind, "halo")) return !strcmp(c->cls, "open") || !strcmp(c->cls, "view");
    return !strcmp(c->kind, "case") && !strcmp(c->cls, "test");
}
static void execute(const Cmd *c) {
    const char *how;
    if (!strcmp(c->kind, "case")) how = run_case(c);
    else if (!strcmp(c->kind, "halo") || !strcmp(c->kind, "halo_ctl")) how = run_halo(c);
    else { tell("no_command", NULL, NULL); how = "unknown-kind"; }
    ledger("command|%s|%s", c->id, how, "", "");
}
/* the harness behavior bank may name a LISTED test from other words: every word after "run" must be in that entry, and it must be the only best hit.
 * Returns 1 = c is that row, -1 = it names a test that is not listed, 0 = nothing */
static int bank_test(const Words *t, Cmd *c) {
    char op[P], bank[P], cwd[1100]; static char out[1 << 16]; char *a[TOK + 4]; int na = 0;
    if (t->over || t->n < 2 || strcmp(t->w[0], "run")) return 0;
    snprintf(cwd, sizeof cwd, "%s/&.widgits/_shared-lib/harness", HOUSE); snprintf(op, sizeof op, "%s/ops/+x/harness_bank_op.+x", cwd); snprintf(bank, sizeof bank, "%s/bank", cwd);
    if (!runnable(op)) return 0;
    a[na++] = op; a[na++] = "find"; a[na++] = bank; for (int i = 1; i < t->n; i++) a[na++] = (char *)t->w[i]; a[na] = NULL;
    if (!run_model(a, "", cwd, 20, out, sizeof out)) return 0;
    double s1 = 0, s2 = 0; char id1[128] = "", id2[128] = "";
    if (sscanf(out, "%lf|%127[^|]", &s1, id1) != 2 || strncmp(id1, "harness.", 8)) return 0;
    char *nl = strchr(out, '\n'); if (nl && sscanf(nl + 1, "%lf|%127[^|]", &s2, id2) == 2 && s1 - s2 < 1e-9) return 0;
    for (int i = 1; i < t->n; i++) {
        char *one[] = { op, "find", bank, (char *)t->w[i], NULL }; char key[160]; snprintf(key, sizeof key, "|%s|", id1);
        if (!run_model(one, "", cwd, 20, out, sizeof out) || !strstr(out, key)) return 0;
    }
    FILE *f = cmd_rows(); int got = 0; if (!f) return 0;
    while (!got && next_cmd(f, c)) got = !strcmp(c->kind, "case") && !strcmp(c->target, id1 + 8);
    fclose(f); return got ? 1 : -1;
}
/* the work-intent bank, through tool_score_op: is this a job the house knows? It is only ever SAID, never run */
static int known_job(const Words *t) {
    char op[P], rules[P], bank[P], bop[P], cwd[1100]; static char out[1 << 16]; char *a[TOK + 8]; int na = 0;
    snprintf(cwd, sizeof cwd, "%s/&.widgits", HOUSE);
    snprintf(op, sizeof op, "%s/_shared-lib/ops/+x/tool_score_op.+x", cwd); snprintf(rules, sizeof rules, "%s/concept-bank/tool_rules.pdl", cwd);
    snprintf(bank, sizeof bank, "%s/_shared-lib/harness/bank-work", cwd); snprintf(bop, sizeof bop, "%s/_shared-lib/harness/ops/+x/harness_bank_op.+x", cwd);
    if (t->over || !t->n || !runnable(op) || !runnable(bop)) return 0;
    a[na++] = op; a[na++] = rules; a[na++] = bank; for (int i = 0; i < t->n; i++) a[na++] = (char *)t->w[i]; a[na++] = "--bank-op"; a[na++] = bop; a[na] = NULL;
    return run_model(a, "", cwd, 20, out, sizeof out) && strstr(out, "\nFIRE|");
}
static void do_command(const char *sentence) {
    Words t, never; Cmd c; char p[1200];
    if (!command_words(sentence, &t)) return;
    cmd_list("NEVER", &never);
    for (int i = 0; i < t.n; i++) if (has(&never, t.w[i])) { tell("no_command", NULL, NULL); ledger("command|%s|%s", "-", "refused", "", ""); return; }
    int got = find_cmd(&t, NULL, &c); if (!got) got = bank_test(&t, &c);
    if (got == 1 && spoken_ok(&c)) execute(&c);
    else if (got == 1) {
        snprintf(p, sizeof p, "%s/pending", DIR_); FILE *f = fopen(p, "w"); if (f) { fprintf(f, "%s %ld\n", c.id, (long)time(NULL)); fclose(f); }
        tell("typed", c.id, NULL); ledger("command|%s|%s", c.id, "needs-typing", "", "");
    }
    else { int job = got == -1 || known_job(&t); tell(job ? "not_listed" : "no_command", NULL, NULL); ledger("command|%s|%s", "-", job ? "not-listed" : "no-match", "", ""); }
}
/* `cursword_op confirm <id>`, typed at a terminal: runs the row a spoken line asked for, within WAIT | confirm seconds */
static int confirm(const char *id) {
    Cmd c; char p[1200], want[64] = ""; long at = 0;
    if (!isatty(0)) { fprintf(stderr, "cursword_op: confirm has to be typed at a terminal\n"); return 2; }
    snprintf(p, sizeof p, "%s/pending", DIR_); FILE *f = fopen(p, "r");
    if (f) { if (fscanf(f, "%63s %ld", want, &at) != 2) want[0] = 0; fclose(f); }
    if (strcmp(want, id) || time(NULL) - at > number("WAIT", "confirm", 120) || !find_cmd(NULL, id, &c)) { fprintf(stderr, "cursword_op: nothing called %s is waiting\n", id); return 2; }
    remove(p); remove(SAY); execute(&c); return 0;
}

#include "cursword_learn.c"

/* ---- the input and its facts ---------------------------------------------------------------------------------- */
/* facts of a sentence: named|unnamed, bare|more, first, use_events|use_hai|use_haiku|which */
static void facts(const char *raw, char *out, size_t cap, char *name, size_t nn) {
    static char heard[HEARD * 2], rest[HEARD * 2]; char a[200], b[200], want[260], filler[400];
    words(raw, heard, sizeof heard); snprintf(rest, sizeof rest, "%s", heard); name[0] = 0;
    FILE *f = rows();
    while (next_row(f, "CALL", a, sizeof a, NULL, 0)) {
        words(a, want, sizeof want); if (strlen(want) <= 2) continue; char *at;
        if (strstr(heard, want) && !name[0]) snprintf(name, nn, "%.*s", (int)strlen(want) - 2, want + 1);
        while ((at = strstr(rest, want))) memmove(at + 1, at + strlen(want), strlen(at + strlen(want)) + 1);
    }
    fclose(f);
    snprintf(out, cap, " anything %s %s ", name[0] ? "named" : "unnamed", strcmp(rest, " ") ? "more" : "bare");
    value("FILLER", NULL, filler, sizeof filler); char fw[420], fw2[420]; words(filler, fw, sizeof fw); memcpy(fw2, fw, sizeof fw);
    for (char *t = strtok(fw2, " "); t; t = strtok(NULL, " ")) { char w[64], *at; snprintf(w, sizeof w, " %s ", t); while ((at = strstr(rest, w))) memmove(at + 1, at + strlen(w), strlen(at + strlen(w)) + 1); }
    /* first: the sentence STARTS with his name (FILLER words before it allowed). Ordinary talk that only mentions "curse word" is not addressed to him. */
    const char *s = heard; char w[260];
    for (int more = 1; more; ) { more = 0; for (char *t = fw, *e; *t; t = e) { while (*t == ' ') t++; e = t; while (*e && *e != ' ') e++; if (e == t) break; snprintf(w, sizeof w, " %.*s ", (int)(e - t), t); if (!strncmp(s, w, strlen(w))) { s += strlen(w) - 1; more = 1; } } }
    f = rows(); while (next_row(f, "CALL", a, sizeof a, NULL, 0)) { words(a, want, sizeof want); if (strlen(want) > 2 && !strncmp(s, want, strlen(want))) { strncat(out, "first ", cap - strlen(out) - 1); break; } } fclose(f);
    if (is_command(raw)) strncat(out, "command ", cap - strlen(out) - 1);
    f = rows();
    while (next_row(f, "PHRASE", a, sizeof a, b, sizeof b)) { words(b, want, sizeof want); if (!strcmp(rest, want)) { strncat(out, a, cap - strlen(out) - 2); strcat(out, " "); break; } }
    fclose(f);
    for (int i = 0; name[0] && lrows("WORD", a, sizeof a, i, b, sizeof b); i++) { words(b, want, sizeof want); if (!strcmp(rest, want)) { strncat(out, a, cap - strlen(out) - 2); strcat(out, " "); break; } }
}
/* does every word of the heard column hold? */
static int holds(const char *column, const char *have) {
    char c[200], w[64]; snprintf(c, sizeof c, "%s", column); int any = 0;
    for (char *t = strtok(c, " "); t; t = strtok(NULL, " ")) { any = 1; snprintf(w, sizeof w, " %s ", t); if (!strstr(have, w)) return 0; }
    return any;
}
/* turn = two or three lines: facts, the name that called, the sentence */
static int read_turn(char *fx, size_t fn, char *name, size_t nn, char *sentence, size_t sn) {
    FILE *f = fopen(TURN, "r"); if (!f) return 0; fx[0] = name[0] = sentence[0] = 0;
    if (fgets(fx, (int)fn, f)) fx[strcspn(fx, "\n")] = 0;
    if (fgets(name, (int)nn, f)) name[strcspn(name, "\n")] = 0;
    size_t k = fread(sentence, 1, sn - 1, f); sentence[k] = 0; fclose(f); return 1;
}
static void row(const char *from, const char *heard, const char *to, const char *act) {
    char fx[256], name[200], state[32], brain[32]; static char sentence[HEARD];
    if (!access(FIRED, F_OK) || !read_turn(fx, sizeof fx, name, sizeof name, sentence, sizeof sentence)) return;   /* a row already won, or nothing was heard */
    derive(state, sizeof state, brain, sizeof brain);
    if (strcmp(state, from) || !holds(heard, fx)) return;
    ledger("state|%s|%s|%s|%s", from, to, heard, act);
    FILE *f = fopen(FIRED, "w"); if (f) { fprintf(f, "%s\n", to); fclose(f); }
    if (!name[0]) snprintf(name, sizeof name, "-");
    SENTENCE = sentence;
    if (learning() && (!strcmp(act, "which") || !strcmp(act, "do") || !strncmp(act, "brain_", 6) || !strcmp(act, "scores") || (!strcmp(act, "answer") && strcmp(brain, "events")))) row_add("N\t%ld", (long)time(NULL));
    if (!strcmp(act, "reward_good")) { reward(1); return; }
    if (!strcmp(act, "reward_bad")) { reward(-1); return; }
    if (!strcmp(act, "why")) { why(0); return; }
    if (!strcmp(act, "scores")) { scores(1); return; }
    if (!strcmp(act, "greet")) fixed_reply(name);
    else if (!strcmp(act, "answer")) { if (strcmp(brain, "events")) ask_model(brain, sentence); else fixed_reply(name); }
    else if (!strcmp(act, "which")) says(brain);
    else if (!strcmp(act, "do")) { do_command(sentence); ledger("state|%s|%s|%s|%s", to, to, "done", act); }   /* a test takes long: the wait of this state starts again now */
    else if (!strncmp(act, "brain_", 6)) {
        const char *b = act + 6; char bin[P], key[40];
        if (strcmp(b, "events") && !model_bin(b, bin, sizeof bin)) { snprintf(key, sizeof key, "missing_%s", b); says(key); }
        else { ledger("brain|%s", b, "", "", ""); says(b); }
    }
}
/* ---- tables and the heard page --------------------------------------------------------------------------------- */
/* the active FSM table: the last `table|name` ledger row. called = the event pages; any other name = tables/<name>.pdl */
static void active_table(char *o, size_t n) {
    char l[1024], f1[32], f2[32]; long t; snprintf(o, n, "called"); FILE *f = fopen(LED, "r"); if (!f) return;
    while (fgets(l, sizeof l, f)) if (sscanf(l, "%ld|%31[^|\n]|%31[^|\n]", &t, f1, f2) == 3 && !strcmp(f1, "table")) snprintf(o, n, "%s", f2);
    fclose(f);
}
/* every `ROW | from | heard | to | action` of a table file; run = try them (the first that holds wins), else print them */
static void table_file(const char *path, const char *state, int run) {
    FILE *f = fopen(path, "r"); if (!f) return; char l[1024];
    while (fgets(l, sizeof l, f)) {
        char *col[5], *s = l; int k = 0; if (strncmp(l, "ROW", 3)) continue;
        while (k < 5) { col[k++] = s; char *bar = strchr(s, '|'); if (!bar) break; *bar = 0; s = bar + 1; }
        if (k < 5) continue;
        for (int i = 1; i < 5; i++) col[i] = trim(col[i]);
        if (!run) printf("%s | %s | %s | %s\n", col[1], col[2], col[3], col[4]);
        else row(strcmp(col[1], "any") ? col[1] : state, col[2], col[3], col[4]);
    }
    fclose(f);
}
static void play(const char *pkg_name, const char *trigger) {
    pid_t pid = fork();
    if (pid == 0) {
        char script[P], pkg[P]; snprintf(script, sizeof script, "%s/&.widgits/events-hq/ops/play_event.sh", HOUSE); snprintf(pkg, sizeof pkg, "%s/events/%s", APP, pkg_name);
        int z = open("/dev/null", O_WRONLY); if (z >= 0) { dup2(z, 1); dup2(z, 2); }
        execlp("bash", "bash", script, pkg, HOUSE, trigger, (char *)NULL); _exit(127);
    }
    if (pid > 0) waitpid(pid, NULL, 0);
}
/* every chat line goes to the heard page (events/heard), whose command is `cursword_op take`; busy or not */
static void heard_page(const char *raw) {
    if (!learning()) return;
    int lk = lock_file("inlock"); char p[P]; snprintf(p, sizeof p, "%s/line", LDIR);
    int fd = open(p, O_WRONLY | O_CREAT | O_TRUNC, 0600); if (fd >= 0) { if (write(fd, raw, strlen(raw)) < 0) perror(p); close(fd); }
    play("heard", "heard");
    if (!access(p, F_OK)) { fprintf(stderr, "cursword_op: the heard page did not take the line\n"); remove(p); }
    if (lk >= 0) close(lk);
}
/* one input through the pages: the page of the current state, then on while the row lands in a THROUGH state */
static void drive(const char *fx, const char *name, const char *sentence) {
    char state[32], brain[32], to[32], a[64];
    FILE *f = fopen(TURN, "w"); if (!f) { perror(TURN); exit(2); } fprintf(f, "%s\n%s\n%s", fx, name, sentence); fclose(f);
    for (int step = 0; step < 6; step++) {
        derive(state, sizeof state, brain, sizeof brain); remove(FIRED);
        char tb[32], path[P]; active_table(tb, sizeof tb);
        if (!step && sentence[0]) { snprintf(path, sizeof path, "%s/brain.pdl", APP); table_file(path, state, 1); }   /* the grand brain's rows first */
        if (access(FIRED, F_OK)) {
            if (strcmp(tb, "called")) { snprintf(path, sizeof path, "%s/tables/%s.pdl", APP, tb); table_file(path, state, 1); }
            else play("called", state);
        }
        if (!(f = fopen(FIRED, "r"))) break;                              /* no row held: stay */
        to[0] = 0; if (fgets(to, sizeof to, f)) to[strcspn(to, "\n")] = 0; fclose(f);
        FILE *r = rows(); int through = 0; while (!through && next_row(r, "THROUGH", a, sizeof a, NULL, 0)) through = !strcmp(a, to); fclose(r);
        if (!through) break;
    }
    remove(FIRED); remove(TURN);
}
/* every row of the pages, as a person reads them */
static void table(void) {
    char tb[32], path[P]; active_table(tb, sizeof tb); printf("table %s\nFROM | heard | TO | action\n", tb);
    snprintf(path, sizeof path, "%s/brain.pdl", APP); table_file(path, "", 0);
    if (strcmp(tb, "called")) { snprintf(path, sizeof path, "%s/tables/%s.pdl", APP, tb); table_file(path, "", 0); return; }
    for (int pg = 1; pg <= 16; pg++) {
        char p[P], l[1024]; snprintf(p, sizeof p, "%s/events/called/event_pkg/pages/page_%d/event.ir.pdl", APP, pg); FILE *f = fopen(p, "r"); if (!f) continue;
        while (fgets(l, sizeof l, f)) {
            const char *keys[4] = { "from=", "heard=", "to=", "action=" }; if (strncmp(l, "NODE", 4) || !strstr(l, "from=")) continue;
            l[strcspn(l, "\r\n")] = 0;
            for (int i = 0; i < 4; i++) { const char *v = strstr(l, keys[i]); if (v) v += strlen(keys[i]); printf("%.*s%s", v ? (int)strcspn(v, "|") : 0, v ? v : "", i < 3 ? " | " : "\n"); }
        }
        fclose(f);
    }
}

int main(int argc, char **argv) {
    if (argc < 2) return 2;
    const char *v = argv[1];
    /* <house>/@.apps/cursword/ops/+x/cursword_op.+x */
    char self[1024]; ssize_t k = readlink("/proc/self/exe", self, sizeof self - 1); if (k <= 0) return 2; self[k] = 0;
    for (int i = 0; i < 3; i++) { char *cut = strrchr(self, '/'); if (!cut) return 2; *cut = 0; }
    snprintf(APP, sizeof APP, "%s", self);
    for (int i = 0; i < 2; i++) { char *cut = strrchr(self, '/'); if (!cut) return 2; *cut = 0; }
    snprintf(HOUSE, sizeof HOUSE, "%.890s", self);
    char data[900]; const char *e = getenv("AVANTASY_DATA"), *h = getenv("HOME");
    if (e && *e) snprintf(data, sizeof data, "%s", e); else snprintf(data, sizeof data, "%s/.local/share/house-listener", h ? h : ".");
    snprintf(DIR_, sizeof DIR_, "%s/cursword", data); mkdir(data, 0700); mkdir(DIR_, 0700);
    snprintf(SAY, sizeof SAY, "%s/say", DIR_); snprintf(LED, sizeof LED, "%s/ledger.txt", DIR_);
    snprintf(TURN, sizeof TURN, "%s/turn", DIR_); snprintf(FIRED, sizeof FIRED, "%s/fired", DIR_);
    snprintf(LDIR, sizeof LDIR, "%s/learn", DIR_); mkdir(LDIR, 0700);

    char state[32], brain[32];
    if (!strcmp(v, "row")) { if (argc != 6) return 2; row(argv[2], argv[3], argv[4], argv[5]); return 0; }   /* under the lock of the hear that runs the page */
    if (!strcmp(v, "table")) { table(); return 0; }
    if (!strcmp(v, "state")) { derive(state, sizeof state, brain, sizeof brain); printf("%s\n", state); return 0; }
    if (!strcmp(v, "take")) {                                             /* only the heard page calls this */
        char p[P]; static char line[HEARD]; snprintf(p, sizeof p, "%s/line", LDIR); FILE *f = fopen(p, "r"); if (!f) return 0;
        size_t n = fread(line, 1, sizeof line - 1, f); line[n] = 0; fclose(f); remove(p); take_line(line); return 0;
    }

    char lk[1100], in[1100]; snprintf(lk, sizeof lk, "%s/lock", DIR_); snprintf(in, sizeof in, "%s/heard", DIR_);
    static char raw[HEARD];
    if (!strcmp(v, "hear")) {                                              /* taken in first: a busy Cursword still learns the line */
        FILE *f = fopen(in, "r"); if (!f) { remove(SAY); return 0; }
        size_t got = fread(raw, 1, sizeof raw - 1, f); raw[got] = 0; fclose(f); remove(in);
        for (size_t i = 0; i < got; i++) if ((unsigned char)raw[i] < 32) raw[i] = ' ';
        heard_page(raw);
    }
    int lfd = open(lk, O_CREAT | O_RDWR | O_CLOEXEC, 0600); if (lfd < 0) return 2;
    if (flock(lfd, LOCK_EX | (strcmp(v, "hear") ? 0 : LOCK_NB))) return 3;   /* a sentence heard while he is busy is not answered */

    if (!strcmp(v, "which")) { remove(SAY); derive(state, sizeof state, brain, sizeof brain); says(brain); return 0; }
    if (!strcmp(v, "use")) {
        if (argc != 3 || (strcmp(argv[2], "events") && strcmp(argv[2], "hai") && strcmp(argv[2], "haiku"))) { fprintf(stderr, "usage: cursword_op use events|hai|haiku\n"); return 2; }
        remove(SAY); char bin[P], key[40];
        if (strcmp(argv[2], "events") && !model_bin(argv[2], bin, sizeof bin)) { snprintf(key, sizeof key, "missing_%s", argv[2]); says(key); return 2; }
        ledger("brain|%s", argv[2], "", "", ""); says(argv[2]); return 0;
    }
    if (!strcmp(v, "good") || !strcmp(v, "no")) { remove(SAY); reward(v[0] == 'g' ? 1 : -1); return 0; }
    if (!strcmp(v, "why")) { remove(SAY); why(1); return 0; }
    if (!strcmp(v, "scores")) { scores(0); return 0; }
    if (!strcmp(v, "bench")) return argc == 4 ? bench(argv[2], argv[3]) : 2;
    if (!strcmp(v, "weights")) { weights(); return 0; }
    if (!strcmp(v, "replay")) { char p[P]; snprintf(p, sizeof p, "%s/lstm.w", LDIR); remove(p); weights(); return 0; }   /* drop the one cache, compute all again */
    if (!strcmp(v, "use-table")) {
        char p[P]; if (argc != 3 || !plain_name(argv[2])) return 2;
        snprintf(p, sizeof p, "%s/tables/%s.pdl", APP, argv[2]);
        if (strcmp(argv[2], "called") && access(p, R_OK)) { fprintf(stderr, "cursword_op: no %s\n", p); return 2; }
        ledger("table|%s", argv[2], "", "", ""); ledger("state|%s|%s|%s|%s", "any", "idle", "table", "-"); return 0;
    }
    if (!strcmp(v, "confirm")) return argc == 3 ? confirm(argv[2]) : 2;
    if (!strcmp(v, "spoken")) { remove(SAY); drive(" anything spoken ", "", ""); return 0; }
    if (strcmp(v, "hear")) return 2;
    remove(SAY);                                                          /* never leave an old reply to be spoken twice */
    static char fx[256], name[200];
    if (!raw[0]) return 0;
    facts(raw, fx, sizeof fx, name, sizeof name);
    drive(fx, name, raw);
    return 0;
}
