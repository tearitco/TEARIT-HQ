#define _GNU_SOURCE
/* asset_ptr_test - harness op for _shared-lib/asset_ptr.c (the ASSET row resolver, D202). The SAME source file the board engine text-includes.
 *   asset_ptr_test resolve <path>          prints "RESOLVED <target>" (exit 0) or "NOT_FOUND" (exit 1) for a path that is not a file
 *   asset_ptr_test copy <path> <out>       reads <path> through ap_fopen (a plain file or an ASSET row) into <out>; exit 0 / 1 when it cannot be opened
 *   asset_ptr_test rows <dir>              counts the ASSET rows of every <dir>/<sub>/assets.pdl: "rows=N" (a count only; whether the target exists is not asked) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <unistd.h>
#include <sys/stat.h>
#include "../../asset_ptr.c"
int main(int argc, char **argv) {
    if (argc >= 3 && !strcmp(argv[1], "resolve")) { char t[AP_PATH]; if (ap_resolve(argv[2], t, sizeof t)) { printf("RESOLVED %s\n", t); return 0; } printf("NOT_FOUND\n"); return 1; }
    if (argc >= 4 && !strcmp(argv[1], "copy")) {
        FILE *f = ap_fopen(argv[2], "rb"); if (!f) { printf("NOT_OPEN\n"); return 1; }
        FILE *o = fopen(argv[3], "wb"); if (!o) { fclose(f); return 2; } char b[65536]; size_t n; long tot = 0;
        while ((n = fread(b, 1, sizeof b, f)) > 0) { fwrite(b, 1, n, o); tot += (long)n; } fclose(f); fclose(o); printf("bytes=%ld\n", tot); return 0;
    }
    if (argc >= 3 && !strcmp(argv[1], "rows")) {
        DIR *d = opendir(argv[2]); if (!d) return 2; struct dirent *e; long rows = 0;
        while ((e = readdir(d))) { if (e->d_name[0] == '.') continue; char f[AP_PATH], ln[1024]; snprintf(f, sizeof f, "%s/%s/assets.pdl", argv[2], e->d_name);
            FILE *fp = fopen(f, "r"); if (!fp) continue; while (fgets(ln, sizeof ln, fp)) if (!strncmp(ln, "ASSET", 5)) rows++; fclose(fp); }
        closedir(d); printf("rows=%ld\n", rows); return 0;
    }
    fprintf(stderr, "usage: asset_ptr_test resolve <path> | copy <path> <out> | rows <dir>\n"); return 2;
}
