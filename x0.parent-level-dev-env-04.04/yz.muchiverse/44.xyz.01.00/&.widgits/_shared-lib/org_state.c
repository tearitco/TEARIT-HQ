/* org_state.c - WHO IS IN THE ORGANISATION. Pure text-include (org_op, office.c). Derived, never stored:
 *   <house>/#.desktop/org_events.pdl      the ledger, written only by org_op: <epoch>|hire|id|label|job|under|style, |busy|id, |idle|id, |leave|id, |restyle|id|style, |link|from|to|dotted, |unlink|from|to, |pin|id|label|under|style, |unpin|id
 *   <house>/@.apps/org-chart/org.pdl      config: STYLE, ROLE, MACHINE, BUSYFILE and MAP rows (no agent name is written in C)
 *   <house>/#.desktop/agents.txt          hand rows name|busy|job|under   (MAP rows say what each one is)
 *   <house>/#.desktop/agents_live.<pid>.txt   the same rows, one file per live cli-hq window
 * A ledger id is the authority for its label, job, parent and style; a legacy row with the same id only gives it its busy mark (until the ledger has a busy/idle row for it), and an id that left stays gone.
 * A parent that is not there (left, never hired) is replaced by the nearest ancestor that is. */
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>

#define ORG_MAX 128
#define ORG_LINKS 32
#define ORG_PATH 4400
typedef struct { char id[48], label[48], job[80], under[48], style[32]; int busy, gone, ledger, said /* the ledger has a busy/idle row */, parent /* index after org_derive, -1 = root */; long said_at; int pinned; char p_label[48], p_under[48], p_style[32]; char machine[16] /* MACHINE prefix its job carried, "" = none */; } OrgNode;
typedef struct { char from[48], to[48]; } OrgLink;
typedef struct { OrgNode n[ORG_MAX]; int nn; OrgLink l[ORG_LINKS]; int nl; } Org;
typedef struct { char name[32], art[64], band[8], frame[8], role[16]; int side, bar; } OrgStyle;
typedef struct { char art[64]; } OrgRole;
typedef struct { char art[64], text[16]; } OrgMachine;

static int org_split(char *s, char **f, int max) {      /* fields between bars, blanks around them cut */
    int n = 0; s[strcspn(s, "\r\n")] = 0;
    while (n < max) {
        while (*s == ' ') s++;
        f[n++] = s; char *q = strchr(s, '|'); char *e = q ? q : s + strlen(s);
        while (e > s && e[-1] == ' ') e--;
        *e = 0; if (!q) break;
        s = q + 1;
    }
    return n;
}
static OrgNode *org_find(Org *o, const char *id) { for (int i = 0; i < o->nn; i++) if (!strcmp(o->n[i].id, id)) return &o->n[i]; return NULL; }
static void org_set(char *d, size_t cap, const char *s) { snprintf(d, cap, "%s", !strcmp(s, "-") ? "" : s); }

