/* makehuman_crowd_op - ONE mesh file that holds SEVERAL MakeHuman bodies in a row, so a page can draw many people (2026-12-23, owner: "get the other humans generated and walking and chatting, just use the same make humans
 * in house with different clothes, not hard"). The engine draws ONE grid mesh per page; since 2026-12-23 it can draw that mesh several times (mesh INSTANCES, case bv_gpu_inst): each instance picks a SLOT (a body of the row) and has its own place, yaw and
 * skin / top / bottom colours. So the crowd needs only a few BODY TYPES (slots), not one mesh per person; the clothes of a person differ by colour (the people op writes them) and by the garment SHAPES of the slot.
 *
 *   makehuman_crowd_op <house> <desk> build      reads <desk>/crowd_bodies.pdl, writes <desk>/mesh.bin and the keys slot_pitch / slot_n / slot_half_w of <desk>/mesh.txt (every other line kept, mesh_ver bumped)
 *
 * crowd_bodies.pdl (CONFIG, rows split on |, # = comment):
 *   SLOT | k | gender | age | weight | muscle | height | proportions | top | bottom | feet      k = 0..3 in order, the sliders 0..1 of makehuman_macro_op, garments = MakeHuman clothes ids ("-" = none)
 *   RULE | res | 96            the grid resolution of makehuman_grid_op buildm (several bodies need more than the 64 of one)
 *   RULE | margin | 1.5         pitch = the widest body x extent times margin
 * THE CHAIN is the one of makehuman_body_op (makehuman_macro_op rows -> makehuman_dblend_op -> makehuman_mesh_op obj -> makehuman_cloth_op obj per garment -> makehuman_grid_op buildm); the data folders are the same ($MH_PDL_DIR, $MH_BASE_JSON,
 * $MH_CLOTHES_DIR, default /home/no/Downloads/makehuman-data-scratch/...; AGPL-derived data, not in the repo). Slot k is the whole row of OBJs shifted by k * pitch in x; ONE file per material: 0 body, 1 tops, 2 bottoms, 3 shoes.
 * mesh.bin and the keys are PROJECTIONS of crowd_bodies.pdl: delete them and run this op, the same bytes come back (the chain is deterministic).
 * Exit 0 ok, 2 usage / missing data, 3 a bad row or a failed chain step (nothing written), 9 write failure. Prints  crowd slots=<n> pitch=<mesh units> half_w=<..> res=<..> triangles=<..>.
 * Build: gcc -std=gnu11 -Wall -Wextra -O2 -o +x/makehuman_crowd_op.+x makehuman_crowd_op.c -lm */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <limits.h>
