/* req_log_op - the log of REAL requests (JB typed 2026-12-28; design: ATTRITION-STRATEGY.md "Logging real requests"). NOT tool_log_op: that one takes only harness-made rows, never words of the owner.
 * Usage: req_log_op [--dir D] on | off | add <who> <words> <hand_pick> <score> <acted> <shadow_pick> | out <id> <right_job> <judged_by> | count | forget | --describe
 *   D default: $HOME/.local/share/house-listener/requests (made 700; files 600). D inside a git work tree is REFUSED (the log is never in a repo).
 *   OFF by default: D/switch.on absent = off, and `add` then writes nothing (exit 1). `off` removes the switch and keeps the rows. `forget` removes the rows AND the switch.
 *   Rows in D/requests.txt:  REQ|time|id|who|words|hand_pick|score|acted|shadow_pick      OUT|time|id|right_job|judged_by
 *     Luna hook (luna.sh): hand_pick + score = the hand router's top job, acted=0 (it only shadows); shadow_pick = what Luna actually picked, `luna.work` / `luna.run.NAME` / `luna.do.X`.
 *     who = owner|agent; acted = 0|1; picks are job ids [A-Za-z0-9._-] or `-`; score is a number or `-`; judged_by = owner|harness. `out` needs an id already logged.
 *   Capped at 2000 rows on disk (REQ and OUT together), oldest dropped, after every write.
 *   REFUSED words (exit 2, nothing written, the reason names the rule and never repeats the words): empty, over 200 bytes, bar / newline / control byte, e-mail (any '@', or spoken "at x dot com"),
 *     long digit run (7+ digits, spaces and -.() between them ignored; or 5+ spoken number words in a row), secret words (list below), a long mixed letter-digit string, home paths (~, $HOME, /home, /Users, xyzfs).
 *     This filter will miss things; JB reads rows before any are used to train. Never sent anywhere: this op has no network code.
 *   count prints only numbers (on/off, rows), never words.
 * Exit 0 ok, 1 switched off (add), 2 usage / refusal. */
#define _GNU_SOURCE
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define CAP 2000
#define MAXW 200
#define PL (PATH_MAX + 64)

static char dir[PATH_MAX], logp[PL], swp[PL], tmpp[PL], lockp[PL];

static int refuse(const char *why) { fprintf(stderr, "req_log_op: refused: %s\n", why); return 2; }

static const char *SECRET[] = { "password", "passwords", "passwd", "passcode", "passphrase", "pass word", "pass phrase", "pass code", "key", "keys", "apikey", "token", "tokens", "secret", "secrets",
    "credential", "credentials", "pin", "otp", "cvv", "ssn", "login", "log in", "recovery code", "recovery codes", "social security", "credit card", "card number", NULL };
