#define _GNU_SOURCE
/* makehuman_body_op - the BODY bar of the editor: sliders that rebuild the page's 3D body (owner 2026-12-20: "change left sidebar to allow ... modifications thru slider fx").
 *
 *   makehuman_body_op <house> open               show the body bar for the page on show in THIS window (a make_clone style page: <desk>/mesh.txt + mesh.bin)
 *   makehuman_body_op <house> close              hide it again
 *   makehuman_body_op <house> step <key> <+|->   move one slider by 0.1 (0..1), rebuild the body, publish it
 *   makehuman_body_op <house> cycle <top|bottom|feet>   the next garment of the slot from clothes.pdl (then none), rebuild; the garment is fitted onto THIS body (makehuman_cloth_op) and drawn in its own colour
 *   makehuman_body_op <house> reset              drop the page's slider rows (the page falls back to its default body)
 *   makehuman_body_op <house> refresh            rewrite the bar's feed for the page now on show
 *
 * WHICH WINDOW: the editor launcher exports PCHQ_PKG; an extra window's package is <app>/instances/<id>, so its board dir is <pkg>/board; the first window's is <app>/board.
 * THE LEDGER (no ghost data): <page>/body.pdl is APPEND-ONLY rows "SET | key | value" (last row per key wins). The sliders, the mesh.bin and mesh.txt (mesh_ver, skin colour) are all derived
 * from it, so deleting mesh.bin and re-running `refresh`-then-any-step gives the same bytes. A page with no rows = its default (gender 0 female / 1 male by the desk name prefix).
 * THE CHAIN (the same ops that were proven one by one): makehuman_macro_op rows -> makehuman_dblend_op -> makehuman_mesh_op obj -> makehuman_grid_op build. The 1258 split target files
 * are NOT in the repo (AGPL-derived data): the folder is $MH_PDL_DIR, default /home/no/Downloads/makehuman-data-scratch/pdl; the base mesh json is $MH_BASE_JSON.
 * THE FEED: <board>/state/body_ui.txt (the window reads it last, so side_pal / side_left set there hide the palettes bar in THIS window only): body_on, body_title, n_body,
 * body_<i>_label, body_<i>_act (a step action, or "void" for a plain label). Written atomically.
 * Not built: clothes (MakeHuman clothes are separate meshes, none are converted); skin is one tone slider. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <limits.h>
#include <sys/stat.h>

#define NS 7
static const char *SKEY[NS] = { "gender", "age", "weight", "muscle", "height", "proportions", "skin" };
static const char *SLAB[NS] = { "gender", "age", "weight", "muscle", "height", "proportions", "skin tone" };

static int sh_run(const char *cmd) { return system(cmd); }

static int ends_with(const char *s, const char *suf) { size_t a = strlen(s), b = strlen(suf); return a >= b && !strcmp(s + a - b, suf); }

/* the page on show in the window: <pkg>/pieces/world_01/state.txt map_id + desk_id -> <house>/@.apps/<map>/<map>-pchq/pieces/system/maps/<map>/<desk> */
static int page_dir(const char *house, const char *pkg, char *out, size_t n, char *desk, size_t dn) {
    char p[PATH_MAX], ln[256], map[128] = "";
    snprintf(p, sizeof p, "%s/pieces/world_01/state.txt", pkg); FILE *f = fopen(p, "r"); if (!f) return 0;
    desk[0] = 0;
    while (fgets(ln, sizeof ln, f)) { ln[strcspn(ln, "\r\n")] = 0; if (!strncmp(ln, "map_id=", 7)) snprintf(map, sizeof map, "%s", ln + 7); else if (!strncmp(ln, "desk_id=", 8)) snprintf(desk, dn, "%s", ln + 8); }
    fclose(f); if (!map[0] || !desk[0]) return 0;
    snprintf(out, n, "%s/@.apps/%s/%s-pchq/pieces/system/maps/%s/%s", house, map, map, map, desk);
    snprintf(p, sizeof p, "%s/mesh.txt", out); return access(p, R_OK) == 0;
}

