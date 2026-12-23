/* hangar_events_op - projects the hangar actors from play_state.txt into the desk's events.txt, so the board draws them.
 *   hangar_events_op <desk folder>
 * The hero (status alive) becomes one row `x y r g b rig:asa 0 <dir> 0` (box-limb rig from rig_asa.pdl beside the desk).
 * Each live monster (state not dead) becomes `x y r g b rig:<id> 0 2 0` (rig_<id>.pdl beside the desk). A dead monster leaves a blood POOL row
 * (`pool`, a flat box on its floor cell). The last shot (shot_dir / shot_len in the projection) is a `tracer` row: a thin yellow box along the shot.
 * 2026-12-01: a `flash` row (muzzle, after a fire) and a `hurt:<id>` row (the monster the last fire hit, one action) are written too.
 * 2026-12-22 (D259, animation cues): three one-action rows tell the board WHICH baked clip to restart, each in the field order `x y r g b name N 0 0` with N = the
 *   STAMP of the moment the row was written (CLOCK_MONOTONIC ms mod 1e9, the rmmc held-arm swing standard; the projection fields last_hit_seq, mon.<id>.walk, mon.<id>.atk say WHETHER a cue exists, 0 = none, no row): `hurt:<id> S` (hit),
 *   `walk:<id> S` (the monster stepped), `atk:<id> S` (it hit the player). The engine keeps no memory: it plays the clip while now - S is under its length, then idle.
 *   walk and atk rows carry the MONSTER'S own colour and are written BEFORE the monster rows, so the flat 2D view (which draws every row without a sheet as a square) shows no
 *   difference; a `settle` picture (a held still) omits them, so a still shows the monster at rest. A dead monster has none.
 * Writes events.txt whole (temp + rename). Exit 0 ok, 2 usage, 4 no state, 9 IO. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
/* D259: the stamp of a cue row = CLOCK_MONOTONIC ms modulo 1e9, the clock the engine reads (the rmmc held-arm swing standard); see bv_vanim.h */
static long stamp_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (long)((t.tv_sec * 1000LL + t.tv_nsec / 1000000) % 1000000000LL); }
/* D268 EXAGGERATION (owner 2026-12-22: "make the effect very exaggerated and noticeable, we can always scale back; I cannot judge effects I cannot see"): FX_BIG scales the SIZE of the bolt and the muzzle flash, FX_SLOW stretches the bolt flight time.
 * 3.0 and 3.0 are the exaggerated values; build with -DFX_BIG=1.0f -DFX_SLOW=1.0f (or edit here) for the original, realistic sizes. */
#ifndef FX_BIG
#define FX_BIG 5.0f
#endif
#ifndef FX_SLOW
#define FX_SLOW 3.0f
#endif
/* D260 (2026-12-22): the SCALE row of rig_<id>.pdl beside the events (a baked monster's world size as a multiple of the old box figure; 1 when the rig has none). The pool and the blood
 * mark grow with it, so they are not hidden under a bigger body. Read once per monster per projection; a missing file or row = 1. */
static float rig_scale(const char *dir, const char *id) {
    char p[1200], l[200]; float s = 1.0f; snprintf(p, sizeof p, "%s/rig_%s.pdl", dir, id); FILE *rf = fopen(p, "r"); if (!rf) return 1.0f;
    while (fgets(l, sizeof l, rf)) { char *b = strchr(l, '|'); if (!strncmp(l, "SCALE", 5) && b) { float v = (float)atof(b + 1); if (v >= 0.25f && v <= 4.0f) s = v; } }
    fclose(rf); return s; }
