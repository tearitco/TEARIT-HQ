/* ui_walk_op - MENU COVERAGE walker (BOOK 17.ai/SELF-PLAY-FILM-AND-LEARN-HARNESS-DESIGN-2026-11-29.md section 14: "menu coverage is measured, not claimed").
 * Drives a phone-style app's projector op like a person: publish the screen (`<proj> / / --once <instance>`), read the buttons from <instance>/.hq_manager/ui.txt (a_N_verb / a_N_arg), press one (`<proj> <verb> <arg> <instance>`), repeat.
 * Every button has an id `verb:arg`. The EXPECTED set is derived from DATA, not from the walk: a spec file lists where the ids come from.
 *   Usage: ui_walk_op <house> <projector_op> <instance_dir> <spec_file> [max_steps]
 *   Spec rows (pipe): STAGES|<stages.pdl, path under house>   (STAGE|key|label|step|min|max|toggle or step: ids ui_toggle:key  or  ui_step:key:-1 and ui_step:key:+1)
 *                     OPTIONS|<rules op path under house>|<ledger path that does not exist>   (`<op> <ledger> options`: name|def|cur|min|max|step|label: a switch (0..1) gives ui_setopt:name, else ui_setopt:name:-1 and :+1)
 *                     FIXED|<id>                                (ids no data lists: ui_new:new, ui_page:next, ...)
 * The walk: unpressed buttons first (not restart/new/submit), then an unpressed submit, then unpressed new/restart (at most 3 restarts), else the least-pressed visible button (seeded tie-break). It stops when every expected id was pressed, or at max_steps.
 * Output: COVERAGE|pressed|expected|steps, MISSING|id, UNEXPECTED|id (a button on a screen that no data row announced = the spec or the app is wrong), MSG|count|text (every distinct answer in last.txt), BUG|step|id|text for answers that mean a defect.
 * Exit 0 coverage 100% and no BUG and no UNEXPECTED, 3 otherwise, 2 usage. The projector's own environment (WU_OP, WU_RULES, WU_STAGES) is inherited.
 * Build: gcc -std=gnu11 -Wall -O2 -o +x/ui_walk_op.+x ui_walk_op.c */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#define P 4096
#define MAXI 400
typedef struct { char id[96]; int expected, count, rep; } Id;
static Id IDS[MAXI]; static int NIDS; static unsigned long long RNG = 20261129ULL;
static double urand(void) { RNG = RNG * 6364136223846793005ULL + 1442695040888963407ULL; return (double)(RNG >> 11) / 9007199254740992.0; }
static Id *find(const char *id, int add) { for (int i = 0; i < NIDS; i++) if (!strcmp(IDS[i].id, id)) return &IDS[i]; if (!add || NIDS >= MAXI) return NULL; snprintf(IDS[NIDS].id, sizeof IDS[NIDS].id, "%s", id); return &IDS[NIDS++]; }
static int runv(char *const av[], char *out, size_t cap) {
    int pf[2]; if (pipe(pf)) return -1; pid_t pid = fork(); if (pid < 0) return -1;
    if (!pid) { dup2(pf[1], 1); dup2(pf[1], 2); close(pf[0]); close(pf[1]); execv(av[0], av); _exit(127); }
    close(pf[1]); size_t n = 0; ssize_t r; if (out) { while ((r = read(pf[0], out + n, cap - 1 - n)) > 0) { n += (size_t)r; if (n >= cap - 1) break; } out[n] = 0; } else { char b[512]; while (read(pf[0], b, sizeof b) > 0) {} } close(pf[0]);
    int st; waitpid(pid, &st, 0); return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}
