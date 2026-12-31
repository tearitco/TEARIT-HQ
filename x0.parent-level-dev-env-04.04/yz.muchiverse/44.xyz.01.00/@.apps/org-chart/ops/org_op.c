/* org_op - the ONE writer of the organisation ledger <house>/#.desktop/org_events.pdl (append only, one flocked write, capped, compacted by temp + rename). Anyone may call it: event pages, scripts, an agent.
 *   org_op [--house DIR] hire <id> <label> <job> <under> [style]     job or under "-" = none; style defaults to the id
 *   org_op busy|idle|leave <id>      org_op restyle <id> <style>      org_op link <from> <to> dotted      org_op unlink <from> <to>      org_op pin|unpin <id>
 *   org_op seed <file>               rows hire|... and link|..., skipping what is already there
 *   org_op tree                      the derived team, one row per desk      org_op layout <W> <H>   where each desk and line goes
 * With no arguments after the verb they are read from GAME_ARG (how an event page passes them), separated by spaces or, when GAME_ARG holds a bar, by bars.
 * ORG_DATA = the listener data folder (busy marker files), ORG_CAP = the ledger cap in bytes (default 65536).
 * Exit: 0 done, 2 usage, 3 refused (the ledger is untouched), 4 ledger full, 1 I/O failed.
 * Build: gcc -std=gnu11 -Wall -Wextra -O2 -o +x/org_op.+x org_op.c */
#define _GNU_SOURCE
#include <fcntl.h>
#include <limits.h>
#include <sys/file.h>
#include <unistd.h>
#include "../../../&.widgits/_shared-lib/org_state.c"
#include "../../../&.widgits/_shared-lib/org_layout.c"

static char g_house[PATH_MAX];
static long cap(void) { const char *e = getenv("ORG_CAP"); long v = e ? atol(e) : 0; return v >= 256 ? v : 65536; }
static int refuse(const char *why) { fprintf(stderr, "org_op: refused: %s\n", why); return 3; }
static int word_ok(const char *s) { if (!*s || strlen(s) > 47) return 0; for (; *s; s++) if (!(islower((unsigned char)*s) || isdigit((unsigned char)*s) || *s == '-' || *s == '_')) return 0; return 1; }
static int text_ok(const char *s, size_t max) { if (strlen(s) > max) return 0; for (; *s; s++) if (*s == '|' || (unsigned char)*s < 32) return 0; return 1; }
static int active(Org *o, const char *id) { OrgNode *a = org_find(o, id); return a && !a->gone; }