static double def_of(const char *key, const char *desk) {
    if (!strcmp(key, "gender")) return !strncmp(desk, "male", 4) ? 1.0 : 0.0;
    if (!strcmp(key, "skin")) return 0.3;
    return 0.5;
}

/* last row per key from body.pdl; returns the value or the default */
static double slider_get(const char *pg, const char *desk, const char *key) {
    char p[PATH_MAX], ln[256]; double v = def_of(key, desk); snprintf(p, sizeof p, "%s/body.pdl", pg); FILE *f = fopen(p, "r"); if (!f) return v;
    while (fgets(ln, sizeof ln, f)) {
        char k[64]; double x; if (strncmp(ln, "SET", 3)) continue;
        char *a = strchr(ln, '|'); if (!a) continue; char *b = strchr(a + 1, '|'); if (!b) continue;
        char *kk = a + 1; while (*kk == ' ') kk++; size_t kl = strcspn(kk, " |"); if (kl >= sizeof k) continue; memcpy(k, kk, kl); k[kl] = 0;
        x = atof(b + 1); if (!strcmp(k, key)) v = x < 0 ? 0 : x > 1 ? 1 : x;
    }
    fclose(f); return v;
}

/* GARMENTS: @.apps/make_clone/clothes.pdl rows "CLOTH | slot | id | label | r | g | b"; the choice per slot is a ledger row "SET | top | Tank_Top_01" (or none), last wins. Slot k -> material k+1 in the 3D file. */
#define NSLOT 3
static const char *SLOT[NSLOT] = { "top", "bottom", "feet" };
typedef struct { char slot[16], id[64], label[64]; int r, g, b; } Cloth;
static Cloth CAT[64]; static int ncat = 0;
static void trimf(char *s) { size_t n = strlen(s); while (n && (s[n - 1] == ' ' || s[n - 1] == '\n' || s[n - 1] == '\r')) s[--n] = 0; }
static void load_catalog(const char *house) {
    char p[PATH_MAX], ln[512]; snprintf(p, sizeof p, "%s/@.apps/make_clone/clothes.pdl", house); FILE *f = fopen(p, "r"); if (!f) return; ncat = 0;
    while (ncat < 64 && fgets(ln, sizeof ln, f)) {
        if (strncmp(ln, "CLOTH", 5)) continue;
        char *fld[7]; int k = 0; char *c = ln;
        while (k < 7) { fld[k++] = c; char *b = strchr(c, '|'); if (!b) break; *b = 0; c = b + 1; }
        if (k < 7) continue;
        for (int i = 0; i < 7; i++) { while (*fld[i] == ' ') fld[i]++; trimf(fld[i]); }
        Cloth *o = &CAT[ncat++]; snprintf(o->slot, sizeof o->slot, "%s", fld[1]); snprintf(o->id, sizeof o->id, "%s", fld[2]); snprintf(o->label, sizeof o->label, "%s", fld[3]); o->r = atoi(fld[4]); o->g = atoi(fld[5]); o->b = atoi(fld[6]);
    }
    fclose(f);
}
static const Cloth *cat_find(const char *slot, const char *id) { for (int i = 0; i < ncat; i++) if (!strcmp(CAT[i].slot, slot) && !strcmp(CAT[i].id, id)) return &CAT[i]; return NULL; }
/* the last "SET | key | value" string of the page ledger; "none" when there is no row */
static void str_get(const char *pg, const char *key, char *out, size_t n) {
    char p[PATH_MAX], ln[256]; snprintf(out, n, "none"); snprintf(p, sizeof p, "%s/body.pdl", pg); FILE *f = fopen(p, "r"); if (!f) return;
    while (fgets(ln, sizeof ln, f)) {
        if (strncmp(ln, "SET", 3)) continue;
        char *a = strchr(ln, '|'); if (!a) continue;
        char *b = strchr(a + 1, '|'); if (!b) continue;
        char *kk = a + 1; while (*kk == ' ') kk++; size_t kl = strcspn(kk, " |"); if (strlen(key) != kl || strncmp(kk, key, kl)) continue;
        b++; while (*b == ' ') b++; snprintf(out, n, "%s", b); trimf(out);
    }
    fclose(f);
}

