/* rmmc_verb - the ENGINE of the rmmc verb pages (BOOK 16.game/EVENT-VERB-PAGES-DESIGN.md; the registered command rmmc_verb; same shape as tearit-map/ops/tearit_verb.c, D137).
 *   rmmc_verb.+x <verb>     (lower case, the page name) with the rest of the call in the environment word GAME_ARG (space separated: x z for spawn, a direction for walk and face, who for seat)
 * A page (@.apps/rmmc/events/<verb>/, written by verbgen from verbs.pdl, played by play_event.sh) runs this. It calls ONE rule op, vox_op (walk, face, jump, reset, seat, move), on the rmmc LEDGER, then
 * rmmc_project_op to redraw the PROJECTION the engine reads, and writes play/result.txt ("ok" or "refused: <reason> [exit N]", a PROJECTION; the ledger is the authority).
 * Environment: RMMC_LEDGER (default <house>/@.apps/rpg-edit-hq/state/games/rmmc/game/ledger.txt: the editor instance, never the shared #.desktop/vox_ledger.txt), RMMC_DESK (the projection folder, default the island desk of this book),
 *   RMMC_SEED (default <desk>/seed), RMMC_ACTOR (default asa), RMMC_CALLER (human or harness: when set, it must equal the actor's seat row or the verb refuses with exit 24 and writes NOTHING; unset = a direct call, no check).
 * shoot (D158): a held item with a GUN row (rules.pdl) is fired by `mine`, or the page `shoot` fires GAME_ARG "weapon [aim]".
 * Exit: 0 accepted; vox_op's own code when it refuses (10 unknown actor, 11 off the island, 14 ledger not reproducible, 15 no ground, 18 blocked); 24 not your seat; 2 unknown verb or bad argument (mine place pick: not wired).
 * Only the verbs named below are accepted (verbgen check reads the verb comparisons below against verbs.pdl).
 * Build: gcc -std=gnu11 -Wall -Wextra -O2 -o +x/rmmc_verb.+x rmmc_verb.c */
#define _POSIX_C_SOURCE 200809L
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
static int known(const char *v) {
    return !strcmp(v, "spawn") || !strcmp(v, "walk") || !strcmp(v, "face") || !strcmp(v, "jump") || !strcmp(v, "reset") || !strcmp(v, "seat") || !strcmp(v, "mine") || !strcmp(v, "place") || !strcmp(v, "craft") || !strcmp(v, "shoot") || !strcmp(v, "ride") || !strcmp(v, "refuel") || !strcmp(v, "panel") || !strcmp(v, "lever") || !strcmp(v, "animal") || !strcmp(v, "survival") || !strcmp(v, "eat") || !strcmp(v, "sleep"); }   /* D208: the helm popup's Yes button runs the CLI, so the vehicle verbs are known to it */
static int rule_int(const char *dir, const char *key, int def) {   /* one number of the vox rules.pdl (RULE | key | value), def when absent: the keys read it, the rule is data (D207) */
    char p[PATH_MAX + 32], l[300]; snprintf(p, sizeof p, "%s/rules.pdl", dir); FILE *f = fopen(p, "r"); if (!f) return def; int v = def;
    while (fgets(l, sizeof l, f)) { char k[64], n[16]; if (sscanf(l, " RULE | %63[^| ] | %15s", k, n) == 2 && !strcmp(k, key)) { v = atoi(n); break; } }
    fclose(f); return v;
}
static int run(char *const av[], char *out, size_t osz) {
    int p[2]; if (pipe(p)) return 2; pid_t c = fork(); if (c < 0) return 2;
    if (c == 0) { alarm(20); dup2(p[1], 1); dup2(p[1], 2); close(p[0]); close(p[1]); execv(av[0], av); _exit(127); }
    close(p[1]); size_t n = 0; ssize_t k; while (n < osz - 1 && (k = read(p[0], out + n, osz - 1 - n)) > 0) n += (size_t)k; out[n] = 0; close(p[0]);
    int st = 0; waitpid(c, &st, 0); char *e = strchr(out, '\n'); if (e) *e = 0; return WIFEXITED(st) ? WEXITSTATUS(st) : 99; }
static void result(const char *rp, int code, const char *out) { FILE *f = fopen(rp, "w"); if (f) { if (code == 0) fputs("ok\n", f); else fprintf(f, "refused: %s [exit %d]\n", out[0] ? out : "no reason given", code); fclose(f); } }
/* the picked hotbar item is a TOOL when vox/rules.pdl has a TOOL row of that name (hand excluded): data decides, no tool list in C */
/* creative mode (rmmc_mode_op, default OFF): only then does the verb layer write the hotbar GIVE rows below */
static int creative_on(const char *book) { char p[PATH_MAX + 96], l[64]; snprintf(p, sizeof p, "%s/play/creative.txt", book); FILE *f = fopen(p, "r"); if (!f) return 0; int on = 0; while (fgets(l, sizeof l, f)) if (!strncmp(l, "creative=1", 10)) on = 1; fclose(f); return on; }
static int picked_tool(const char *book, const char *data, char *out, size_t n) {
    char pp[PATH_MAX + 96], item[64] = ""; snprintf(pp, sizeof pp, "%s/play/pick.txt", book); FILE *f = fopen(pp, "r"); if (!f) return 0;
    if (fgets(item, sizeof item, f)) item[strcspn(item, "\r\n'| ")] = 0; fclose(f); if (!item[0] || !strcmp(item, "hand")) return 0;
    char rp[PATH_MAX + 96], l[256]; snprintf(rp, sizeof rp, "%s/rules.pdl", data); f = fopen(rp, "r"); if (!f) return 0; int ok = 0;
    while (fgets(l, sizeof l, f)) { char k[16], a[64]; if (sscanf(l, " %15[^| ] | %63[^| \r\n]", k, a) == 2 && !strcmp(k, "TOOL") && !strcmp(a, item)) { ok = 1; break; } }
    fclose(f); if (ok) snprintf(out, n, "%s", item); return ok; }
