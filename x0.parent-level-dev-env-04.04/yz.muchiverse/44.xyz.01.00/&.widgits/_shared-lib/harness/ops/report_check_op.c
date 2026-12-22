/* report_check_op - checks that a handoff REPORT carries mechanical evidence (the op a script, not trust, uses to judge it).
 * Usage: report_check_op <report.md> [--xo-dir <dir>]      reads the report line by line (lines over 8191 bytes are truncated), recognizes evidence lines that start (after leading spaces and an optional `- ` or `* `) with the exact upper-case keys CMD:, OUT:, BEFORE:, AFTER:, PLAYER-CAN-NOW:, WRITTEN-BY:, PROVENANCE:, NOT-PROVEN:, and prints one `OK|<name>` or `FAIL|<name>|<why>` row per check in this order: cmd, out, before-line, before-file, before-size, before-png, before-path, after-line, after-file, after-size, after-png, after-path, differ, player-can-now, written-by, provenance, not-proven; then `VERDICT PASS` or `VERDICT FAIL`.
 *        BEFORE/AFTER paths are resolved against the report's directory; --xo-dir exempts paths under its realpath from the /tmp/ rule. Exit 0 = pass, 1 = fail, 2 = bad usage or missing/unreadable report (error on stderr, nothing on stdout). */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <libgen.h>
#include <sys/stat.h>
#include <ctype.h>
#define LBUF 8192
#define PBUF 4096
#define CBUF 64

static const unsigned char PNG_MAGIC[8] = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };
static const char *const VERBS[] = {
    "walk", "shoot", "open", "click", "press", "move", "see", "fire",
    "pick", "jump", "enter", "drive", "play", "kill", "buy", NULL
};
static int nfail = 0;

static void ok(const char *name) { printf("OK|%s\n", name); }
static void fail(const char *name, const char *why) { printf("FAIL|%s|%s\n", name, why); nfail++; }

static int get_line(FILE *f, char *buf, size_t cap, long *count) {
    if (!fgets(buf, (int)cap, f)) return 0;
    (*count)++;
    if (!strchr(buf, '\n') && !feof(f)) {
        int c;
        while ((c = fgetc(f)) != EOF && c != '\n') { }
    }
    return 1;
}

static char *evidence(char *line, const char *key) {
    char *p = line, *t;
    size_t kl = strlen(key), n;
    while (*p == ' ' || *p == '\t') p++;
    if ((p[0] == '-' || p[0] == '*') && p[1] == ' ') {
        p += 2;
        while (*p == ' ' || *p == '\t') p++;
    }
    if (strncmp(p, key, kl) != 0) return NULL;
    t = p + kl;
    while (*t == ' ' || *t == '\t' || *t == '\r' || *t == '\n') t++;
    n = strlen(t);
    while (n > 0 && (t[n - 1] == ' ' || t[n - 1] == '\t' || t[n - 1] == '\r' || t[n - 1] == '\n')) t[--n] = '\0';
    return t;
}

static int space_words(const char *s) {
    int n = 0;
    while (*s) {
        while (*s == ' ' || *s == '\t') s++;
        if (!*s) break;
        n++;
        while (*s && *s != ' ' && *s != '\t') s++;
    }
    return n;
}

static int word_char(unsigned char c) { return isalnum(c) || c == '_'; }

static int has_verb(const char *s) {
    int i;
    for (i = 0; VERBS[i]; i++) {
        size_t vl = strlen(VERBS[i]);
        const char *p;
        for (p = s; *p; p++) {
            if (strncasecmp(p, VERBS[i], vl) == 0 &&
                (p == s || !word_char((unsigned char)p[-1])) &&
                !word_char((unsigned char)p[vl])) return 1;
        }
    }
    return 0;
}

static int provenance_ok(const char *t) {
    size_t n = strlen(t);
    if (strncmp(t, "cmp ", 4) != 0) return 0;
    if (n < 10 || strcmp(t + n - 10, " identical") != 0) return 0;
    return space_words(t) >= 4;
}

typedef struct {
    char real[PBUF];
    long long size;
    int exists;
} FileInfo;

