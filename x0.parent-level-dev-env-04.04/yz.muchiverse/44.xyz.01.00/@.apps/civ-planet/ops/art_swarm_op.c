/* art_swarm_op (2026-12-20): draw every missing picture of the art catalog with the free workers, in waves, and install what the judge accepts.
 * Usage: art_swarm_op <house> <catalog> <brixels_dir> <kit_dir> <workdir> <per_job> <width> <machines> <plan|run> [max_jobs]
 *   paths: catalog/brixels_dir/kit_dir/workdir are RELATIVE to <house> (the job runner copies inputs from there); kit_dir holds palette.txt, judge.sh, example_kane-front.txt, good_city_mid.txt, good_apollo.txt.
 *   machines: comma list (debil,mac,jb), handed out round robin. width: jobs at once, 1..3 (the runner refuses a fourth). per_job: sprites per brief, 1..6.
 * What it does: for every `ASSET | group | hint | names` row of the catalog it finds the names with no <brixels_dir>/civ1_<name>-front.txt, writes one brief per per_job names (workdir/task_artNNN.txt), builds the job (oc_job_new_op, judge = `NEED=<n> sh judge.sh`, which fails on an empty or short sheet), and in `run` mode runs the jobs in waves of <width>, then installs each ACCEPTED sheet with art_install_op. A job that does not pass is simply drawn again the next time you run it (the missing list is recomputed from the folder): safe to re-run.
 * Output: `JOB artNNN <machine> <names>` per job; in run mode `ACCEPTED artNNN <sheet>` or `FAILED artNNN`, `INSTALLED n` lines from the installer, and a last line `DONE jobs=<j> accepted=<a>`. Exit 0 ok; 2 bad usage; 3 a step failed (catalog unreadable, job build failed). Free workers draft, a script judges, a person reads the pictures: this op does not look at them. */
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

#define MAXJ 200
typedef struct { char names[6][64]; int n; char group[64]; char hint[400]; } Job;
static Job J[MAXJ]; static int nj;

static int has(const char *house, const char *dir, const char *name) { char p[4600]; snprintf(p, sizeof p, "%.1500s/%.1500s/civ1_%.60s-front.txt", house, dir, name); return access(p, F_OK) == 0; }

