/* camera_piece_op (2026-12-23, D277, wishlist camera_entity_piece): the FILM CAMERA as a visible PIECE FOLDER with data, bound to a LEDGER actor.
 * Owner: "if you want a camera entity for filming it should be visible, a file folder with data"; "the camera should have been on the SAME marine that is in the ledger, not an invented one".
 * The piece lives beside xelector_01 and moon_01: <pieces>/camera_NN/state.txt, lines key=value:
 *   entity_type=camera  target_id=<ledger actor id, for Doom rig:asa>  mode=third|first|top  back=<cells>  up=<tp_height>  yaw=<0..359>  pitch=<-90..89>  visible=0|1
 * It stores ONLY the camera's own facts. It never stores the target's cell (that is the ledger's fact: one authority).
 * Usage: camera_piece_op set   <pieces_dir> <id> key=value ...   write/update the piece (atomic); refuses a missing target_id, a target that looks like a cell ("9,66") and out-of-range numbers (exit 2)
 *        camera_piece_op show  <pieces_dir> <id>                 print the file
 *        camera_piece_op audit <pieces_dir> <id> <ledger_actor_id> <ledger_x> <ledger_y>
 *             AGREE (exit 0) only when ALL hold: target_id == the ledger actor id; xelector_01 possessed_id == that id; xelector_01 pos_x,pos_y == the ledger cell.
 *             else DISAGREE <which> (exit 1): the camera is on a cursor cell or an invented actor, not on the ledger's one.
 * The visible mark (an events row drawn like the tracer) and the sync into bv_state are the next stages of D277; this stage is the data and the authority check.
 * Build: gcc -std=gnu11 -Wall -O2 -o tools/+x/camera_piece_op.+x tools/camera_piece_op.c */
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static int num_ok(const char *k, const char *v) {
    char *e; double d = strtod(v, &e); if (e == v || *e) return 0;
    if (!strcmp(k, "back")) return d >= 0 && d <= 50;
    if (!strcmp(k, "up")) return d >= -20 && d <= 100;
    if (!strcmp(k, "yaw")) return d >= 0 && d < 360;
    if (!strcmp(k, "pitch")) return d >= -90 && d <= 89;
    if (!strcmp(k, "visible")) return d == 0 || d == 1;
    return 0;
}
static int is_cell(const char *s) { return strchr(s, ',') != NULL || (s[0] >= '0' && s[0] <= '9'); }
static int get(const char *path, const char *key, char *out, size_t n) {
    FILE *f = fopen(path, "r"); char ln[512]; size_t kl = strlen(key); if (!f) return 0;
    while (fgets(ln, sizeof ln, f)) if (!strncmp(ln, key, kl) && ln[kl] == '=') { ln[strcspn(ln, "\r\n")] = 0; snprintf(out, n, "%s", ln + kl + 1); fclose(f); return 1; }
    fclose(f); return 0;
}
int main(int argc, char **argv) {
    char p[PATH_MAX], t[PATH_MAX + 8]; if (argc < 4) { fprintf(stderr, "usage: see header\n"); return 2; }
    snprintf(p, sizeof p, "%s/%s/state.txt", argv[2], argv[3]);
    if (!strcmp(argv[1], "show")) { FILE *f = fopen(p, "r"); char ln[512]; if (!f) return 3; while (fgets(ln, sizeof ln, f)) fputs(ln, stdout); fclose(f); return 0; }
    if (!strcmp(argv[1], "set")) {
        static const char *keys[] = { "target_id", "mode", "back", "up", "yaw", "pitch", "visible" }; char val[7][128] = {{0}}; int i, j, have[7] = {0};
        for (j = 0; j < 7; j++) get(p, keys[j], val[j], sizeof val[j]), have[j] = val[j][0] != 0;
        for (i = 4; i < argc; i++) { char *eq = strchr(argv[i], '='); if (!eq) return 2; *eq = 0; for (j = 0; j < 7 && strcmp(argv[i], keys[j]); j++); if (j == 7) { fprintf(stderr, "camera_piece_op: unknown key %s\n", argv[i]); return 2; }
            if (j == 0) { if (!eq[1] || is_cell(eq + 1)) { fprintf(stderr, "camera_piece_op: target_id must be a ledger actor id, not a cell\n"); return 2; } }
            else if (j == 1) { if (strcmp(eq + 1, "third") && strcmp(eq + 1, "first") && strcmp(eq + 1, "top")) return 2; }
            else if (!num_ok(argv[i], eq + 1)) { fprintf(stderr, "camera_piece_op: bad number for %s\n", argv[i]); return 2; }
            snprintf(val[j], sizeof val[j], "%s", eq + 1); have[j] = 1; }
        if (!have[0]) { fprintf(stderr, "camera_piece_op: target_id is required\n"); return 2; }
        { char d[PATH_MAX]; snprintf(d, sizeof d, "%s/%s", argv[2], argv[3]); mkdir(d, 0755); }
        snprintf(t, sizeof t, "%s.tmp", p); FILE *f = fopen(t, "w"); if (!f) return 6; fprintf(f, "entity_type=camera\n");
        for (j = 0; j < 7; j++) { if (have[j]) fprintf(f, "%s=%s\n", keys[j], val[j]); }
        fclose(f); rename(t, p); printf("SET %s\n", argv[3]); return 0;
    }
    if (!strcmp(argv[1], "audit") && argc == 7) {
        char tid[128] = "", pid[128] = "", sx[40] = "", sy[40] = "", xp[PATH_MAX];
        if (!get(p, "target_id", tid, sizeof tid)) { printf("DISAGREE no-camera-piece-or-no-target\n"); return 1; }
        if (strcmp(tid, argv[4])) { printf("DISAGREE target_id=%s ledger_actor=%s\n", tid, argv[4]); return 1; }
        snprintf(xp, sizeof xp, "%s/xelector_01/state.txt", argv[2]);
        get(xp, "possessed_id", pid, sizeof pid); get(xp, "pos_x", sx, sizeof sx); get(xp, "pos_y", sy, sizeof sy);
        if (strcmp(pid, argv[4])) { printf("DISAGREE possessed_id=%s ledger_actor=%s\n", pid, argv[4]); return 1; }
        if (atoi(sx) != atoi(argv[5]) || atoi(sy) != atoi(argv[6])) { printf("DISAGREE cursor=%s,%s ledger_cell=%s,%s\n", sx, sy, argv[5], argv[6]); return 1; }
        printf("AGREE %s at %s,%s\n", tid, sx, sy); return 0;
    }
    return 2;
}
