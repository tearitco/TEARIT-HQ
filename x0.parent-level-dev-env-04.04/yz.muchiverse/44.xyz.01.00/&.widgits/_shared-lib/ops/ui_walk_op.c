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
#include <sys/stat.h>
#include <time.h>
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
/* FILM MODE (live mode plus env UI_SHOT_ALL=1): photograph EVERY successful press (after the screen settles) and append one row to <UI_SHOT_DIR>/shots.tsv: step, button id, button label, page title, the app's answer, png name. The film builder reads that manifest; the narrator turns each row into a fixed template line (no free text, no model). */
/* LIVE MODE (env UI_LIVE_PID = the window's pid, UI_LIVE_WIN, UI_SHOT_DIR, UI_SHOT_OP, UI_LIVE_XY "x y"): the window's own module publishes ui.txt, a press is the button's TYPED NAV NUMBER (10 + its index) and Enter through the per-pid relay file
 * (proven 2026-11-29: digits 1,3 + Enter fired nav 13 once); after each press wait (blocking nanosleep, never a spin) for ui.txt to change, then photograph the first press of every id. A hot machine pauses the walk. */
static void nap(long ms) { struct timespec t = { ms / 1000, (ms % 1000) * 1000000L }; nanosleep(&t, NULL); }
/* FITS ON SCREEN: a rough row count of a projection (title 1, each info text ceil(len/40), each button ceil((len+4)/34), the message row ceil(len/40)); a phone screen shows about 20 rows. Calibrated on the real window 2026-11-29: the Game setup page (estimate 19) fits with about three rows to spare; the old Decide page (13 buttons) and the Check page of quarter 3 pushed buttons below the fold. */
static int est_rows(const char *all) { int rows = 1; char *cp = strdup(all); for (char *ln = strtok(cp, "\n"); ln; ln = strtok(NULL, "\n")) { char *e = strchr(ln, '='); if (!e) continue; size_t n; while (e[1] == ' ') e++; n = strlen(e + 1); while (n && e[1 + n - 1] == ' ') n--; if ((!strncmp(ln, "i_", 2) && strstr(ln, "_text=")) || !strncmp(ln, "m_0_text=", 9)) { if (n) rows += ((int)n + 39) / 40; } else if (!strncmp(ln, "a_", 2) && strstr(ln, "_label=")) rows += ((int)n + 4 + 33) / 34; } free(cp); return rows; }
static long long fsig(const char *p) { struct stat s; if (stat(p, &s)) return -1; return (long long)s.st_size * 1000003LL + s.st_mtim.tv_sec * 1000LL + s.st_mtim.tv_nsec / 1000000; }
static int temp_mc(void) { FILE *f = fopen("/sys/class/hwmon/hwmon2/temp1_input", "r"); int t = 0; if (f) { if (fscanf(f, "%d", &t) != 1) t = 0; fclose(f); } return t; }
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
    const char *lpid = getenv("UI_LIVE_PID"), *lwin = getenv("UI_LIVE_WIN"), *shotdir = getenv("UI_SHOT_DIR"), *shotop = getenv("UI_SHOT_OP"), *lxy = getenv("UI_LIVE_XY"); int live = lpid != NULL, shots = 0, noeff = 0; char relay[P] = ""; if (live) snprintf(relay, sizeof relay, "%s/#.desktop/entity_menu_history/%s.txt", house, lpid);
    char ui[P], last[P]; snprintf(ui, sizeof ui, "%s/.hq_manager/ui.txt", inst); snprintf(last, sizeof last, "%s/.hq_manager/last.txt", inst);
    typedef struct { char text[200]; int n; } Msg; static Msg MS[80]; int nms = 0; static char bugs[200][300]; int nbug = 0; static char ovt[40][80]; static int ovr[40], nov = 0; int restarts = 0, steps = 0, over = 0, refused = 0, dp_n = 0;   /* dp_n: decisions pages visited this quarter (later controls sit on pages 2 to 4) */   /* refused: the last submit was refused, so wander (least pressed) until it works; otherwise move FORWARD */ static Btn B[200];
    static const char *badwords[] = { "Could not", "does not replay", "Unknown", "failed" };   /* a refusal such as "Cannot submit: ..." is correct behaviour, not a defect */
    for (; steps < maxsteps; steps++) {
        int pressed = 0; for (int i = 0; i < NIDS; i++) if (IDS[i].expected && IDS[i].count > 0) pressed++; if (pressed == nexp) break;
        if (live) { int waited = 0; while (temp_mc() > 74000 && waited < 600) { nap(5000); waited += 5; } }   /* hot machine: pause (a blocking nap), never spin */
        else { char *av[] = { (char *)proj, "/", "/", "--once", (char *)inst, NULL }; runv(av, NULL, 0); }
        int nb = read_buttons(ui, B, 200); if (!nb) { printf("NOBUTTONS|%d\n", steps); break; }
        { static char all[65536]; FILE *uf = fopen(ui, "r"); size_t k = uf ? fread(all, 1, sizeof all - 1, uf) : 0; all[k] = 0; if (uf) fclose(uf); over = strstr(all, "game is over") != NULL;
          { char title[80] = ""; char *u = strstr(all, "page_title="); if (u) { u += 11; size_t n = strcspn(u, "\r\n"); if (n > 79) n = 79; memcpy(title, u, n); title[n] = 0; } int er = est_rows(all); int t; for (t = 0; t < nov; t++) if (!strcmp(ovt[t], title)) break; if (t == nov && nov < 40) { snprintf(ovt[nov], sizeof ovt[nov], "%s", title); ovr[nov++] = er; } else if (t < nov && er > ovr[t]) ovr[t] = er; } }   /* the SCREEN says the game is over */
        int pick = -1; int g = 99; double bestc = 1e18;
        for (int i = 0; i < nb; i++) { char id[200]; snprintf(id, sizeof id, "%s:%s", B[i].verb, B[i].arg); Id *d = find(id, 1); if (!d) continue; int isw = !strcmp(B[i].verb, "ui_submit"), isn = !strcmp(B[i].verb, "ui_new"), isr = !strcmp(B[i].verb, "ui_restart"); int grp; double c = d->count + urand() * 0.5; int fwd = !strcmp(B[i].verb, "ui_page") && !strcmp(B[i].arg, "next") && !refused && !over;   /* forward navigation first: a quarter takes about five presses, not a hundred */
            if (fwd) c = -1; if (!strcmp(B[i].verb, "ui_submit") && !refused) c = -2;
            if (!strcmp(B[i].verb, "ui_dpage") && dp_n < 5 && !over) c = -3;   /* later-quarter controls sit on the second decisions page: visit it once per quarter */   /* on the Check page, submit beats moving on */
            int sw = !strcmp(B[i].verb, "ui_setopt") && !strchr(B[i].arg, ':');   /* a SWITCH option is pressed twice so the walk plays the default rules (the second press restores it) */
            if ((d->count < (d->rep ? d->rep : 1) && !isw && !isn && !isr) || (sw && d->count == 1)) grp = 0; else if (d->count == 0 && isw) grp = 1; else if (d->count == 0 && isn) grp = 2; else if (isr) grp = (over && restarts < 3) ? 2 : (restarts < 3 ? 4 : 9);   /* once the game is over a restart is wanted next */ else if (isn) grp = 8; else if (!strcmp(B[i].verb, "ui_page") && !strcmp(B[i].arg, "prev")) grp = 7;   /* backward navigation after its first press: a last resort (alternating prev and next cancels out and never reaches the Check page) */
            else grp = 3;
            if (grp < g || (grp == g && grp > 2 && c < bestc)) { g = grp; bestc = c; pick = i; }   /* lowest group wins; an unpressed group keeps its earliest button on screen */
        }
        if (pick < 0) { printf("STUCK|%d\n", steps); break; }
        char id[200]; snprintf(id, sizeof id, "%s:%s", B[pick].verb, B[pick].arg); Id *d = find(id, 1); d->count++; if (!strcmp(B[pick].verb, "ui_restart")) restarts++;
        if (live) {
            static int pbase[32]; static char ptitle[32][80]; static int npt = 0; char title[80] = ""; { char *u; static char all2[65536]; FILE *uf = fopen(ui, "r"); size_t k = uf ? fread(all2, 1, sizeof all2 - 1, uf) : 0; all2[k] = 0; if (uf) fclose(uf); u = strstr(all2, "page_title="); if (u) { u += 11; size_t n = strcspn(u, "\r\n"); if (n > 79) n = 79; memcpy(title, u, n); title[n] = 0; } }
            int pi2 = -1; for (int t = 0; t < npt; t++) if (!strcmp(ptitle[t], title)) pi2 = t; if (pi2 < 0 && npt < 32) { pi2 = npt++; snprintf(ptitle[pi2], sizeof ptitle[pi2], "%s", title); pbase[pi2] = 10; } if (pi2 < 0) pi2 = 0;   /* the nav base is learned per page: a page that overflows puts its two scroll arrows first (base 14), others start at 10 */
            char lastp[P]; snprintf(lastp, sizeof lastp, "%s/.hq_manager/lastpress.txt", inst); int done = 0;
            if (lxy && steps % 10 == 0) { char xy[64]; snprintf(xy, sizeof xy, "%s", lxy); char *sp = strchr(xy, ' '); if (sp) { *sp = 0; char *mv[] = { "/usr/bin/xdotool", "mousemove", xy, sp + 1, NULL }; runv(mv, NULL, 0); } }
            for (int attempt = 0; attempt < 4 && !done; attempt++) {
                long long lb = fsig(lastp); int nav = pbase[pi2] + pick; char digits[16]; snprintf(digits, sizeof digits, "%d", nav); FILE *rf = fopen(relay, "a"); if (rf) { for (char *dch = digits; *dch; dch++) fprintf(rf, "KEY_PRESSED: %d\n", (int)*dch); fprintf(rf, "KEY_PRESSED: 13\n"); fclose(rf); }
                int ex = 0; for (int w2 = 0; w2 < 50; w2++) { nap(150); if (fsig(lastp) != lb) { ex = 1; break; } }
                if (!ex) { noeff++; printf("NOEFFECT|%d|%s|nav %d on page %s\n", steps, id, nav, title); pbase[pi2] = pbase[pi2] == 10 ? 14 : (pbase[pi2] == 14 ? 12 : 10); continue; }
                char got[200] = ""; { FILE *lf = fopen(lastp, "r"); if (lf) { if (fgets(got, sizeof got, lf)) got[strcspn(got, "\r\n")] = 0; fclose(lf); } }
                if (!strcmp(got, id)) { done = 1; break; }
                int ja = -1; for (int j = 0; j < nb; j++) { char bid[200]; snprintf(bid, sizeof bid, "%s:%s", B[j].verb, B[j].arg); if (!strcmp(bid, got)) ja = j; }
                { Id *ad = find(got, 1); if (ad) ad->count++; } printf("MISPRESS|%d|wanted %s|got %s|nav %d on page %s\n", steps, id, got, nav, title);   /* the press really executed the OTHER button: it counts for that one */
                if (ja >= 0) pbase[pi2] = nav - ja; else pbase[pi2] += 2;
                nap(900);
            }
            nap(900); if (!done) { d->count--; if (d->count < 0) d->count = 0; }
            else if (shotdir && shotop && lwin && (d->count == 1 || getenv("UI_SHOT_ALL"))) { char png[P], nm[120]; snprintf(nm, sizeof nm, "%s", id); for (char *q = nm; *q; q++) if (*q == ':' || *q == '/' || *q == '+') *q = '_'; snprintf(png, sizeof png, "%s/%03d-%s.png", shotdir, steps, nm); char *sh[] = { (char *)shotop, (char *)lwin, png, NULL }; runv(sh, NULL, 0); shots++;
                if (getenv("UI_SHOT_ALL")) { char lastm[220] = ""; { FILE *lf2 = fopen(last, "r"); if (lf2) { if (fgets(lastm, sizeof lastm, lf2)) lastm[strcspn(lastm, "\r\n")] = 0; fclose(lf2); } } char lab[100]; snprintf(lab, sizeof lab, "%s", B[pick].label); char *lp2 = lab; while (*lp2 == ' ') lp2++; size_t ll = strlen(lp2); while (ll && lp2[ll - 1] == ' ') lp2[--ll] = 0; char mf[P]; snprintf(mf, sizeof mf, "%s/shots.tsv", shotdir); FILE *mfp = fopen(mf, "a"); if (mfp) { fprintf(mfp, "%d\t%s\t%s\t%s\t%s\t%03d-%s.png\n", steps, id, lp2, title, lastm, steps, nm); fclose(mfp); } } }
        } else { char *av[] = { (char *)proj, B[pick].verb, B[pick].arg, (char *)inst, NULL }; runv(av, NULL, 0); }
        if (getenv("WALK_TRACE")) fprintf(stderr, "STEP|%d|%s|group %d\n", steps, id, g);
        char msg[220] = "";   /* (the answer of the press just made) */ { FILE *f = fopen(last, "r"); if (f) { if (fgets(msg, sizeof msg, f)) msg[strcspn(msg, "\r\n")] = 0; fclose(f); } }
        if (!strcmp(B[pick].verb, "ui_dpage")) dp_n++; if (!strncmp(msg, "Quarter ", 8)) dp_n = 0;
        refused = !strncmp(msg, "Cannot submit", 13) ? 1 : (!strncmp(msg, "Quarter ", 8) ? 0 : refused);
        int m; for (m = 0; m < nms; m++) if (!strcmp(MS[m].text, msg)) { MS[m].n++; break; } if (m == nms && nms < 80) { snprintf(MS[nms].text, sizeof MS[nms].text, "%s", msg); MS[nms++].n = 1; }
        for (unsigned k = 0; k < sizeof badwords / sizeof *badwords; k++) if (strcasestr(msg, badwords[k]) && nbug < 200) { snprintf(bugs[nbug++], sizeof bugs[0], "BUG|%d|%s|%s", steps, id, msg); break; }
    }
    int pressed = 0; for (int i = 0; i < NIDS; i++) if (IDS[i].expected && IDS[i].count > 0) pressed++;
    printf("COVERAGE|%d|%d|%d\n", pressed, nexp, steps); if (live) printf("LIVE|shots=%d|noeffect=%d\n", shots, noeff); int unexp = 0;
    for (int i = 0; i < NIDS; i++) { if (IDS[i].expected && !IDS[i].count) printf("MISSING|%s\n", IDS[i].id); if (!IDS[i].expected && IDS[i].count) { printf("UNEXPECTED|%s\n", IDS[i].id); unexp++; } }
    int overflow = 0; for (int t = 0; t < nov; t++) { printf("ROWS|%s|%d\n", ovt[t], ovr[t]); if (ovr[t] > 20) { printf("OVERFLOW|%s|%d|20\n", ovt[t], ovr[t]); overflow++; } }
    for (int m = 0; m < nms; m++) printf("MSG|%d|%s\n", MS[m].n, MS[m].text); for (int b = 0; b < nbug; b++) puts(bugs[b]);
    return (pressed == nexp && !nbug && !unexp && !overflow) ? 0 : 3;
}