/* the state as the fewest rows: what a too-long ledger is rewritten to */
static int snapshot(const Org *o, FILE *f) {
    for (int i = 0; i < o->nn; i++) {
        const OrgNode *a = &o->n[i];
        fprintf(f, "%ld|hire|%s|%s|%s|%s|%s\n", a->said_at, a->id, a->label, a->job[0] ? a->job : "-", a->under[0] ? a->under : "-", a->style);
        if (a->gone) fprintf(f, "%ld|leave|%s\n", a->said_at, a->id);
        else if (a->said) fprintf(f, "%ld|%s|%s\n", a->said_at, a->busy ? "busy" : "idle", a->id);
        if (a->pinned) fprintf(f, "%ld|pin|%s|%s|%s|%s\n", a->said_at, a->id, a->p_label, a->p_under[0] ? a->p_under : "-", a->p_style);
    }
    for (int i = 0; i < o->nl; i++) fprintf(f, "0|link|%s|%s|dotted\n", o->l[i].from, o->l[i].to);
    return ferror(f) ? -1 : 0;
}
static int append(const Org *o, const char *row) {      /* the lock is held by the caller */
    char p[ORG_PATH], tmp[ORG_PATH + 32]; org_ledger_path(p, sizeof p, g_house); size_t n = strlen(row);
    struct stat st; long size = stat(p, &st) ? 0 : (long)st.st_size;
    if (size + (long)n + 1 > cap()) {
        snprintf(tmp, sizeof tmp, "%s.%d", p, (int)getpid()); FILE *f = fopen(tmp, "w"); if (!f) return 1;
        int bad = snapshot(o, f); fflush(f); long now = ftell(f);
        if (bad || fsync(fileno(f))) { fclose(f); unlink(tmp); return 1; }
        fclose(f);
        if (now + (long)n > cap()) { unlink(tmp); fprintf(stderr, "org_op: ledger full (cap %ld bytes)\n", cap()); return 4; }
        if (rename(tmp, p)) { unlink(tmp); return 1; }
    }
    int fd = open(p, O_RDWR | O_APPEND | O_CREAT, 0644); if (fd < 0) return 1;
    char last = '\n'; off_t end = lseek(fd, 0, SEEK_END); if (end > 0 && pread(fd, &last, 1, end - 1) != 1) last = '\n';
    char buf[600]; int len = snprintf(buf, sizeof buf, "%s%s", last == '\n' ? "" : "\n", row);      /* a torn row is closed off, never joined */
    int ok = write(fd, buf, (size_t)len) == len;
    close(fd); return ok ? 0 : 1;
}
static int write_verb(const char *v, char **a, int na) {
    static Org o; org_read_ledger(&o, g_house); char row[512]; long t = (long)time(NULL);
    if (!strcmp(v, "hire")) {
        if (na < 4 || na > 5) return 2;
        const char *id = a[0], *label = a[1], *job = a[2], *under = a[3], *style = na > 4 ? a[4] : a[0];
        if (!word_ok(id) || !word_ok(style) || !text_ok(label, 47) || !text_ok(job, 79) || !label[0]) return refuse("bad id, label, job or style (ids and styles are a-z 0-9 - _)");
        if (active(&o, id)) return refuse("that id is already here");
        if (!org_find(&o, id) && o.nn == ORG_MAX) return refuse("too many ids");
        if (strcmp(under, "-")) {
            if (!active(&o, under)) return refuse("no such manager");
            const char *k = under; for (int i = 0; i <= o.nn && k[0]; i++) { if (!strcmp(k, id)) return refuse("that would make a loop"); OrgNode *g = org_find(&o, k); k = g ? g->under : ""; }
        }
        snprintf(row, sizeof row, "%ld|hire|%s|%s|%s|%s|%s\n", t, id, label, job[0] ? job : "-", under, style);
    } else if (!strcmp(v, "busy") || !strcmp(v, "idle") || !strcmp(v, "leave")) {
        if (na != 1) return 2;
        if (!active(&o, a[0])) return refuse("no such id in the ledger");
        snprintf(row, sizeof row, "%ld|%s|%s\n", t, v, a[0]);
    } else if (!strcmp(v, "pin")) {                                                   /* keep this name, rank and place whoever hires the id again */
        if (na != 1) return 2;
        OrgNode *g = org_find(&o, a[0]); if (!g || g->gone) return refuse("no such id in the ledger");
        snprintf(row, sizeof row, "%ld|pin|%s|%s|%s|%s\n", t, a[0], g->label, g->under[0] ? g->under : "-", g->style);
    } else if (!strcmp(v, "unpin")) {
        if (na != 1) return 2;
        snprintf(row, sizeof row, "%ld|unpin|%s\n", t, a[0]);
    } else if (!strcmp(v, "restyle")) {
        if (na != 2) return 2;
        if (!active(&o, a[0])) return refuse("no such id in the ledger");
        if (!word_ok(a[1])) return refuse("bad style name");
        snprintf(row, sizeof row, "%ld|restyle|%s|%s\n", t, a[0], a[1]);
    } else if (!strcmp(v, "unlink")) {
        if (na != 2) return 2;
        int i = 0; while (i < o.nl && (strcmp(o.l[i].from, a[0]) || strcmp(o.l[i].to, a[1]))) i++;
        if (i == o.nl) return 0;                                                       /* no such line: nothing to write */
        snprintf(row, sizeof row, "%ld|unlink|%s|%s\n", t, a[0], a[1]);
    } else {
        if (na != 3 || strcmp(a[2], "dotted")) return 2;
        if (!active(&o, a[0]) || !active(&o, a[1]) || !strcmp(a[0], a[1])) return refuse("a link needs two different ids that are here");
        for (int i = 0; i < o.nl; i++) if (!strcmp(o.l[i].from, a[0]) && !strcmp(o.l[i].to, a[1])) return 0;
        if (o.nl == ORG_LINKS) return refuse("too many links");
        snprintf(row, sizeof row, "%ld|link|%s|%s|dotted\n", t, a[0], a[1]);
    }
    return append(&o, row);
}
static int locked_write(const char *v, char **a, int na) {
    char p[ORG_PATH]; snprintf(p, sizeof p, "%s/#.desktop/org_events.lock", g_house);
    int lk = open(p, O_CREAT | O_RDWR | O_CLOEXEC, 0644); if (lk < 0 || flock(lk, LOCK_EX)) { fprintf(stderr, "org_op: cannot lock the ledger\n"); return 1; }
    int r = write_verb(v, a, na); close(lk);
    if (r == 2) fprintf(stderr, "org_op: wrong arguments for %s\n", v);
    return r;
}
static int seed(const char *file) {
    FILE *f = fopen(file, "r"); if (!f) { fprintf(stderr, "org_op: no %s\n", file); return 1; }
    char l[512]; int rc = 0;
    while (!rc && fgets(l, sizeof l, f)) {
        char *c[6]; int k = org_split(l, c, 6); static Org o; org_read_ledger(&o, g_house);
        if (k == 6 && !strcmp(c[0], "hire")) { if (!org_find(&o, c[1])) rc = locked_write("hire", c + 1, 5); }      /* someone who left is not hired back by a seed */
        else if (k == 4 && !strcmp(c[0], "link")) rc = locked_write("link", c + 1, 3);
    }
    fclose(f); return rc;
}
static void derive(Org *o, unsigned char *side) {
    org_derive(o, g_house, getenv("ORG_DATA"));
    memset(side, 0, ORG_MAX);
    for (int i = 0; i < o->nn; i++) { OrgStyle s; org_style(g_house, o->n[i].style, &s); side[i] = (unsigned char)s.side; }
}
/* "who <name>": which desk a worker folder or nickname belongs to, so the chart never goes dark over a name it was not told.
 * Rows in org.pdl: DESK ids come from BUSYFILE rows, nicknames from ALIAS | name | desk. Order: an ALIAS row, the desk itself, then
 * "<desk>-anything". An unknown name exits 3 (the caller records it). Reads only. */