/* one ledger row applied to the state; anything malformed is ignored */
static void org_apply(Org *o, char *line) {
    char *f[7]; int k = org_split(line, f, 7); if (k < 3) return;
    const char *v = f[1]; OrgNode *a = org_find(o, f[2]);
    if (!strcmp(v, "hire") && k >= 7) {
        if (!a) { if (o->nn == ORG_MAX) return; a = &o->n[o->nn++]; memset(a, 0, sizeof *a); }
        OrgNode was = *a; memset(a, 0, sizeof *a); a->ledger = 1;
        org_set(a->id, sizeof a->id, f[2]); org_set(a->label, sizeof a->label, f[3]); org_set(a->job, sizeof a->job, f[4]); org_set(a->under, sizeof a->under, f[5]); org_set(a->style, sizeof a->style, f[6]);
        if (was.pinned) { a->pinned = 1; memcpy(a->p_label, was.p_label, sizeof a->p_label); memcpy(a->p_under, was.p_under, sizeof a->p_under); memcpy(a->p_style, was.p_style, sizeof a->p_style);   /* JB 2026-12-29: "no wiping anyone" */
            memcpy(a->label, was.p_label, sizeof a->label); memcpy(a->under, was.p_under, sizeof a->under); memcpy(a->style, was.p_style, sizeof a->style); }
    } else if (!strcmp(v, "link") && k >= 4) {
        for (int i = 0; i < o->nl; i++) if (!strcmp(o->l[i].from, f[2]) && !strcmp(o->l[i].to, f[3])) return;
        if (o->nl < ORG_LINKS) { org_set(o->l[o->nl].from, 48, f[2]); org_set(o->l[o->nl].to, 48, f[3]); o->nl++; }
    } else if (!strcmp(v, "unlink") && k >= 4) {   /* a temporary dotted line is over (2026-12-29) */
        for (int i = 0; i < o->nl; i++) if (!strcmp(o->l[i].from, f[2]) && !strcmp(o->l[i].to, f[3])) { memmove(&o->l[i], &o->l[i + 1], (size_t)(o->nl - i - 1) * sizeof o->l[0]); o->nl--; break; }
    } else if (!a) return;
    else if (!strcmp(v, "pin") && k >= 6) { a->pinned = 1; org_set(a->p_label, sizeof a->p_label, f[3]); org_set(a->p_under, sizeof a->p_under, f[4]); org_set(a->p_style, sizeof a->p_style, f[5]);
        memcpy(a->label, a->p_label, sizeof a->label); memcpy(a->under, a->p_under, sizeof a->under); memcpy(a->style, a->p_style, sizeof a->style); }
    else if (!strcmp(v, "unpin")) a->pinned = 0;
    else if (!strcmp(v, "busy") || !strcmp(v, "idle")) { a->busy = v[0] == 'b'; a->said = 1; a->said_at = atol(f[0]); }
    else if (!strcmp(v, "leave")) { a->gone = 1; a->busy = 0; a->said = 0; }
    else if (!strcmp(v, "restyle") && k >= 4) org_set(a->style, sizeof a->style, f[3]);
}
static void org_ledger_path(char *p, size_t cap, const char *house) { snprintf(p, cap, "%s/#.desktop/org_events.pdl", house); }
static void org_read_ledger(Org *o, const char *house) {
    char p[ORG_PATH], l[512]; org_ledger_path(p, sizeof p, house); memset(o, 0, sizeof *o);
    FILE *f = fopen(p, "r"); if (!f) return;
    while (fgets(l, sizeof l, f)) if (strchr(l, '\n')) org_apply(o, l);      /* a torn last row (no newline) does not count */
    fclose(f);
}

static void org_conf_path(char *p, size_t cap, const char *house) { snprintf(p, cap, "%s/@.apps/org-chart/org.pdl", house); }
/* STYLE | name | art | band rrggbb or - | frame green or plain | place below, side (right), side-near (right, nearest), side-left or roam (no slot in the tree: walks a path along the bottom) | bar yes or no | role (a ROLE row name, - or absent none) */
static int org_style(const char *house, const char *name, OrgStyle *s) {
    char p[ORG_PATH], l[512], *f[9]; org_conf_path(p, sizeof p, house); memset(s, 0, sizeof *s); s->bar = 1;
    snprintf(s->name, sizeof s->name, "%s", name);
    FILE *fp = fopen(p, "r"); if (!fp) return 0;
    while (fgets(l, sizeof l, fp)) { int k = org_split(l, f, 9); if (k >= 7 && !strcmp(f[0], "STYLE") && !strcmp(f[1], name)) {
        org_set(s->art, sizeof s->art, f[2]); org_set(s->band, sizeof s->band, f[3]); org_set(s->frame, sizeof s->frame, f[4]); s->side = !strcmp(f[5], "side") ? 1 : !strcmp(f[5], "side-left") ? 2 : !strcmp(f[5], "roam") ? 3 : !strcmp(f[5], "side-near") ? 4 : 0; s->bar = strcmp(f[6], "no") != 0; if (k > 7) org_set(s->role, sizeof s->role, f[7]);
        fclose(fp); return 1;
    } }
    fclose(fp); return 0;
}

