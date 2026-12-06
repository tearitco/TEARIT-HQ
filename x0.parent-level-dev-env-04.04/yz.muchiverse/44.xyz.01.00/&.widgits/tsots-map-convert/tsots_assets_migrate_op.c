#define _GNU_SOURCE
/* tsots_assets_migrate_op - ONE-TIME migration (D202, 2026-12-06): turn every tracked symlink into an ASSET row, BEFORE the links are `git rm`ed.
 *   tsots_assets_migrate_op <repo_root> [--write]
 * Lists mode 120000 entries (git ls-files -s -z), reads each link's target from the git BLOB (git cat-file blob, not the disk), normalises it against the link's folder
 * to a repo-root-relative path, checks the target EXISTS on disk (and counts how many are not tracked: on 2026-12-06 162 of 190 pointed into the untracked #.NNEST_ASSETS/sp-rmmv.map.png]99=24x and tsots-parallax folders, i.e. the links were already dangling on any fresh checkout) and groups rows per folder:
 *     <folder>/assets.pdl:   ASSET | <link name> | <repo-relative target>
 * Without --write it only prints "MIGRATE <folder>/<name> -> <target>" and a summary (links=N ok=K bad=B); with --write it writes the assets.pdl files.
 * Exit 0 = every target tracked, 1 = a target missing / not tracked / outside the repo (nothing written then), 2 = usage / git failure.
 * Kept in the repo as the record of how the 190 rows were made (nothing else calls it). Reader side: _shared-lib/asset_ptr.c. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <fcntl.h>
static char *run(const char *root, char *const argv[], size_t *len, int *rc) {
    int p[2]; if (pipe(p)) return NULL; pid_t pid = fork(); if (pid < 0) return NULL;
    if (pid == 0) { dup2(p[1], 1); int nul = open("/dev/null", 1); if (nul >= 0) dup2(nul, 2); close(p[0]); close(p[1]); if (chdir(root)) _exit(126); execvp(argv[0], argv); _exit(127); }
    close(p[1]); size_t cap = 1 << 16, n = 0; char *b = malloc(cap); ssize_t r;
    while ((r = read(p[0], b + n, cap - 1 - n)) > 0) { n += (size_t)r; if (n + 1 >= cap) { cap *= 2; b = realloc(b, cap); } }
    b[n] = 0; close(p[0]); int st = 0; waitpid(pid, &st, 0); *rc = WIFEXITED(st) ? WEXITSTATUS(st) : 255; *len = n; return b;
}
/* join dir + rel, collapsing . and .. ; -1 when it climbs above the root */
static int norm(const char *dir, const char *rel, char *out, size_t on) {
    char tmp[8192]; snprintf(tmp, sizeof tmp, "%s/%s", dir, rel); char *seg[512]; int ns = 0;
    for (char *s = strtok(tmp, "/"); s; s = strtok(NULL, "/")) { if (!strcmp(s, ".")) continue; if (!strcmp(s, "..")) { if (!ns) return -1; ns--; continue; } if (ns < 512) seg[ns++] = s; }
    out[0] = 0; size_t l = 0; for (int i = 0; i < ns; i++) l += (size_t)snprintf(out + l, on - l, "%s%s", i ? "/" : "", seg[i]); return 0;
}
int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: tsots_assets_migrate_op <repo_root> [--write]\n"); return 2; }
    int wr = argc > 2 && !strcmp(argv[2], "--write"); const char *root = argv[1]; size_t n; int rc;
    char *ls_a[] = { "git", "ls-files", "-s", "-z", NULL }; char *ls = run(root, ls_a, &n, &rc); if (!ls || rc) return 2;
    typedef struct { char dir[1024], name[128], tgt[2048]; } Row; Row *rows = calloc(4096, sizeof *rows); int nr = 0, bad = 0, untracked = 0;
    for (size_t i = 0; i < n; i += strlen(ls + i) + 1) {
        char *e = ls + i; if (strncmp(e, "120000 ", 7)) continue;
        char sha[64]; if (sscanf(e + 7, "%63s", sha) != 1) continue; char *tab = strchr(e, '\t'); if (!tab) continue; char *path = tab + 1;
        char *cat[] = { "git", "cat-file", "blob", sha, NULL }; size_t bl; int brc; char *bl_s = run(root, cat, &bl, &brc); if (!bl_s || brc) { bad++; continue; }
        char *sl = strrchr(path, '/'); char dir[1024] = "", name[128]; if (sl) { snprintf(dir, sizeof dir, "%.*s", (int)(sl - path), path); snprintf(name, sizeof name, "%s", sl + 1); } else snprintf(name, sizeof name, "%s", path);
        char tgt[2048]; if (norm(dir, bl_s, tgt, sizeof tgt) || !tgt[0]) { printf("BAD %s -> %s (outside the repo)\n", path, bl_s); bad++; free(bl_s); continue; }
        char *ck[] = { "git", "ls-files", "--error-unmatch", "--", tgt, NULL }; size_t cl; int crc; char *co = run(root, ck, &cl, &crc); free(co);
        { char ab[4400]; snprintf(ab, sizeof ab, "%s/%s", root, tgt); if (access(ab, R_OK)) { printf("BAD %s -> %s (target missing on disk)\n", path, tgt); bad++; free(bl_s); continue; } }
        if (crc) untracked++;
        printf("MIGRATE %s -> %s\n", path, tgt);
        if (nr < 4096) { snprintf(rows[nr].dir, sizeof rows[nr].dir, "%s", dir); snprintf(rows[nr].name, sizeof rows[nr].name, "%s", name); snprintf(rows[nr].tgt, sizeof rows[nr].tgt, "%s", tgt); nr++; }
        free(bl_s);
    }
    printf("links=%d ok=%d bad=%d target_untracked=%d\n", nr + bad, nr, bad, untracked);
    if (bad) return 1;
    if (wr) for (int i = 0; i < nr; i++) {
        if (i && !strcmp(rows[i].dir, rows[i - 1].dir)) continue;       /* ls-files order keeps a folder's links together: write the folder once */
        char f[4096]; snprintf(f, sizeof f, "%s/%s/assets.pdl", root, rows[i].dir); FILE *fp = fopen(f, "w"); if (!fp) { perror(f); return 2; }
        fprintf(fp, "# ASSET rows (D202): files of this desk that live in #.NNEST_ASSETS, not here. Reader: _shared-lib/asset_ptr.c (ap_fopen). Target = path relative to the repo root.\n");
        for (int j = i; j < nr && !strcmp(rows[j].dir, rows[i].dir); j++) fprintf(fp, "ASSET | %s | %s\n", rows[j].name, rows[j].tgt);
        fclose(fp);
    }
    return 0;
}