#define MAXM 16
typedef struct { char id[32]; char state[16]; int x, y, has_x, has_y, has_s, hp, maxhp, walk, atk, died; char rn[72]; } Mon;   /* rn = the name of the rig row: the id, or id~layer when the body is WOUNDED to a drawable layer (D280); every cue row (hurt walk atk dead) must carry the SAME name, the engine matches them by it */
static Mon m[MAXM]; static int nm;
static Mon *get(const char *id) {
    for (int i = 0; i < nm; i++) if (!strcmp(m[i].id, id)) return &m[i];
    if (nm >= MAXM) return NULL;
    snprintf(m[nm].id, sizeof m[nm].id, "%s", id); return &m[nm++];
}
/* D280 (2026-12-23): the WOUNDED variant of a rig. The depth rule is the op anatomy_op (depth = lost / (maxhp / 2); the layer it names is the deepest exposed one); the variant is a data file the generator anatomy_skin_op wrote beside the desk (rig_<id>~<layer>.skin.csv + .pdl).
 * No variant file, no anatomy_op or any error: the plain rig (a wound too thin to draw is just the blood mark). One fork per hurt body per projection (it runs per action, not per frame). */
static void wound_name(const char *argv0, const char *dir, const char *id, const char *species, int lost, int maxhp, char *out, size_t on) {
    char self[4096], ops[4096], op[4200], tab[4200], cmd[8600], ln[300], layer[40] = "";   /* realpath needs PATH_MAX (4096): glibc fortify aborts on a smaller buffer */
    snprintf(out, on, "%s", id);
    if (lost <= 0 || maxhp < 1 || !realpath(argv0, self)) return;
    char *sl = strrchr(self, '/'); if (!sl) return; *sl = 0; snprintf(ops, sizeof ops, "%s", self);   /* .../ops/+x */
    snprintf(op, sizeof op, "%s/anatomy_op.+x", ops);
    char *s2 = strrchr(self, '/'); if (!s2) return; *s2 = 0; s2 = strrchr(self, '/'); if (!s2) return; *s2 = 0; snprintf(tab, sizeof tab, "%s/anatomy.pdl", self);   /* .../doom */
    if (strchr(op, '\'') || strchr(tab, '\'') || access(op, X_OK) || access(tab, R_OK)) return;
    snprintf(cmd, sizeof cmd, "'%s' depth '%s' %s torso %d %d 2>/dev/null", op, tab, species, lost, maxhp);
    FILE *p = popen(cmd, "r"); if (!p) return;
    char removed[200] = "";
    while (fgets(ln, sizeof ln, p)) { char *d = strstr(ln, "deepest="), *r = strstr(ln, "removed="); if (d) sscanf(d + 8, "%39[^ \n]", layer); if (r) sscanf(r + 8, "%199[^ \n]", removed); }
    pclose(p);
    if (!layer[0] || !strcmp(layer, "none")) return;
    /* candidates: the deepest exposed layer, then the removed ones from the inside out: a body hurt deeper than any drawable layer shows the deepest layer there IS a variant for */
    char cand[16][40]; int nc = 0;
    snprintf(cand[nc++], sizeof cand[0], "%s", layer);
    if (strcmp(removed, "none")) { char *tok[16]; int nt = 0; for (char *t = strtok(removed, ","); t && nt < 16; t = strtok(NULL, ",")) tok[nt++] = t; for (int q = nt - 1; q >= 0 && nc < 16; q--) snprintf(cand[nc++], sizeof cand[0], "%.39s", tok[q]); }
    for (int q = 0; q < nc; q++) { char vp[1300]; snprintf(vp, sizeof vp, "%s/rig_%s~%s.skin.csv", dir, id, cand[q]); if (!access(vp, R_OK)) { snprintf(out, on, "%s~%s", id, cand[q]); return; } }
}
/* 2026-12-23 (owner: an island with trees around the huum house): STATIC SCENERY. The events file is written whole on every action, so static event rows (the house's own tree: tokens) would be wiped. A desk may carry
 * scenery.txt (written by its generator, huum_interior_op build: a projection of its island.pdl TREE rows); its rows are appended unchanged. A desk with no scenery.txt (Doom's) draws exactly as before. */
