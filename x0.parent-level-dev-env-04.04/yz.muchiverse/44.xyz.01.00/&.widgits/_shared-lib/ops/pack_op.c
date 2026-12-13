/* pack_op - build a SHIPPABLE ZIP of part of a house from a recipe (companion of instance_op, BOOK 17).
 *
 *   pack_op <recipe.pdl> plan  <house>              print name, the INCLUDE paths that exist, and the always-excluded patterns; writes nothing
 *   pack_op <recipe.pdl> build <house> <out.zip>    stage into mkdtemp /tmp/pack_XXXXXX with tar (INCLUDE relative to house, honouring EXCLUDE and the ALWAYS excluded), add README.txt as the recipe README text, write MANIFEST.txt (sha256 TAB bytes TAB relative path, via popen of sha256sum), run `zip -qr <out.zip> .` inside the stage, remove the stage, print PACKED ... and write <out.zip>.sha256 beside it
 *   pack_op verify <out.zip>                        unzip into a fresh mkdtemp dir, check every MANIFEST.txt line (sha256 and size), print VERIFIED files=<n> (exit 0) or MISMATCH <path> (exit 1); always remove the temp dir
 * Recipe rows (pipe-separated like instance_op, '#' comments): PACK | name | version    INCLUDE | <path relative to house>    EXCLUDE | <tar pattern>    README | <one line of text>    RUN | <one line of how to start it> (added to README as "Start: ...").
 * SAFETY (code, not data): an INCLUDE must not start with '/' or contain '..'; <out.zip> must not be the house or inside it; every path given to a shell is single-quoted and any path containing a single quote is rejected; these are ALWAYS excluded: xyzfs/users, .git, node_modules, .NNEST_ASSETS, results, entity_menu_history, human_input, *.7z.
 * Exit: 0 ok, 1 verify mismatch, 2 usage / unsafe recipe, 3 stage / zip failed.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/pack_op.+x ops/pack_op.c */
#define _POSIX_C_SOURCE 200809L
#define _XOPEN_SOURCE 700
#define _DEFAULT_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <unistd.h>
#include <ftw.h>
#include <sys/stat.h>
#define MI 64
#define PATH 4096
#define CMD 65536
typedef struct { char rel[PATH]; off_t sz; } File;
static char name[80], version[80], inc[MI][512], exc[MI][512], rd[MI][512], runl[MI][512];
static int ninc, nexc, nrd, nrun;
static const char *always[] = { "xyzfs/users", ".git", "node_modules", ".NNEST_ASSETS", "results", "entity_menu_history", "human_input", "*.7z" };
static File *fl; static int nf, cf; static const char *stage_g;
static void trim(char *s) { char *e = s + strlen(s); while (e > s && (e[-1] == ' ' || e[-1] == '\n' || e[-1] == '\r')) *--e = 0; char *b = s; while (*b == ' ') b++; if (b != s) memmove(s, b, strlen(b) + 1); }
static int load(const char *p) {
    FILE *f = fopen(p, "r"); char ln[3200]; if (!f) return 0;
    while (fgets(ln, sizeof ln, f)) { char *g[6]; int k = 0; char *c = ln;
        while (k < 6) { g[k++] = c; char *b = strstr(c, " | "); if (!b) break; *b = 0; c = b + 3; }
        for (int i = 0; i < k; i++) trim(g[i]);
        if (g[0][0] == '#') continue;
        if (!strcmp(g[0], "PACK") && k >= 2) { snprintf(name, sizeof name, "%.79s", g[1]); if (k >= 3) snprintf(version, sizeof version, "%.79s", g[2]); }
        else if (!strcmp(g[0], "INCLUDE") && k >= 2 && ninc < MI) snprintf(inc[ninc++], 512, "%.511s", g[1]);
        else if (!strcmp(g[0], "EXCLUDE") && k >= 2 && nexc < MI) snprintf(exc[nexc++], 512, "%.511s", g[1]);
        else if (!strcmp(g[0], "README") && k >= 2 && nrd < MI) snprintf(rd[nrd++], 512, "%.511s", g[1]);
        else if (!strcmp(g[0], "RUN") && k >= 2 && nrun < MI) snprintf(runl[nrun++], 512, "%.511s", g[1]); }
    fclose(f); return name[0] && ninc > 0; }
static void join(char *o, size_t n, const char *a, const char *b) {
    size_t al = strlen(a), bl = strlen(b); if (!n) { if (n) *o = 0; return; }
    if (al > n - 1) al = n - 1;
    memcpy(o, a, al);
    if (al < n - 1) o[al++] = '/';
    if (bl > n - 1 - al) bl = n - 1 - al;
    memcpy(o + al, b, bl); o[al + bl] = 0; }
static void abspath(const char *p, char *o, size_t n) {
    if (p[0] == '/') { size_t l = strlen(p); if (l >= n) l = n - 1; memcpy(o, p, l); o[l] = 0; return; }
    char cwd[PATH]; if (!getcwd(cwd, sizeof cwd)) cwd[0] = 0; join(o, n, cwd, p); }
