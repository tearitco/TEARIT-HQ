/* cursword_op: Cursword as a finite state machine whose transitions are the commands of his event pages (events/called, one page per state).
 *   cursword_op hear              a sentence is waiting in <data>/cursword/heard: run the page of the current state (and of THROUGH states after it)
 *   cursword_op spoken            the listener finished playing the reply: the same, with the input "spoken"
 *   cursword_op row <from> <heard> <to> <do>   ONE transition row; only the event pages call this. The first row of a page that holds wins.
 *   cursword_op use events|hai|haiku           switch the brain by hand
 *   cursword_op which | state | table          which brain; the current state; every row as FROM | heard | TO | action
 * <data> = $AVANTASY_DATA or ~/.local/share/house-listener (as before).
 * out: <data>/cursword/say = what to speak, absent = silence. <data>/cursword/ledger.txt is append-only; state and brain are DERIVED from it:
 *      epoch|state|from|to|heard-column|action   epoch|brain|name   epoch|called|name|reply (a fixed reply)   epoch|model|name|chars-or-fail
 * What was heard is never kept: the file is removed when read, the working copy (turn) is removed when the call ends, a model's reply is not logged.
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
static void fixed_reply(const char *name) {
    static char reply[64][200]; char a[200]; int nr = 0; long calls = 0; char l[1024];
    FILE *f = rows(); while (nr < 64 && next_row(f, "REPLY", a, sizeof a, NULL, 0)) strcpy(reply[nr++], a); fclose(f);
    if (!nr) return;
    if ((f = fopen(LED, "r"))) { while (fgets(l, sizeof l, f)) { char *bar = strchr(l, '|'); if (bar && !strncmp(bar, "|called|", 8)) calls++; }   /* the reply rows, not the state rows that name the state "called" */ fclose(f); }
    const char *r = reply[calls % nr]; ledger("called|%s|%s", name, r, "", ""); say(r);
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
    f = rows();
    while (next_row(f, "PHRASE", a, sizeof a, b, sizeof b)) { words(b, want, sizeof want); if (!strcmp(rest, want)) { strncat(out, a, cap - strlen(out) - 2); strcat(out, " "); break; } }
    fclose(f);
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
    if (!strcmp(act, "greet")) fixed_reply(name);
    else if (!strcmp(act, "answer")) { if (strcmp(brain, "events")) ask_model(brain, sentence); else fixed_reply(name); }
    else if (!strcmp(act, "which")) says(brain);
    else if (!strncmp(act, "brain_", 6)) {
        const char *b = act + 6; char bin[P], key[40];
        if (strcmp(b, "events") && !model_bin(b, bin, sizeof bin)) { snprintf(key, sizeof key, "missing_%s", b); says(key); }
        else { ledger("brain|%s", b, "", "", ""); says(b); }
    }
}
/* one input through the pages: the page of the current state, then on while the row lands in a THROUGH state */
static void drive(const char *fx, const char *name, const char *sentence) {
    char state[32], brain[32], to[32], a[64];
    FILE *f = fopen(TURN, "w"); if (!f) { perror(TURN); exit(2); } fprintf(f, "%s\n%s\n%s", fx, name, sentence); fclose(f);
    for (int step = 0; step < 6; step++) {
        derive(state, sizeof state, brain, sizeof brain); remove(FIRED);
        pid_t pid = fork();
        if (pid == 0) {
            char play[P], pkg[P]; snprintf(play, sizeof play, "%s/&.widgits/events-hq/ops/play_event.sh", HOUSE); snprintf(pkg, sizeof pkg, "%s/events/called", APP);
            int z = open("/dev/null", O_WRONLY); if (z >= 0) { dup2(z, 1); dup2(z, 2); }
            execlp("bash", "bash", play, pkg, HOUSE, state, (char *)NULL); _exit(127);
        }
        int st; if (pid < 0 || waitpid(pid, &st, 0) < 0) break;
        if (!(f = fopen(FIRED, "r"))) break;                              /* no row held: stay */
        to[0] = 0; if (fgets(to, sizeof to, f)) to[strcspn(to, "\n")] = 0; fclose(f);
        FILE *r = rows(); int through = 0; while (!through && next_row(r, "THROUGH", a, sizeof a, NULL, 0)) through = !strcmp(a, to); fclose(r);
        if (!through) break;
    }
    remove(FIRED); remove(TURN);
}
/* every row of the pages, as a person reads them */
static void table(void) {
    printf("FROM | heard | TO | action\n");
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

    char state[32], brain[32];
    if (!strcmp(v, "row")) { if (argc != 6) return 2; row(argv[2], argv[3], argv[4], argv[5]); return 0; }   /* under the lock of the hear that runs the page */
    if (!strcmp(v, "table")) { table(); return 0; }
    if (!strcmp(v, "state")) { derive(state, sizeof state, brain, sizeof brain); printf("%s\n", state); return 0; }

    char lk[1100], in[1100]; snprintf(lk, sizeof lk, "%s/lock", DIR_); snprintf(in, sizeof in, "%s/heard", DIR_);
    int lfd = open(lk, O_CREAT | O_RDWR | O_CLOEXEC, 0600); if (lfd < 0) return 2;
    if (flock(lfd, LOCK_EX | (strcmp(v, "hear") ? 0 : LOCK_NB))) { remove(in); return 3; }   /* a sentence heard while he is busy is dropped */

    if (!strcmp(v, "which")) { remove(SAY); derive(state, sizeof state, brain, sizeof brain); says(brain); return 0; }
    if (!strcmp(v, "use")) {
        if (argc != 3 || (strcmp(argv[2], "events") && strcmp(argv[2], "hai") && strcmp(argv[2], "haiku"))) { fprintf(stderr, "usage: cursword_op use events|hai|haiku\n"); return 2; }
        remove(SAY); char bin[P], key[40];
        if (strcmp(argv[2], "events") && !model_bin(argv[2], bin, sizeof bin)) { snprintf(key, sizeof key, "missing_%s", argv[2]); says(key); return 2; }
        ledger("brain|%s", argv[2], "", "", ""); says(argv[2]); return 0;
    }
    if (!strcmp(v, "spoken")) { remove(SAY); drive(" anything spoken ", "", ""); return 0; }
    if (strcmp(v, "hear")) return 2;
    remove(SAY);                                                          /* never leave an old reply to be spoken twice */
    static char raw[HEARD], fx[256], name[200];
    FILE *f = fopen(in, "r"); if (!f) return 0;
    size_t got = fread(raw, 1, sizeof raw - 1, f); raw[got] = 0; fclose(f); remove(in);
    for (size_t i = 0; i < got; i++) if ((unsigned char)raw[i] < 32) raw[i] = ' ';
    facts(raw, fx, sizeof fx, name, sizeof name);
    drive(fx, name, raw);
    return 0;
}