static void scenery_rows(const char *desk, FILE *out) {
    char p[1100], ln[256]; snprintf(p, sizeof p, "%s/scenery.txt", desk); FILE *f = fopen(p, "r"); if (!f) return;
    while (fgets(ln, sizeof ln, f)) { if (ln[0] == '#' || ln[0] == '\n' || !strncmp(ln, "SECTION", 7)) continue; fputs(ln, out); }
    fclose(f);
}
/* D281 (2026-12-23): PORTALS are drawn as `rig:portal` rows (rig_portal.pdl beside the events, a small violet column) at every PORTAL row of @.apps/doom/hangar/portals.pdl whose desk is the desk of the projection (desk= in play_state.txt). No file, no portals. */
static void portal_rows(const char *argv0, const char *desk, FILE *out) {
    char self[4096], path[4200], ln[300], *fl[8];
    FILE *pf;
    if (!desk[0] || !realpath(argv0, self)) return;
    for (int up = 0; up < 3; up++) { char *s = strrchr(self, '/'); if (!s) return; *s = 0; }   /* .../ops/+x/op -> .../doom */
    snprintf(path, sizeof path, "%s/hangar/portals.pdl", self);
    pf = fopen(path, "r"); if (!pf) return;
    while (fgets(ln, sizeof ln, pf)) {
        int k = 0; char *p = ln;
        ln[strcspn(ln, "\r\n")] = 0;
        if (strncmp(ln, "PORTAL", 6)) continue;
        while (k < 8) { char *bar = strchr(p, '|'); if (bar) *bar = 0; while (*p == ' ') p++; fl[k++] = p; { char *e = p + strlen(p); while (e > p && e[-1] == ' ') *--e = 0; } if (!bar) break; p = bar + 1; }
        if (k == 7 && !strcmp(fl[3], desk)) fprintf(out, "%d %d 150 90 240 rig:portal 0 2 0\n", atoi(fl[4]), atoi(fl[5]));
    }
    fclose(pf);
}
int main(int argc, char **argv) {
    char sp[1024], tp[1100], ep[1024], line[256];
    FILE *f;
    int hx = 0, hy = 0, have_h = 0, halive = 0, keyred = 1, have_key = 0;
    char pdesk[40] = "";           /* desk= in the projection, for the portal rows (D281) */
    int hhp = -1, hmax = 100;   /* the hero hit points (hp=) and the hero maximum: hp_max= when the projection has it, else the HUD value 100 (GAME CONVENTION, D280) */
    char sdir = 0; int slen = 0;   /* the last shot (shot_dir / shot_len in the projection); sdir 0 = none */
    int lact = 0;                  /* 2026-12-01: last_action in the projection: 0 none, 1 move, 2 fire (the muzzle flash shows only after a fire) */
    int aim = 0;                   /* D284 (2026-12-23): aim= in the projection: 1 = the weapon is raised (a held L2), 0 = lowered; the marine row picks the LOW pose (patterns 7 idle, 8 walk: the gun arm down and forward) when it is 0 */
    char face = 'S';           /* 2026-12-23: facing= in the projection (N E S W): the marine row turns to it and walks after a move */
    char hitid[32] = "";           /* 2026-12-01 (hit flash): last_hit in the projection: the monster the last input hit ("" = none) */
    int hitseq = 0;                /* 2026-12-22 (D259): last_hit_seq: the number of the player action that made the hit */
    /* 2026-12-01 (D197, step 5): an optional second folder is where events.txt goes (the rig files sit beside it); the state is always argv[1] */
    /* settle: write the same rows but omit the muzzle flash and the tracer. The ledger is not touched.
     * A still holds a photo for the whole spoken line, so the held frame is this settled picture. */
    int settle = 0;
    const char *dest = NULL;
    if (argc == 3 && !strcmp(argv[2], "settle")) settle = 1;
    else if (argc == 3) dest = argv[2];
    else if (argc == 4 && !strcmp(argv[3], "settle")) { dest = argv[2]; settle = 1; }
    else if (argc != 2) { fprintf(stderr, "usage: hangar_events_op <play folder> [events folder] [settle]\n"); return 2; }
    snprintf(sp, sizeof sp, "%s/play_state.txt", argv[1]);
    snprintf(ep, sizeof ep, "%s/events.txt", dest ? dest : argv[1]);
    f = fopen(sp, "r"); if (!f) return 4;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (!strncmp(line, "pos_x=", 6)) { hx = atoi(line + 6); have_h |= 1; continue; }
        if (!strncmp(line, "pos_y=", 6)) { hy = atoi(line + 6); have_h |= 2; continue; }
        if (!strcmp(line, "status=alive")) halive = 1;
        if (!strncmp(line, "shot_dir=", 9)) { sdir = line[9] == 'N' || line[9] == 'E' || line[9] == 'S' || line[9] == 'W' ? line[9] : 0; continue; }
        if (!strncmp(line, "shot_len=", 9)) { slen = atoi(line + 9); continue; }
        if (!strncmp(line, "facing=", 7)) { face = line[7] == 'N' || line[7] == 'E' || line[7] == 'W' ? line[7] : 'S'; continue; }
        if (!strncmp(line, "aim=", 4)) { aim = line[4] == '1'; continue; }
        if (!strncmp(line, "last_action=", 12)) { lact = !strcmp(line + 12, "fire") ? 2 : !strcmp(line + 12, "move") ? 1 : 0; continue; }
        if (!strncmp(line, "last_hit_seq=", 13)) { hitseq = atoi(line + 13); continue; }
        if (!strncmp(line, "last_hit=", 9)) { snprintf(hitid, sizeof hitid, "%s", strcmp(line + 9, "none") ? line + 9 : ""); continue; }
        if (!strncmp(line, "desk=", 5)) { snprintf(pdesk, sizeof pdesk, "%s", line + 5); continue; }
        if (!strncmp(line, "key_red=", 8)) { keyred = atoi(line + 8); have_key = 1; continue; }
        if (!strncmp(line, "hp=", 3)) { hhp = atoi(line + 3); continue; }
        if (!strncmp(line, "hp_max=", 7) && atoi(line + 7) > 0) { hmax = atoi(line + 7); continue; }
        if (strncmp(line, "mon.", 4)) continue;
        char *eq = strchr(line, '='); if (!eq) continue;
        *eq = 0; char *val = eq + 1; char *dot = strrchr(line, '.'); if (!dot) continue;
        char key[32]; snprintf(key, sizeof key, "%s", dot + 1);
        char id[32]; size_t L = (size_t)(dot - (line + 4)); if (L >= sizeof id) continue; memcpy(id, line + 4, L); id[L] = 0;
        Mon *q = get(id); if (!q) continue;
        if (!strcmp(key, "state")) { snprintf(q->state, sizeof q->state, "%s", val); q->has_s = 1; }
        else if (!strcmp(key, "x")) { q->x = atoi(val); q->has_x = 1; }
        else if (!strcmp(key, "y")) { q->y = atoi(val); q->has_y = 1; }
        else if (!strcmp(key, "hp")) q->hp = atoi(val);
        else if (!strcmp(key, "maxhp")) q->maxhp = atoi(val);
        else if (!strcmp(key, "walk")) q->walk = atoi(val);
        else if (!strcmp(key, "atk")) q->atk = atoi(val);
        else if (!strcmp(key, "died")) q->died = atoi(val);
    }
    fclose(f);
    snprintf(tp, sizeof tp, "%s.tmp", ep);
    f = fopen(tp, "w"); if (!f) return 9;
    fprintf(f, "SECTION | KEY | VALUE\n");
    char hrn[72]; snprintf(hrn, sizeof hrn, "asa");   /* D280: the wounded variant names, computed once */
    if (have_h == 3 && halive && hhp >= 0 && hhp < hmax) wound_name(argv[0], dest ? dest : argv[1], "asa", "humanoid", hmax - hhp, hmax, hrn, sizeof hrn);
    for (int i = 0; i < nm; i++) {
        char spc[32]; snprintf(spc, sizeof spc, "%s", m[i].id); int sl2 = (int)strlen(spc); while (sl2 > 1 && spc[sl2 - 1] >= '0' && spc[sl2 - 1] <= '9') spc[--sl2] = 0;   /* imp1 -> imp */
        snprintf(m[i].rn, sizeof m[i].rn, "%s", m[i].id);
        if (m[i].maxhp > 0 && m[i].hp < m[i].maxhp) wound_name(argv[0], dest ? dest : argv[1], m[i].id, spc, m[i].maxhp - (m[i].hp > 0 ? m[i].hp : 0), m[i].maxhp, m[i].rn, sizeof m[i].rn);
    }
    if (have_h == 3 && halive) fprintf(f, "%d %d 200 40 40 rig:%s %ld %d %d\n", hx, hy, hrn, lact == 1 ? stamp_ms() : 0L, face == 'N' ? 8 : face == 'E' ? 6 : face == 'W' ? 4 : 2, lact == 1 ? (aim ? 1 : 8) : (aim ? 0 : 7));   /* index = the move stamp, direction = the facing, pattern 1 = walk (the engine ends it after rig_walk_ms), 0 = idle; D284: 8 = walk and 7 = idle with the weapon LOWERED (aim=0, the default) */
    /* The last shot is a TRACER: a thin yellow box along the shot at eye height, starting 0.35 cells in front of the
     * cell centre so the eye (HUD z 1, centre of the cell) is not inside it. Ankle height 0.20 sat on the floor and
     * read as no bullet. A move clears shot_len, so the tracer lasts one action. */
    /* slen 0 and a fire means the wall is the next cell: still draw the bullet, stopped on that face.
     * A monster or barrel hit stops on the near face of its cell. A wall stop is the face after the last open cell. */
    /* PICKUP red is cell 9,64 in hangar/rules.pdl. Drawn only while key_red is still 0, and only on the hangar desk. */
    if (have_key && keyred == 0 && strstr(ep, "e1m1_hangar"))      /* 2026-12-23: was `!strstr(e1m2_annex)`, so EVERY other desk drew the key too: the huum interior (51 rows) showed it at 9,64, outside the level, and the cursor could possess it (owner: "huum human is now a red voxel, floating outside the level"). Now only the hangar desk, as the comment says. */
        fprintf(f, "9 64 220 20 30 rig:key 0 2 0\n");   /* 2026-12-23: the red key is a small bobbing rig (rig_key.pdl), not a one-cell red cube */
    portal_rows(argv[0], pdesk, f);   /* D281 */
    scenery_rows(argv[1], f);          /* static scenery of the desk (trees of the huum island), none for Doom */
    if (!settle && have_h == 3 && sdir && (slen > 0 || lact == 2)) {
        int dx = sdir == 'E' ? 1 : sdir == 'W' ? -1 : 0, dy = sdir == 'S' ? 1 : sdir == 'N' ? -1 : 0;
        /* Start 1.2 cells out so the eye is not inside the rod. The rod sits above the floor, not across the lens. */
        float near = 1.20f, far = hitid[0] ? ((float)slen - 0.5f) : (0.5f + (float)slen);
        float x0 = 0.46f, x1 = 0.54f, z0 = 0.46f, z1 = 0.54f;
        if (far < 0.5f) far = 0.5f;
        if (dx) { x0 = 0.5f + (float)dx * near; x1 = 0.5f + (float)dx * far; if (x0 > x1) { float t = x0; x0 = x1; x1 = t; } }
        if (dy) { z0 = 0.5f + (float)dy * near; z1 = 0.5f + (float)dy * far; if (z0 > z1) { float t = z0; z0 = z1; z1 = t; } }
        /* D268: the row is STAMPED (field 7 = the shot's CLOCK_MONOTONIC ms, field 8 = the flight time in ms, 60 + 45 per cell of path; field 9 = 1 when the bullet travels toward +x/+z) and the box is the WHOLE PATH,
         * thickened to 0.16 so a far camera sees it. The engine flies a bolt along it, so the bullet MOVES (a row with stamp 0 stays the old static box). */
        {
            int pos = (dx > 0 || dy > 0) ? 1 : 2;
            int flight = (int)((60.0f + 45.0f * (far - near)) * FX_SLOW + 0.5f);   /* FX_SLOW stretches the flight so the eye can follow it */
            if (dx) { z0 = 0.5f - 0.08f * FX_BIG; z1 = 0.5f + 0.08f * FX_BIG; } else { x0 = 0.5f - 0.08f * FX_BIG; x1 = 0.5f + 0.08f * FX_BIG; }
            fprintf(f, "%d %d 255 235 90 tracer %ld %d %d %.2f %.2f %.2f %.2f %.2f %.2f\n", hx, hy, stamp_ms(), flight, pos, x0, 1.46f - 0.08f * FX_BIG, z0, x1, 1.46f + 0.08f * FX_BIG, z1);
        }
    }
    /* The MUZZLE FLASH (2026-12-01): a small bright box at chest height, inside the shooter's own cell on the muzzle side (0.3 cell
     * toward the shot). Written only when the LAST input was a fire, so a move clears it. Box offsets are from the cell corner. */
    if (!settle && have_h == 3 && lact == 2) {
        int dx = sdir == 'E' ? 1 : sdir == 'W' ? -1 : 0, dy = sdir == 'S' ? 1 : sdir == 'N' ? -1 : 0;
        float cx = 0.5f + 1.15f * (float)dx, cz = 0.5f + 1.15f * (float)dy;
        /* D268: stamped (field 7), so the engine shows it only for 90 ms after the shot; the box is a little larger (0.28) so it reads from a far camera. */
        fprintf(f, "%d %d 255 240 120 flash %ld 0 0 %.2f %.2f %.2f %.2f %.2f %.2f\n", hx, hy, stamp_ms(), cx - 0.14f * FX_BIG, 1.65f - 0.15f * FX_BIG, cz - 0.14f * FX_BIG, cx + 0.14f * FX_BIG, 1.65f + 0.15f * FX_BIG, cz + 0.14f * FX_BIG);
    }
    /* The HIT MARK (2026-12-01): one `hurt:<id>` row on the hit monster's cell. It exists only while the projection's last_hit names
     * the monster (a move clears it, so the mark lasts one action). bv_render_3d draws no box for it: it recolours the rig row on the
     * same cell red. */
    if (have_h == 3 && hitid[0] && hitseq > 0) {   /* D259: last_hit_seq > 0 = the replay says a hit happened in the current action */
        for (int i = 0; i < nm; i++)
            if (!strcmp(m[i].id, hitid) && m[i].has_x && m[i].has_y) fprintf(f, "%d %d 255 32 32 hurt:%s %ld 0 0\n", m[i].x, m[i].y, m[i].rn, stamp_ms());
    }
    /* D259 (2026-12-22): the WALK and ATTACK cues, one row each, written before the monster rows and in the monster's own colour (see the header).
     * The number N is the player action in which it happened; the board restarts the baked walk or attack clip when N changes. */
