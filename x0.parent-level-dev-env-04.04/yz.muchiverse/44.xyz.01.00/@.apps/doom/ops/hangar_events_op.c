/* hangar_events_op - projects the hangar actors from play_state.txt into the desk's events.txt, so the board draws them.
 *   hangar_events_op <desk folder>
 * The hero (status alive) becomes one row `x y r g b rig:asa 0 <dir> 0` (box-limb rig from rig_asa.pdl beside the desk).
 * Each live monster (state not dead) becomes `x y r g b rig:<id> 0 2 0` (rig_<id>.pdl beside the desk). A dead monster leaves a blood prop `x y 120 0 0 !blood 0 0 0`.
 * Writes events.txt whole (temp + rename). Exit 0 ok, 2 usage, 4 no state, 9 IO. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MAXM 16
typedef struct { char id[32]; char state[16]; int x, y, has_x, has_y, has_s; } Mon;
static Mon m[MAXM]; static int nm;
static Mon *get(const char *id) {
    for (int i = 0; i < nm; i++) if (!strcmp(m[i].id, id)) return &m[i];
    if (nm >= MAXM) return NULL;
    snprintf(m[nm].id, sizeof m[nm].id, "%s", id); return &m[nm++];
}
int main(int argc, char **argv) {
    char sp[1024], tp[1100], ep[1024], line[256];
    FILE *f;
    int hx = 0, hy = 0, have_h = 0, halive = 0;
    if (argc != 2) { fprintf(stderr, "usage: hangar_events_op <desk folder>\n"); return 2; }
    snprintf(sp, sizeof sp, "%s/play_state.txt", argv[1]);
    snprintf(ep, sizeof ep, "%s/events.txt", argv[1]);
    f = fopen(sp, "r"); if (!f) return 4;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (!strncmp(line, "pos_x=", 6)) { hx = atoi(line + 6); have_h |= 1; continue; }
        if (!strncmp(line, "pos_y=", 6)) { hy = atoi(line + 6); have_h |= 2; continue; }
        if (!strcmp(line, "status=alive")) halive = 1;
        if (strncmp(line, "mon.", 4)) continue;
        char *eq = strchr(line, '='); if (!eq) continue;
        *eq = 0; char *val = eq + 1; char *dot = strrchr(line, '.'); if (!dot) continue;
        char key[32]; snprintf(key, sizeof key, "%s", dot + 1);
        char id[32]; size_t L = (size_t)(dot - (line + 4)); if (L >= sizeof id) continue; memcpy(id, line + 4, L); id[L] = 0;
        Mon *q = get(id); if (!q) continue;
        if (!strcmp(key, "state")) { snprintf(q->state, sizeof q->state, "%s", val); q->has_s = 1; }
        else if (!strcmp(key, "x")) { q->x = atoi(val); q->has_x = 1; }
        else if (!strcmp(key, "y")) { q->y = atoi(val); q->has_y = 1; }
    }
    fclose(f);
    snprintf(tp, sizeof tp, "%s.tmp", ep);
    f = fopen(tp, "w"); if (!f) return 9;
    fprintf(f, "SECTION | KEY | VALUE\n");
    if (have_h == 3 && halive) fprintf(f, "%d %d 200 40 40 rig:asa 0 2 0\n", hx, hy);
    for (int i = 0; i < nm; i++) {
        if (!m[i].has_x || !m[i].has_y || !m[i].has_s) continue;
        if (!strcmp(m[i].state, "dead")) { fprintf(f, "%d %d 120 0 0 !blood 0 0 0\n", m[i].x, m[i].y); continue; }   /* 2026-12-01 (owner): a dead monster leaves a blood puddle (a dark red prop) on its cell */
        fprintf(f, "%d %d 200 40 40 rig:%s 0 2 0\n", m[i].x, m[i].y, m[i].id);
    }
    if (fclose(f) != 0) return 9;
    if (rename(tp, ep) != 0) return 9;
    return 0;
}
