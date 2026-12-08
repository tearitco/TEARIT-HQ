/* lever_win.c - the action op of the LEVER gym window (2026-12-08, owner: "a gym is a picture"). Buttons run it; it only calls lever_op (the one authority of the physics)
 * and appends a RUN row to the gym ledger; then it rewrites the window's projection ui.txt from the LAST ledger row (a projection, safe to delete).
 *   lever_win push <effort_arm_mm> <instance>   one push at effort force 10000 mN on a load arm of 1000 mm (a row: RUN | n | de | dl | force | lever_op output)
 *   lever_win refresh - <instance>               rewrites ui.txt only
 * Instance dir = <gym>/window/instances/lever; ledger = <gym>/ledger.txt; rules and op = <simple-machines>/rules.pdl, ops/+x/lever_op.+x.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o window/ops/+x/lever_win.+x window/ops/lever_win.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void cap(const char *cmd, char *out, size_t n) { out[0] = 0; FILE *p = popen(cmd, "r"); if (!p) return; size_t u = 0; while (u + 1 < n && fgets(out + u, (int)(n - u), p)) u = strlen(out); pclose(p); }
static void chomp(char *s) { size_t l = strlen(s); while (l && (s[l-1] == '\n' || s[l-1] == '\r')) s[--l] = 0; }

int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "usage: lever_win push|refresh <effort_arm_mm|-> <instance> [renderer args ignored]\n"); return 2; }
    const char *verb = argv[1], *arg = argv[2], *inst = argv[3];
    char gym[1024], sm[1024], ledger[1100], op[1100], rules[1100], ui[1100], tmp[1100], cmd[4096], res[1024] = "";
    snprintf(gym, sizeof gym, "%s/../../..", inst);        /* instance -> instances -> window -> lever */
    snprintf(sm, sizeof sm, "%s/../../../../..", inst);    /* lever -> museum -> simple-machines */
    snprintf(ledger, sizeof ledger, "%s/ledger.txt", gym);
    snprintf(op, sizeof op, "%s/ops/+x/lever_op.+x", sm);
    snprintf(rules, sizeof rules, "%s/rules.pdl", sm);
    snprintf(ui, sizeof ui, "%s/.hq_manager/ui.txt", inst);
    snprintf(tmp, sizeof tmp, "%s/.hq_manager/ui.tmp", inst);
    if (!strcmp(verb, "push")) {
        int de = atoi(arg); if (de < 500 || de > 9000) { fprintf(stderr, "effort arm must be 500..9000 mm\n"); return 2; }
        snprintf(cmd, sizeof cmd, "'%s' '%s' solve %d 1000 10000 2>&1", op, rules, de); cap(cmd, res, sizeof res); chomp(res);
        if (strncmp(res, "ma_x1000=", 9)) { fprintf(stderr, "lever_op said: %s\n", res); return 3; }
        int n = 1; FILE *c = fopen(ledger, "r"); if (c) { char b[512]; while (fgets(b, sizeof b, c)) if (!strncmp(b, "RUN | ", 6)) n++; fclose(c); }
        FILE *l = fopen(ledger, "a"); if (!l) return 3; fprintf(l, "RUN | %d | %d | 1000 | 10000 | %s\n", n, de, res); fclose(l);
    } else if (strcmp(verb, "refresh")) { fprintf(stderr, "unknown verb %s\n", verb); return 2; }
    int de = 0, dl = 0, ma = 0, load = 0, disp = 0, work = 0, rows = 0; char bal[16] = "-";
    FILE *f = fopen(ledger, "r"); char b[512];
    while (f && fgets(b, sizeof b, f)) if (!strncmp(b, "RUN | ", 6)) { rows++; char *p = strstr(b, "ma_x1000="); sscanf(b, "RUN | %*d | %d | %d", &de, &dl);
        if (p) sscanf(p, "ma_x1000=%d load_force_mN=%d load_disp_ratio_x1000=%d work_ratio_pct=%d balanced=%15s", &ma, &load, &disp, &work, bal); }
    if (f) fclose(f);
    FILE *o = fopen(tmp, "w"); if (!o) return 3;
    fprintf(o, "window_title=Lever gym: a bar, a pivot, a load\n");
    if (rows == 0) {
        fprintf(o, "bar_line=(no push yet: press an effort arm)\nfulcrum_line=\neffort_line=\nload_line=\nlesson_line=The lever turns a long gentle push into a short strong one.\nstatus_line=ledger empty\n");
    } else {
        int tot = de + dl, ec = de * 20 / tot; if (ec < 1) ec = 1; if (ec > 19) ec = 19; int lc = 20 - ec;
        char bar[160] = "", fu[160] = ""; int k = 0;
        bar[k++] = '['; for (int i = 0; i < ec; i++) bar[k++] = '='; bar[k++] = '^'; for (int i = 0; i < lc; i++) bar[k++] = '='; bar[k++] = ']'; bar[k] = 0;
        k = 0; strcpy(fu, "^ = the pivot (fulcrum); long arm on the left");
        fprintf(o, "bar_line=%s\nfulcrum_line=%s\n", bar, fu);
        fprintf(o, "effort_line=EFFORT: push down 10 N on the long arm (%d mm from the pivot)\n", de);
        fprintf(o, "load_line=LOAD: %d.%03d N lifted on the short arm (%d mm), it moves %d.%03d as far\n", load / 1000, load % 1000, dl, disp / 1000, disp % 1000);
        fprintf(o, "lesson_line=Mechanical advantage %d.%03d: force is multiplied, distance is divided. Work out is %d percent of work in (pivot friction); balanced=%s\n", ma / 1000, ma % 1000, work, bal);
        fprintf(o, "status_line=ledger rows: %d (every push is a row; the numbers come from lever_op, never typed)\n", rows);
    }
    fclose(o); if (rename(tmp, ui)) return 3; printf("ok %s\n", verb); return 0;
}
