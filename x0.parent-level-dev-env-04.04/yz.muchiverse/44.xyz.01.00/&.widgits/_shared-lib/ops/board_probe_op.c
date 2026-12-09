/* board_probe_op - ask a board's 3D engine "does THIS event row appear where it must?" and answer by numbers, never by eye (2026-12-07, D225 clouds; the meta harness for every future "does the engine draw X").
 *   board_probe_op <house> <probes.pdl> <steps.fsm.pdl> <out_dir> [only=<id>]
 * Why it exists: the first cloud live test was invalid three times (stale frame, wrong camera frame, a difference that was Asa's animation, a known-good control that was never run). This op makes the right recipe the only recipe:
 *   - every shot is `scene_shot.sh` (an offline render of a COPY of the live session; the live window and engine are never touched, no wake, no wait);
 *   - a CAL probe (a known-good row such as a tree) runs FIRST. If any CAL probe fails the rig is invalid: every TEST probe is reported SKIP (exit 7), never FAIL and never PASS;
 *   - the row is judged only where it must be: frame_region_op projects the world box to a screen rectangle, animated things are masked out (ignore boxes), and pixels are COUNTED there, base shot versus variant shot.
 * probes.pdl (CONFIG, one per book; # comments):
 *   APP    | <app dir relative to the house, or absolute>                      e.g. @.apps/rpg-edit-hq (its board/state/ui.txt names the live session)
 *   EVENTS | <events.txt relative to the house>                   the PROJECTION file a row is appended to for the variant shot, restored byte for byte after (never read back as input)
 *   FOV    | <vertical degrees>                                   default 82 (bv_render_3d.c g_fov_deg)
 *   PROBE  | id | role CAL or TEST | row (the events line) | eye x,y,z | at x,y,z (WORLD coordinates, Y up) | box x0,y0,z0,x1,y1,z1 | pred (white, rgb:R,G,B,tol, light:N) | min_count | ignore boxes (; separated, or -)
 * steps.fsm.pdl (the FSM as DATA: the order is the sequence; `restore` always runs once `inject` ran, even after a failure):
 *   STEP | n | name | on_fail (stop or go)    names: shot_base budget inject shot_variant restore locate measure judge
 * Output (one line each): PROBE|id|PASS|FAIL|SKIP|step|detail... and a last VERDICT|PASS|FAIL|INVALID_RIG|passed=N|failed=N|skipped=N. Exit 0 pass, 6 a probe failed, 7 invalid rig (a CAL probe failed), 2 usage, 3 a missing file/tool.
 * Build: gcc -std=gnu11 -Wall -Wextra -O2 -o +x/board_probe_op.+x board_probe_op.c   (needs frame_region_op.+x and the board-viewer tools/scene_shot.sh) */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <unistd.h>
#include <sys/stat.h>
#define MAXP 32
#define MAXS 16
#define LN 1024
typedef struct { char id[48], role[8], row[256], eye[64], at[64], box[128], pred[64], ign[256]; int min; } Probe;
typedef struct { char name[24]; int stop; } Step;
static Probe P[MAXP]; static int np; static Step S[MAXS]; static int ns;
static char HOUSE[900], APP[900], EVENTS[900], OUT[900], FOV[16] = "82", FRO[1000], SHOT[1000];
static int split(char *line, char **f, int max) { int n = 0; char *s = line; while (n < max) { while (*s == ' ') s++; f[n++] = s; char *b = strchr(s, '|'); if (!b) break; *b = 0; s = b + 1; }
    for (int i = 0; i < n; i++) { char *e = f[i] + strlen(f[i]); while (e > f[i] && isspace((unsigned char)e[-1])) *--e = 0; } return n; }