#ifndef HE_MUT_NO_ANIM_ROWS   /* sabotage build (harness doom_anim_cue): the cue rows are not written */
    if (!settle && have_h == 3)
        for (int i = 0; i < nm; i++) {
            if (!m[i].has_x || !m[i].has_y || !m[i].has_s || !strcmp(m[i].state, "dead")) continue;
            if (m[i].walk > 0) fprintf(f, "%d %d 200 40 40 walk:%s %ld 0 0\n", m[i].x, m[i].y, m[i].rn, stamp_ms());
            if (m[i].atk > 0) fprintf(f, "%d %d 200 40 40 atk:%s %ld 0 0\n", m[i].x, m[i].y, m[i].rn, stamp_ms());
        }
    /* D259: the DEATH cue. A monster that died in the CURRENT player action gets `dead:<id> S` on its cell (the stamp as above); the engine plays the baked death clip from it and then holds the last frame.
     * An older corpse has no row and shows the held last frame. (The pool and the lying rig row below are unchanged.) */
#ifndef HE_MUT_NO_ANIM_ROWS
    if (!settle && have_h == 3)
        for (int i = 0; i < nm; i++)
            if (m[i].has_x && m[i].has_y && m[i].has_s && !strcmp(m[i].state, "dead") && m[i].died > 0) fprintf(f, "%d %d 200 40 40 dead:%s %ld 0 0\n", m[i].x, m[i].y, m[i].rn, stamp_ms());
