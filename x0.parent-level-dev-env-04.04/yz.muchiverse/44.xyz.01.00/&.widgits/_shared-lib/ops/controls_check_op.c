/* controls_check_op - the CONTROLS CHECKLIST auditor (2026-12-22; skill controls-checklist). Drafted by a free worker (opencode hy4-flash, one of three drafts that all passed cc_judge), read line by line and installed by claude.
 * Data: controls.pdl rows `CHECK | id | group | what | how | expect | case`; evidence.txt rows `EVID | unix | id | PASS|FAIL|BLOCKED | actor | note | artifact` (append-only; the LAST row of an id is its status; no row = UNKNOWN).
 * Usage: controls_check_op <controls.pdl> <evidence.txt> report [group] | next [group] | gate <group>... | evidence <id> <PASS|FAIL|BLOCKED> <actor> <note> [artifact]
 *        controls_check_op <controls.pdl> lint
 * Exit 0 ok, 1 a gate or lint failed, 2 usage or bad argument (ERR on stderr). Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/controls_check_op.+x ops/controls_check_op.c */
#include <ctype.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MAX_LINE 1000
#define READ_BUF (MAX_LINE + 4)
#define MAX_CHECKS 500
#define MAX_EVID 5000
#define FIELD_LEN 1004
#define ID_LEN 41
#define GROUP_LEN 21

typedef enum { ST_UNKNOWN = 0, ST_PASS, ST_FAIL, ST_BLOCKED } Status;

typedef struct {
    char id[ID_LEN];
    char group[GROUP_LEN];
    char what[FIELD_LEN];
    char how[FIELD_LEN];
    char expect[FIELD_LEN];
    char case_name[FIELD_LEN];
    Status status;
} Check;

static Check checks[MAX_CHECKS];
static int nchecks;
static char groups[MAX_CHECKS][GROUP_LEN];
static int ngroups;

static void errf(const char *fmt, ...) {
    va_list ap;
    fputs("ERR ", stderr);
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
}

static char *trim(char *s) {
    while (*s && isspace((unsigned char)*s)) s++;
    size_t n = strlen(s);
    while (n > 0 && isspace((unsigned char)s[n - 1])) s[--n] = '\0';
    return s;
}

static int blank_str(const char *s) {
    while (*s && isspace((unsigned char)*s)) s++;
    return *s == '\0';
}

static int valid_name(const char *s, size_t maxlen) {
    size_t n = strlen(s);
    if (n < 1 || n > maxlen) return 0;
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
              c == '.' || c == '_' || c == '-')) {
            return 0;
        }
    }
    return 1;
}

static int split_fields(char *line, char *fields[], int cap) {
    int n = 0;
    char *p = trim(line);
    for (;;) {
        if (n >= cap) return cap + 1;
        char *bar = strchr(p, '|');
        if (bar) *bar = '\0';
        fields[n++] = trim(p);
        if (!bar) break;
        p = bar + 1;
    }
    return n;
}

static int read_line(FILE *f, char buf[READ_BUF], int *lineno) {
    if (!fgets(buf, READ_BUF, f)) return ferror(f) ? -1 : 0;
    size_t len = strlen(buf);
    if (len > 0 && buf[len - 1] == '\n') buf[--len] = '\0';
    if (len > MAX_LINE) return -1;
    (*lineno)++;
    return 1;
}

static int add_group(const char *name) {
    for (int i = 0; i < ngroups; i++) {
        if (strcmp(groups[i], name) == 0) return i;
    }
    snprintf(groups[ngroups], GROUP_LEN, "%s", name);
    return ngroups++;
}

static int find_group(const char *name) {
    for (int i = 0; i < ngroups; i++) {
        if (strcmp(groups[i], name) == 0) return i;
    }
    return -1;
}

static int find_check(const char *id) {
    for (int i = 0; i < nchecks; i++) {
        if (strcmp(checks[i].id, id) == 0) return i;
    }
    return -1;
}

static const char *status_str(Status s) {
    switch (s) {
        case ST_PASS: return "PASS";
        case ST_FAIL: return "FAIL";
        case ST_BLOCKED: return "BLOCKED";
        default: return "UNKNOWN";
    }
}