static void write_atomic(const char *path, const char *text) {
    char t[PATH_MAX + 8]; snprintf(t, sizeof t, "%s.tmp", path); FILE *f = fopen(t, "w"); if (!f) return; fputs(text, f); fclose(f); rename(t, path);
}

static void feed(const char *board, const char *pg, const char *desk, const char *self, int on) {
    char path[PATH_MAX], *buf = malloc(32768); if (!buf) return; buf[0] = 0; char tmp[640];
    mkdir(board, 0755); snprintf(path, sizeof path, "%s/state", board); mkdir(path, 0755); snprintf(path, sizeof path, "%s/state/body_ui.txt", board);
    if (!on) { write_atomic(path, "body_on=\nbody_off=1\n"); free(buf); return; }
    strcat(buf, "body_on=1\nbody_off=\nside_pal=\nside_left=\nside_stamp=\n");
    snprintf(tmp, sizeof tmp, "body_title=body: %s\nn_body=%d\n", desk, NS * 2 + NSLOT + 2); strcat(buf, tmp);
    int i = 0;
    for (int s = 0; s < NSLOT; s++) {      /* one row per garment slot: a click goes to the next garment of the slot, then none */
        char cur[64]; str_get(pg, SLOT[s], cur, sizeof cur); const Cloth *cl = cat_find(SLOT[s], cur);
        snprintf(tmp, sizeof tmp, "body_%d_label=%s: %s\nbody_%d_act='%s' '%s' cycle %s\n", i, SLOT[s], cl ? cl->label : "none", i, self, "__HOUSE__", SLOT[s]); strcat(buf, tmp); i++;
    }
    for (int s = 0; s < NS; s++) {
        double v = slider_get(pg, desk, SKEY[s]);
        snprintf(tmp, sizeof tmp, "body_%d_label=%s - %.1f\nbody_%d_act='%s' '%s' step %s -\n", i, SLAB[s], v, i, self, "__HOUSE__", SKEY[s]); strcat(buf, tmp); i++;
        snprintf(tmp, sizeof tmp, "body_%d_label=%s + %.1f\nbody_%d_act='%s' '%s' step %s +\n", i, SLAB[s], v, i, self, "__HOUSE__", SKEY[s]); strcat(buf, tmp); i++;
    }
    snprintf(tmp, sizeof tmp, "body_%d_label=reset body\nbody_%d_act='%s' '%s' reset\n", i, i, self, "__HOUSE__"); strcat(buf, tmp); i++;
    snprintf(tmp, sizeof tmp, "body_%d_label=close\nbody_%d_act='%s' '%s' close\n", i, i, self, "__HOUSE__"); strcat(buf, tmp);
    write_atomic(path, buf); free(buf);
}

static void fix_house(const char *board, const char *house) {   /* the feed holds __HOUSE__ so feed() stays free of paths; fill it in the written file */
    char path[PATH_MAX], cmd[PATH_MAX * 2 + 64]; snprintf(path, sizeof path, "%s/state/body_ui.txt", board);
    FILE *f = fopen(path, "r"); if (!f) return; char *buf = malloc(32768); size_t n = fread(buf, 1, 32767, f); buf[n] = 0; fclose(f);
    char *out = malloc(65536); out[0] = 0; char *p = buf, *q;
    while ((q = strstr(p, "__HOUSE__"))) { strncat(out, p, (size_t)(q - p)); strcat(out, house); p = q + 9; }
    strcat(out, p); write_atomic(path, out); free(buf); free(out); (void)cmd;
}