#endif
#endif
    /* 2026-12-09 (owner): the BLOOD MARK. A live monster that has lost health carries one small dark-red plate on the face toward the player, at chest height.
     * Its edge grows with health lost over health full (0.08 to 0.30 of a cell, always smaller than the rig, which is about 0.45 wide), it is ABSENT at full health,
     * and a dead monster has the pool instead. The one-beat red flash is the hurt row above; this mark is what is left after it. maxhp comes from the rule op (play_state mon.<id>.maxhp). */
#ifndef HE_MUT_NO_BLOOD   /* sabotage build (harness doom_blood): no blood mark */
    if (have_h == 3)
        for (int i = 0; i < nm; i++) {
            if (!m[i].has_x || !m[i].has_y || !m[i].has_s || !strcmp(m[i].state, "dead") || m[i].maxhp <= 0 || m[i].hp >= m[i].maxhp) continue;
            float fr = (float)(m[i].maxhp - m[i].hp) / (float)m[i].maxhp; if (fr > 1.f) fr = 1.f;
            float sc = rig_scale(dest ? dest : argv[1], m[i].id);   /* D260 */
            float k = 1.0f + 0.6f * (sc - 1.0f), off = 0.28f + 0.29f * (sc - 1.0f), yc = sc > 1.0f ? 2.0f - 0.45f * (sc > 2.0f ? 1.0f : sc - 1.0f) : 2.0f, hh = 0.15f * k;   /* edge, distance from the centre (kept inside the cell: the baked horned demon body reaches 0.41 to 0.68 from its centre (measured from its voxels), the cell edge is at 0.5, a plate beyond it hides inside the neighbour), height of the plate */
            float e = (0.04f + 0.13f * fr) * k;   /* half edge */
            int ddx = hx - m[i].x, ddy = hy - m[i].y;
            if (abs(ddx) >= abs(ddy)) { float fx = ddx >= 0 ? 0.5f + off : 0.5f - off; fprintf(f, "%d %d 230 20 20 blood 0 0 0 %.3f %.3f %.3f %.3f %.3f %.3f\n", m[i].x, m[i].y, fx - 0.02f, yc - hh, 0.5f - e, fx + 0.02f, yc + hh, 0.5f + e); }
            else { float fz = ddy >= 0 ? 0.5f + off : 0.5f - off; fprintf(f, "%d %d 230 20 20 blood 0 0 0 %.3f %.3f %.3f %.3f %.3f %.3f\n", m[i].x, m[i].y, 0.5f - e, yc - hh, fz - 0.02f, 0.5f + e, yc + hh, fz + 0.02f); }
        }