#include <unistd.h>
#include <sys/stat.h>
#define MAXS 4
typedef struct { double g, a, w, m, h, pr; char gar[3][64]; } Slot;
static Slot S[MAXS]; static int ns; static int res = 96; static double margin = 1.5;
static int split(char *line, char **f, int max) {
    int n = 0; char *s = line;
    while (n < max) { f[n++] = s; char *b = strchr(s, '|'); if (!b) break; *b = 0; s = b + 1; }
    for (int i = 0; i < n; i++) { while (*f[i] == ' ') f[i]++; size_t l = strlen(f[i]); while (l && (f[i][l - 1] == ' ' || f[i][l - 1] == '\n' || f[i][l - 1] == '\r')) f[i][--l] = 0; }
    return n;
}
static int sh(const char *cmd) { return system(cmd); }
static int read_cfg(const char *desk) {
    char p[PATH_MAX], ln[512]; snprintf(p, sizeof p, "%s/crowd_bodies.pdl", desk); FILE *f = fopen(p, "r"); if (!f) { fprintf(stderr, "crowd: no %s\n", p); return 3; }
    while (fgets(ln, sizeof ln, f)) {
        char *fl[12]; if (ln[0] == '#' || ln[0] == '\n') continue; int n = split(ln, fl, 12);
        if (!strcmp(fl[0], "SLOT") && n >= 11) { int k = atoi(fl[1]); if (k != ns || k >= MAXS) { fprintf(stderr, "crowd: SLOT rows must be 0..%d in order\n", MAXS - 1); fclose(f); return 3; }
            Slot *s = &S[ns++]; s->g = atof(fl[2]); s->a = atof(fl[3]); s->w = atof(fl[4]); s->m = atof(fl[5]); s->h = atof(fl[6]); s->pr = atof(fl[7]);
            for (int i = 0; i < 3; i++) snprintf(s->gar[i], sizeof s->gar[i], "%s", fl[8 + i]); }
        else if (!strcmp(fl[0], "RULE") && n >= 3) { if (!strcmp(fl[1], "res")) res = atoi(fl[2]); else if (!strcmp(fl[1], "margin")) margin = atof(fl[2]); }
        else if (strcmp(fl[0], "SECTION") && fl[0][0]) { fprintf(stderr, "crowd: unreadable row starting %s\n", fl[0]); fclose(f); return 3; }
    }
    fclose(f); if (ns < 1) { fprintf(stderr, "crowd: no SLOT row\n"); return 3; }
    if (res < 32 || res > 256) { fprintf(stderr, "crowd: RULE res %d out of 32..256\n", res); return 3; }
    return 0;
}
typedef struct { float *v; int nv; int *f; int nf; } Obj;      /* quads or triangles flattened: f holds 4 ints per face (a repeated last index for a triangle is not needed: the files hold quads) */
static int load_obj(const char *path, Obj *o) {
    FILE *f = fopen(path, "r"); if (!f) return 1; char ln[256]; int capv = 4096, capf = 4096; o->v = malloc((size_t)capv * 3 * sizeof(float)); o->f = malloc((size_t)capf * 4 * sizeof(int)); o->nv = o->nf = 0;
    while (fgets(ln, sizeof ln, f)) {
        if (ln[0] == 'v' && ln[1] == ' ') { if (o->nv >= capv) { capv *= 2; o->v = realloc(o->v, (size_t)capv * 3 * sizeof(float)); } float *p = o->v + (size_t)o->nv * 3; if (sscanf(ln + 2, "%f %f %f", p, p + 1, p + 2) == 3) o->nv++; }
        else if (ln[0] == 'f' && ln[1] == ' ') { if (o->nf >= capf) { capf *= 2; o->f = realloc(o->f, (size_t)capf * 4 * sizeof(int)); } int *q = o->f + (size_t)o->nf * 4; int a, b, c, d; int k = sscanf(ln + 2, "%d %d %d %d", &a, &b, &c, &d); if (k == 4) { q[0] = a; q[1] = b; q[2] = c; q[3] = d; o->nf++; } else if (k == 3) { q[0] = a; q[1] = b; q[2] = c; q[3] = c; o->nf++; } }
    }
    fclose(f); return o->nv > 0 && o->nf > 0 ? 0 : 2;
}
int main(int argc, char **argv) {
    if (argc != 4 || strcmp(argv[3], "build")) { fputs("usage: makehuman_crowd_op <house> <desk> build\n", stderr); return 2; }
    const char *house = argv[1], *desk = argv[2]; int rc = read_cfg(desk); if (rc) return rc;
    const char *pd = getenv("MH_PDL_DIR"), *bj = getenv("MH_BASE_JSON"), *cd = getenv("MH_CLOTHES_DIR"); char pdl[PATH_MAX], base[PATH_MAX], cdir[PATH_MAX], ops[PATH_MAX], paths[PATH_MAX];
    snprintf(pdl, sizeof pdl, "%s", pd && pd[0] ? pd : "/home/no/Downloads/makehuman-data-scratch/pdl");
    snprintf(base, sizeof base, "%s", bj && bj[0] ? bj : "/home/no/Downloads/makehuman-data-scratch/x/package/public/data/models/human_full_size.json");
    snprintf(cdir, sizeof cdir, "%s", cd && cd[0] ? cd : "/home/no/Downloads/makehuman-data-scratch/x/package/public/data/proxies/clothes");
    snprintf(ops, sizeof ops, "%s/@.apps/make_clone/ops/+x", house); snprintf(paths, sizeof paths, "%s/@.apps/make_clone/jobs/mh_paths.txt", house);
    if (access(pdl, R_OK) || access(base, R_OK)) { fprintf(stderr, "crowd: data not found (MH_PDL_DIR=%s MH_BASE_JSON=%s)\n", pdl, base); return 2; }
    char tmp[PATH_MAX]; snprintf(tmp, sizeof tmp, "/tmp/mhcrowd-%d", (int)getpid()); mkdir(tmp, 0700); char cmd[PATH_MAX * 3 + 256];
    for (int k = 0; k < ns && !rc; k++) {      /* per slot: the body and each garment, fitted on THIS body */
        snprintf(cmd, sizeof cmd, "'%s/makehuman_macro_op.+x' rows '%s' %.4f %.4f %.4f %.4f %.4f 0.333333333 0.333333333 0.333333333 %.4f > '%s/w%d' && '%s/makehuman_dblend_op.+x' dblend '%s' '%s' '%s/w%d' '%s/d%d.f32' > /dev/null && '%s/makehuman_mesh_op.+x' obj '%s' '%s/d%d.f32' '%s/s%d_0.obj' > /dev/null",
                 ops, paths, S[k].g, S[k].a, S[k].w, S[k].m, S[k].h, S[k].pr, tmp, k, ops, pdl, paths, tmp, k, tmp, k, ops, base, tmp, k, tmp, k);
        rc = sh(cmd) ? 3 : 0;
        for (int s = 0; s < 3 && !rc; s++) { if (!strcmp(S[k].gar[s], "-")) continue;
            snprintf(cmd, sizeof cmd, "'%s/makehuman_cloth_op.+x' obj '%s/%s/%s.json' '%s' '%s/d%d.f32' '%s/s%d_%d.obj' > /dev/null", ops, cdir, S[k].gar[s], S[k].gar[s], base, tmp, k, tmp, k, s + 1);
            rc = sh(cmd) ? 3 : 0; }
    }
    double hw0 = 0; static Obj O[MAXS][4];      /* load all, measure the widest body x extent */
    for (int k = 0; k < ns && !rc; k++) for (int m = 0; m < 4; m++) { char p[PATH_MAX]; snprintf(p, sizeof p, "%s/s%d_%d.obj", tmp, k, m); if (access(p, R_OK)) continue;
        if (load_obj(p, &O[k][m])) { fprintf(stderr, "crowd: cannot read %s\n", p); rc = 3; break; }
        if (m == 0) for (int i = 0; i < O[k][m].nv; i++) { double x = fabs(O[k][m].v[i * 3]); if (x > hw0) hw0 = x; } }
    double pitch = 0, half = 0; long tris = 0;
    if (!rc) {
        pitch = ceil(hw0 * 2.0 * margin); half = pitch * 0.5 - 0.01;
        for (int m = 0; m < 4; m++) {      /* one merged OBJ per material: every slot shifted by k * pitch in x, indices offset */
            char p[PATH_MAX]; snprintf(p, sizeof p, "%s/m%d.obj", tmp, m); FILE *o = fopen(p, "w"); if (!o) { rc = 9; break; } int off = 0, any = 0;
            for (int k = 0; k < ns; k++) { Obj *b = &O[k][m]; if (!b->v) continue; any = 1;
                for (int i = 0; i < b->nv; i++) fprintf(o, "v %.5f %.5f %.5f\n", b->v[i * 3] + (float)(k * pitch), b->v[i * 3 + 1], b->v[i * 3 + 2]);
                for (int i = 0; i < b->nf; i++) { const int *q = b->f + (size_t)i * 4; if (q[3] == q[2]) fprintf(o, "f %d %d %d\n", q[0] + off, q[1] + off, q[2] + off); else fprintf(o, "f %d %d %d %d\n", q[0] + off, q[1] + off, q[2] + off, q[3] + off); tris += (q[3] == q[2]) ? 1 : 2; }
                off += b->nv; }
            if (!any) fprintf(o, "v 0 0 0\nv 0 0 0.001\nv 0 0.001 0\nf 1 2 3\n");      /* a material nobody uses still needs a file: one degenerate triangle */
            fclose(o); }
        snprintf(cmd, sizeof cmd, "'%s/makehuman_grid_op.+x' buildm %d '%s/g.bin' '%s/m0.obj' '%s/m1.obj' '%s/m2.obj' '%s/m3.obj' > /dev/null", ops, res, tmp, tmp, tmp, tmp, tmp); if (!rc) rc = sh(cmd) ? 3 : 0;
    }
    if (!rc) {
        char dst[PATH_MAX]; snprintf(dst, sizeof dst, "%s/mesh.bin", desk); snprintf(cmd, sizeof cmd, "cp '%s/g.bin' '%s.new' && mv '%s.new' '%s'", tmp, dst, dst, dst); if (sh(cmd)) rc = 9;
    }
    if (!rc) {      /* mesh.txt: keep every line except the three slot keys and mesh_ver; bump mesh_ver */
        char mt[PATH_MAX], ln[512]; snprintf(mt, sizeof mt, "%s/mesh.txt", desk); FILE *f = fopen(mt, "r"); char *keep = calloc(1, 8192); long ver = 0;
        if (f) { while (fgets(ln, sizeof ln, f)) { if (!strncmp(ln, "slot_pitch=", 11) || !strncmp(ln, "slot_n=", 7) || !strncmp(ln, "slot_half_w=", 12)) continue; if (!strncmp(ln, "mesh_ver=", 9)) { ver = atol(ln + 9); continue; } if (strlen(keep) + strlen(ln) < 8000) strcat(keep, ln); } fclose(f); }
        char t[PATH_MAX]; snprintf(t, sizeof t, "%s.tmp", mt); FILE *w = fopen(t, "w");
        if (!w) rc = 9; else { fputs(keep, w); fprintf(w, "slot_pitch=%.3f\nslot_n=%d\nslot_half_w=%.3f\nmesh_ver=%ld\n", pitch, ns, half, ver + 1); if (fclose(w) || rename(t, mt)) rc = 9; }
        free(keep);
    }
    snprintf(cmd, sizeof cmd, "rm -rf '%s'", tmp); sh(cmd);
    if (rc) { fprintf(stderr, "crowd: failed (code %d), nothing written\n", rc); return rc; }
    printf("crowd slots=%d pitch=%.1f half_w=%.2f res=%d triangles=%ld\n", ns, pitch, half, res, tris); return 0;
}