static Status parse_verdict(const char *s) {
    if (strcmp(s, "PASS") == 0) return ST_PASS;
    if (strcmp(s, "FAIL") == 0) return ST_FAIL;
    if (strcmp(s, "BLOCKED") == 0) return ST_BLOCKED;
    return ST_UNKNOWN;
}

static int verdict_ok(const char *s) {
    return strcmp(s, "PASS") == 0 || strcmp(s, "FAIL") == 0 || strcmp(s, "BLOCKED") == 0;
}

static int load_controls(const char *path, int lint_mode, int *fail_line, char *why, size_t whyn) {
    FILE *f = fopen(path, "r");
    if (!f) {
        snprintf(why, whyn, "cannot open controls file");
        return 2;
    }
    char buf[READ_BUF];
    int lineno = 0;
    int rc;
    while ((rc = read_line(f, buf, &lineno)) == 1) {
        char *t = trim(buf);
        if (*t == '\0' || *t == '#') continue;
        char *fields[8];
        if (split_fields(t, fields, 8) != 7) {
            *fail_line = lineno;
            snprintf(why, whyn, "expected 7 fields");
            fclose(f);
            return 1;
        }
        if (strcmp(fields[0], "CHECK") != 0) {
            *fail_line = lineno;
            snprintf(why, whyn, "invalid row kind");
            fclose(f);
            return 1;
        }
        if (!valid_name(fields[1], ID_LEN - 1)) {
            *fail_line = lineno;
            snprintf(why, whyn, "invalid id");
            fclose(f);
            return 1;
        }
        if (!valid_name(fields[2], GROUP_LEN - 1)) {
            *fail_line = lineno;
            snprintf(why, whyn, "invalid group");
            fclose(f);
            return 1;
        }
        if (find_check(fields[1]) >= 0) {
            *fail_line = lineno;
            snprintf(why, whyn, "duplicate id");
            fclose(f);
            return 1;
        }
        if (nchecks >= MAX_CHECKS) {
            snprintf(why, whyn, "too many checks (limit %d)", MAX_CHECKS);
            fclose(f);
            return 2;
        }
        Check *c = &checks[nchecks++];
        memset(c, 0, sizeof(*c));
        snprintf(c->id, sizeof(c->id), "%s", fields[1]);
        snprintf(c->group, sizeof(c->group), "%s", fields[2]);
        snprintf(c->what, sizeof(c->what), "%s", fields[3]);
        snprintf(c->how, sizeof(c->how), "%s", fields[4]);
        snprintf(c->expect, sizeof(c->expect), "%s", fields[5]);
        snprintf(c->case_name, sizeof(c->case_name), "%s", fields[6]);
        c->status = ST_UNKNOWN;
        add_group(c->group);
    }
    fclose(f);
    if (rc < 0) {
        snprintf(why, whyn, "line exceeds %d chars", MAX_LINE);
        return 2;
    }
    if (lint_mode && nchecks == 0) {
        *fail_line = lineno > 0 ? lineno : 1;
        snprintf(why, whyn, "no checks");
        return 1;
    }
    return 0;
}

static int load_controls_strict(const char *path) {
    int line = 0;
    char why[256];
    int res = load_controls(path, 0, &line, why, sizeof(why));
    if (res == 1) {
        errf("line %d: %s", line, why);
        return -1;
    }
    if (res == 2) {
        errf("%s", why);
        return -1;
    }
    return 0;
}

static int count_evidence_rows(const char *path, long *count) {
    FILE *f = fopen(path, "r");
    if (!f) {
        if (errno == ENOENT) {
            *count = 0;
            return 0;
        }
        errf("cannot open evidence file");
        return -1;
    }
    char buf[READ_BUF];
    int lineno = 0;
    int rc;
    long rows = 0;
    while ((rc = read_line(f, buf, &lineno)) == 1) {
        char *t = trim(buf);
        if (*t == '\0' || *t == '#') continue;
        rows++;
    }
    fclose(f);
    if (rc < 0) {
        errf("line exceeds %d chars", MAX_LINE);
        return -1;
    }
    *count = rows;
    return 0;
}