static int who(const char *name) {
    char p[ORG_PATH], l[512], desks[128][48], best[48] = ""; int nd = 0;
    snprintf(p, sizeof p, "%s/@.apps/org-chart/org.pdl", g_house);
    FILE *f = fopen(p, "r"); if (!f) return 1;
    while (fgets(l, sizeof l, f)) {
        char k[16], a[48], b[48];
        if (sscanf(l, "%15s | %47[^| \n] | %47[^| \n]", k, a, b) != 3) continue;
        if (!strcmp(k, "BUSYFILE") && nd < 128) snprintf(desks[nd++], 48, "%s", a);
        else if (!strcmp(k, "ALIAS") && !strcmp(a, name)) snprintf(best, sizeof best, "%s", b);
    }
    fclose(f);
    if (best[0]) { puts(best); return 0; }                       /* a nickname row wins (q0 is Luna clone's job) */
    for (int i = 0; i < nd; i++) if (!strcmp(desks[i], name)) { puts(name); return 0; }
    size_t top = 0;
    for (int i = 0; i < nd; i++) { size_t n = strlen(desks[i]); if (n > top && !strncmp(name, desks[i], n) && name[n] == '-') { top = n; snprintf(best, sizeof best, "%.47s", desks[i]); } }
    if (best[0]) { puts(best); return 0; }
    return 3;
}
static int tree(void) {
    static Org o; static unsigned char side[ORG_MAX]; derive(&o, side);
    for (int i = 0; i < o.nn; i++) printf("NODE %s under=%s label=%s job=%s style=%s busy=%d%s%s\n", o.n[i].id, o.n[i].parent < 0 ? "-" : o.n[o.n[i].parent].id, o.n[i].label, o.n[i].job, o.n[i].style, o.n[i].busy, o.n[i].machine[0] ? " machine=" : "", o.n[i].machine);
    for (int i = 0; i < o.nl; i++) printf("LINK %s %s dotted\n", o.l[i].from, o.l[i].to);
    return 0;
}
static int layout(int W, int H) {
    static Org o; static unsigned char side[ORG_MAX]; static OrgLayout L; derive(&o, side); org_layout(&o, side, W, H, &L);
    printf("WINDOW %d %d size=%d fits=%d dots=%d\n", W, H, L.u, L.fits, L.nd);
    for (int i = 0; i < o.nn; i++) printf("BOX %s %d %d %d %d\n", o.n[i].id, L.box[i].x, L.box[i].y, L.box[i].w, L.box[i].h);
    for (int i = 0; i < L.ns; i++) printf("SEG %d %d %d %d\n", L.seg[i].x, L.seg[i].y, L.seg[i].w, L.seg[i].h);
    for (int i = 0; i < L.nd; i++) printf("DOT %d %d\n", L.dot[i].x, L.dot[i].y);
    return 0;
}
int main(int argc, char **argv) {
    int i = 1;
    if (argc > 2 && !strcmp(argv[1], "--house")) { snprintf(g_house, sizeof g_house, "%s", argv[2]); i = 3; }
    else {      /* <house>/@.apps/org-chart/ops/+x/<this> */
        if (readlink("/proc/self/exe", g_house, sizeof g_house - 1) <= 0) return 1;
        for (int k = 0; k < 5; k++) { char *s = strrchr(g_house, '/'); if (!s) return 1; *s = 0; }
    }
    if (i >= argc) { fprintf(stderr, "usage: org_op [--house DIR] hire|busy|idle|leave|restyle|link|seed|tree|layout ...\n"); return 2; }
    char p[ORG_PATH]; snprintf(p, sizeof p, "%s/#.desktop", g_house); struct stat st;
    if (stat(p, &st) || !S_ISDIR(st.st_mode)) { fprintf(stderr, "org_op: no house at %s\n", g_house); return 1; }
    const char *v = argv[i++]; char **a = argv + i; int na = argc - i;
    static char env[512]; static char *ev[8];
    if (!na && getenv("GAME_ARG") && *getenv("GAME_ARG")) {
        snprintf(env, sizeof env, "%s", getenv("GAME_ARG"));
        if (strchr(env, '|')) na = org_split(env, ev, 8);
        else for (char *t = strtok(env, " "); t && na < 8; t = strtok(NULL, " ")) ev[na++] = t;
        a = ev;
    }
    if (!strcmp(v, "tree")) return tree();
    if (!strcmp(v, "who")) return na == 1 ? who(a[0]) : 2;
    if (!strcmp(v, "layout")) { if (na != 2 || atoi(a[0]) < 64 || atoi(a[1]) < 64 || atoi(a[0]) > 4096 || atoi(a[1]) > 4096) return 2; return layout(atoi(a[0]), atoi(a[1])); }
    if (!strcmp(v, "seed")) return na == 1 ? seed(a[0]) : 2;
    if (!strcmp(v, "hire") || !strcmp(v, "busy") || !strcmp(v, "idle") || !strcmp(v, "leave") || !strcmp(v, "restyle") || !strcmp(v, "link") || !strcmp(v, "unlink") || !strcmp(v, "pin") || !strcmp(v, "unpin")) return locked_write(v, a, na);
    fprintf(stderr, "org_op: unknown verb %s\n", v); return 2;
}