/* ROLE | name | picture under &.widgits/palettes/sprites, - none */
static inline int org_role(const char *house, const char *name, OrgRole *r) {
    char p[ORG_PATH], l[512], *f[4]; org_conf_path(p, sizeof p, house); memset(r, 0, sizeof *r);
    FILE *fp = fopen(p, "r"); if (!fp) return 0;
    while (fgets(l, sizeof l, fp)) if (org_split(l, f, 4) >= 3 && !strcmp(f[0], "ROLE") && !strcmp(f[1], name)) {
        org_set(r->art, sizeof r->art, f[2]);
        fclose(fp); return 1;
    }
    fclose(fp); return 0;
}

/* MACHINE | prefix | picture under &.widgits/palettes/sprites, - none | short text */
static int org_machine(const char *house, const char *prefix, OrgMachine *m) {
    char p[ORG_PATH], l[512], *f[5]; org_conf_path(p, sizeof p, house); memset(m, 0, sizeof *m);
    FILE *fp = fopen(p, "r"); if (!fp) return 0;
    while (fgets(l, sizeof l, fp)) if (org_split(l, f, 5) >= 4 && !strcmp(f[0], "MACHINE") && !strcasecmp(f[1], prefix)) {
        org_set(m->art, sizeof m->art, f[2]); org_set(m->text, sizeof m->text, f[3]);
        fclose(fp); return 1;
    }
    fclose(fp); return 0;
}
/* "mac: build" becomes job "build", machine "mac". A leading window number stays. Only a prefix with a MACHINE row is cut. */
static void org_unprefix(const char *house, char *job, char *machine, size_t cap) {
    char *s = job + strspn(job, "0123456789 "), *colon = strchr(s, ':'), prefix[16]; OrgMachine m;
    if (!colon || colon == s || colon - s >= (long)sizeof prefix) return;
    snprintf(prefix, sizeof prefix, "%.*s", (int)(colon - s), s);
    if (!org_machine(house, prefix, &m)) return;
    for (char *c = prefix; *c; c++) *c = (char)tolower((unsigned char)*c);
    snprintf(machine, cap, "%s", prefix);
    const char *tail = colon + 1; while (*tail == ' ') tail++;
    memmove(s, tail, strlen(tail) + 1);
    for (size_t n = strlen(job); n && job[n - 1] == ' '; ) job[--n] = 0;
}

/* a MAP pattern: *, prefix*, or an exact word; several separated by commas; letter case ignored */
static int org_match(const char *pat, const char *s) {
    while (*pat) {
        size_t n = strcspn(pat, ",");
        if (n && pat[n - 1] == '*') { if (!strncasecmp(pat, s, n - 1)) return 1; }
        else if (strlen(s) == n && !strncasecmp(pat, s, n)) return 1;
        pat += n; if (*pat) pat++;
    }
    return 0;
}
/* {name} {job} {num} filled in; `slug` keeps an id to a-z 0-9 - _ */
static void org_fill(char *out, size_t cap, const char *tpl, const char *name, const char *job, int num, int slug) {
    size_t k = 0; char nb[16]; snprintf(nb, sizeof nb, "%d", num);
    for (const char *c = tpl; *c && k + 1 < cap; ) {
        const char *ins = NULL;
        if (!strncmp(c, "{name}", 6)) { ins = name; c += 6; } else if (!strncmp(c, "{job}", 5)) { ins = job; c += 5; } else if (!strncmp(c, "{num}", 5)) { ins = nb; c += 5; }
        if (ins) { while (*ins && k + 1 < cap) out[k++] = *ins++; } else out[k++] = *c++;
    }
    out[k] = 0;
    if (slug) for (char *c = out; *c; c++) { *c = (char)tolower((unsigned char)*c); if (!isalnum((unsigned char)*c) && *c != '-' && *c != '_') *c = '-'; }
    if (!strcmp(out, "-")) out[0] = 0;
}