static int load_evidence(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) {
        if (errno == ENOENT) return 0;
        errf("cannot open evidence file");
        return -1;
    }
    char buf[READ_BUF];
    int lineno = 0;
    int rc;
    long rows = 0;
    while ((rc = read_line(f, buf, &lineno)) == 1) {
        char *t = trim(buf);
        if (*t == '\0' || *t == '#') continue;
        rows++;
        if (rows > MAX_EVID) {
            fclose(f);
            errf("too many evidence rows (limit %d)", MAX_EVID);
            return -1;
        }
        char *fields[8];
        if (split_fields(t, fields, 8) != 7) continue;
        if (strcmp(fields[0], "EVID") != 0) continue;
        if (!verdict_ok(fields[3])) continue;
        int ci = find_check(fields[2]);
        if (ci >= 0) checks[ci].status = parse_verdict(fields[3]);
    }
    fclose(f);
    if (rc < 0) {
        errf("line exceeds %d chars", MAX_LINE);
        return -1;
    }
    return 0;
}

static int has_bad_char(const char *s) {
    return strchr(s, '|') != NULL || strchr(s, '\n') != NULL || strchr(s, '\r') != NULL;
}

static int cmd_lint(const char *path) {
    int line = 0;
    char why[256];
    int res = load_controls(path, 1, &line, why, sizeof(why));
    if (res == 1) {
        printf("LINT FAIL line %d %s\n", line, why);
        return 1;
    }
    if (res == 2) {
        errf("%s", why);
        return 2;
    }
    printf("LINT OK checks=%d groups=%d\n", nchecks, ngroups);
    return 0;
}

static int cmd_report(const char *pdl, const char *ev, int argc, char **argv) {
    if (argc != 4 && argc != 5) {
        errf("usage: report [group]");
        return 2;
    }
    if (load_controls_strict(pdl) < 0) return 2;
    if (load_evidence(ev) < 0) return 2;
    int show[MAX_CHECKS];
    int nshow = 0;
    if (argc == 5) {
        int gi = find_group(argv[4]);
        if (gi < 0) {
            errf("unknown group %s", argv[4]);
            return 2;
        }
        show[nshow++] = gi;
    } else {
        for (int g = 0; g < ngroups; g++) show[nshow++] = g;
    }
    int tt = 0, tp = 0, tf = 0, tb = 0, tu = 0;
    for (int s = 0; s < nshow; s++) {
        int gi = show[s];
        int t = 0, p = 0, f = 0, b = 0, u = 0;
        for (int i = 0; i < nchecks; i++) {
            if (strcmp(checks[i].group, groups[gi]) != 0) continue;
            t++;
            switch (checks[i].status) {
                case ST_PASS: p++; break;
                case ST_FAIL: f++; break;
                case ST_BLOCKED: b++; break;
                default: u++; break;
            }
        }
        printf("GROUP %s total=%d pass=%d fail=%d blocked=%d unknown=%d\n",
               groups[gi], t, p, f, b, u);
        for (int i = 0; i < nchecks; i++) {
            if (strcmp(checks[i].group, groups[gi]) == 0) {
                printf("  %s %s\n", status_str(checks[i].status), checks[i].id);
            }
        }
        tt += t; tp += p; tf += f; tb += b; tu += u;
    }
    printf("TOTAL total=%d pass=%d fail=%d blocked=%d unknown=%d\n", tt, tp, tf, tb, tu);
    return 0;
}

static int cmd_next(const char *pdl, const char *ev, int argc, char **argv) {
    if (argc != 4 && argc != 5) {
        errf("usage: next [group]");
        return 2;
    }
    if (load_controls_strict(pdl) < 0) return 2;
    if (load_evidence(ev) < 0) return 2;
    int gi = -1;
    if (argc == 5) {
        gi = find_group(argv[4]);
        if (gi < 0) {
            errf("unknown group %s", argv[4]);
            return 2;
        }
    }
    static const Status order[3] = { ST_FAIL, ST_UNKNOWN, ST_BLOCKED };
    for (int k = 0; k < 3; k++) {
        for (int i = 0; i < nchecks; i++) {
            if (gi >= 0 && strcmp(checks[i].group, groups[gi]) != 0) continue;
            if (checks[i].status != order[k]) continue;
            printf("%s %s | %s\n", status_str(checks[i].status), checks[i].id, checks[i].how);
        }
    }
    return 0;
}