#endif
    for (int i = 0; i < nm; i++) {
        if (!m[i].has_x || !m[i].has_y || !m[i].has_s) continue;
        /* 2026-12-01 (owner): a dead monster leaves a BLOOD POOL: a flat dark-red box on the floor of its cell (y 1.00 to 1.04, 0.76 of the cell wide). */
        /* 2026-12-01 (Doom death pose): a dead monster keeps its POOL and its RIG, the rig in pose 6 (the lying pose: no STATE row in the
         * rig file, so the rest pose; bv_render_3d BV_RIG_POSE_LYING flattens it onto the floor along its facing). */
        if (!strcmp(m[i].state, "dead")) {
            { float ph = 0.38f + 0.18f * (rig_scale(dest ? dest : argv[1], m[i].id) - 1.0f); if (ph > 0.9f) ph = 0.9f; if (ph < 0.2f) ph = 0.2f;   /* D260: half width of the pool */
              fprintf(f, "%d %d 120 0 0 pool 0 0 0 %.2f 1.00 %.2f %.2f 1.04 %.2f\n", m[i].x, m[i].y, 0.5f - ph, 0.5f - ph, 0.5f + ph, 0.5f + ph); }
#ifndef HE_MUT_NO_LYING   /* sabotage build (harness doom_dead): the dead monster has no lying rig row */
            /* Field order is index, direction, pattern. Pattern 6 is the lying pose. Direction 2 keeps a facing. 0 6 0 put the 6 in the facing and the body stayed upright. */
            fprintf(f, "%d %d 200 40 40 rig:%s 0 2 6\n", m[i].x, m[i].y, m[i].rn);
#endif
            continue;
        }
        fprintf(f, "%d %d 200 40 40 rig:%s 0 2 0\n", m[i].x, m[i].y, m[i].rn);
    }
    if (fclose(f) != 0) return 9;
    if (rename(tp, ep) != 0) return 9;
    return 0;
}