static int split(char *ln, char **f, int max) { int n = 0; char *s = ln; while (n < max) { f[n++] = s; char *b = strchr(s, '|'); if (!b) break; *b = 0; s = b + 1; } for (int i = 0; i < n; i++) { while (*f[i] == ' ') f[i]++; char *e = f[i] + strlen(f[i]); while (e > f[i] && (e[-1] == ' ' || e[-1] == '\n' || e[-1] == '\r')) *--e = 0; } return n; }
static void expect(const char *id) { Id *i = find(id, 1); if (i) i->expected = 1; }
typedef struct { char verb[40], arg[80], label[100]; } Btn;
static int read_buttons(const char *ui, Btn *b, int max) {
    FILE *f = fopen(ui, "r"); if (!f) return 0; char ln[600]; int n = 0; static Btn tmp[200]; memset(tmp, 0, sizeof tmp);
    while (fgets(ln, sizeof ln, f)) { ln[strcspn(ln, "\n")] = 0; int i; char *e = strchr(ln, '='); if (!e) continue; if (sscanf(ln, "a_%d_", &i) != 1 || i < 0 || i >= 200) continue; char *k = strchr(ln, '_'); k = strchr(k + 1, '_') + 1; if (!strncmp(k, "verb", 4)) snprintf(tmp[i].verb, sizeof tmp[i].verb, "%s", e + 1); else if (!strncmp(k, "arg", 3)) snprintf(tmp[i].arg, sizeof tmp[i].arg, "%s", e + 1); else if (!strncmp(k, "label", 5)) snprintf(tmp[i].label, sizeof tmp[i].label, "%s", e + 1); if (i + 1 > n) n = i + 1; }
    fclose(f); for (int i = 0; i < n && i < max; i++) b[i] = tmp[i]; return n < max ? n : max;
}
int main(int argc, char **argv) {
    if (argc < 5) { fprintf(stderr, "usage: ui_walk_op <house> <projector_op> <instance> <spec> [max_steps]\n"); return 2; }
    const char *house = argv[1], *proj = argv[2], *inst = argv[3]; int maxsteps = argc > 5 ? atoi(argv[5]) : 3000; char ln[1200], *x[8];
    FILE *sp = fopen(argv[4], "r"); if (!sp) { fprintf(stderr, "cannot read spec\n"); return 2; }
    while (fgets(ln, sizeof ln, sp)) { int n = split(ln, x, 4);
        if (n >= 2 && !strcmp(x[0], "FIXED")) expect(x[1]);
        else if (n >= 3 && !strcmp(x[0], "REPEAT")) { Id *d = find(x[1], 1); if (d) d->rep = atoi(x[2]); }   /* press this id n times when it is first wanted (e.g. shorten the game) */
        else if (n >= 2 && !strcmp(x[0], "STAGES")) { char f[P]; snprintf(f, sizeof f, "%s/%s", house, x[1]); FILE *r = fopen(f, "r"); char l2[600], *y[9]; while (r && fgets(l2, sizeof l2, r)) { if (strncmp(l2, "STAGE |", 7)) continue; if (split(l2, y, 8) < 7) continue; char id[96]; if (!strcmp(y[6], "toggle")) { snprintf(id, sizeof id, "ui_toggle:%s", y[1]); expect(id); } else { snprintf(id, sizeof id, "ui_step:%s:-1", y[1]); expect(id); snprintf(id, sizeof id, "ui_step:%s:+1", y[1]); expect(id); } } if (r) fclose(r); }
        else if (n >= 3 && !strcmp(x[0], "OPTIONS")) { char op[P], out[8192]; snprintf(op, sizeof op, "%s/%s", house, x[1]); char *av[] = { op, x[2], "options", NULL }; if (runv(av, out, sizeof out) == 0) for (char *l = strtok(out, "\n"); l; l = strtok(NULL, "\n")) { char *y[8]; if (split(l, y, 7) < 7) continue; char id[96]; if (atof(y[3]) == 0 && atof(y[4]) == 1) { snprintf(id, sizeof id, "ui_setopt:%s", y[0]); expect(id); } else { snprintf(id, sizeof id, "ui_setopt:%s:-1", y[0]); expect(id); snprintf(id, sizeof id, "ui_setopt:%s:+1", y[0]); expect(id); } } }
    }
    fclose(sp); int nexp = 0; for (int i = 0; i < NIDS; i++) nexp += IDS[i].expected; if (!nexp) { fprintf(stderr, "the spec lists no expected buttons\n"); return 2; }
    char ui[P], last[P]; snprintf(ui, sizeof ui, "%s/.hq_manager/ui.txt", inst); snprintf(last, sizeof last, "%s/.hq_manager/last.txt", inst);
    typedef struct { char text[200]; int n; } Msg; static Msg MS[80]; int nms = 0; static char bugs[200][300]; int nbug = 0; int restarts = 0, steps = 0, over = 0; static Btn B[200];
    static const char *badwords[] = { "Could not", "does not replay", "Unknown", "failed" };   /* a refusal such as "Cannot submit: ..." is correct behaviour, not a defect */
    for (; steps < maxsteps; steps++) {
        int pressed = 0; for (int i = 0; i < NIDS; i++) if (IDS[i].expected && IDS[i].count > 0) pressed++; if (pressed == nexp) break;
        { char *av[] = { (char *)proj, "/", "/", "--once", (char *)inst, NULL }; runv(av, NULL, 0); }
        int nb = read_buttons(ui, B, 200); if (!nb) { printf("NOBUTTONS|%d\n", steps); break; }
        { static char all[65536]; FILE *uf = fopen(ui, "r"); size_t k = uf ? fread(all, 1, sizeof all - 1, uf) : 0; all[k] = 0; if (uf) fclose(uf); over = strstr(all, "game is over") != NULL; }   /* the SCREEN says the game is over */
        int pick = -1; int g = 99; double bestc = 1e18;
        for (int i = 0; i < nb; i++) { char id[200]; snprintf(id, sizeof id, "%s:%s", B[i].verb, B[i].arg); Id *d = find(id, 1); if (!d) continue; int isw = !strcmp(B[i].verb, "ui_submit"), isn = !strcmp(B[i].verb, "ui_new"), isr = !strcmp(B[i].verb, "ui_restart"); int grp; double c = d->count + urand() * 0.5;
            int sw = !strcmp(B[i].verb, "ui_setopt") && !strchr(B[i].arg, ':');   /* a SWITCH option is pressed twice so the walk plays the default rules (the second press restores it) */
            if ((d->count < (d->rep ? d->rep : 1) && !isw && !isn && !isr) || (sw && d->count == 1)) grp = 0; else if (d->count == 0 && isw) grp = 1; else if (d->count == 0 && isn) grp = 2; else if (isr) grp = (over && restarts < 3) ? 2 : (restarts < 3 ? 4 : 9);   /* once the game is over a restart is wanted next */ else if (isn) grp = 8; else if (!strcmp(B[i].verb, "ui_page") && !strcmp(B[i].arg, "prev")) grp = 7;   /* backward navigation after its first press: a last resort (alternating prev and next cancels out and never reaches the Check page) */
            else grp = 3;
            if (grp < g || (grp == g && grp > 2 && c < bestc)) { g = grp; bestc = c; pick = i; }   /* lowest group wins; an unpressed group keeps its earliest button on screen */
        }
        if (pick < 0) { printf("STUCK|%d\n", steps); break; }
        char id[200]; snprintf(id, sizeof id, "%s:%s", B[pick].verb, B[pick].arg); Id *d = find(id, 1); d->count++; if (!strcmp(B[pick].verb, "ui_restart")) restarts++;
        { char *av[] = { (char *)proj, B[pick].verb, B[pick].arg, (char *)inst, NULL }; runv(av, NULL, 0); }
        if (getenv("WALK_TRACE")) fprintf(stderr, "STEP|%d|%s|group %d\n", steps, id, g);
        char msg[220] = ""; { FILE *f = fopen(last, "r"); if (f) { if (fgets(msg, sizeof msg, f)) msg[strcspn(msg, "\r\n")] = 0; fclose(f); } }
        int m; for (m = 0; m < nms; m++) if (!strcmp(MS[m].text, msg)) { MS[m].n++; break; } if (m == nms && nms < 80) { snprintf(MS[nms].text, sizeof MS[nms].text, "%s", msg); MS[nms++].n = 1; }
        for (unsigned k = 0; k < sizeof badwords / sizeof *badwords; k++) if (strcasestr(msg, badwords[k]) && nbug < 200) { snprintf(bugs[nbug++], sizeof bugs[0], "BUG|%d|%s|%s", steps, id, msg); break; }
    }
    int pressed = 0; for (int i = 0; i < NIDS; i++) if (IDS[i].expected && IDS[i].count > 0) pressed++;
    printf("COVERAGE|%d|%d|%d\n", pressed, nexp, steps); int unexp = 0;
    for (int i = 0; i < NIDS; i++) { if (IDS[i].expected && !IDS[i].count) printf("MISSING|%s\n", IDS[i].id); if (!IDS[i].expected && IDS[i].count) { printf("UNEXPECTED|%s\n", IDS[i].id); unexp++; } }
    for (int m = 0; m < nms; m++) printf("MSG|%d|%s\n", MS[m].n, MS[m].text); for (int b = 0; b < nbug; b++) puts(bugs[b]);
    return (pressed == nexp && !nbug && !unexp) ? 0 : 3;
}
