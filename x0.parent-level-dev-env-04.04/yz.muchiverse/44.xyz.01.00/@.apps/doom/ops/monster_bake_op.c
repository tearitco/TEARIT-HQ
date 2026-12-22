/* monster_bake_op.c - one spec file in, one baked voxel animation (.vanim) out (D258, step S5).
 *
 * WRITTEN BY CLAUDE 2026-12-22 after two free-worker attempts on this exact task returned "no output" on four models
 * (jobs mbake on jb and mbake2 on the Mac); the judge it was written against is @.apps/doom/jobs/mb_judge.txt.
 *
 *   monster_bake_op <spec.pdl> [--out DIR] [--work DIR] [--keep]
 *
 * It runs three EXISTING ops that sit next to it (never linked, one process each, no shell):
 *   glb_pose_op.+x  pose a clip of the glb at a time and write an OBJ
 *   vox_bake_op.+x  fit one scale over ALL frames, then bake every OBJ to a frame file
 *   vanim_op.+x     pack the frame files into the .vanim
 * and writes <stem>.rig.pdl, the MODEL and CLIP rows an actor's rig file needs.
 *
 * SPEC FILE (rows separated by newlines, fields by '|', blanks around a field trimmed, '#' lines and blank lines ignored):
 *   GLB  | <glb path, relative to the folder of the spec>
 *   OUT  | <name>.vanim
 *   DIM  | <x> | <y> | <z>                    each 1..64
 *   FPS  | <n>                                1..30
 *   HEIGHT | <blocks>                       optional, 0.2..4: the wanted standing height; written to the rig file as `SCALE | n` (the engine multiplies the voxel size by it)
 *   CLIP | <state> | <glb clip name> | <0|1>   state: idle walk attack hurt dead; loop flag; 1..16 rows
 * The glb clip name may itself contain bars (CharacterArmature|Idle): the state is the first field, the loop flag the text
 * after the LAST bar, the clip name everything between. A clip is found by exact name, then by the text after its last '|'.
 * Its length D is the largest time of its samplers; it gets n = round(D*FPS) frames (1..64), frame i posed at t = i*D/n. The ONE scale is fitted over
 * every clip except `dead` (a lying pose would shrink the standing one); dead frames may overflow the grid and are cut.
 * The baked clip is named by its STATE (idle, walk, ...), not by the glb name (Blender cuts names at 63 characters, and
 * the skeleton's hurt clip ends in a bar); two CLIP rows with the same state are an error. The rig rows are `CLIP | state | state`.
 * stdout on success: one line `monster_bake: <OUT> clips=<n> frames=<n> scale=<S>`. Any error: one line on stderr, exit 2,
 * nothing on stdout, no half-written .vanim.
 * Intermediates (OBJ, frame files, pack.pdl, fit.txt) live in the work folder and are deleted unless --keep.
 */
#include "glb_core.c"
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define MAXCLIP 16
#define MAXFR 64
#define PATHMAX 1024
#define BUFMAX (PATHMAX * 2 + 64)   /* a derived path: a folder of up to PATHMAX plus a file name */

typedef struct {
    char state[16], glb_clip[160], vname[24];
    int loop, nframes;
    double dur;
} Clip;

static char g_spec_dir[PATHMAX], g_glb[PATHMAX], g_out_name[128], g_stem[128], g_outdir[PATHMAX], g_work[PATHMAX], g_tools[PATHMAX];
static int g_dim[3], g_fps, g_nclip, g_keep, g_work_made;
static double g_height;   /* HEIGHT row: the target standing height in blocks (0 = none); SCALE row of the rig file is derived from it */
static double g_rigscale;   /* the SCALE derived from HEIGHT, 0 = no row */
static Clip g_clip[MAXCLIP];
static char g_scale[64], g_origin[3][64];

static int die(const char *fmt, const char *a) {
    fprintf(stderr, "monster_bake_op: ");
    fprintf(stderr, fmt, a ? a : "");
    fprintf(stderr, "\n");
    return 2;
}

static char *trim(char *s) {
    char *e;
    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') s++;
    e = s + strlen(s);
    while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r' || e[-1] == '\n')) *--e = 0;
    return s;
}

static int to_int(const char *s, int lo, int hi, int *out) {
    char *end;
    long v;
    if (!*s) return 0;
    v = strtol(s, &end, 10);
    if (*end || v < lo || v > hi) return 0;
    *out = (int)v;
    return 1;
}

static const char *after_last_bar(const char *s) {
    const char *b = strrchr(s, '|');
    return b ? b + 1 : s;
}