/* a held item with a GUN row in vox/rules.pdl is FIRED by the use key (b) instead of swung (D158): data decides, no weapon list in C. Returns 1 and the item name when `item` (or, when item is empty, the picked hotbar item) has a GUN row */
static int is_gun(const char *data, const char *item) {
    if (!item[0]) return 0; char rp[PATH_MAX + 96], l[256]; snprintf(rp, sizeof rp, "%s/rules.pdl", data); FILE *f = fopen(rp, "r"); if (!f) return 0; int ok = 0;
    while (fgets(l, sizeof l, f)) { char k[16], a[64]; if (sscanf(l, " %15[^| ] | %63[^| \r\n]", k, a) == 2 && !strcmp(k, "GUN") && !strcmp(a, item)) { ok = 1; break; } }
    fclose(f); return ok; }
static int picked_gun(const char *book, const char *data, char *out, size_t n) {
    char pp[PATH_MAX + 96], item[64] = ""; snprintf(pp, sizeof pp, "%s/play/pick.txt", book); FILE *f = fopen(pp, "r"); if (!f) return 0;
    if (fgets(item, sizeof item, f)) item[strcspn(item, "\r\n'| ")] = 0; fclose(f); if (!is_gun(data, item)) return 0; snprintf(out, n, "%s", item); return 1; }
/* facing from the LEDGER, by the rule the projection draws with (rmmc_project_op: the last horizontal MOVE delta or the last FACE row, whichever is later; a jump moves only in y and keeps it): so what she visibly faces is the column mine and place act on */
static char facing_of(const char *ledger, const char *actor) {
    FILE *f = fopen(ledger, "r"); if (!f) return 0; char l[256], dir = 0; int px = 0, pz = 0, have = 0;
    while (fgets(l, sizeof l, f)) { char k[16], a[64], b[32], c[32], d[32];
        if (sscanf(l, "%15s | %63s | %31s | %31s | %31s", k, a, b, c, d) >= 3 && !strcmp(a, actor)) {
            if (!strcmp(k, "FACE") && strlen(b) == 1 && strchr("nesw", b[0])) dir = b[0];
            else if (!strcmp(k, "MOVE")) { int x = atoi(b), z = atoi(d); if (have) { if (x > px) dir = 'e'; else if (x < px) dir = 'w'; else if (z > pz) dir = 's'; else if (z < pz) dir = 'n'; } px = x; pz = z; have = 1; } } }
    fclose(f); return dir; }
