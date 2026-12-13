/* title_op (2026-12-13, Spike A of RESPONSE-PLAN-MOTHRA-BASE...): the logic of a game START SCREEN and the CLONE ledger. Rows are data, the ledger is the only authority.
 *   title_op <app_dir> <verb> [args]      <app_dir> holds options.pdl; state/ is created when missing
 *   show | new_clone <name...> | load | pick <id> | kill <id> | centroid | stub <name> | replay
 * DATA options.pdl (" | " separated, '#' comments): OPTION | id | LABEL | action    RULE | key | number   (clone_cost, start_tears, name_max)
 * LEDGER state/clones.ledger, append-only, last field of every row is a chain value h=<8 hex>: 32-bit FNV-1a of (the previous row's h text, "0" for the first) followed by the row text without its h field.
 *   Row kinds: GRANT | tears | n    CLONE_NEW | id | name | cost    CLONE_DEAD | id    ACTIVE | id.   tears = start_tears + GRANT - cost of CLONE_NEW rows.
 * Exit: 0 ok, 2 usage / bad argument, 3 tampered or unreadable data, 4 not enough tears, 5 no such living clone, 6 centroid refused.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/title_op.+x ops/title_op.c */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#define MAXO 16
#define MAXC 64
static char app[3000], lpath[3200];
static struct { char id[40], label[80], action[80]; } opt[MAXO]; static int nopt;
static long clone_cost = 1, start_tears = 3, name_max = 24;
static struct { char id[16], name[100]; int dead; } cl[MAXC]; static int ncl; static char active[16] = "none"; static long tears; static int nrows;
static void trim(char *s) { char *e = s + strlen(s); while (e > s && (e[-1] == ' ' || e[-1] == '\n' || e[-1] == '\r')) *--e = 0; char *b = s; while (*b == ' ') b++; if (b != s) memmove(s, b, strlen(b) + 1); }
static void load_options(void) {
    char p[3100], ln[400]; snprintf(p, sizeof p, "%s/options.pdl", app); FILE *f = fopen(p, "r"); if (!f) { fprintf(stderr, "title_op: no options.pdl\n"); exit(3); }
    while (fgets(ln, sizeof ln, f)) { char *g[4]; int k = 0; char *c = ln; while (k < 4) { g[k++] = c; char *b = strstr(c, " | "); if (!b) break; *b = 0; c = b + 3; } for (int i = 0; i < k; i++) trim(g[i]);
        if (g[0][0] == '#') continue;
        if (!strcmp(g[0], "OPTION") && k >= 4 && nopt < MAXO) { snprintf(opt[nopt].id, 40, "%.39s", g[1]); snprintf(opt[nopt].label, 80, "%.79s", g[2]); snprintf(opt[nopt].action, 80, "%.79s", g[3]); nopt++; }
        else if (!strcmp(g[0], "RULE") && k >= 3) { long v = atol(g[2]); if (!strcmp(g[1], "clone_cost")) clone_cost = v; else if (!strcmp(g[1], "start_tears")) start_tears = v; else if (!strcmp(g[1], "name_max")) name_max = v; } }
    fclose(f); }