static int under(const char *p, const char *d) { size_t l = strlen(d); return !strncmp(p, d, l) && (p[l] == 0 || p[l] == '/'); }
static int shq(const char *p, char *o, size_t n) {
    if (!p || strchr(p, '\'') || strlen(p) + 3 > n) return 0;
    size_t l = strlen(p); o[0] = '\''; memcpy(o + 1, p, l); o[l + 1] = '\''; o[l + 2] = 0; return 1; }
static int ap(char *s, size_t n, const char *fmt, ...) {
    size_t l = strlen(s); if (l >= n) return 0; va_list a; va_start(a, fmt);
    int w = vsnprintf(s + l, n - l, fmt, a); va_end(a); return w >= 0 && (size_t)w < n - l; }
static int sha_of(const char *path, char out[65]) {
    char q[PATH + 4], c[CMD]; if (!shq(path, q, sizeof q)) return -1;
    strcpy(c, "sha256sum "); strcat(c, q);
    FILE *f = popen(c, "r"); if (!f) return -1; char ln[300];
    if (!fgets(ln, sizeof ln, f)) { pclose(f); return -1; } pclose(f);
    if (strlen(ln) < 64) return -1;
    memcpy(out, ln, 64); out[64] = 0; return 0; }
static void rmtree(const char *d) {
    char q[PATH + 4], c[CMD]; if (!shq(d, q, sizeof q)) return;
    strcpy(c, "rm -rf "); strcat(c, q); int r = system(c); (void)r; }
static int gather(const char *p, const struct stat *sb, int t, struct FTW *ft) {
    (void)ft; if (t != FTW_F) return 0;
    if (nf == cf) { int nn = cf ? cf * 2 : 128; File *x = realloc(fl, (size_t)nn * sizeof *fl); if (!x) return 1; fl = x; cf = nn; }
    const char *rel = p + strlen(stage_g) + 1;
    snprintf(fl[nf].rel, PATH, "%.4095s", rel); fl[nf].sz = sb->st_size; nf++; return 0; }
static int plan(const char *house) {
    printf("name %s version %s\n", name, version);
    for (int i = 0; i < ninc; i++) { char p[PATH]; join(p, sizeof p, house, inc[i]); if (access(p, F_OK) == 0) printf("include %s\n", inc[i]); }
    for (int i = 0; i < nexc; i++) printf("exclude %s\n", exc[i]);
    printf("always-excluded"); for (size_t i = 0; i < sizeof always / sizeof *always; i++) printf(" %s", always[i]); printf("\n"); return 0; }
static int build(const char *house, const char *ziparg) {
    char h[PATH], z[PATH], stage[] = "/tmp/pack_XXXXXX", tarf[PATH], c[CMD], q[PATH + 4], qt[PATH + 4], qs[PATH + 4], qp[600];
    abspath(house, h, sizeof h); abspath(ziparg, z, sizeof z);
    if (strchr(h, '\'') || strchr(z, '\'')) { fprintf(stderr, "pack_op: path contains a single quote\n"); return 2; }
    if (under(z, h)) { fprintf(stderr, "pack_op: out.zip is the house or inside it\n"); return 2; }
    if (!mkdtemp(stage)) return 3;
    int rc = 0;
    join(tarf, sizeof tarf, stage, "stage.tar");
    if (!shq(h, q, sizeof q) || !shq(tarf, qt, sizeof qt)) { rc = 2; goto done; }
    c[0] = 0; if (!ap(c, sizeof c, "tar -C %s -cf %s", q, qt)) { rc = 3; goto done; }
    for (size_t i = 0; i < sizeof always / sizeof *always; i++) { char pat[400]; snprintf(pat, sizeof pat, "--exclude=%.389s", always[i]);
        if (!shq(pat, qp, sizeof qp) || !ap(c, sizeof c, " %s", qp)) { rc = 3; goto done; } }
    for (int i = 0; i < nexc; i++) { char pat[600]; snprintf(pat, sizeof pat, "--exclude=%.589s", exc[i]);
        if (!shq(pat, qp, sizeof qp) || !ap(c, sizeof c, " %s", qp)) { rc = 3; goto done; } }
    for (int i = 0; i < ninc; i++) { char qi[PATH + 4];
        if (!shq(inc[i], qi, sizeof qi) || !ap(c, sizeof c, " %s", qi)) { rc = 3; goto done; } }
    if (system(c)) { rc = 3; goto done; }
    if (!shq(stage, qs, sizeof qs)) { rc = 2; goto done; }
    c[0] = 0; if (!ap(c, sizeof c, "tar -C %s -xf %s", qs, qt) || system(c)) { rc = 3; goto done; }
    unlink(tarf);
    char rp[PATH]; join(rp, sizeof rp, stage, "README.txt"); FILE *f = fopen(rp, "w"); if (!f) { rc = 3; goto done; }
    for (int i = 0; i < nrd; i++) fprintf(f, "%s\n", rd[i]);
    for (int i = 0; i < nrun; i++) fprintf(f, "Start: %s\n", runl[i]);
    fclose(f);
    stage_g = stage; if (nftw(stage, gather, 32, FTW_PHYS)) { rc = 3; goto done; }
    char mp[PATH]; join(mp, sizeof mp, stage, "MANIFEST.txt"); FILE *mf = fopen(mp, "w"); if (!mf) { rc = 3; goto done; }
    for (int i = 0; i < nf; i++) { char full[PATH], hx[65]; join(full, sizeof full, stage, fl[i].rel);
        if (sha_of(full, hx)) { fclose(mf); rc = 3; goto done; } fprintf(mf, "%s\t%lld\t%s\n", hx, (long long)fl[i].sz, fl[i].rel); } fclose(mf);
    if (!shq(z, q, sizeof q)) { rc = 2; goto done; }
    c[0] = 0; if (!ap(c, sizeof c, "cd %s && zip -qr %s .", qs, q)) { rc = 3; goto done; }
    if (system(c)) { rc = 3; goto done; }
    struct stat zs; char zh[65]; if (stat(z, &zs) || sha_of(z, zh)) { rc = 3; goto done; }
    size_t zl = strlen(z); char zp[PATH]; if (zl + 8 >= sizeof zp) { rc = 3; goto done; }
    memcpy(zp, z, zl); strcpy(zp + zl, ".sha256"); FILE *sf = fopen(zp, "w"); if (!sf) { rc = 3; goto done; }
    fprintf(sf, "%s  %s\n", zh, z); fclose(sf);
    printf("PACKED %s files=%d bytes=%lld sha256=%s\n", ziparg, nf, (long long)zs.st_size, zh);
done:
    rmtree(stage); free(fl); return rc; }