int main(int argc, char **argv) {
    if (argc < 2 || (!known(argv[1]))) { fprintf(stderr, "rmmc_verb: unknown verb\n"); return 2; }
    const char *v = argv[1], *arg = getenv("GAME_ARG"); if (!arg) arg = "";
    for (const char *c = arg; *c; c++) if (*c == '\n' || *c == '\r' || *c == '\'' || *c == '|' || (unsigned char)*c < 32) { fprintf(stderr, "rmmc_verb: bad argument\n"); return 2; }
    char a1[64] = "", a2[64] = ""; { char t[256]; snprintf(t, sizeof t, "%s", arg); for (char *c = t; *c; c++) if (*c == ',') *c = ' '; if (sscanf(t, "%63s %63s", a1, a2) < 0) a1[0] = 0; }
    if ((!strcmp(v, "walk") || !strcmp(v, "face")) && (strlen(a1) != 1 || !strchr("nesw", a1[0]))) { fprintf(stderr, "rmmc_verb: %s needs n, e, s or w\n", v); return 2; }
    int sx = 0, sz = 0; if (!strcmp(v, "spawn") && (!a1[0] || !a2[0] || sscanf(a1, "%d", &sx) != 1 || sscanf(a2, "%d", &sz) != 1)) { fprintf(stderr, "rmmc_verb: spawn needs x z\n"); return 2; }
    if (!strcmp(v, "seat") && strcmp(a1, "human") && strcmp(a1, "harness")) { fprintf(stderr, "rmmc_verb: seat needs human or harness\n"); return 2; }
    char self[PATH_MAX]; if (!realpath(argv[0], self)) return 2;
    char house[PATH_MAX]; snprintf(house, sizeof house, "%s", self); for (int i = 0; i < 5; i++) { char *s = strrchr(house, '/'); if (!s) return 2; *s = 0; }   /* <house>/@.apps/rmmc/ops/+x/<this> */
    char xo[PATH_MAX + 16]; snprintf(xo, sizeof xo, "%s/xyzfs", house); struct stat st; if (stat(xo, &st) != 0) { fprintf(stderr, "rmmc_verb: house not found above %s\n", self); return 2; }
    static char book[PATH_MAX + 32], vop[PATH_MAX + 64], pop[PATH_MAX + 64], data[PATH_MAX + 64], led[PATH_MAX + 128], desk[PATH_MAX + 160], seed[PATH_MAX + 200], pose[PATH_MAX + 64], hm[PATH_MAX + 96], rp[PATH_MAX + 80], dir[PATH_MAX + 64];
    static char gymop[PATH_MAX + 128], gymrules[PATH_MAX + 128], gymled[PATH_MAX + 160];   /* D229: the lever gym (op, its rules, its own ledger beside the game ledger) */
    static char ewin[PATH_MAX + 128], einst[PATH_MAX + 128];   /* D215: the cabin panel talks to the elevator window op (its instance and op) */
    snprintf(ewin, sizeof ewin, "%s/@.apps/nand-logic/museum/elevator/window/ops/+x/elev_win.+x", house); snprintf(einst, sizeof einst, "%s/@.apps/nand-logic/museum/elevator/window/instances/elevator", house);
    if (getenv("RMMC_ELEV_INSTANCE") && *getenv("RMMC_ELEV_INSTANCE")) snprintf(einst, sizeof einst, "%s", getenv("RMMC_ELEV_INSTANCE"));   /* a harness points the panel at a scratch elevator */
    snprintf(book, sizeof book, "%s/@.apps/rmmc", house); snprintf(vop, sizeof vop, "%s/@.apps/vox/ops/+x/vox_op.+x", house); snprintf(pop, sizeof pop, "%s/ops/+x/rmmc_project_op.+x", book);
    snprintf(data, sizeof data, "%s/vox", book); snprintf(pose, sizeof pose, "%s/pose.pdl", book); snprintf(hm, sizeof hm, "%s/vox/terrain.heightmap", book);
    const char *e = getenv("RMMC_LEDGER"); if (e && *e) snprintf(led, sizeof led, "%s", e); else snprintf(led, sizeof led, "%s/@.apps/rpg-edit-hq/state/games/rmmc/game/ledger.txt", house);
    snprintf(gymop, sizeof gymop, "%s/@.apps/simple-machines/ops/+x/gym_op.+x", house); snprintf(gymrules, sizeof gymrules, "%s/@.apps/simple-machines/rules.pdl", house); { snprintf(gymled, sizeof gymled, "%s", led); char *sl = strrchr(gymled, '/'); if (sl) snprintf(sl, 20, "/gym_ledger.txt"); else snprintf(gymled, sizeof gymled, "gym_ledger.txt"); } e = getenv("RMMC_GYM_LEDGER"); if (e && *e) snprintf(gymled, sizeof gymled, "%s", e);
    static char anop[PATH_MAX + 128], andata[PATH_MAX + 128], anled[PATH_MAX + 160];   /* D233: the passive animals (op, its data, its own ledger beside the game ledger) */
    snprintf(anop, sizeof anop, "%s/ops/+x/animal_op.+x", book); snprintf(andata, sizeof andata, "%s/animals.pdl", book); { snprintf(anled, sizeof anled, "%s", led); char *sl = strrchr(anled, '/'); if (sl) snprintf(sl, 24, "/animal_ledger.txt"); else snprintf(anled, sizeof anled, "animal_ledger.txt"); } e = getenv("RMMC_ANIMAL_LEDGER"); if (e && *e) snprintf(anled, sizeof anled, "%s", e);
    e = getenv("RMMC_DESK"); if (e && *e) snprintf(desk, sizeof desk, "%s", e); else snprintf(desk, sizeof desk, "%s/rmmc-pchq/pieces/system/maps/rmmc/rmmc-0001", book);
    e = getenv("RMMC_SEED"); if (e && *e) snprintf(seed, sizeof seed, "%s", e); else snprintf(seed, sizeof seed, "%s/seed", desk);
    const char *actor = getenv("RMMC_ACTOR"); if (!actor || !*actor) actor = "asa";
    { char d[PATH_MAX + 130]; snprintf(d, sizeof d, "%s", led); for (char *p = d + 1; *p; p++) if (*p == '/') { *p = 0; mkdir(d, 0755); *p = '/'; } char *sl = strrchr(d, '/'); if (sl) { *sl = 0; mkdir(d, 0755); } }   /* the ledger folder is made on the first verb (mkdir -p) */
    snprintf(dir, sizeof dir, "%s/play", book); mkdir(dir, 0755); snprintf(rp, sizeof rp, "%s/result.txt", dir);
    char out[600] = "", gunname[64] = ""; int code = 0;
    { const char *who = getenv("RMMC_CALLER");   /* the seat check: nothing is written when it is not this caller's turn */
      if (who && *who && strcmp(v, "seat")) { char *av[] = { vop, "seat", data, led, (char *)actor, NULL }; char o2[200]; int c2 = run(av, o2, sizeof o2);
          if (c2 == 0 && strncmp(o2, "seat=", 5) == 0 && strcmp(o2 + 5, who)) { snprintf(out, sizeof out, "not your seat (the seat is %s)", o2 + 5); result(rp, 24, out); fprintf(stderr, "%s\n", out); return 24; } } }
    if (!strcmp(v, "spawn")) { char gx[32], gz[32], o2[200]; snprintf(gx, sizeof gx, "%d", sx); snprintf(gz, sizeof gz, "%d", sz); char *g[] = { vop, "ground", data, led, gx, gz, NULL }; int c2 = run(g, o2, sizeof o2);
        int top = -1; if (c2 == 0) sscanf(o2, "top=%d", &top);
        if (c2 != 0 || top < 0) { snprintf(out, sizeof out, "no ground at %d,%d", sx, sz); code = 11; }
        else { char my[32]; snprintf(my, sizeof my, "%d", top + 1); char *av[] = { vop, "move", data, led, (char *)actor, gx, my, gz, NULL }; code = run(av, out, sizeof out); } }
    else if (!strcmp(v, "walk")) {   /* D201 (C1): in a car the arrow keys DRIVE: up = throttle 100, down = throttle -100 (brakes, then reverses), left or right = throttle 100 with a steer; on foot it is the walk it always was */
        char o2[200]; char *wa[] = { vop, "where", data, led, (char *)actor, NULL }; int incar = run(wa, o2, sizeof o2) == 0 && strstr(o2, " car=") != NULL;
        if (incar) {
            char vid[32] = "", vo[600] = ""; const char *cp = strstr(o2, " car="); snprintf(vid, sizeof vid, "%.30s", cp + 5); vid[strcspn(vid, " \n")] = 0;
            { char *vs[] = { vop, "vstate", data, led, vid, NULL }; run(vs, vo, sizeof vo); }
            if (strstr(vo, " flight=1")) {   /* D207: a ROCKET (a model with a thruster): up = full thrust for RULE rocket_key_rows steps, down = engine off for as many (coast), left or right = pitch the nose one step, one step of time */
                char rows[16] = "1", *thr = "0", *st = "-"; int nr = rule_int(data, "rocket_key_rows", 50);
                if (a1[0] == 'n') { thr = "100"; snprintf(rows, sizeof rows, "%d", nr); } else if (a1[0] == 's') snprintf(rows, sizeof rows, "%d", nr); else st = a1[0] == 'w' ? "l" : "r";
                char *av[] = { vop, "drive", data, led, (char *)actor, thr, st, "0", rows, NULL }; code = run(av, out, sizeof out); }
            else { const char *thr = a1[0] == 's' ? "-100" : "100", *st = a1[0] == 'w' ? "l" : a1[0] == 'e' ? "r" : "-"; char *av[] = { vop, "drive", data, led, (char *)actor, (char *)thr, (char *)st, "0", NULL }; code = run(av, out, sizeof out); } }
        else { char *av[] = { vop, "walk", data, led, (char *)actor, a1, NULL }; code = run(av, out, sizeof out); } }
    else if (!strcmp(v, "panel")) {   /* D215 (2026-12-01): a press on the numbered cabin panel: floor a1 (0, 1 or 2) is a CALL through elev_win (the window and the game share one ledger op) */
        if (strlen(a1) != 1 || a1[0] < 48 || a1[0] > 50) { fprintf(stderr, "rmmc_verb: panel needs a floor 0, 1 or 2\n"); return 2; }
        char *av[] = { ewin, "call", a1, einst, NULL }; code = run(av, out, sizeof out);
    }
    else if (!strcmp(v, "refuel")) { char nn[16]; snprintf(nn, sizeof nn, "%d", a1[0] ? atoi(a1) : 1); char *av[] = { vop, "refuel", data, led, (char *)actor, nn, NULL }; code = run(av, out, sizeof out); }   /* D202 (C3): fuel items from the bag into the nearest car */
    else if (!strcmp(v, "ride")) { char *av[] = { vop, "ride", data, led, (char *)actor, NULL }; code = run(av, out, sizeof out); }   /* D201 (C1): one key to get in (nearest car in reach, opens the driver door, sits) and out */
    else if (!strcmp(v, "lever")) {   /* D229: the lever gym. GAME_ARG = build | load [mN] | board | push; the rules are gym_op (hash-chained GYM rows in gym_ledger.txt beside the game ledger), the physics lever_op. build puts the lever two cells east of her; board needs her to STAND on the effort plate (she walks there with the ordinary walk verb). */
        char o2[200]; int ax = 0, ay = 0, az = 0; char *wa[] = { vop, "where", data, led, (char *)actor, NULL };
        if (!strcmp(a1, "auto")) {   /* the KEY h (D229): the next valid step, read from the gym ledger: nothing built = build; no load = load; nobody aboard = board (refused until she stands on the plate); else push. The key holds no rule: it only picks a verb. */
            char st[300], ab[64] = "-"; long long ld = 0; char *sv[] = { gymop, gymrules, gymled, "state", NULL };
            if (run(sv, st, sizeof st) != 0) snprintf(a1, sizeof a1, "build");
            else { char *q = strstr(st, "load_mN="); if (q) ld = atoll(q + 8); q = strstr(st, "aboard="); if (q) sscanf(q + 7, "%63s", ab); snprintf(a1, sizeof a1, "%s", ld < 1 ? "load" : !strcmp(ab, "-") ? "board" : "push"); } }
        if (!strcmp(a1, "build") || !strcmp(a1, "board")) {
            if (run(wa, o2, sizeof o2) != 0 || sscanf(o2, "at=%d,%d,%d", &ax, &ay, &az) != 3) { snprintf(out, sizeof out, "no such actor"); code = 10; }
            else if (!strcmp(a1, "build")) { char xs[16], zs[16], kd[32] = "lever"; snprintf(xs, sizeof xs, "%d", ax + 2); snprintf(zs, sizeof zs, "%d", az);
                if (a2[0]) snprintf(kd, sizeof kd, "%s", a2); else { char kp[PATH_MAX + 96], kl[32] = ""; snprintf(kp, sizeof kp, "%s/play/gym_kind.txt", book); FILE *kf = fopen(kp, "r"); if (kf) { if (fgets(kl, sizeof kl, kf)) kl[strcspn(kl, "\r\n")] = 0; fclose(kf); } if (kl[0]) snprintf(kd, sizeof kd, "%s", kl); }   /* no kind given: the PREFERENCE file play/gym_kind.txt (lever kind <name>), else the lever */
                char *av[] = { gymop, gymrules, gymled, "build", kd, xs, zs, NULL }; code = run(av, out, sizeof out); }   /* dimensions: RULE gym_default_<kind>_p1/p2 */
            else { char o3[200]; int px = -1, pz = -1; char *pv[] = { gymop, gymrules, gymled, "plate", NULL }; code = run(pv, o3, sizeof o3);
                if (code == 0 && sscanf(o3, "plate=%d,%d", &px, &pz) == 2 && (ax != px || az != pz)) { snprintf(out, sizeof out, "walk onto the effort plate first: it is the cell %d,%d", px, pz); code = 13; }
                else if (code != 0) snprintf(out, sizeof out, "%s", o3);
                else { char *av[] = { gymop, gymrules, gymled, "board", (char *)actor, NULL }; code = run(av, out, sizeof out); } } }
        else if (!strcmp(a1, "next")) {   /* the KEY n (D229): the next machine in the order lever pulley incline wheel wedge screw, a PREFERENCE (play/gym_kind.txt), never a ledger row */
            static const char *kn[] = { "lever", "pulley", "incline", "wheel", "wedge", "screw" }; char kp[PATH_MAX + 96], cur[32] = "lever"; snprintf(kp, sizeof kp, "%s/play/gym_kind.txt", book); FILE *kf = fopen(kp, "r"); if (kf) { if (fgets(cur, sizeof cur, kf)) cur[strcspn(cur, "\r\n")] = 0; fclose(kf); }
            int ci = 0; for (int i = 0; i < 6; i++) if (!strcmp(cur, kn[i])) ci = i; kf = fopen(kp, "w"); if (kf) { fprintf(kf, "%s\n", kn[(ci + 1) % 6]); fclose(kf); code = 0; } else { snprintf(out, sizeof out, "cannot write %s", kp); code = 3; } }
        else if (!strcmp(a1, "kind")) {   /* a PREFERENCE (never a ledger row): which machine the key h builds next: lever pulley incline wheel wedge screw */
            static const char *kinds[] = { "lever", "pulley", "incline", "wheel", "wedge", "screw" }; int okk = 0; for (int i = 0; i < 6; i++) if (!strcmp(a2, kinds[i])) okk = 1;
            if (!okk) { snprintf(out, sizeof out, "kind must be lever, pulley, incline, wheel, wedge or screw"); code = 13; } else { char kp[PATH_MAX + 96]; snprintf(kp, sizeof kp, "%s/play/gym_kind.txt", book); FILE *kf = fopen(kp, "w"); if (kf) { fprintf(kf, "%s\n", a2); fclose(kf); code = 0; } else { snprintf(out, sizeof out, "cannot write %s", kp); code = 3; } } }
        else if (!strcmp(a1, "load")) { char *av[] = { gymop, gymrules, gymled, "load", a2[0] ? a2 : (char *)"1000000", NULL }; code = run(av, out, sizeof out); }
        else if (!strcmp(a1, "push")) { char *av[] = { gymop, gymrules, gymled, "push", NULL }; code = run(av, out, sizeof out); }
        else { snprintf(out, sizeof out, "lever needs build, load, board or push"); code = 2; } }
    else if (!strcmp(v, "eat")) { char *av[] = { vop, "act", data, led, (char *)actor, (char *)"eat", NULL }; code = run(av, out, sizeof out); }   /* D233: eat the first food in the bag (vox_op: food_<item> or survival_food_<item>, refused 16 no food, 23 not hungry) */
    else if (!strcmp(v, "sleep")) { char *av[] = { vop, "sleep", data, led, (char *)actor, NULL }; code = run(av, out, sizeof out); }   /* D233: sleep in a bed within reach; night only (19), a bed near (20); skips to the wake minute */
    else if (!strcmp(v, "survival")) {   /* D232/D233: the survival switch. GAME_ARG = on | off | toggle (default toggle). The rule is vox_op survival (one SURVIVAL row); turning it ON for the first time also calls animal_op populate (the START rows of animals.pdl appear around her, once: a repeat is refused 16 and ignored here). Hunger and health then follow the survival_* rules. */
        char cur[64] = "", o2[200], so[200]; char *rd[] = { vop, "survival", data, led, NULL }; int rc0 = run(rd, cur, sizeof cur); int on = rc0 == 0 && strstr(cur, "survival=on") != NULL;
        int want = !strcmp(a1, "on") ? 1 : !strcmp(a1, "off") ? 0 : (!a1[0] || !strcmp(a1, "toggle")) ? !on : -1;
        if (want < 0) { snprintf(out, sizeof out, "survival needs on, off or toggle"); code = 2; }
        else if (want == on) snprintf(out, sizeof out, "survival is already %s", on ? "on" : "off");
        else { char *sv[] = { vop, "survival", data, led, want ? (char *)"on" : (char *)"off", NULL }; code = run(sv, out, sizeof out);
            if (code == 0 && want) { int ax = 0, ay = 0, az = 0, turn = 0; char *wa[] = { vop, "where", data, led, (char *)actor, NULL }; char *st[] = { vop, "status", data, led, NULL };
                if (run(wa, o2, sizeof o2) == 0 && sscanf(o2, "at=%d,%d,%d", &ax, &ay, &az) == 3) { if (run(st, so, sizeof so) == 0) { char *q = strstr(so, "turn="); if (q) turn = atoi(q + 5); }
                    char xs[16], zs[16], ts[16]; snprintf(xs, sizeof xs, "%d", ax); snprintf(zs, sizeof zs, "%d", az); snprintf(ts, sizeof ts, "%d", turn); char pp[300]; char *pv[] = { anop, andata, anled, "populate", xs, zs, ts, NULL };
                    if (run(pv, pp, sizeof pp) == 0) { size_t L = strlen(out); while (L && out[L - 1] == '\n') out[--L] = 0; snprintf(out + L, sizeof out - L, " %s", pp); } } } } }
    else if (!strcmp(v, "animal")) {   /* D233: the passive animals. GAME_ARG = spawn [chicken|sheep] | hit | auto. The rules are animal_op (hash-chained ANIMAL rows in animal_ledger.txt beside the game ledger, numbers in animals.pdl); this verb only picks the cell and turn and puts a drop in the bag. spawn is a STOPGAP for natural spawning (removal condition: the map generator places animals). */
        char o2[200], so[200]; int ax = 0, ay = 0, az = 0, turn = 0; char *wa[] = { vop, "where", data, led, (char *)actor, NULL }; char *sv[] = { vop, "status", data, led, NULL };
        if (run(wa, o2, sizeof o2) != 0 || sscanf(o2, "at=%d,%d,%d", &ax, &ay, &az) != 3) { snprintf(out, sizeof out, "no such actor"); code = 10; }
        else { if (run(sv, so, sizeof so) == 0) { char *q = strstr(so, "turn="); if (q) turn = atoi(q + 5); }
            char ts[16], xs[16], zs[16], xe[16]; snprintf(ts, sizeof ts, "%d", turn); snprintf(xs, sizeof xs, "%d", ax); snprintf(zs, sizeof zs, "%d", az); snprintf(xe, sizeof xe, "%d", ax + 1);
            int doh = !strcmp(a1, "hit") || !strcmp(a1, "auto"), dos = !strcmp(a1, "spawn"), don = !strcmp(a1, "night"), dosp = !strcmp(a1, "spawner");
            if (!doh && !dos && !don && !dosp) { snprintf(out, sizeof out, "animal needs spawn, hit, auto, night or spawner"); code = 2; }
            if (don) {   /* 2026-12-09: one game turn of the night: a zombie may appear (animal_op nightspawn, refused 16 in daylight) and every standing spawner may make one (spawner tick). The rules and numbers are animal_op and animals.pdl */
                char *nv[] = { anop, andata, anled, "nightspawn", xs, zs, ts, NULL }; code = run(nv, out, sizeof out); if (code == 16) snprintf(out, sizeof out, "it is day: nothing spawns from the dark");
                { char o3[120]; char *tk[] = { anop, andata, anled, "spawner", "tick", ts, NULL }; if (run(tk, o3, sizeof o3) == 0 && strcmp(o3, "spawned=0")) { size_t L = strlen(out); snprintf(out + L, sizeof out - L, " %s", o3); if (code == 16) code = 0; } } }
            if (dosp) {   /* a SPAWNER block one cell east of the actor; creative mode only (Minecraft survival cannot get one) */
                if (!creative_on(book)) { snprintf(out, sizeof out, "a spawner can only be placed in creative mode"); code = 16; }
                else { char *sp[] = { anop, andata, anled, "spawner", "place", xe, zs, ts, NULL }; code = run(sp, out, sizeof out); } }
            if (doh) { char *av[] = { anop, andata, anled, "strike", xs, zs, ts, NULL }; code = run(av, out, sizeof out);
                if (code == 0) { char cp[300]; snprintf(cp, sizeof cp, "%s", out); size_t L = strlen(out); while (L && out[L - 1] == '\n') out[--L] = 0;   /* a death carries drop=<item> n=<count> and maybe drop2=<item> n2=<count>: each is a GIVE row in the bag */
                    const char *pat[2] = { "drop=%31s n=%d", "drop2=%31s n2=%d" }; const char *key[2] = { " drop=", " drop2=" };
                    for (int k = 0; k < 2; k++) { char *d = strstr(cp, key[k]); char item[32] = ""; int n = 0; if (d && sscanf(d + 1, pat[k], item, &n) == 2 && n > 0) { char ns[16], gv[160]; snprintf(ns, sizeof ns, "%d", n); char *gi[] = { vop, "give", data, led, (char *)actor, item, ns, (char *)"animal_drop", NULL }; if (run(gi, gv, sizeof gv) == 0) { L = strlen(out); snprintf(out + L, sizeof out - L, " bag+%d %s", n, item); } } } }
                else if (!strcmp(a1, "auto") && code == 13) dos = 1; else if (code == 13) { int bk = 1; const int ox[5] = { 0, 1, -1, 0, 0 }, oz[5] = { 0, 0, 0, 1, -1 }; for (int k = 0; k < 5 && bk; k++) { char bx[16], bz[16]; snprintf(bx, sizeof bx, "%d", ax + ox[k]); snprintf(bz, sizeof bz, "%d", az + oz[k]); char *bv[] = { anop, andata, anled, "spawner", "break", bx, bz, ts, NULL }; if (run(bv, out, sizeof out) == 0) { code = 0; bk = 0; snprintf(out, sizeof out, "spawner destroyed"); } }   /* 2026-12-09: no animal near, so a standing spawner within one cell is mined */
                    if (bk) snprintf(out, sizeof out, "no animal within one cell and no spawner"); } }
            if (dos) { char st[120]; char *sa[] = { anop, andata, anled, "count", NULL }; int cnt = 0; if (run(sa, st, sizeof st) == 0) { char *q = strstr(st, "animals="); if (q) cnt = atoi(q + 8); }   /* run() keeps only the FIRST line, so the count is its own verb */
                char id[32], kd[16]; snprintf(kd, sizeof kd, "%s", a2[0] ? a2 : (cnt % 2 == 0 ? "chicken" : "sheep")); snprintf(id, sizeof id, "%s%d", kd, cnt + 1);
                char *av[] = { anop, andata, anled, "spawn", id, kd, xe, zs, ts, NULL }; code = run(av, out, sizeof out); } } }
    else if (!strcmp(v, "face")) { char *av[] = { vop, "face", data, led, (char *)actor, a1, NULL }; code = run(av, out, sizeof out); }
    else if (!strcmp(v, "jump")) { char *av[] = { vop, "jump", data, led, (char *)actor, NULL }; code = run(av, out, sizeof out); }
    else if (!strcmp(v, "reset")) { char *av[] = { vop, "reset", data, led, (char *)actor, NULL }; code = run(av, out, sizeof out); }
    else if (!strcmp(v, "shoot") || (!strcmp(v, "mine") && picked_gun(book, data, gunname, sizeof gunname))) {   /* SHOOT (D158): the verb page `shoot` (GAME_ARG = weapon [n|e|s|w[+-1..9]]) or the use key with a gun held. The aim is the cell under the crosshair when the board aims (RMMC_AIM), else the facing; vox_op traces the ray, checks the ammo, writes SHOT and the consequences */
        char wn[64] = "", aim[64] = "", o2[200]; int x, y, z, fx, fy, fz; const char *am = getenv("RMMC_AIM");
        if (!strcmp(v, "shoot") && a1[0]) snprintf(wn, sizeof wn, "%s", a1); else snprintf(wn, sizeof wn, "%s", gunname);
        if (!wn[0] && !strcmp(v, "shoot")) { char pp[PATH_MAX + 96]; snprintf(pp, sizeof pp, "%s/play/pick.txt", book); FILE *pf = fopen(pp, "r"); if (pf) { if (fgets(wn, sizeof wn, pf)) wn[strcspn(wn, "\r\n'| ")] = 0; fclose(pf); } }
        if (!is_gun(data, wn)) { snprintf(out, sizeof out, "%s is not a weapon: pick a gun in the hotbar", wn[0] ? wn : "nothing"); code = 16; }
        else { if (!strcmp(v, "shoot") && a2[0]) snprintf(aim, sizeof aim, "%s", a2);
            else if (am && *am && strcmp(am, "none") && sscanf(am, "%d,%d,%d,%d,%d,%d", &x, &y, &z, &fx, &fy, &fz) == 6) snprintf(aim, sizeof aim, "%d,%d,%d", x, y, z);
            else { char *wa[] = { vop, "where", data, led, (char *)actor, NULL }; char fc = '-'; if (run(wa, o2, sizeof o2) == 0) { char *fp = strstr(o2, "face="); if (fp) fc = fp[5]; } if (!strchr("nesw", fc)) fc = facing_of(led, actor); if (!strchr("nesw", fc)) fc = 's'; snprintf(aim, sizeof aim, "%c", fc); }
            char *av[] = { vop, "shoot", data, led, (char *)actor, wn, aim, NULL }; code = run(av, out, sizeof out); } }
    else if ((!strcmp(v, "mine") || !strcmp(v, "place")) && getenv("RMMC_AIM") && *getenv("RMMC_AIM")) {      /* AIM (D147): the block under the crosshair, "x,y,z,fx,fy,fz" in vox cells (the driver converts the engine's aim.txt). mine digs x,y,z; place fills the cell on the face you look at. vox_op checks reach and writes the row */
        int x, y, z, fx, fy, fz; const char *am = getenv("RMMC_AIM");
        if (!strcmp(am, "none")) { snprintf(out, sizeof out, "nothing under the crosshair"); code = 13; }
        else if (sscanf(am, "%d,%d,%d,%d,%d,%d", &x, &y, &z, &fx, &fy, &fz) != 6) { snprintf(out, sizeof out, "bad aim %.60s", am); code = 2; }
        else if (!strcmp(v, "mine")) { char cell[96], tool[64] = "hand"; snprintf(cell, sizeof cell, "%d,%d,%d", x, y, z);
            if (picked_tool(book, data, tool, sizeof tool) && creative_on(book)) { char one[8] = "1", og[200]; char *gv[] = { vop, "give", data, led, (char *)actor, tool, one, "hotbar", NULL }; run(gv, og, sizeof og); }
            char *av[] = { vop, "mine", data, led, (char *)actor, tool, cell, NULL }; code = run(av, out, sizeof out); }
        else { char item[64] = "dirt", pp[PATH_MAX + 96]; snprintf(pp, sizeof pp, "%s/play/pick.txt", book); FILE *pf = fopen(pp, "r"); if (pf) { if (fgets(item, sizeof item, pf)) item[strcspn(item, "\r\n'| ")] = 0; fclose(pf); } if (!item[0]) snprintf(item, sizeof item, "dirt");
            char cell[96], one[8] = "1"; snprintf(cell, sizeof cell, "%d,%d,%d", x + fx, y + fy, z + fz); char *gv[] = { vop, "give", data, led, (char *)actor, item, one, "hotbar", NULL }; char og[200]; if (creative_on(book)) run(gv, og, sizeof og);
            char *av[] = { vop, "place", data, led, (char *)actor, item, cell, NULL }; code = run(av, out, sizeof out); } }
    else if (!strcmp(v, "mine") || !strcmp(v, "place")) {   /* NO AIM (third person, a board without aim=1, a harness): the column IN FRONT of her: where (her cell + facing) -> that column's top -> MINE it / PLACE on top of it (one ledger row each, vox_op) */
        char o2[200]; char *wa[] = { vop, "where", data, led, (char *)actor, NULL }; int ax = 0, ay = 0, az = 0; char fc = '-';
        if (run(wa, o2, sizeof o2) != 0 || sscanf(o2, "at=%d,%d,%d", &ax, &ay, &az) != 3) { snprintf(out, sizeof out, "no such actor"); code = 10; }
        else { char *fp = strstr(o2, "face="); if (fp) fc = fp[5]; if (!strchr("nesw", fc)) fc = facing_of(led, actor); if (!strchr("nesw", fc)) fc = 's';
            int fx = ax + (fc == 'e') - (fc == 'w'), fz = az + (fc == 's') - (fc == 'n'); char gx[32], gz[32], o3[200]; snprintf(gx, sizeof gx, "%d", fx); snprintf(gz, sizeof gz, "%d", fz);
            char *g[] = { vop, "ground", data, led, gx, gz, NULL }; int c2 = run(g, o3, sizeof o3); int top = -1; if (c2 == 0) sscanf(o3, "top=%d", &top);
            if (c2 != 0 || top < 0) { snprintf(out, sizeof out, "no ground in front at %d,%d", fx, fz); code = 11; }
            else if (!strcmp(v, "mine")) { char cell[96], tool[64] = "hand"; snprintf(cell, sizeof cell, "%d,%d,%d", fx, top, fz);
                if (picked_tool(book, data, tool, sizeof tool) && creative_on(book)) { char one[8] = "1", og[200]; char *gv[] = { vop, "give", data, led, (char *)actor, tool, one, "hotbar", NULL }; run(gv, og, sizeof og); }      /* picked_tool FIRST: it also names the tool that is swung; only the free GIVE needs creative mode */   /* creative hotbar: the picked tool is given first, as for a placed block */
                char *av[] = { vop, "mine", data, led, (char *)actor, tool, cell, NULL }; code = run(av, out, sizeof out);
                if (code == 12) { char first[200]; snprintf(first, sizeof first, "%s", out);   /* D239: when the top is out of reach, walk down the column to the next SOLID cell in reach, at most eight tries */
                    for (int i = 1; i <= 8 && top - i >= 0; i++) { int yy = top - i; char ys[16], xs[16], zs[16], cy[96], co[200] = "";
                        snprintf(ys, sizeof ys, "%d", yy); snprintf(xs, sizeof xs, "%d", fx); snprintf(zs, sizeof zs, "%d", fz);
                        char *cv[] = { vop, "cell", data, led, xs, ys, zs, NULL }; if (run(cv, co, sizeof co) == 0 && strstr(co, "air")) continue;
                        snprintf(cy, sizeof cy, "%d,%d,%d", fx, yy, fz); char *bv[] = { vop, "mine", data, led, (char *)actor, tool, cy, NULL }; code = run(bv, out, sizeof out);
                        if (code != 12) break; }
                    if (code == 12) snprintf(out, sizeof out, "%s", first); } }
            else { char item[64] = "dirt", pp[PATH_MAX + 96]; snprintf(pp, sizeof pp, "%s/play/pick.txt", book); FILE *pf = fopen(pp, "r"); if (pf) { if (fgets(item, sizeof item, pf)) item[strcspn(item, "\r\n'| ")] = 0; fclose(pf); } if (!item[0]) snprintf(item, sizeof item, "dirt");
                char cell[96], one[8] = "1"; snprintf(cell, sizeof cell, "%d,%d,%d", fx, top + 1, fz); char *gv[] = { vop, "give", data, led, (char *)actor, item, one, "hotbar", NULL }; char og[200]; if (creative_on(book)) run(gv, og, sizeof og);   /* creative hotbar: the picked block is given first, as a GIVE row */
                char *av[] = { vop, "place", data, led, (char *)actor, item, cell, NULL }; code = run(av, out, sizeof out); } } }
    else if (!strcmp(v, "craft")) {   /* the picked hotbar item names what to craft: the RECIPE row of vox/rules.pdl whose OUT item it is (data decides; a recipe name in GAME_ARG wins) */
        char item[64] = "", rec[64] = "", pp[PATH_MAX + 96], rp[PATH_MAX + 96], l[300]; snprintf(pp, sizeof pp, "%s/play/pick.txt", book); FILE *pf = fopen(pp, "r");
        if (pf) { if (fgets(item, sizeof item, pf)) item[strcspn(item, "\r\n'| ")] = 0; fclose(pf); }
        if (a1[0]) snprintf(rec, sizeof rec, "%s", a1);
        else { snprintf(rp, sizeof rp, "%s/rules.pdl", data); FILE *rf = fopen(rp, "r");
            while (rf && fgets(l, sizeof l, rf)) { char k[16], nm[64], o[64]; if (sscanf(l, " %15[^| ] | %63[^| ] | %63[^| ]", k, nm, o) == 3 && !strcmp(k, "RECIPE") && !strcmp(o, item)) { snprintf(rec, sizeof rec, "%s", nm); break; } }
            if (rf) fclose(rf); }
        if (!rec[0]) { snprintf(out, sizeof out, "no recipe makes %s: pick the item to craft in the hotbar", item[0] ? item : "nothing"); code = 16; }
        else { char *av[] = { vop, "craft", data, led, (char *)actor, rec, NULL }; code = run(av, out, sizeof out); } }
    else { char *av[] = { vop, "seat", data, led, (char *)actor, a1, NULL }; code = run(av, out, sizeof out); }
    if (code == 0 && access(pop, X_OK) == 0) { char o2[300]; char *av[] = { pop, "project", seed, desk, led, pose, hm, "--sky-layers", vop, data, "--gym", gymop, gymrules, gymled, "--animals", anop, andata, anled, "--lights", vop, data, led, NULL }; if (run(av, o2, sizeof o2)) { snprintf(out, sizeof out, "projection failed: %s", o2); code = 5; } }
    if (code == 0) {   /* D237: the 3D sun and moon follow the game's day (the vox clock that sleep already reads); a projection, a failure here never fails the verb. RMMC_PCHQ points a harness at a scratch root */
        char sr[PATH_MAX + 64], sp[PATH_MAX + 64], so[300]; const char *ev = getenv("RMMC_PCHQ"); if (ev && *ev) snprintf(sr, sizeof sr, "%s", ev); else snprintf(sr, sizeof sr, "%s/@.apps/rpg-edit-hq/rpg-edit-hq-pchq", house);
        snprintf(sp, sizeof sp, "%s/ops/+x/rmmc_sun_op.+x", book); char *sv[] = { (char *)vop, "status", (char *)data, led, NULL };
        if (access(sp, X_OK) == 0 && !run(sv, so, sizeof so)) { long mn = -1; char *q = strstr(so, "minute="); if (q) mn = atol(q + 7); char ms[24]; snprintf(ms, sizeof ms, "%ld", mn); char *av2[] = { sp, sr, ms, "1440", NULL }; char o3[200]; if (mn >= 0) (void)run(av2, o3, sizeof o3); } }
    result(rp, code, out); if (code) fprintf(stderr, "%s\n", out);
    return code; }