/* ---- the spec ---- */
static int parse_spec(const char *path) {
    FILE *f = fopen(path, "r");
    char line[512], *slash;
    int have_glb = 0, have_out = 0, have_dim = 0, have_fps = 0;
    if (!f) return die("cannot read spec '%s'", path);
    snprintf(g_spec_dir, sizeof g_spec_dir, "%s", path);
    slash = strrchr(g_spec_dir, '/');
    if (slash) slash[1] = 0; else snprintf(g_spec_dir, sizeof g_spec_dir, "./");
    while (fgets(line, sizeof line, f)) {
        char *fld[5], *p = trim(line);
        int nf = 0;
        if (!*p || *p == '#') continue;
        if (!strncmp(p, "CLIP", 4)) {   /* a glb clip name may hold bars itself: state = field 1, loop = after the LAST bar, name = between */
            char *b1 = strchr(p, '|'), *b2 = b1 ? strchr(b1 + 1, '|') : NULL, *bl = strrchr(p, '|');
            fld[0] = p; fld[1] = NULL; nf = 0;
            if (b1 && b2 && bl > b2 && !(p[4] != ' ' && p[4] != '|' && p[4] != '\t')) { *b1 = 0; *b2 = 0; *bl = 0; fld[0] = trim(p); fld[1] = trim(b1 + 1); fld[2] = trim(b2 + 1); fld[3] = trim(bl + 1); nf = 4; }
            else { fclose(f); return die("bad CLIP row", NULL); }
            goto have_fields;
        }
        for (fld[nf++] = p; nf < 5 && (p = strchr(fld[nf - 1], '|')); fld[nf++] = p + 1) *p = 0;
        { int k; for (k = 0; k < nf; k++) fld[k] = trim(fld[k]); }
        have_fields:
        if (!strcmp(fld[0], "GLB") && nf == 2 && *fld[1]) {
            snprintf(g_glb, sizeof g_glb, "%s%s", fld[1][0] == '/' ? "" : g_spec_dir, fld[1]); have_glb = 1;
        } else if (!strcmp(fld[0], "OUT") && nf == 2 && strstr(fld[1], ".vanim") && !strchr(fld[1], '/')) {
            snprintf(g_out_name, sizeof g_out_name, "%s", fld[1]); snprintf(g_stem, sizeof g_stem, "%s", fld[1]);
            *strstr(g_stem, ".vanim") = 0; have_out = 1;
        } else if (!strcmp(fld[0], "DIM") && nf == 4) {
            int k; have_dim = 1;
            for (k = 0; k < 3; k++) if (!to_int(fld[k + 1], 1, 64, &g_dim[k])) have_dim = 0;
            if (!have_dim) { fclose(f); return die("bad DIM row", NULL); }
        } else if (!strcmp(fld[0], "HEIGHT") && nf == 2) {
            char *e2; g_height = strtod(fld[1], &e2);
            if (*e2 || g_height < 0.2 || g_height > 4.0) { fclose(f); return die("bad HEIGHT row (0.2 to 4 blocks)", NULL); }
        } else if (!strcmp(fld[0], "FPS") && nf == 2) {
            if (!to_int(fld[1], 1, 30, &g_fps)) { fclose(f); return die("bad FPS row", NULL); }
            have_fps = 1;
        } else if (!strcmp(fld[0], "CLIP") && nf == 4) {
            Clip *c;
            const char *st = fld[1];
            if (g_nclip >= MAXCLIP) { fclose(f); return die("more than 16 CLIP rows", NULL); }
            if (strcmp(st, "idle") && strcmp(st, "walk") && strcmp(st, "attack") && strcmp(st, "hurt") && strcmp(st, "dead")) {
                fclose(f); return die("bad state '%s'", st);
            }
            c = &g_clip[g_nclip++];
            snprintf(c->state, sizeof c->state, "%s", st);
            snprintf(c->glb_clip, sizeof c->glb_clip, "%s", fld[2]);
            if (!to_int(fld[3], 0, 1, &c->loop) || !*fld[2]) { fclose(f); return die("bad CLIP row", NULL); }
            snprintf(c->vname, sizeof c->vname, "%s", st);   /* the baked clip is named by its STATE: glb names are source details (Blender cuts them at 63 characters, one ends in a bar) */
        } else {
            fclose(f); return die("bad row '%s'", fld[0]);
        }
    }
    fclose(f);
    if (!have_glb || !have_out || !have_dim || !have_fps || g_nclip < 1) return die("the spec needs GLB, OUT, DIM, FPS and at least one CLIP", NULL);
    { int a, b; for (a = 0; a < g_nclip; a++) for (b = a + 1; b < g_nclip; b++)
        if (!strcmp(g_clip[a].vname, g_clip[b].vname)) return die("two CLIP rows have the same state '%s'", g_clip[a].vname); }
    return 0;
}