static int verify(const char *ziparg) {
    char z[PATH], stage[] = "/tmp/pack_XXXXXX", c[CMD], q1[PATH + 4], q2[PATH + 4];
    abspath(ziparg, z, sizeof z);
    if (strchr(z, '\'')) { fprintf(stderr, "pack_op: path contains a single quote\n"); return 2; }
    if (!mkdtemp(stage)) return 3;
    int rc = 0;
    if (!shq(z, q1, sizeof q1) || !shq(stage, q2, sizeof q2)) { rc = 2; goto done; }
    c[0] = 0; if (!ap(c, sizeof c, "unzip -q %s -d %s", q1, q2) || system(c)) { rc = 3; goto done; }
    char mp[PATH]; join(mp, sizeof mp, stage, "MANIFEST.txt"); FILE *f = fopen(mp, "r"); if (!f) { rc = 3; goto done; }
    char ln[1200]; int n = 0;
    while (fgets(ln, sizeof ln, f)) { trim(ln); if (!ln[0]) continue;
        char *t1 = strchr(ln, '\t'); if (!t1) { rc = 3; break; } *t1 = 0;
        char *t2 = strchr(t1 + 1, '\t'); if (!t2) { rc = 3; break; } *t2 = 0;
        const char *hash = ln, *szs = t1 + 1, *rel = t2 + 1; char full[PATH], hx[65]; struct stat sb;
        join(full, sizeof full, stage, rel);
        if (sha_of(full, hx) || strcmp(hx, hash) || stat(full, &sb) || (long long)sb.st_size != strtoll(szs, NULL, 10)) { printf("MISMATCH %s\n", rel); rc = 1; break; }
        n++; }
    fclose(f); if (!rc) printf("VERIFIED files=%d\n", n);
done:
    rmtree(stage); return rc; }
int main(int argc, char **argv) {
    if (argc == 3 && !strcmp(argv[1], "verify")) return verify(argv[2]);
    if (argc < 4) { fprintf(stderr, "usage: pack_op <recipe.pdl> plan|build <house> [out.zip] | verify <out.zip>\n"); return 2; }
    const char *recipe = argv[1], *vb = argv[2], *house = argv[3];
    if (!load(recipe)) { fprintf(stderr, "pack_op: bad recipe\n"); return 2; }
    for (int i = 0; i < ninc; i++) if (inc[i][0] == '/' || strstr(inc[i], "..") || strchr(inc[i], '\'')) { fprintf(stderr, "pack_op: unsafe INCLUDE %s\n", inc[i]); return 2; }
    for (int i = 0; i < nexc; i++) if (strchr(exc[i], '\'')) { fprintf(stderr, "pack_op: unsafe EXCLUDE %s\n", exc[i]); return 2; }
    if (strchr(house, '\'')) { fprintf(stderr, "pack_op: path contains a single quote\n"); return 2; }
    if (!strcmp(vb, "plan")) return plan(house);
    if (!strcmp(vb, "build") && argc >= 5) { if (strchr(argv[4], '\'')) { fprintf(stderr, "pack_op: path contains a single quote\n"); return 2; } return build(house, argv[4]); }
    fprintf(stderr, "usage: pack_op <recipe.pdl> plan|build <house> [out.zip] | verify <out.zip>\n"); return 2; }