static void resolve_against(const char *text, const char *rdir, char *out, size_t cap) {
    if (text[0] == '/') snprintf(out, cap, "%s", text);
    else snprintf(out, cap, "%s/%s", rdir, text);
}

static int is_png(const char *path) {
    unsigned char head[8];
    FILE *f = fopen(path, "rb");
    int good = 0;
    if (f) {
        if (fread(head, 1, 8, f) == 8 && memcmp(head, PNG_MAGIC, 8) == 0) good = 1;
        fclose(f);
    }
    return good;
}

static int path_allowed(const char *real, const char *xo_prefix) {
    if (strncmp(real, "/tmp/", 5) != 0) return 1;
    if (xo_prefix[0] && strncmp(real, xo_prefix, strlen(xo_prefix)) == 0) return 1;
    return 0;
}

static int check_side(const char *prefix, const char *path_text, const char *rdir,
                      const char *xo_prefix, FileInfo *fi) {
    char name[CBUF], full[PBUF];
    struct stat st;
    memset(fi, 0, sizeof *fi);
    snprintf(name, sizeof name, "%s-line", prefix);
    if (!path_text[0]) { fail(name, "missing"); return 0; }
    ok(name);
    resolve_against(path_text, rdir, full, sizeof full);
    snprintf(name, sizeof name, "%s-file", prefix);
    if (!realpath(full, fi->real) || stat(fi->real, &st) != 0 || !S_ISREG(st.st_mode)) {
        fail(name, "missing or not a regular file");
        return 0;
    }
    fi->exists = 1;
    fi->size = (long long)st.st_size;
    ok(name);
    snprintf(name, sizeof name, "%s-size", prefix);
    if (fi->size <= 2000) fail(name, "size <= 2000"); else ok(name);
    snprintf(name, sizeof name, "%s-png", prefix);
    if (!is_png(fi->real)) fail(name, "bad PNG magic"); else ok(name);
    snprintf(name, sizeof name, "%s-path", prefix);
    if (path_allowed(fi->real, xo_prefix)) ok(name); else fail(name, "path under /tmp");
    return 1;
}

static int files_differ(const FileInfo *a, const FileInfo *b) {
    unsigned char ba[4096], bb[4096];
    FILE *fa, *fb;
    int diff = 0;
    if (strcmp(a->real, b->real) == 0) return 0;
    if (a->size != b->size) return 1;
    fa = fopen(a->real, "rb");
    fb = fopen(b->real, "rb");
    if (!fa || !fb) {
        if (fa) fclose(fa);
        if (fb) fclose(fb);
        return 1;
    }
    for (;;) {
        size_t na = fread(ba, 1, sizeof ba, fa);
        size_t nb = fread(bb, 1, sizeof bb, fb);
        if (na != nb || memcmp(ba, bb, na) != 0) { diff = 1; break; }
        if (na < sizeof ba) break;
    }
    fclose(fa);
    fclose(fb);
    return diff;
}