int main(int argc, char **argv) {
    const char *house, *cat, *dir, *kit, *work, *machines; int per, width, run, maxj = MAXJ, k, w;
    char mach[8][24]; int nm = 0; FILE *f; char ln[4000];
    if (argc < 10 || argc > 11) { fprintf(stderr, "usage: art_swarm_op <house> <catalog> <brixels_dir> <kit_dir> <workdir> <per_job> <width> <machines> <plan|run> [max_jobs]\n"); return 2; }
    house = argv[1]; cat = argv[2]; dir = argv[3]; kit = argv[4]; work = argv[5]; per = atoi(argv[6]); width = atoi(argv[7]); machines = argv[8]; run = !strcmp(argv[9], "run");
    if (argc == 11) maxj = atoi(argv[10]);
    if (per < 1 || per > 6 || width < 1 || width > 3 || maxj < 1 || (!run && strcmp(argv[9], "plan"))) return 2;
    { char m[200], *t; snprintf(m, sizeof m, "%.190s", machines); for (t = strtok(m, ","); t && nm < 8; t = strtok(NULL, ",")) { if (strcmp(t, "debil") && strcmp(t, "mac") && strcmp(t, "jb") && strcmp(t, "local") && strcmp(t, "jbk")) return 2; snprintf(mach[nm++], 24, "%s", t); } }
    if (!nm) return 2;
    { char p[4600]; snprintf(p, sizeof p, "%.1500s/%.1500s", house, cat); if (!(f = fopen(p, "r"))) { fprintf(stderr, "cannot read catalog\n"); return 3; } }
    while (fgets(ln, sizeof ln, f) && nj < maxj) {
        char *fld[4], *p = ln, *bar, *nmst; int i, nf = 0, cur = -1;
        if (strncmp(ln, "ASSET | ", 8)) continue;
        ln[strcspn(ln, "\r\n")] = 0; p = ln + 8;
        while (nf < 3) { fld[nf++] = p; bar = strstr(p, " | "); if (!bar) break; *bar = 0; p = bar + 3; }
        if (nf < 3) continue;
        fld[3] = p; nmst = fld[3];
        for (nmst = strtok(fld[3], " "); nmst; nmst = strtok(NULL, " ")) {
            int ok = 1; size_t q; for (q = 0; nmst[q]; q++) if (!((nmst[q] >= 'a' && nmst[q] <= 'z') || (nmst[q] >= '0' && nmst[q] <= '9') || nmst[q] == '_')) ok = 0;
            if (!ok || strlen(nmst) > 48 || has(house, dir, nmst)) continue;
            if (cur < 0 || J[cur].n >= per || strcmp(J[cur].group, fld[0])) { if (nj >= maxj) break; cur = nj++; J[cur].n = 0; snprintf(J[cur].group, sizeof J[cur].group, "%.63s", fld[0]); snprintf(J[cur].hint, sizeof J[cur].hint, "%.399s", fld[1]); }
            snprintf(J[cur].names[J[cur].n++], 64, "%s", nmst);
        }
        (void)i;
    }
    fclose(f);
    for (k = 0; k < nj; k++) {
        char task[4600], jobp[4600], cmd[9000], names[500] = ""; int i;
        for (i = 0; i < J[k].n; i++) { strcat(names, "civ_"); strcat(names, J[k].names[i]); strcat(names, i + 1 < J[k].n ? " " : ""); }
        printf("JOB art%03d %s %s\n", k, mach[k % nm], names);
        if (!run) continue;
        snprintf(task, sizeof task, "%.1500s/%.1500s/task_art%03d.txt", house, work, k);
        if (!(f = fopen(task, "w"))) { fprintf(stderr, "cannot write brief\n"); return 3; }
        fprintf(f, "TASK: draw pixel-art sprites as text for a polished 3D strategy game (a Civilization-style game on a round planet, all eras up to the space race). Read example_kane-front.txt (32 columns, one row per line), good_city_mid.txt and good_apollo.txt (good finished examples) and palette.txt. Output ONE file SPRITES.txt. For each sprite write a header line \"=== <name>\" then 20 to 29 rows of EXACTLY 32 characters using only palette letters and . for empty. Front view, centred, base on the bottom row, drawn BIG and DETAILED: use shading (a darker letter on the shadow side, a lighter on the lit side), outlines (H or K), small details. Fill at least 18 percent of the cells. Use the letter J for the main civ colour (cloth, roof, banner, stripe, glow) in every sprite so the game can recolour it. Group: %s. Look: %s. Sprites, names exactly: %s. Count every row: 32. A line starting with # is a comment.\n", J[k].group, J[k].hint, names);
        fclose(f);
        snprintf(jobp, sizeof jobp, "%.1500s/%.1500s/art%03d.job.pdl", house, work, k);
        snprintf(cmd, sizeof cmd, "cd '%s' && '%s/&.widgits/_shared-lib/ops/+x/oc_job_new_op.+x' art%03d %s '%s/task_art%03d.txt' SPRITES.txt 'NEED=%d sh judge.sh' '%s/example_kane-front.txt' '%s/good_city_mid.txt' '%s/good_apollo.txt' '%s/palette.txt' '%s/judge.sh' > '%s'", house, house, k, mach[k % nm], work, k, J[k].n, kit, kit, kit, kit, kit, jobp);
        if (system(cmd) != 0) { fprintf(stderr, "job build failed\n"); return 3; }
        { const char *t = getenv("ART_TIMEOUT"); int tv = t ? atoi(t) : 300; char sc[9400]; if (tv < 60 || tv > 900) tv = 300; snprintf(sc, sizeof sc, "sed -i 's/ [|] 900 [|] / | %d | /' '%s'", tv, jobp); if (system(sc) != 0) return 3; }
    }
    if (run) {
        int acc = 0;
        for (w = 0; w < nj; w += width) {
            pid_t pid[3]; int cnt = 0, i;
            for (i = 0; i < width && w + i < nj; i++) {
                int jk = w + i; pid_t p = fork();
                if (p == 0) { char cmd[9000]; snprintf(cmd, sizeof cmd, "cd '%s' && nice '%s/&.widgits/_shared-lib/ops/+x/oc_job_op.+x' '%s/art%03d.job.pdl' run '%s' > '%s/art%03d.out' 2>&1", house, house, work, jk, house, work, jk); _exit(system(cmd) == 0 ? 0 : 1); }
                pid[cnt++] = p;
            }
            for (i = 0; i < cnt; i++) {
                int jk = w + i, st = 0; char outp[4600], ln2[1000], sheet[900] = ""; FILE *o; int busy = 0; char model[120] = "-";
                waitpid(pid[i], &st, 0);
                snprintf(outp, sizeof outp, "%.1500s/%.1500s/art%03d.out", house, work, jk);
                if ((o = fopen(outp, "r"))) { while (fgets(ln2, sizeof ln2, o)) { char *mp; if (strstr(ln2, "BUSY")) busy = 1; if ((mp = strstr(ln2, "model="))) { snprintf(model, sizeof model, "%.110s", mp + 6); model[strcspn(model, " \r\n")] = 0; } else if ((mp = strstr(ln2, "PERCENT 50 model "))) { snprintf(model, sizeof model, "%.100s", mp + 17); model[strcspn(model, " \r\n")] = 0; } } rewind(o); while (fgets(ln2, sizeof ln2, o)) if (!strncmp(ln2, "ACCEPTED ", 9)) { char *sp = strchr(ln2 + 9, ' '); if (sp) *sp = 0; ln2[strcspn(ln2, "\r\n")] = 0; snprintf(sheet, sizeof sheet, "%.890s", ln2 + 9); } fclose(o); }
                if (sheet[0]) {
                    char cmd[9000]; printf("ACCEPTED art%03d %s\n", jk, sheet); fflush(stdout);
                    snprintf(cmd, sizeof cmd, "'%s/@.apps/civ-planet/ops/+x/art_install_op.+x' '%s' '%s/%s'", house, sheet, house, dir);
                    if (system(cmd) == 0) acc++; else printf("INSTALL-REFUSED art%03d\n", jk);
                } else printf("FAILED art%03d\n", jk);
                { char jp[4600]; FILE *jr; snprintf(jp, sizeof jp, "%.1500s/%.1500s/jobrows.txt", house, work); if ((jr = fopen(jp, "a"))) { fprintf(jr, "JOBROW | %ld | art_sprite | art%03d | %s | %s | %s\n", (long)time(NULL), jk, mach[jk % nm], model, busy ? "BUSY" : (sheet[0] ? "ACCEPTED" : "FAILED")); fclose(jr); } }
                fflush(stdout);
            }
        }
        printf("DONE jobs=%d accepted=%d\n", nj, acc);
    }
    return 0;
}