/* ---- the glb: find a clip and its length ---- */
static JV *find_clip(JV *root, const char *name) {
    JV *an = jget(root, "animations");
    int i, n = jlen(an);
    for (i = 0; i < n; i++) { const char *nm = jstr(jget(jat(an, i), "name")); if (nm && !strcmp(nm, name)) return jat(an, i); }
    for (i = 0; i < n; i++) { const char *nm = jstr(jget(jat(an, i), "name")); if (nm && !strcmp(after_last_bar(nm), name)) return jat(an, i); }
    return NULL;
}

static int clip_duration(const Glb *g, JV *clip, double *out) {
    JV *sm = jget(clip, "samplers");
    double d = 0;
    int i;
    for (i = 0; i < jlen(sm); i++) {
        int idx, cnt, nc, k;
        float *v;
        if (!glb_int(jget(jat(sm, i), "input"), &idx)) return 0;
        v = glb_accessor(g, idx, &cnt, &nc);
        if (!v) return 0;
        for (k = 0; k < cnt; k++) if ((double)v[(size_t)k * nc] > d) d = (double)v[(size_t)k * nc];
        free(v);
    }
    *out = d > 0 ? d : 0.001;
    return 1;
}

/* ---- running a sibling op: fork + execv, stdout to a file when asked ---- */
static int run(char *const argv[], const char *stdout_path) {
    pid_t p = fork();
    int st;
    if (p < 0) return -1;
    if (p == 0) {
        if (stdout_path) {
            FILE *o = freopen(stdout_path, "w", stdout);
            if (!o) _exit(127);
        } else {
            FILE *o = freopen("/dev/null", "w", stdout);
            if (!o) _exit(127);
        }
        execv(argv[0], argv);
        _exit(127);
    }
    if (waitpid(p, &st, 0) < 0) return -1;
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

static char *dup_str(const char *s) {
    char *d = malloc(strlen(s) + 1);
    if (d) strcpy(d, s);
    return d;
}

static void cleanup(void) {
    int c, i;
    char p[BUFMAX];
    if (g_keep) return;
    for (c = 0; c < g_nclip; c++) for (i = 0; i < g_clip[c].nframes; i++) {
        snprintf(p, sizeof p, "%s/%d_%d.obj", g_work, c, i); unlink(p);
        snprintf(p, sizeof p, "%s/%d_%d.vf", g_work, c, i); unlink(p);
    }
    snprintf(p, sizeof p, "%s/pack.pdl", g_work); unlink(p);
    snprintf(p, sizeof p, "%s/fit.txt", g_work); unlink(p);
    if (g_work_made) rmdir(g_work);
}

/* lowest and highest y of the vertices of an OBJ written by glb_pose_op; 0 when it holds none */
static int obj_y_range(const char *path, double *lo, double *hi) {
    FILE *f = fopen(path, "r"); char l[512]; int n = 0;
    if (!f) return 0;
    while (fgets(l, sizeof l, f)) { double x, y, z; if (l[0] == 'v' && l[1] == ' ' && sscanf(l + 2, "%lf %lf %lf", &x, &y, &z) == 3) {
        if (!n || y < *lo)
            *lo = y;
        if (!n || y > *hi)
            *hi = y;
        n++; } }
    fclose(f); return n > 0;
}

static int bake(void) {
    char tool[3][BUFMAX], tbuf[32], dim[3][16], packp[BUFMAX], fitp[BUFMAX], outp[BUFMAX];
    char **objs = NULL, **fitv = NULL;
    int objclip[MAXCLIP * MAXFR];
    int c, i, nobj = 0, total = 0, rc = 2, ntok = 0;
    FILE *f;
    snprintf(tool[0], BUFMAX, "%s/glb_pose_op.+x", g_tools);
    snprintf(tool[1], BUFMAX, "%s/vox_bake_op.+x", g_tools);
    snprintf(tool[2], BUFMAX, "%s/vanim_op.+x", g_tools);
    for (i = 0; i < 3; i++) snprintf(dim[i], sizeof dim[i], "%d", g_dim[i]);
    for (c = 0; c < g_nclip; c++) total += g_clip[c].nframes;
    objs = calloc((size_t)total + 1, sizeof *objs);
    fitv = calloc((size_t)total + 9, sizeof *fitv);
    if (!objs || !fitv) return die("out of memory", NULL);
    /* 4. pose every frame */
    for (c = 0; c < g_nclip; c++) for (i = 0; i < g_clip[c].nframes; i++) {
        char op[BUFMAX];
        char *argv[6];
        snprintf(op, sizeof op, "%s/%d_%d.obj", g_work, c, i);
        snprintf(tbuf, sizeof tbuf, "%.6f", (double)i * g_clip[c].dur / g_clip[c].nframes);
        argv[0] = tool[0]; argv[1] = g_glb; argv[2] = g_clip[c].glb_clip; argv[3] = tbuf; argv[4] = op; argv[5] = NULL;
        if (run(argv, NULL) != 0) { rc = die("glb_pose_op failed for clip '%s'", g_clip[c].glb_clip); goto done; }
        objs[nobj] = dup_str(op); objclip[nobj++] = c;
    }
    /* 5. ONE fit over every frame of every clip */
    snprintf(fitp, sizeof fitp, "%s/fit.txt", g_work);
    fitv[ntok++] = tool[1]; fitv[ntok++] = "fit";
    /* the scale is fitted over the STANDING states only: a death pose lies down, is much longer than the body is tall, and fitted with
     * the rest it shrank the zombie to 40 percent (measured 2026-12-22). The dead frames may overflow the grid and are cut at its edge. */
    { int stand = 0; for (c = 0; c < g_nclip; c++) if (strcmp(g_clip[c].state, "dead")) stand = 1;
      for (i = 0; i < nobj; i++) if (!stand || strcmp(g_clip[objclip[i]].state, "dead")) fitv[ntok++] = objs[i]; }
    fitv[ntok++] = "--dim"; fitv[ntok++] = dim[0]; fitv[ntok++] = dim[1]; fitv[ntok++] = dim[2]; fitv[ntok] = NULL;
    if (run(fitv, fitp) != 0) { rc = die("vox_bake_op fit failed", NULL); goto done; }
    {
        char line[512], *s, *o;
        int got = 0;
        f = fopen(fitp, "r");
        if (!f) { rc = die("no fit output", NULL); goto done; }
        while (fgets(line, sizeof line, f)) {
            s = strstr(line, "scale="); o = strstr(line, "origin=");
            if (s && o && sscanf(s, "scale=%63s", g_scale) == 1 && sscanf(o, "origin=%63s %63s %63s", g_origin[0], g_origin[1], g_origin[2]) == 3) { got = 1; break; }
        }
        fclose(f);
        if (!got) { rc = die("cannot read the FIT line", NULL); goto done; }
    }
    /* 6. bake every frame, scale and origin passed exactly as printed */
    nobj = 0;
    for (c = 0; c < g_nclip; c++) for (i = 0; i < g_clip[c].nframes; i++) {
        char vf[BUFMAX];
        char *argv[16];
        int k = 0;
        snprintf(vf, sizeof vf, "%s/%d_%d.vf", g_work, c, i);
        argv[k++] = tool[1]; argv[k++] = "bake"; argv[k++] = objs[nobj++]; argv[k++] = vf;
        argv[k++] = "--dim"; argv[k++] = dim[0]; argv[k++] = dim[1]; argv[k++] = dim[2];
        argv[k++] = "--scale"; argv[k++] = g_scale; argv[k++] = "--origin"; argv[k++] = g_origin[0]; argv[k++] = g_origin[1]; argv[k++] = g_origin[2]; argv[k] = NULL;
        if (run(argv, NULL) != 0) { rc = die("vox_bake_op bake failed", NULL); goto done; }
    }
    /* 7. pack */
    snprintf(packp, sizeof packp, "%s/pack.pdl", g_work);
    f = fopen(packp, "w");
    if (!f) { rc = die("cannot write pack.pdl", NULL); goto done; }
    fprintf(f, "DIM | %d | %d | %d\n", g_dim[0], g_dim[1], g_dim[2]);
    for (c = 0; c < g_nclip; c++) {
        fprintf(f, "CLIP | %s | %d | %d |", g_clip[c].vname, g_fps, g_clip[c].loop);
        for (i = 0; i < g_clip[c].nframes; i++) fprintf(f, " %s/%d_%d.vf", g_work, c, i);
        fprintf(f, "\n");
    }
    fclose(f);
    snprintf(outp, sizeof outp, "%s/%s", g_outdir, g_out_name);
    { char *argv[5] = { tool[2], "pack", outp, packp, NULL };
      if (run(argv, NULL) != 0) { unlink(outp); rc = die("vanim_op pack failed", NULL); goto done; } }
    /* 7b. the world scale: HEIGHT is the wanted standing height in blocks; the baked model is (y range of the standing frames) x S voxels tall, a voxel is
     * 0.05625 block (BV_RIG_SCALE) at SCALE 1, so SCALE = HEIGHT / (voxels x 0.05625), kept inside the engine's 0.25 to 4 */
    { double lo = 0, hi = 0, glo = 0, ghi = 0; int any = 0, stand = 0;
      for (c = 0; c < g_nclip; c++) if (strcmp(g_clip[c].state, "dead")) stand = 1;
      for (i = 0; i < total; i++) if ((!stand || strcmp(g_clip[objclip[i]].state, "dead")) && obj_y_range(objs[i], &lo, &hi)) {
          if (!any || lo < glo)
              glo = lo;
          if (!any || hi > ghi)
              ghi = hi;
          any = 1; }
      g_rigscale = 0;
      if (g_height > 0 && any && ghi > glo) { double vox = (ghi - glo) * atof(g_scale), s = g_height / (vox * 0.05625);
          g_rigscale = s < 0.25 ? 0.25 : s > 4.0 ? 4.0 : s; } }
    /* 8. the rig rows */
    { char rp[BUFMAX]; snprintf(rp, sizeof rp, "%s/%s.rig.pdl", g_outdir, g_stem);
      f = fopen(rp, "w");
      if (!f) { unlink(outp); rc = die("cannot write the rig file", NULL); goto done; }
      fprintf(f, "MODEL | %s\n", g_out_name);
      if (g_rigscale > 0) fprintf(f, "SCALE | %.2f\n", g_rigscale);
      for (c = 0; c < g_nclip; c++) fprintf(f, "CLIP | %s | %s\n", g_clip[c].state, g_clip[c].vname);
      fclose(f); }
    printf("monster_bake: %s clips=%d frames=%d scale=%s\n", g_out_name, g_nclip, total, g_scale);
    rc = 0;
done:
    for (i = 0; i < total; i++) free(objs[i]);
    free(objs); free(fitv);
    return rc;
}

int main(int argc, char **argv) {
    const char *spec = NULL, *out = NULL, *work = NULL;
    char exe[PATHMAX], *slash;
    ssize_t n;
    Glb g;
    int i, rc;
    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--out") && i + 1 < argc) out = argv[++i];
        else if (!strcmp(argv[i], "--work") && i + 1 < argc) work = argv[++i];
        else if (!strcmp(argv[i], "--keep")) g_keep = 1;
        else if (!spec && argv[i][0] != '-') spec = argv[i];
        else return die("usage: monster_bake_op <spec.pdl> [--out DIR] [--work DIR] [--keep]", NULL);
    }
    if (!spec) return die("usage: monster_bake_op <spec.pdl> [--out DIR] [--work DIR] [--keep]", NULL);
    n = readlink("/proc/self/exe", exe, sizeof exe - 1);
    if (n <= 0) return die("cannot find my own folder", NULL);
    exe[n] = 0;
    slash = strrchr(exe, '/'); if (slash) *slash = 0;
    snprintf(g_tools, sizeof g_tools, "%s", exe);
    (void)jnum;   /* glb_core.c is shared; this op reads no plain numbers but keeps the whole API */
    if ((rc = parse_spec(spec)) != 0) return rc;
    if (glb_load(g_glb, &g) != 0) return die("cannot read glb '%s'", g_glb);
    for (i = 0; i < g_nclip; i++) {
        JV *c = find_clip(g.root, g_clip[i].glb_clip);
        double d;
        long nf;
        if (!c) { glb_free(&g); return die("the glb has no clip '%s'", g_clip[i].glb_clip); }
        if (!clip_duration(&g, c, &d)) { glb_free(&g); return die("cannot read the length of clip '%s'", g_clip[i].glb_clip); }
        nf = (long)(d * g_fps + 0.5);
        g_clip[i].dur = d;
        g_clip[i].nframes = nf < 1 ? 1 : nf > MAXFR ? MAXFR : (int)nf;
    }
    glb_free(&g);
    snprintf(g_outdir, sizeof g_outdir, "%s", out ? out : g_spec_dir);
    { size_t l = strlen(g_outdir); while (l > 1 && g_outdir[l - 1] == '/') g_outdir[--l] = 0; }
    if (mkdir(g_outdir, 0777) != 0 && errno != EEXIST) return die("cannot create the out folder '%s'", g_outdir);
    if (work) snprintf(g_work, sizeof g_work, "%s", work); else snprintf(g_work, sizeof g_work, "%s/.work_%ld", g_outdir, (long)getpid());
    if (mkdir(g_work, 0777) == 0) g_work_made = 1; else if (errno != EEXIST) return die("cannot create the work folder '%s'", g_work);
    rc = bake();
    cleanup();
    return rc;
}