static int load_probes(const char *p) { FILE *f = fopen(p, "r"); if (!f) return 3; char l[LN], *x[12];
    while (fgets(l, sizeof l, f)) { if (l[0] == '#' || l[0] == '\n') continue; int n = split(l, x, 12);
        if (n >= 2 && !strcmp(x[0], "APP")) snprintf(APP, sizeof APP, "%s%s%s", x[1][0] == '/' ? "" : HOUSE, x[1][0] == '/' ? "" : "/", x[1]);
        else if (n >= 2 && !strcmp(x[0], "EVENTS")) snprintf(EVENTS, sizeof EVENTS, "%s%s%s", x[1][0] == '/' ? "" : HOUSE, x[1][0] == '/' ? "" : "/", x[1]);
        else if (n >= 2 && !strcmp(x[0], "FOV")) snprintf(FOV, sizeof FOV, "%s", x[1]);
        else if (n >= 10 && !strcmp(x[0], "PROBE") && np < MAXP) { Probe *q = &P[np++]; snprintf(q->id, sizeof q->id, "%s", x[1]); snprintf(q->role, sizeof q->role, "%s", x[2]); snprintf(q->row, sizeof q->row, "%s", x[3]); snprintf(q->eye, sizeof q->eye, "%s", x[4]);
            snprintf(q->at, sizeof q->at, "%s", x[5]); snprintf(q->box, sizeof q->box, "%s", x[6]); snprintf(q->pred, sizeof q->pred, "%s", x[7]); q->min = atoi(x[8]); snprintf(q->ign, sizeof q->ign, "%s", x[9]); } }
    fclose(f); return np && APP[0] && EVENTS[0] ? 0 : 4; }
static int load_steps(const char *p) { FILE *f = fopen(p, "r"); if (!f) return 3; char l[LN], *x[6]; while (fgets(l, sizeof l, f)) { if (l[0] == '#' || l[0] == '\n') continue; int n = split(l, x, 6);
        if (n >= 4 && !strcmp(x[0], "STEP") && ns < MAXS) { snprintf(S[ns].name, sizeof S[ns].name, "%s", x[2]); S[ns++].stop = !strcmp(x[3], "stop"); } } fclose(f); return ns ? 0 : 4; }
static char *slurp(const char *p, size_t *n) { FILE *f = fopen(p, "rb"); if (!f) return NULL; fseek(f, 0, SEEK_END); long z = ftell(f); rewind(f); char *b = malloc((size_t)z + 1); if (!b || fread(b, 1, (size_t)z, f) != (size_t)z) { fclose(f); free(b); return NULL; } b[z] = 0; fclose(f); *n = (size_t)z; return b; }
static int put(const char *p, const char *b, size_t n) { FILE *f = fopen(p, "wb"); if (!f) return -1; int r = fwrite(b, 1, n, f) == n ? 0 : -1; if (fclose(f)) r = -1; return r; }
static int run_out(const char *cmd, char *out, size_t n) { FILE *p = popen(cmd, "r"); if (!p) return -1; size_t k = 0; int c; while ((c = fgetc(p)) != EOF) { if (k + 1 < n) out[k++] = (char)c; } out[k] = 0; int st = pclose(p); return st == -1 ? -1 : (st >> 8) & 255; }
static char *g_orig; static size_t g_orig_n; static int g_injected;   /* the events file as it was, so a restore is byte for byte */
static void restore_now(void) { if (g_injected && g_orig) { put(EVENTS, g_orig, g_orig_n); g_injected = 0; } }
static int num(const char *s, const char *key, long *v) { const char *p = strstr(s, key); if (!p) return 0; *v = atol(p + strlen(key)); return 1; }
typedef struct { Probe *p; char base[1000], var[1000]; char rect[64], ign[MAXP * 2][64]; int nign; long cb, cv, changed; char detail[400]; } Run;
static int do_shot(Run *r, const char *png, const char *tag) {
    char cmd[4000], out[600]; double e[3], t[3]; sscanf(r->p->eye, "%lf,%lf,%lf", &e[0], &e[1], &e[2]); sscanf(r->p->at, "%lf,%lf,%lf", &t[0], &t[1], &t[2]);
    snprintf(cmd, sizeof cmd, "%s'%s' '%s' '%s' look:eye_x=%g look:eye_y=%g look:eye_z=%g look:at_x=%g look:at_y=%g look:at_z=%g 2>&1", getenv("BOARD_PROBE_SHOT") ? "" : "sh ", getenv("BOARD_PROBE_SHOT") ? getenv("BOARD_PROBE_SHOT") : SHOT, APP, png, e[0], e[1], e[2], t[0], t[1], t[2]);
    int rc = run_out(cmd, out, sizeof out); if (rc > 1) { snprintf(r->detail, sizeof r->detail, "%s shot failed rc=%d: %.200s", tag, rc, out); return 1; } return 0; }