static const char *NUMW[] = { "zero", "oh", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine", NULL };

/* phrase present with a non-alphanumeric (or the end) on both sides */
static int has_phrase(const char *s, const char *p) {
    size_t n = strlen(p);
    for (const char *q = s; (q = strcasestr(q, p)); q++)
        if ((q == s || !isalnum((unsigned char)q[-1])) && !isalnum((unsigned char)q[n])) return 1;
    return 0;
}

static const char *bad_words(const char *s) {
    size_t n = strlen(s);
    if (!n || strspn(s, " ") == n) return "empty";
    if (n > MAXW) return "over 200 characters";
    for (const unsigned char *c = (const unsigned char *)s; *c; c++) {
        if (*c == '|') return "bar";
        if (*c < 32 || *c == 127) return "newline or control character";
    }
    if (strchr(s, '@')) return "e-mail address";
    if (has_phrase(s, "at") && has_phrase(s, "dot") && (has_phrase(s, "com") || has_phrase(s, "org") || has_phrase(s, "net") || has_phrase(s, "edu"))) return "spoken e-mail address";
    int digits = 0;
    for (const char *c = s; *c; c++) {
        if (isdigit((unsigned char)*c)) { if (++digits >= 7) return "long digit run"; }
        else if (!strchr(" -.()+,", *c)) digits = 0;
    }
    for (int i = 0; SECRET[i]; i++) if (has_phrase(s, SECRET[i])) return "secret word";
    if (strchr(s, '~') || strcasestr(s, "$HOME") || strcasestr(s, "/home") || strcasestr(s, "/users") || strcasestr(s, "\\users") || strcasestr(s, "xyzfs")) return "home path";
    char copy[MAXW + 1];
    snprintf(copy, sizeof copy, "%s", s);
    int run = 0;
    for (char *t = strtok(copy, " ,.-!?"); t; t = strtok(NULL, " ,.-!?")) {
        int num = 0, al = 0, dg = 0;
        for (int i = 0; NUMW[i]; i++) if (!strcasecmp(t, NUMW[i])) num = 1;
        run = num ? run + 1 : 0;
        if (run >= 5) return "long spoken digit run";
        for (const char *c = t; *c; c++) { if (isalpha((unsigned char)*c)) al = 1; if (isdigit((unsigned char)*c)) dg = 1; }
        if (strlen(t) >= 16 && al && dg) return "long mixed letter-digit string";
    }
    return NULL;
}

/* job ids and names: short, no spaces, so free text cannot ride in a pick field */
static int good_id(const char *s) {
    size_t n = strlen(s);
    if (!n || n > 64) return 0;
    for (; *s; s++) if (!isalnum((unsigned char)*s) && !strchr("._-", *s)) return 0;
    return 1;
}

static int mkdirs(const char *p) {
    char b[PATH_MAX];
    snprintf(b, sizeof b, "%s", p);
    for (char *s = b + 1; *s; s++) if (*s == '/') { *s = 0; if (mkdir(b, 0700) && errno != EEXIST) return -1; *s = '/'; }
    return (mkdir(b, 0700) && errno != EEXIST) ? -1 : 0;
}

/* is p, or any folder above it, a git work tree? */
static int in_repo(const char *p) {
    char b[PATH_MAX], g[PL];
    snprintf(b, sizeof b, "%s", p);
    for (;;) {
        snprintf(g, sizeof g, "%s/.git", b);
        if (!access(g, F_OK)) return 1;
        char *sl = strrchr(b, '/');
        if (!sl || sl == b) return 0;
        *sl = 0;
    }
}

/* make the folder, refuse a repo, force 700, take the lock */
static int open_dir(void) {
    char real[PATH_MAX];
    if (mkdirs(dir) || !realpath(dir, real)) return refuse("cannot make the log folder");
    if (in_repo(real)) return refuse("the log folder is inside a git work tree");
    if (chmod(real, 0700)) return refuse("cannot set the folder to 700");
    int fd = open(lockp, O_CREAT | O_RDWR | O_CLOEXEC | O_NOFOLLOW, 0600);
    if (fd < 0 || flock(fd, LOCK_EX)) return refuse("cannot lock the log folder");
    return 0;
}

static long count_rows(const char *kind) {
    FILE *f = fopen(logp, "r");
    if (!f) return 0;
    char ln[1024];
    long n = 0;
    size_t k = kind ? strlen(kind) : 0;
    while (fgets(ln, sizeof ln, f)) if (!kind || !strncmp(ln, kind, k)) n++;
    fclose(f);
    return n;
}

static int has_id(const char *id) {
    FILE *f = fopen(logp, "r");
    if (!f) return 0;
    char ln[1024];
    int found = 0;
    size_t n = strlen(id);
    while (!found && fgets(ln, sizeof ln, f)) {
        if (strncmp(ln, "REQ|", 4)) continue;
        char *p = strchr(ln + 4, '|');
        if (p && !strncmp(p + 1, id, n) && p[1 + n] == '|') found = 1;
    }
    fclose(f);
    return found;
}

/* append one row, then keep only the last CAP rows */
static int append_row(const char *row) {
    int fd = open(logp, O_WRONLY | O_APPEND | O_CREAT | O_NOFOLLOW, 0600);
    if (fd < 0) return refuse("cannot open the log");
    size_t n = strlen(row);
    int bad = fchmod(fd, 0600) || write(fd, row, n) != (ssize_t)n;
    if (close(fd) || bad) return refuse("cannot write the log");
    long drop = count_rows(NULL) - CAP;
    if (drop <= 0) return 0;
    FILE *in = fopen(logp, "r");
    unlink(tmpp);
    int tfd = open(tmpp, O_WRONLY | O_CREAT | O_EXCL, 0600);
    FILE *o = tfd < 0 ? NULL : fdopen(tfd, "w");
    if (!in || !o) { if (in) fclose(in); if (o) fclose(o); return refuse("cannot trim the log"); }
    char ln[1024];
    long i = 0;
    while (fgets(ln, sizeof ln, in)) if (i++ >= drop) fputs(ln, o);
    fclose(in);
    if (fclose(o) || rename(tmpp, logp)) return refuse("cannot trim the log");
    return 0;
}

int main(int argc, char **argv) {
    umask(077);
    int a = 1;
    if (argc == 2 && !strcmp(argv[1], "--describe")) {
        puts("req_log_op: IN [--dir D] on|off|add who words hand_pick score acted shadow_pick|out id right_job judged_by|count|forget | OUT D/requests.txt REQ and OUT rows (600, folder 700, cap 2000), OFF unless D/switch.on | exit 0 ok, 1 off, 2 refusal");
        return 0;
    }
    if (argc > 2 && !strcmp(argv[1], "--dir")) { snprintf(dir, sizeof dir, "%s", argv[2]); a = 3; }
    else {
        const char *h = getenv("HOME");
        if (!h || h[0] != '/') return refuse("HOME is not set");
        snprintf(dir, sizeof dir, "%s/.local/share/house-listener/requests", h);
    }
    if (dir[0] != '/') return refuse("the log folder must be an absolute path");
    if (a >= argc) return refuse("usage: req_log_op [--dir D] on|off|add|out|count|forget");
    snprintf(logp, sizeof logp, "%s/requests.txt", dir);
    snprintf(swp, sizeof swp, "%s/switch.on", dir);
    snprintf(tmpp, sizeof tmpp, "%s/requests.tmp", dir);
    snprintf(lockp, sizeof lockp, "%s/lock", dir);
    const char *cmd = argv[a++];
    int n = argc - a;
    char **v = argv + a;
    int rc;

    if (!strcmp(cmd, "on") && !n) {
        if ((rc = open_dir())) return rc;
        int fd = open(swp, O_WRONLY | O_CREAT | O_NOFOLLOW, 0600);
        if (fd < 0) return refuse("cannot write the switch");
        close(fd);
        puts("ON");
        return 0;
    }
    if (!strcmp(cmd, "off") && !n) {
        if (unlink(swp) && errno != ENOENT) return refuse("cannot remove the switch");
        puts("OFF");
        return 0;
    }
    if (!strcmp(cmd, "forget") && !n) {
        if (!access(dir, F_OK) && (rc = open_dir())) return rc;   /* wait for an add in flight, so it cannot bring a row back */
        const char *f[] = { swp, logp, tmpp, NULL };
        for (int i = 0; f[i]; i++) if (unlink(f[i]) && errno != ENOENT) return refuse("cannot delete a log file");
        puts("FORGOTTEN");
        return 0;
    }
    if (!strcmp(cmd, "count") && !n) {
        printf("SWITCH|%s\nREQ|%ld\nOUT|%ld\n", access(swp, F_OK) ? "off" : "on", count_rows("REQ|"), count_rows("OUT|"));
        return 0;
    }
    if (!strcmp(cmd, "add") && n == 6) {
        if (access(swp, F_OK)) { puts("OFF"); return 1; }
        const char *who = v[0], *words = v[1], *hand = v[2], *score = v[3], *acted = v[4], *shadow = v[5];
        if (strcmp(who, "owner") && strcmp(who, "agent")) return refuse("who is owner or agent");
        const char *why = bad_words(words);
        if (why) return refuse(why);
        if (!good_id(hand) || !good_id(shadow)) return refuse("a pick is a job id or -");
        if (strcmp(score, "-")) { char *e; strtod(score, &e); if (e == score || *e || strlen(score) > 16) return refuse("score is a number or -"); }
        if (strcmp(acted, "0") && strcmp(acted, "1")) return refuse("acted is 0 or 1");
        if ((rc = open_dir())) return rc;
        if (access(swp, F_OK)) { puts("OFF"); return 1; }   /* switched off while we waited for the lock */
        char id[64], row[800];
        struct timespec ts;
        clock_gettime(CLOCK_REALTIME, &ts);
        snprintf(id, sizeof id, "r%ld%03ld-%d", (long)ts.tv_sec, ts.tv_nsec / 1000000, (int)getpid());
        snprintf(row, sizeof row, "REQ|%ld|%s|%s|%s|%s|%s|%s|%s\n", (long)ts.tv_sec, id, who, words, hand, score, acted, shadow);
        if ((rc = append_row(row))) return rc;
        printf("ID|%s\n", id);
        return 0;
    }
    if (!strcmp(cmd, "out") && n == 3) {
        if (!good_id(v[0]) || !good_id(v[1])) return refuse("id and right_job are ids or -");
        if (strcmp(v[2], "owner") && strcmp(v[2], "harness")) return refuse("judged_by is owner or harness");
        if (access(logp, F_OK)) return refuse("no such id");
        if ((rc = open_dir())) return rc;
        if (!has_id(v[0])) return refuse("no such id");
        char row[256];
        snprintf(row, sizeof row, "OUT|%ld|%s|%s|%s\n", (long)time(NULL), v[0], v[1], v[2]);
        return append_row(row);
    }
    return refuse("usage: req_log_op [--dir D] on|off|add|out|count|forget");
}