static uint32_t fnv(uint32_t h, const char *s) { for (; *s; s++) { h ^= (unsigned char)*s; h *= 16777619u; } return h; }
/* chain value of a row: FNV-1a over (previous h text) + row text. */
static void chain(const char *prev, const char *row, char out[9]) { uint32_t h = fnv(2166136261u, prev); h = fnv(h, row); snprintf(out, 9, "%08x", h); }
static char lasth[9] = "0";
/* replay the ledger: 0 ok, or the 1-based row number of the first bad row. */
static int replay_ledger(void) {
    nrows = 0; ncl = 0; tears = start_tears; snprintf(active, sizeof active, "none"); snprintf(lasth, sizeof lasth, "0");
    FILE *f = fopen(lpath, "r"); if (!f) return 0; char ln[600]; int bad = 0;
    while (!bad && fgets(ln, sizeof ln, f)) { ln[strcspn(ln, "\r\n")] = 0; nrows++;
        char *hp = strstr(ln, " | h="); if (!hp || strlen(hp + 5) != 8) { bad = nrows; break; }
        char hv[9]; snprintf(hv, 9, "%s", hp + 5); *hp = 0; char want[9]; chain(lasth, ln, want); if (strcmp(want, hv)) { bad = nrows; break; } snprintf(lasth, sizeof lasth, "%s", hv);
        char *g[5]; int k = 0; char *c = ln; while (k < 5) { g[k++] = c; char *b = strstr(c, " | "); if (!b) break; *b = 0; c = b + 3; }
        if (!strcmp(g[0], "GRANT") && k >= 3) tears += atol(g[2]);
        else if (!strcmp(g[0], "CLONE_NEW") && k >= 4 && ncl < MAXC) { snprintf(cl[ncl].id, 16, "%.15s", g[1]); snprintf(cl[ncl].name, 100, "%.99s", g[2]); cl[ncl].dead = 0; ncl++; tears -= atol(g[3]); }
        else if (!strcmp(g[0], "CLONE_DEAD") && k >= 2) { for (int i = 0; i < ncl; i++) if (!strcmp(cl[i].id, g[1])) cl[i].dead = 1; if (!strcmp(active, g[1])) snprintf(active, sizeof active, "none"); }
        else if (!strcmp(g[0], "ACTIVE") && k >= 2) snprintf(active, sizeof active, "%.15s", g[1]);
        else bad = nrows; }
    fclose(f); return bad; }
static int append_row(const char *row) { char h[9]; chain(lasth, row, h); char full[1500]; int n = snprintf(full, sizeof full, "%.1400s | h=%s\n", row, h); int fd = open(lpath, O_WRONLY | O_CREAT | O_APPEND, 0644); if (fd < 0) return -1; ssize_t w = write(fd, full, (size_t)n); close(fd); if (w != n) return -1; snprintf(lasth, sizeof lasth, "%s", h); return 0; }
static int living(void) { int n = 0; for (int i = 0; i < ncl; i++) if (!cl[i].dead) n++; return n; }
static int find_living(const char *id) { for (int i = 0; i < ncl; i++) if (!cl[i].dead && !strcmp(cl[i].id, id)) return i; return -1; }
static void write_ui(const char *status) {
    char up[3200]; snprintf(up, sizeof up, "%s/state/ui.txt", app); FILE *f = fopen(up, "w"); char buf[3000]; int n = 0;
    n += snprintf(buf + n, sizeof buf - (size_t)n, "title=THE TITLE SCREEN\nn_option=%d\n", nopt);
    for (int i = 0; i < nopt; i++) n += snprintf(buf + n, sizeof buf - (size_t)n, "option_%d_id=%s\noption_%d_label=%s\noption_%d_action=%s\n", i + 1, opt[i].id, i + 1, opt[i].label, i + 1, opt[i].action);
    n += snprintf(buf + n, sizeof buf - (size_t)n, "tears=%ld\nclones=%d\nactive=%s\nstatus=%s\n", tears, living(), active, status);
    fputs(buf, stdout); if (f) { fputs(buf, f); fclose(f); } }