static int cmd_gate(const char *pdl, const char *ev, int argc, char **argv) {
    if (argc < 5) {
        errf("usage: gate <group>...");
        return 2;
    }
    if (load_controls_strict(pdl) < 0) return 2;
    if (load_evidence(ev) < 0) return 2;
    int ng = argc - 4;
    for (int k = 0; k < ng; k++) {
        if (find_group(argv[4 + k]) < 0) {
            errf("unknown group %s", argv[4 + k]);
            return 2;
        }
    }
    int fail_idx[MAX_CHECKS];
    int nf = 0;
    for (int i = 0; i < nchecks; i++) {
        int in_group = 0;
        for (int k = 0; k < ng; k++) {
            if (strcmp(checks[i].group, argv[4 + k]) == 0) {
                in_group = 1;
                break;
            }
        }
        if (in_group && checks[i].status != ST_PASS) fail_idx[nf++] = i;
    }
    if (nf == 0) {
        fputs("GATE OK", stdout);
        for (int k = 0; k < ng; k++) printf(" %s", argv[4 + k]);
        fputc('\n', stdout);
        return 0;
    }
    for (int k = 0; k < nf; k++) {
        int i = fail_idx[k];
        printf("GATE FAIL %s %s\n", checks[i].id, status_str(checks[i].status));
    }
    printf("GATE FAIL total=%d\n", nf);
    return 1;
}

static int cmd_evidence(const char *pdl, const char *ev, int argc, char **argv) {
    if (argc != 8 && argc != 9) {
        errf("usage: evidence <id> <verdict> <actor> <note> [artifact]");
        return 2;
    }
    if (load_controls_strict(pdl) < 0) return 2;
    const char *id = argv[4];
    const char *verdict = argv[5];
    const char *actor = argv[6];
    const char *note = argv[7];
    const char *artifact = (argc == 9) ? argv[8] : "-";
    if (find_check(id) < 0) {
        errf("unknown id %s", id);
        return 2;
    }
    if (!verdict_ok(verdict)) {
        errf("invalid verdict");
        return 2;
    }
    if (has_bad_char(actor) || has_bad_char(note) || has_bad_char(artifact)) {
        errf("invalid character '|' or newline");
        return 2;
    }
    if (blank_str(actor)) {
        errf("empty actor");
        return 2;
    }
    if (blank_str(note)) {
        errf("empty note");
        return 2;
    }
    if (strlen(note) > 200) {
        errf("note longer than 200 chars");
        return 2;
    }
    long rows = 0;
    if (count_evidence_rows(ev, &rows) < 0) return 2;
    if (rows >= MAX_EVID) {
        errf("too many evidence rows (limit %d)", MAX_EVID);
        return 2;
    }
    if (strlen(id) + strlen(verdict) + strlen(actor) + strlen(note) +
        strlen(artifact) + 64 > MAX_LINE) {
        errf("evidence row exceeds %d chars", MAX_LINE);
        return 2;
    }
    FILE *f = fopen(ev, "a");
    if (!f) {
        errf("cannot open evidence file");
        return 2;
    }
    int wrote = fprintf(f, "EVID | %lld | %s | %s | %s | %s | %s\n",
                        (long long)time(NULL), id, verdict, actor, note, artifact);
    if (wrote < 0 || fclose(f) != 0) {
        errf("cannot write evidence file");
        return 2;
    }
    printf("OK %s %s\n", id, verdict);
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 3) {
        errf("usage: controls_check_op <controls.pdl> <evidence.txt> <command>");
        return 2;
    }
    const char *pdl = argv[1];
    if (strcmp(argv[2], "lint") == 0) {
        if (argc != 3) {
            errf("usage: lint <controls.pdl>");
            return 2;
        }
        return cmd_lint(pdl);
    }
    if (argc < 4) {
        errf("usage: controls_check_op <controls.pdl> <evidence.txt> <command>");
        return 2;
    }
    const char *ev = argv[2];
    const char *cmd = argv[3];
    if (strcmp(cmd, "report") == 0) return cmd_report(pdl, ev, argc, argv);
    if (strcmp(cmd, "next") == 0) return cmd_next(pdl, ev, argc, argv);
    if (strcmp(cmd, "gate") == 0) return cmd_gate(pdl, ev, argc, argv);
    if (strcmp(cmd, "evidence") == 0) return cmd_evidence(pdl, ev, argc, argv);
    errf("unknown command %s", cmd);
    return 2;
}