static int st_shot_base(Run *r) { snprintf(r->base, sizeof r->base, "%s/%s.base.png", OUT, r->p->id); return do_shot(r, r->base, "base"); }
static int st_budget(Run *r) { char p[1100], *b; size_t n; if (strstr(r->p->row, "skylayer:")) return 0;   /* a sky layer is drawn by the shader: it needs no box, so a full box budget is not its problem */ snprintf(p, sizeof p, "%s.report.txt", r->base); b = slurp(p, &n); if (!b) { snprintf(r->detail, sizeof r->detail, "no scene report beside the shot (the engine under test predates scene_report.txt: set SHOT_BIN to a current build)"); return 1; }
    long full = 0, used = 0, pre = 0; num(b, "gpu_box_full=", &full); num(b, "gpu_boxes=", &used); num(b, "boxes_before_events=", &pre);
    if (full) { snprintf(r->detail, sizeof r->detail, "GPU BOX BUDGET FULL before the row was added: %ld boxes used (%ld before any event: building and edits), cap 128. A new box is silently dropped, so nothing can draw. See %s", used, pre, p); free(b); return 1; } free(b); return 0; }
static int st_inject(Run *r) { (void)r; size_t n; g_orig = slurp(EVENTS, &n); if (!g_orig) { snprintf(r->detail, sizeof r->detail, "cannot read %s", EVENTS); return 1; } g_orig_n = n;
    char *nb = malloc(n + strlen(r->p->row) + 4); memcpy(nb, g_orig, n); if (n && g_orig[n - 1] != '\n') nb[n++] = '\n'; n += (size_t)sprintf(nb + n, "%s\n", r->p->row); g_injected = 1; int rc = put(EVENTS, nb, n); free(nb);
    if (rc) { snprintf(r->detail, sizeof r->detail, "cannot write %s", EVENTS); return 1; } return 0; }
static int st_shot_variant(Run *r) { snprintf(r->var, sizeof r->var, "%s/%s.var.png", OUT, r->p->id); return do_shot(r, r->var, "variant"); }
static int st_restore(Run *r) { (void)r; restore_now(); return 0; }
static int rect_of(Run *r, const char *box, char *out, size_t on) { char cmd[3000], o[300], sz[40]; snprintf(cmd, sizeof cmd, "'%s' info '%s'", FRO, r->base); if (run_out(cmd, o, sizeof o)) return 1; sscanf(o, "size=%39s", sz);
    snprintf(cmd, sizeof cmd, "'%s' project eye=%s at=%s fov=%s size=%s box=%s flipx=1", FRO, r->p->eye, r->p->at, FOV, sz, box); if (run_out(cmd, o, sizeof o)) return 1; char *q = strstr(o, "rect="); if (!q) return 1; int vis = 0; if (strstr(o, "visible=1")) vis = 1; if (!vis) return 2;
    sscanf(q + 5, "%63[^ ]", out); (void)on; return 0; }
static int st_locate(Run *r) { int rc = rect_of(r, r->p->box, r->rect, sizeof r->rect); if (rc == 2) { snprintf(r->detail, sizeof r->detail, "the box is not in view (project says visible=0): fix the camera"); return 1; } if (rc) { snprintf(r->detail, sizeof r->detail, "project failed"); return 1; }
    int x, y, w, h; sscanf(r->rect, "%d,%d,%d,%d", &x, &y, &w, &h); snprintf(r->rect, sizeof r->rect, "%d,%d,%d,%d", x - 6, y - 6, w + 12, h + 12);   /* a margin for the projection's own error */
    r->nign = 0; if (strcmp(r->p->ign, "-")) { char tmp[256]; snprintf(tmp, sizeof tmp, "%s", r->p->ign); for (char *b = strtok(tmp, ";"); b && r->nign < MAXP * 2; b = strtok(NULL, ";")) if (!rect_of(r, b, r->ign[r->nign], 64)) r->nign++; } return 0; }
static int st_measure(Run *r) { char cmd[4000], o[300], ig[2200] = ""; for (int i = 0; i < r->nign; i++) { strcat(ig, " ignore="); strcat(ig, r->ign[i]); }
    snprintf(cmd, sizeof cmd, "'%s' count '%s' roi=%s pred=%s%s", FRO, r->base, r->rect, r->p->pred, ig); if (run_out(cmd, o, sizeof o) || !num(o, "count=", &r->cb)) { snprintf(r->detail, sizeof r->detail, "count base failed"); return 1; }
    snprintf(cmd, sizeof cmd, "'%s' count '%s' roi=%s pred=%s%s", FRO, r->var, r->rect, r->p->pred, ig); if (run_out(cmd, o, sizeof o) || !num(o, "count=", &r->cv)) { snprintf(r->detail, sizeof r->detail, "count variant failed"); return 1; }
    snprintf(cmd, sizeof cmd, "'%s' diff '%s' '%s' roi=%s%s", FRO, r->base, r->var, r->rect, ig); if (run_out(cmd, o, sizeof o) || !num(o, "changed=", &r->changed)) { snprintf(r->detail, sizeof r->detail, "diff failed"); return 1; } return 0; }