/* one legacy row, already split into its words: MAP | source file,live,any | name | under | job | id | label | job shown | style | parent   (first match wins, no match = the row is not an agent) */
typedef struct { char name[48], job[80], under[32]; int busy, num; } OrgRow;
static int org_row(char *l, OrgRow *r) {
    char *f[4]; int k = org_split(l, f, 4); if (k < 2 || !f[0][0] || f[0][0] == '#') return 0;
    memset(r, 0, sizeof *r); r->busy = !strcmp(f[1], "busy");
    snprintf(r->job, sizeof r->job, "%.79s", k > 2 ? f[2] : ""); snprintf(r->under, sizeof r->under, "%.31s", k > 3 ? f[3] : "");
    size_t w = strcspn(f[0], " "); snprintf(r->name, sizeof r->name, "%.*s", (int)(w > 47 ? 47 : w), f[0]);
    const char *rest = f[0] + w; while (*rest == ' ') rest++;
    r->num = atoi(rest);
    while (isdigit((unsigned char)*rest) || *rest == ' ') rest++;
    if (!r->job[0]) snprintf(r->job, sizeof r->job, "%.79s", rest);
    return 1;
}
static void org_legacy(Org *o, const char *house, const OrgRow *r, int live, unsigned char *taken) {
    char p[ORG_PATH], l[512], *f[11]; org_conf_path(p, sizeof p, house); FILE *fp = fopen(p, "r"); if (!fp) return;
    OrgRow own = *r; char machine[16] = ""; org_unprefix(house, own.job, machine, sizeof machine); r = &own;      /* before MAP: its patterns and {job} see the job alone */
    const char *role = r->job + strspn(r->job, "0123456789 ");
    while (fgets(l, sizeof l, fp)) {
        if (org_split(l, f, 11) < 10 || strcmp(f[0], "MAP")) continue;
        if (strcmp(f[1], "any") && strcmp(f[1], live ? "live" : "file")) continue;
        if (!org_match(f[2], r->name) || !org_match(f[3], r->under) || !org_match(f[4], role)) continue;
        char id[48]; org_fill(id, sizeof id, f[5], r->name, role, r->num, 1); if (!id[0]) break;
        OrgNode *a = org_find(o, id);
        for (int k = 2; a && taken[a - o->n] && k < ORG_MAX; k++) { char more[64]; snprintf(more, sizeof more, "%.40s-%d", id, k); a = org_find(o, more); if (!a) { snprintf(id, sizeof id, "%.47s", more); break; } }   /* two rows, one id */
        if (a) {
            taken[a - o->n] = 1;
            if (!a->gone && !a->said) a->busy = r->busy;
            if (!a->machine[0]) snprintf(a->machine, sizeof a->machine, "%s", machine);
        } else if (o->nn < ORG_MAX) {
            a = &o->n[o->nn]; taken[o->nn++] = 1; memset(a, 0, sizeof *a); a->busy = r->busy;
            snprintf(a->id, sizeof a->id, "%s", id); snprintf(a->machine, sizeof a->machine, "%s", machine);
            org_fill(a->label, sizeof a->label, f[6], r->name, r->job, r->num, 0); org_fill(a->job, sizeof a->job, f[7], r->name, r->job, r->num, 0);
            org_set(a->style, sizeof a->style, f[8]); org_set(a->under, sizeof a->under, f[9]);
        }
        break;
    }
    fclose(fp);
}
/* is that pid still a cli-hq manager (the writer of a live file)? */
static int org_live_pid(long pid) {
    char p[64], c[32] = ""; snprintf(p, sizeof p, "/proc/%ld/comm", pid);
    FILE *f = fopen(p, "r"); if (!f) return 0;
    if (!fgets(c, sizeof c, f)) c[0] = 0;
    fclose(f); return !strncmp(c, "cli_hq_manager", 14);
}
static int org_by_num(const void *a, const void *b) { return ((const OrgRow *)a)->num - ((const OrgRow *)b)->num; }