int main(int argc, char **argv) {
    char rpath[PBUF], rdir[PBUF], xo_real[PBUF], xo_prefix[PBUF + 2];
    char before_path[PBUF] = "", after_path[PBUF] = "";
    char pcn[LBUF] = "", wb[LBUF] = "";
    char line[LBUF];
    const char *xo_dir = NULL;
    long lines = 0, pcn_count = 0, wb_count = 0;
    int cmd_seen = 0, out_ok = 0, cmd_pending = 0;
    int prov_ok = 0, np_nonempty = 0, np_none = 0;
    int before_ok = 0, after_ok = 0;
    FileInfo bf, af;
    FILE *f;
    char *t;

    if (argc < 2 || argc > 4 || (argc == 4 && strcmp(argv[2], "--xo-dir") != 0) || argc == 3) {
        fprintf(stderr, "usage: report_check_op <report.md> [--xo-dir <dir>]\n");
        return 2;
    }
    if (argc == 4) xo_dir = argv[3];
    if (!realpath(argv[1], rpath)) {
        fprintf(stderr, "report_check_op: cannot resolve report\n");
        return 2;
    }
    snprintf(rdir, sizeof rdir, "%s", rpath);
    { char *d = dirname(rdir); memmove(rdir, d, strlen(d) + 1); }
    xo_prefix[0] = '\0';
    if (xo_dir) {
        if (!realpath(xo_dir, xo_real)) {
            fprintf(stderr, "report_check_op: cannot resolve --xo-dir\n");
            return 2;
        }
        if (strcmp(xo_real, "/") == 0) snprintf(xo_prefix, sizeof xo_prefix, "/");
        else snprintf(xo_prefix, sizeof xo_prefix, "%s/", xo_real);
    }
    if (!(f = fopen(rpath, "r"))) {
        fprintf(stderr, "report_check_op: cannot read report\n");
        return 2;
    }
    while (get_line(f, line, sizeof line, &lines)) {
        if ((t = evidence(line, "CMD:"))) {
            cmd_seen = 1;
            cmd_pending = 1;
        } else if ((t = evidence(line, "OUT:"))) {
            if (cmd_pending && t[0]) out_ok = 1;
        } else if ((t = evidence(line, "BEFORE:"))) {
            if (t[0] && !before_path[0]) snprintf(before_path, sizeof before_path, "%s", t);
        } else if ((t = evidence(line, "AFTER:"))) {
            if (t[0] && !after_path[0]) snprintf(after_path, sizeof after_path, "%s", t);
        } else if ((t = evidence(line, "PLAYER-CAN-NOW:"))) {
            pcn_count++;
            if (pcn_count == 1) snprintf(pcn, sizeof pcn, "%s", t);
        } else if ((t = evidence(line, "WRITTEN-BY:"))) {
            wb_count++;
            if (wb_count == 1) snprintf(wb, sizeof wb, "%s", t);
        } else if ((t = evidence(line, "PROVENANCE:"))) {
            if (provenance_ok(t)) prov_ok = 1;
        } else if ((t = evidence(line, "NOT-PROVEN:"))) {
            if (t[0]) {
                np_nonempty = 1;
                if (strcasecmp(t, "none") == 0) np_none = 1;
            }
        }
    }
    if (ferror(f)) {
        fclose(f);
        fprintf(stderr, "report_check_op: cannot read report\n");
        return 2;
    }
    fclose(f);

    if (cmd_seen) ok("cmd"); else fail("cmd", "missing");
    if (out_ok) ok("out"); else fail("out", "missing");
    before_ok = check_side("before", before_path, rdir, xo_prefix, &bf);
    after_ok = check_side("after", after_path, rdir, xo_prefix, &af);
    if (before_ok && after_ok) {
        if (files_differ(&bf, &af)) ok("differ");
        else fail("differ", "BEFORE and AFTER are identical bytes");
    }
    if (pcn_count == 0) {
        fail("player-can-now", "missing");
    } else if (pcn_count > 1) {
        fail("player-can-now", "more than one");
    } else {
        size_t plen = strlen(pcn);
        if (plen < 10) fail("player-can-now", "text shorter than 10 characters");
        else if (plen > 200) fail("player-can-now", "text longer than 200 characters");
        else if (space_words(pcn) < 3 && !has_verb(pcn)) fail("player-can-now", "no 3 words or action verb");
        else ok("player-can-now");
    }
    if (wb_count == 1 && (strcmp(wb, "worker") == 0 || strcmp(wb, "self") == 0 || strcmp(wb, "mixed") == 0)) {
        ok("written-by");
    } else {
        fail("written-by", wb_count == 0 ? "missing" : "more than one or invalid value");
    }
    if (wb_count == 1 && (strcmp(wb, "worker") == 0 || strcmp(wb, "mixed") == 0)) {
        if (prov_ok) ok("provenance"); else fail("provenance", "missing");
    } else {
        ok("provenance");
    }
    if (np_none && lines >= 12) {
        fail("not-proven", "none is allowed only in a report under 12 lines");
    } else if (np_nonempty) {
        ok("not-proven");
    } else {
        fail("not-proven", "missing");
    }
    puts(nfail == 0 ? "VERDICT PASS" : "VERDICT FAIL");
    return nfail == 0 ? 0 : 1;
}
