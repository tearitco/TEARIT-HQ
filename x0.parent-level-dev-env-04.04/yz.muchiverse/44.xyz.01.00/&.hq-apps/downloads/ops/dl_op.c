/* dl_op - the downloads list: packs published as release files of the house repository.
 *   dl_op list <toy dir>        read the public release list and publish state/ui.txt
 *   dl_op get-<n> <toy dir>     save pack n into <toy dir>/downloads/. Nothing is opened, unpacked or run.
 * Nothing is sent but the request itself; no key or login is used. Publishing a pack is not done here.
 * DL_FIXTURE=<file> reads that instead of the network (tests). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#else
#define MKDIR(p) mkdir(p, 0755)
#endif
#include "../../dsr/ops/dsr_clock.h"      /* dsr_run: the desk's "run a program and keep its output", reused */

#define REPO "tearitco/TEARIT-HQ"
#define MAXP 8
typedef struct { char url[600], name[128]; long long size; } Pack;

/* a pack is a release file of this repository named pack-<something>.zip, so nothing else published there is listed */
static int scan(const char *j, Pack *p) {
    int n = 0; const char *want = "https://github.com/" REPO "/releases/download/", *k = "\"browser_download_url\"", *prev = j, *at;
    while (n < MAXP && (at = strstr(prev, k))) {
        const char *q = strchr(at + strlen(k), '"'), *e = q ? strchr(q + 1, '"') : NULL; if (!e) break;
        long long size = 0; const char *s = prev, *h; while ((h = strstr(s, "\"size\"")) && h < at) { const char *c = strchr(h, ':'); if (c) size = atoll(c + 1); s = h + 6; }
        prev = e + 1; q++;
        if ((size_t)(e - q) >= sizeof(p[n].url) || strncmp(q, want, strlen(want))) continue;
        memcpy(p[n].url, q, (size_t)(e - q)); p[n].url[e - q] = 0;
        const char *base = strrchr(p[n].url, '/') + 1; size_t l = strlen(base); if (l < 10 || strncmp(base, "pack-", 5) || l >= sizeof(p[n].name) || strcmp(base + l - 4, ".zip") || base[0] == '.') continue;
        int ok = 1; for (const char *c = base; *c; c++) if (!isalnum((unsigned char)*c) && !strchr("._-", *c)) ok = 0;
        if (!ok) continue;
        snprintf(p[n].name, sizeof(p[n].name), "%s", base); p[n].size = size; n++;
    }
    return n;
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: dl_op list|get-<n> <toy dir>\n"); return 2; }
    const char *verb = argv[1], *pkg = argv[2], *fix = getenv("DL_FIXTURE");
    static char json[1 << 20]; int ok = 0; char path[4096], msg[256] = "";
    if (fix) { FILE *f = fopen(fix, "rb"); if (f) { size_t n = fread(json, 1, sizeof(json) - 1, f); json[n] = 0; fclose(f); ok = 1; } }
    else { const char *a[] = {"-sfL", "--max-time", "20", "https://api.github.com/repos/" REPO "/releases", 0}; ok = dsr_run("curl", a, json, sizeof(json)) == 0; }
    Pack p[MAXP]; int n = ok ? scan(json, p) : 0;
    snprintf(path, sizeof(path), "%s/downloads", pkg); MKDIR(path);
    if (!strncmp(verb, "get-", 4)) {
        int i = atoi(verb + 4);
        if (i < 0 || i >= n) snprintf(msg, sizeof(msg), "No such pack. Press Refresh.");
        else { char out[4200]; snprintf(out, sizeof(out), "%s/downloads/%s", pkg, p[i].name);
            const char *a[] = {"-sfL", "--max-time", "600", "-o", out, p[i].url, 0};
            snprintf(msg, sizeof(msg), dsr_run("curl", a, 0, 0) == 0 ? "Saved %s to the downloads folder." : "Could not download %s.", p[i].name); }
    }
    snprintf(path, sizeof(path), "%s/state", pkg); MKDIR(path);
    snprintf(path, sizeof(path), "%s/state/ui.txt", pkg);
    FILE *f = fopen(path, "w"); if (!f) { perror(path); return 1; }
    if (!msg[0]) snprintf(msg, sizeof(msg), !ok ? "Could not reach the download list." : n ? "Pick a pack to save it." : "No packs have been published yet.");
    fprintf(f, "status=%s\nrows_count=%d\n", msg, n);
    for (int i = 0; i < n; i++) {
        snprintf(path, sizeof(path), "%s/downloads/%s", pkg, p[i].name); FILE *h = fopen(path, "rb"); if (h) fclose(h);
        fprintf(f, "row_%d_i=%d\nrow_%d_text=%s  (%.1f MB)%s\n", i, i, i, p[i].name, p[i].size / 1048576.0, h ? "  saved" : "");
    }
    fclose(f); printf("%s packs=%d\n", msg, n); return 0;
}