static int st_judge(Run *r) { long d = r->cv - r->cb; snprintf(r->detail, sizeof r->detail, "rect=%s base=%ld variant=%ld delta=%ld need>=%d changed=%ld masked=%d", r->rect, r->cb, r->cv, d, r->p->min, r->changed, r->nign); return d >= r->p->min && r->changed > 0 ? 0 : 1; }
static int run_probe(Probe *p, char *why, size_t wn) { Run r; memset(&r, 0, sizeof r); r.p = p; g_injected = 0; int rc = 0; const char *at = "";
    for (int i = 0; i < ns && !rc; i++) { const char *n = S[i].name; at = n; int c;
        if (!strcmp(n, "shot_base")) c = st_shot_base(&r); else if (!strcmp(n, "inject")) c = st_inject(&r); else if (!strcmp(n, "shot_variant")) c = st_shot_variant(&r); else if (!strcmp(n, "restore")) c = st_restore(&r);
        else if (!strcmp(n, "budget")) c = st_budget(&r); else if (!strcmp(n, "locate")) c = st_locate(&r); else if (!strcmp(n, "measure")) c = st_measure(&r); else if (!strcmp(n, "judge")) c = st_judge(&r); else { snprintf(r.detail, sizeof r.detail, "unknown step %s", n); c = 1; }
        if (c) { rc = 1; if (!S[i].stop) rc = 0; } }
    restore_now();   /* even after a failed step */
    snprintf(why, wn, "%s|%s", at, r.detail); return rc; }
int main(int argc, char **argv) {
    if (argc < 5) { fputs("usage: board_probe_op <house> <probes.pdl> <steps.fsm.pdl> <out_dir> [only=<id>]\n", stderr); return 2; }
    snprintf(HOUSE, sizeof HOUSE, "%s", argv[1]); snprintf(OUT, sizeof OUT, "%s", argv[4]); const char *only = argc > 5 && !strncmp(argv[5], "only=", 5) ? argv[5] + 5 : NULL; mkdir(OUT, 0775);
    snprintf(FRO, sizeof FRO, "%s/&.widgits/_shared-lib/ops/+x/frame_region_op.+x", HOUSE); snprintf(SHOT, sizeof SHOT, "%s/&.widgits/board-viewer/tools/scene_shot.sh", HOUSE);
    if (access(FRO, X_OK) || (!getenv("BOARD_PROBE_SHOT") && access(SHOT, R_OK))) { fputs("missing frame_region_op.+x or scene_shot.sh\n", stderr); return 3; }
    int r1 = load_probes(argv[2]); if (r1) { fprintf(stderr, "bad probes file (rc %d)\n", r1); return r1; } int r2 = load_steps(argv[3]); if (r2) { fprintf(stderr, "bad steps file (rc %d)\n", r2); return r2; }
    int pass = 0, fail = 0, skip = 0, rig_ok = 1; char why[600];
    for (int i = 0; i < np; i++) if (!strcmp(P[i].role, "CAL") && (!only || !strcmp(only, P[i].id) || 1)) { int bad = run_probe(&P[i], why, sizeof why); printf("PROBE|%s|%s|%s\n", P[i].id, bad ? "FAIL" : "PASS", why); bad ? fail++, rig_ok = 0 : pass++; }
    for (int i = 0; i < np; i++) if (strcmp(P[i].role, "CAL") && (!only || !strcmp(only, P[i].id))) {
        if (!rig_ok) { printf("PROBE|%s|SKIP|calibration|a known-good control failed, so this rig cannot judge anything\n", P[i].id); skip++; continue; }
        int bad = run_probe(&P[i], why, sizeof why); printf("PROBE|%s|%s|%s\n", P[i].id, bad ? "FAIL" : "PASS", why); bad ? fail++ : pass++; }
    printf("VERDICT|%s|passed=%d|failed=%d|skipped=%d\n", !rig_ok ? "INVALID_RIG" : fail ? "FAIL" : "PASS", pass, fail, skip);
    return !rig_ok ? 7 : fail ? 6 : 0; }