/* data present? checked BEFORE a ledger row is appended: a step that cannot rebuild must not leave a slider value the body never got */
static int data_ok(void) {
    const char *pd = getenv("MH_PDL_DIR"), *bj = getenv("MH_BASE_JSON");
    char a[PATH_MAX], b[PATH_MAX]; snprintf(a, sizeof a, "%s", pd && pd[0] ? pd : "/home/no/Downloads/makehuman-data-scratch/pdl");
    snprintf(b, sizeof b, "%s", bj && bj[0] ? bj : "/home/no/Downloads/makehuman-data-scratch/x/package/public/data/models/human_full_size.json");
    if (access(a, R_OK) == 0 && access(b, R_OK) == 0) return 1;
    fprintf(stderr, "makehuman_body_op: data not found (MH_PDL_DIR=%s MH_BASE_JSON=%s)\n", a, b); return 0;
}

static int rebuild(const char *house, const char *pg, const char *desk) {
    const char *pd = getenv("MH_PDL_DIR"); char pdl[PATH_MAX]; snprintf(pdl, sizeof pdl, "%s", pd && pd[0] ? pd : "/home/no/Downloads/makehuman-data-scratch/pdl");
    const char *bj = getenv("MH_BASE_JSON"); char base[PATH_MAX]; snprintf(base, sizeof base, "%s", bj && bj[0] ? bj : "/home/no/Downloads/makehuman-data-scratch/x/package/public/data/models/human_full_size.json");
    char ops[PATH_MAX]; snprintf(ops, sizeof ops, "%s/@.apps/make_clone/ops/+x", house);
    char paths[PATH_MAX]; snprintf(paths, sizeof paths, "%s/@.apps/make_clone/jobs/mh_paths.txt", house);
    if (access(pdl, R_OK) != 0 || access(base, R_OK) != 0) { fprintf(stderr, "makehuman_body_op: data not found (MH_PDL_DIR=%s MH_BASE_JSON=%s)\n", pdl, base); return 2; }
    double g = slider_get(pg, desk, "gender"), a = slider_get(pg, desk, "age"), w = slider_get(pg, desk, "weight"), m = slider_get(pg, desk, "muscle"), h = slider_get(pg, desk, "height"), pr = slider_get(pg, desk, "proportions");
    char tmp[PATH_MAX]; snprintf(tmp, sizeof tmp, "/tmp/mhbody-%d", (int)getpid()); mkdir(tmp, 0700);
    char cmd[PATH_MAX * 3];
    snprintf(cmd, sizeof cmd, "'%s/makehuman_macro_op.+x' rows '%s' %.4f %.4f %.4f %.4f %.4f 0.333333333 0.333333333 0.333333333 %.4f > '%s/w' && "
             "'%s/makehuman_dblend_op.+x' dblend '%s' '%s' '%s/w' '%s/d.f32' > /dev/null && "
             "'%s/makehuman_mesh_op.+x' obj '%s' '%s/d.f32' '%s/b.obj' > /dev/null",
             ops, paths, g, a, w, m, h, pr, tmp, ops, pdl, paths, tmp, tmp, ops, base, tmp, tmp);
    int rc = sh_run(cmd);
    int pos = 0; int gr[NSLOT] = { 0, 0, 0 }, gg[NSLOT] = { 0, 0, 0 }, gb[NSLOT] = { 0, 0, 0 };      /* colour of the garment at material pos+1 */
    if (rc == 0) {      /* stage 2: fit every chosen garment onto this body, then ONE grid: body = material 0, the garments 1.. (v2 file) */
        const char *cd = getenv("MH_CLOTHES_DIR"); char cdir[PATH_MAX]; snprintf(cdir, sizeof cdir, "%s", cd && cd[0] ? cd : "/home/no/Downloads/makehuman-data-scratch/x/package/public/data/proxies/clothes");
        char objs[PATH_MAX * 3] = ""; load_catalog(house);
        for (int s = 0; s < NSLOT && rc == 0; s++) {
            char cur[64]; str_get(pg, SLOT[s], cur, sizeof cur); const Cloth *cl = cat_find(SLOT[s], cur); if (!cl) continue;
            snprintf(cmd, sizeof cmd, "'%s/makehuman_cloth_op.+x' obj '%s/%s/%s.json' '%s' '%s/d.f32' '%s/c%d.obj' > /dev/null", ops, cdir, cl->id, cl->id, base, tmp, tmp, s);
            rc = sh_run(cmd); if (rc) break;
            char one[PATH_MAX]; snprintf(one, sizeof one, " '%s/c%d.obj'", tmp, s); strncat(objs, one, sizeof objs - strlen(objs) - 1);
            gr[pos] = cl->r; gg[pos] = cl->g; gb[pos] = cl->b; pos++;
        }
        if (rc == 0) {
            if (pos) snprintf(cmd, sizeof cmd, "'%s/makehuman_grid_op.+x' buildm 64 '%s/g.bin' '%s/b.obj'%s > /dev/null", ops, tmp, tmp, objs);
            else snprintf(cmd, sizeof cmd, "'%s/makehuman_grid_op.+x' build '%s/b.obj' 64 '%s/g.bin' > /dev/null", ops, tmp, tmp);
            rc = sh_run(cmd);
        }
    }
    if (rc == 0) {
        char dst[PATH_MAX], tm[PATH_MAX]; snprintf(dst, sizeof dst, "%s/mesh.bin", pg); snprintf(tm, sizeof tm, "%s/g.bin", tmp);
        char mv[PATH_MAX * 3]; snprintf(mv, sizeof mv, "cp '%s' '%s.new' && mv '%s.new' '%s'", tm, dst, dst, dst); rc = sh_run(mv);
    }
    snprintf(cmd, sizeof cmd, "rm -rf '%s'", tmp); sh_run(cmd);
    if (rc != 0) return 3;
    /* mesh.txt: keep every key, bump mesh_ver, set the skin colour from the tone slider (light 236,188,150 -> dark 96,62,42) */
    char mt[PATH_MAX], ln[256], keep[4096] = ""; long ver = 0; snprintf(mt, sizeof mt, "%s/mesh.txt", pg);
    FILE *f = fopen(mt, "r"); if (f) { while (fgets(ln, sizeof ln, f)) { if (!strncmp(ln, "mesh_ver=", 9)) { ver = atol(ln + 9); continue; } if (!strncmp(ln, "col", 3)) continue; strncat(keep, ln, sizeof keep - strlen(keep) - 1); } fclose(f); }
    double t = slider_get(pg, desk, "skin");
    char out[5000]; char gc[600] = ""; for (int q = 0; q < pos; q++) { char one[96]; snprintf(one, sizeof one, "col%d_r=%d\ncol%d_g=%d\ncol%d_b=%d\n", q + 1, gr[q], q + 1, gg[q], q + 1, gb[q]); strcat(gc, one); }
    snprintf(out, sizeof out, "%s%scol_r=%d\ncol_g=%d\ncol_b=%d\nmesh_ver=%ld\n", keep, gc, (int)(236 + (96 - 236) * t), (int)(188 + (62 - 188) * t), (int)(150 + (42 - 150) * t), ver + 1);
    write_atomic(mt, out); return 0;
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: makehuman_body_op <house> open|close|refresh|reset|step <key> <+|->\n"); return 2; }
    const char *house = argv[1], *verb = argv[2];
    const char *pkg = getenv("PCHQ_PKG"); if (!pkg || !pkg[0]) { fprintf(stderr, "makehuman_body_op: PCHQ_PKG not set (run it from the editor window)\n"); return 2; }
    char board[PATH_MAX]; if (strstr(pkg, "/instances/")) snprintf(board, sizeof board, "%s/board", pkg); else { snprintf(board, sizeof board, "%s", pkg); char *s = strrchr(board, '/'); if (s) { snprintf(s, 8, "/board"); } }
    char self[PATH_MAX]; snprintf(self, sizeof self, "%s/@.apps/make_clone/ops/+x/makehuman_body_op.+x", house);
    char pg[PATH_MAX], desk[128];
    if (!strcmp(verb, "close")) { char path[PATH_MAX]; mkdir(board, 0755); snprintf(path, sizeof path, "%s/state", board); mkdir(path, 0755); snprintf(path, sizeof path, "%s/state/body_ui.txt", board); write_atomic(path, "body_on=\nbody_off=1\nside_pal=1\nside_left=1\n"); return 0; }
    if (!page_dir(house, pkg, pg, sizeof pg, desk, sizeof desk)) { fprintf(stderr, "makehuman_body_op: the page on show has no mesh.txt (not a body page)\n"); feed(board, pg, desk, self, 0); return 1; }
    if (!strcmp(verb, "open") || !strcmp(verb, "refresh")) { feed(board, pg, desk, self, 1); fix_house(board, house); return 0; }
    if ((!strcmp(verb, "reset") || !strcmp(verb, "step") || !strcmp(verb, "cycle")) && !data_ok()) return 2;
    if (!strcmp(verb, "reset")) { char p[PATH_MAX]; snprintf(p, sizeof p, "%s/body.pdl", pg); FILE *f = fopen(p, "a"); if (!f) return 2; for (int s = 0; s < NS; s++) fprintf(f, "SET | %s | %.3f\n", SKEY[s], def_of(SKEY[s], desk)); for (int s = 0; s < NSLOT; s++) fprintf(f, "SET | %s | none\n", SLOT[s]); fclose(f); }
    else if (!strcmp(verb, "step") && argc >= 5) {
        int s = -1; for (int i = 0; i < NS; i++) if (!strcmp(argv[3], SKEY[i])) s = i; if (s < 0) { fprintf(stderr, "unknown slider %s\n", argv[3]); return 2; }
        double v = slider_get(pg, desk, SKEY[s]) + (argv[4][0] == '-' ? -0.1 : 0.1); v = v < 0 ? 0 : v > 1 ? 1 : v;
        char p[PATH_MAX]; snprintf(p, sizeof p, "%s/body.pdl", pg); FILE *f = fopen(p, "a"); if (!f) return 2; fprintf(f, "SET | %s | %.3f\n", SKEY[s], v); fclose(f);
    } else if (!strcmp(verb, "cycle") && argc >= 4) {      /* the next garment of the slot, then none, then the first again */
        int s = -1; for (int i = 0; i < NSLOT; i++) if (!strcmp(argv[3], SLOT[i])) s = i;
        if (s < 0) { fprintf(stderr, "unknown slot %s\n", argv[3]); return 2; }
        const char *cd = getenv("MH_CLOTHES_DIR"); char cdir[PATH_MAX]; snprintf(cdir, sizeof cdir, "%s", cd && cd[0] ? cd : "/home/no/Downloads/makehuman-data-scratch/x/package/public/data/proxies/clothes");
        if (access(cdir, R_OK) != 0) { fprintf(stderr, "makehuman_body_op: clothes data not found (MH_CLOTHES_DIR=%s)\n", cdir); return 2; }
        load_catalog(house); char cur[64]; str_get(pg, SLOT[s], cur, sizeof cur);
        const char *next = "none"; int seen = !strcmp(cur, "none");      /* none -> the first garment of the slot */
        for (int i = 0; i < ncat; i++) {
            if (strcmp(CAT[i].slot, SLOT[s])) continue;
            if (seen) { next = CAT[i].id; break; }
            if (!strcmp(CAT[i].id, cur)) seen = 1;
        }
        char p[PATH_MAX]; snprintf(p, sizeof p, "%s/body.pdl", pg); FILE *f = fopen(p, "a"); if (!f) return 2; fprintf(f, "SET | %s | %s\n", SLOT[s], next); fclose(f);
    } else { fprintf(stderr, "bad verb\n"); return 2; }
    int rc = rebuild(house, pg, desk); if (rc) return rc;
    feed(board, pg, desk, self, 1); fix_house(board, house); (void)ends_with; return 0;
}