/* PAGE MODE (verbgen pages, 2026-12-13): an event page runs  title_op <verb>  with the argument in env GAME_ARG and the app found from this binary's own path (<app>/ops/+x/title_op.+x), like rmmc_verb. */
static int is_app_dir(const char *d) { char p[3300]; snprintf(p, sizeof p, "%s/options.pdl", d); return access(p, R_OK) == 0; }
int main(int argc, char **argv) {
    char *xv[8]; char gbuf[400]; /* page mode: first argument is a verb, not a folder */
    if (argc >= 2 && !is_app_dir(argv[1])) { char rp[4200]; if (!realpath(argv[0], rp)) return 3; for (int k = 0; k < 3; k++) { char *sl = strrchr(rp, '/'); if (!sl) return 3; *sl = 0; }
        if (!is_app_dir(rp)) { fprintf(stderr, "title_op: no options.pdl beside the op\n"); return 3; }
        int n = 0; xv[n++] = argv[0]; xv[n++] = rp; xv[n++] = argv[1]; const char *ga = getenv("GAME_ARG"); if (ga && ga[0]) { snprintf(gbuf, sizeof gbuf, "%s", ga); for (char *t = strtok(gbuf, " "); t && n < 8; t = strtok(NULL, " ")) xv[n++] = t; }
        argc = n; argv = xv; }
    if (argc < 3) { fprintf(stderr, "usage: title_op <app_dir> show|new_clone <name>|load|pick <id>|kill <id>|centroid|stub <name>|replay\n"); return 2; }
    snprintf(app, sizeof app, "%.2900s", argv[1]); const char *v = argv[2]; char sd[3100]; snprintf(sd, sizeof sd, "%s/state", app); mkdir(sd, 0755); snprintf(lpath, sizeof lpath, "%s/clones.ledger", sd);
    load_options(); int bad = replay_ledger();
    if (!strcmp(v, "replay")) { if (bad) { printf("LEDGER TAMPERED at row %d\n", bad); return 3; } printf("tears=%ld clones=%d active=%s\n", tears, living(), active); return 0; }
    if (bad) { printf("LEDGER TAMPERED at row %d\n", bad); return 3; }
    if (!strcmp(v, "show")) { write_ui("ready"); return 0; }
    if (!strcmp(v, "stub")) { printf("%s: not yet\n", argc > 3 ? argv[3] : "this"); return 0; }
    if (!strcmp(v, "load")) { if (!living()) { printf("no clones yet\n"); return 0; } for (int i = 0; i < ncl; i++) if (!cl[i].dead) printf("%s %s%s\n", cl[i].id, cl[i].name, !strcmp(cl[i].id, active) ? " *" : ""); return 0; }
    if (!strcmp(v, "centroid")) { if (!living()) { printf("you cannot possess anyone: no clone and no faith\n"); return 6; } printf("CENTROID OPEN\n"); return 0; }
    if (!strcmp(v, "pick") || !strcmp(v, "kill")) {
        if (argc < 4) return 2;
        int pick = !strcmp(v, "pick"); int i = find_living(argv[3]); if (i < 0) { fprintf(stderr, "no such living clone\n"); return 5; }
        char row[400]; snprintf(row, sizeof row, "%s | %.40s", pick ? "ACTIVE" : "CLONE_DEAD", cl[i].id); if (append_row(row)) return 3; printf("%s %s\n", pick ? "ACTIVE" : "DEAD", cl[i].id); return 0; }
    if (!strcmp(v, "new_clone")) { char name[200] = ""; for (int i = 3; i < argc; i++) { if (i > 3) strncat(name, " ", sizeof name - strlen(name) - 1); strncat(name, argv[i], sizeof name - strlen(name) - 1); } trim(name);
        if (!name[0] || (long)strlen(name) > name_max) { fprintf(stderr, "bad clone name\n"); return 2; } for (char *c = name; *c; c++) if (*c == '|' || (unsigned char)*c < 32) { fprintf(stderr, "bad clone name\n"); return 2; }
        if (tears < clone_cost) { fprintf(stderr, "not enough tears\n"); return 4; }
        if (ncl >= MAXC) return 2;
        char id[16], row[600]; snprintf(id, sizeof id, "c%d", ncl + 1); snprintf(row, sizeof row, "CLONE_NEW | %s | %.200s | %ld", id, name, clone_cost); if (append_row(row)) return 3;
        snprintf(row, sizeof row, "ACTIVE | %s", id); if (append_row(row)) return 3; printf("CLONE %s %s\n", id, name); return 0; }
    fprintf(stderr, "title_op: unknown verb %s\n", v); return 2; }