/* The team as it is now: gone nodes removed, legacy rows merged in, every `parent` an index. data = the listener data folder (busy marker files), may be NULL. */
static void org_derive(Org *o, const char *house, const char *data) {
    static Org all; unsigned char taken[ORG_MAX] = { 0 }; org_read_ledger(&all, house);
    for (int i = 0; i < all.nn; i++) org_unprefix(house, all.n[i].job, all.n[i].machine, sizeof all.n[i].machine);      /* here, not in the ledger reader: org_op rewrites the ledger from that */
    char p[ORG_PATH], l[512]; OrgRow r;
    snprintf(p, sizeof p, "%s/#.desktop/agents.txt", house); FILE *f = fopen(p, "r");
    while (f && fgets(l, sizeof l, f)) if (org_row(l, &r)) org_legacy(&all, house, &r, 0, taken);
    if (f) fclose(f);
    static OrgRow live[ORG_MAX]; int nlive = 0; snprintf(p, sizeof p, "%s/#.desktop", house); DIR *d = opendir(p);
    for (struct dirent *e; d && (e = readdir(d)); ) {
        long pid; int end = 0;
        if (sscanf(e->d_name, "agents_live.%ld.txt%n", &pid, &end) != 1 || !end || e->d_name[end] || !org_live_pid(pid)) continue;
        snprintf(p, sizeof p, "%s/#.desktop/%s", house, e->d_name); f = fopen(p, "r"); if (!f) continue;
        while (nlive < ORG_MAX && fgets(l, sizeof l, f)) if (org_row(l, &live[nlive])) nlive++;
        fclose(f);
    }
    if (d) closedir(d);
    qsort(live, (size_t)nlive, sizeof live[0], org_by_num);
    for (int i = 0; i < nlive; i++) org_legacy(&all, house, &live[i], 1, taken);
    /* A desk with BUSYFILE rows is judged by its marker files ONLY (JB 2026-12-29: no hand marking): fresh means working, stale or missing means not, whatever the ledger says.
     * A desk with no row keeps its ledger flag. */
    unsigned char marked[ORG_MAX] = { 0 };
    org_conf_path(p, sizeof p, house); f = data ? fopen(p, "r") : NULL;
    while (f && fgets(l, sizeof l, f)) {
        char *c[5]; int nk = org_split(l, c, 5);
        if (nk >= 2 && !strcmp(c[0], "NOWATCH")) { OrgNode *q = org_find(&all, c[1]); if (q) marked[q - all.n] = 2; continue; }   /* the one way out of being watched */
        if (nk < 4 || strcmp(c[0], "BUSYFILE")) continue;
        OrgNode *a = org_find(&all, c[1]); char m[ORG_PATH]; struct stat st; snprintf(m, sizeof m, "%s/%s", data, c[2]);
        if (!a) continue;
        if (!marked[a - all.n]) { marked[a - all.n] = 1; a->busy = 0; }
        if (!stat(m, &st) && time(NULL) - st.st_mtime < atoi(c[3])) a->busy = 1;
    }
    if (f) fclose(f);
    /* every desk is watched by default (JB 2026-12-30): a marker <data>/busy/<id> decides, fresh within 200 s = busy. A desk that never had a marker keeps its ledger flag; NOWATCH | id leaves it alone. */
    for (int i = 0; data && i < all.nn; i++) { char m[ORG_PATH]; struct stat st; if (marked[i]) continue;
        snprintf(m, sizeof m, "%s/busy/%s", data, all.n[i].id); if (!stat(m, &st)) all.n[i].busy = time(NULL) - st.st_mtime < 200; }
    memset(o, 0, sizeof *o);
    for (int i = 0; i < all.nn; i++) if (!all.n[i].gone) o->n[o->nn++] = all.n[i];
    int root = -1; for (int i = 0; i < o->nn && root < 0; i++) if (!o->n[i].under[0]) root = i;
    for (int i = 0; i < o->nn; i++) {
        char want[48]; snprintf(want, sizeof want, "%s", o->n[i].under); o->n[i].parent = -1;
        if (!want[0]) continue;
        for (int step = 0; step < ORG_MAX && want[0]; step++) {      /* climb past whoever is not there */
            OrgNode *a = org_find(o, want); if (a) { o->n[i].parent = (int)(a - o->n); break; }
            OrgNode *g = org_find(&all, want); snprintf(want, sizeof want, "%s", g ? g->under : "");
        }
        if (o->n[i].parent < 0 || o->n[i].parent == i) o->n[i].parent = root == i ? -1 : root;
    }
    for (int i = 0; i < o->nn; i++) {      /* a loop (only a hand-edited file can make one) is cut at the root */
        int k = i; for (int s = 0; s <= o->nn && k >= 0; s++) k = o->n[k].parent;
        if (k >= 0) o->n[i].parent = -1;
    }
    for (int i = 0; i < all.nl; i++) if (org_find(o, all.l[i].from) && org_find(o, all.l[i].to)) o->l[o->nl++] = all.l[i];
}
