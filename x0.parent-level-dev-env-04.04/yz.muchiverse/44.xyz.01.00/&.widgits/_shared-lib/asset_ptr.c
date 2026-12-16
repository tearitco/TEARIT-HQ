/* asset_ptr.c - ONE place that follows an ASSET pointer row (owner 2026-12-06: "no symlinks in code; the fix is a data row, not a link"; D202).
 *
 * Text-included canonical helper (pure, same family as pchq_book_path.c / book_roots rows, D89). It needs <stdio.h> <string.h> <stdlib.h> <unistd.h> <sys/stat.h>.
 *
 * WHY: 190 tracked symlinks (maps/tsots/mapNNN/{map.png,parallax.png,parallax.rgba} -> #.NNEST_ASSETS/...) broke a Windows checkout. Copying 175 MB of
 * pictures into every desk would be a second authority. So a desk folder keeps a data file `assets.pdl` with one row per file that lives elsewhere:
 *     ASSET | <file name in this folder> | <path relative to the repo root, the folder that holds #.NNEST_ASSETS>
 * The file is NOT in the desk folder; every reader that opens it asks this helper when the plain open fails:
 *     FILE *f = ap_fopen(path, "rb");        // fopen(path), else the ASSET target of path's folder assets.pdl
 * ap_resolve(path, out, n) -> 1 and out = the target when path itself is missing and its folder's assets.pdl names it and the target is readable; else 0.
 * The repo root is found by walking up from the folder to the first one that contains `#.NNEST_ASSETS` (cached per folder). A row with ".." or a leading
 * '/' is refused (no climbing out). A real file in the folder always wins over a row (a desk may override its own picture).
 * Cost: only a MISSED open reads assets.pdl; the last 4 folders' rows are cached and re-read when the file size changes (marker rule: size, never mtime).
 * Harness: case no_symlinks (asset_ptr_test). Reader list: HQ-IQ-BOOK OPERATIONAL-LANDMINES.md landmine 14. */
#ifndef ASSET_PTR_C
#define ASSET_PTR_C
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <unistd.h>
#include <sys/stat.h>
#define AP_UNUSED __attribute__((unused))
#define AP_PATH 4352
#define AP_ROWS 8
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-truncation"
typedef struct { char dir[AP_PATH]; long size; int n; char name[AP_ROWS][96]; char tgt[AP_ROWS][512]; char root[AP_PATH]; } ap_slot;

static AP_UNUSED void ap_load(ap_slot *s, const char *dir) {
    char f[AP_PATH], ln[1024]; struct stat st; s->n = 0; s->root[0] = 0;
    snprintf(s->dir, sizeof s->dir, "%s", dir); snprintf(f, sizeof f, "%s/assets.pdl", dir);
    if (stat(f, &st) != 0) { s->size = -1; return; }
    s->size = (long)st.st_size;
    FILE *fp = fopen(f, "r"); if (!fp) return;
    while (s->n < AP_ROWS && fgets(ln, sizeof ln, fp)) {
        char *p = ln; while (*p == ' ' || *p == '\t') p++;
        if (strncmp(p, "ASSET", 5)) continue;
        p += 5; while (*p == ' ' || *p == '\t') p++; if (*p != '|') continue; p++; while (*p == ' ' || *p == '\t') p++;
        char *bar = strchr(p, '|'); if (!bar) continue;
        char *e = bar; while (e > p && (e[-1] == ' ' || e[-1] == '\t')) e--; *e = 0;
        char *t = bar + 1; while (*t == ' ' || *t == '\t') t++;
        t[strcspn(t, "\r\n")] = 0; size_t l = strlen(t); while (l > 0 && (t[l - 1] == ' ' || t[l - 1] == '\t')) t[--l] = 0;
        if (!*p || !*t || strchr(p, '/') || strstr(t, "..") || t[0] == '/') continue;
        snprintf(s->name[s->n], sizeof s->name[0], "%s", p); snprintf(s->tgt[s->n], sizeof s->tgt[0], "%s", t); s->n++;
    }
    fclose(fp);
    /* repo root: the nearest ancestor holding #.NNEST_ASSETS */
    char up[AP_PATH]; snprintf(up, sizeof up, "%s", dir);
    for (int i = 0; i < 24; i++) {
        char probe[AP_PATH]; snprintf(probe, sizeof probe, "%s/#.NNEST_ASSETS", up);
        if (access(probe, F_OK) == 0) { snprintf(s->root, sizeof s->root, "%s", up); return; }
        char *sl = strrchr(up, '/'); if (!sl || sl == up) return; *sl = 0;
    }
}
static AP_UNUSED int ap_resolve(const char *path, char *out, size_t n) {
    static ap_slot slot[4]; static int next;
    if (!path || !*path) return 0;
    if (access(path, F_OK) == 0) return 0;
    const char *sl = strrchr(path, '/'); if (!sl) return 0;
    char dir[AP_PATH]; size_t dl = (size_t)(sl - path); if (dl >= sizeof dir) return 0; memcpy(dir, path, dl); dir[dl] = 0;
    const char *base = sl + 1;
    ap_slot *s = NULL; char f[AP_PATH]; struct stat st; snprintf(f, sizeof f, "%s/assets.pdl", dir);
    long cur = stat(f, &st) == 0 ? (long)st.st_size : -1;
    for (int i = 0; i < 4; i++) if (slot[i].dir[0] && !strcmp(slot[i].dir, dir)) { s = &slot[i]; break; }
    if (!s) { s = &slot[next++ & 3]; s->dir[0] = 0; s->size = -2; }
    if (s->size != cur) ap_load(s, dir);
    if (cur < 0 || !s->root[0]) return 0;
    for (int i = 0; i < s->n; i++) if (!strcmp(s->name[i], base)) {
        snprintf(out, n, "%s/%s", s->root, s->tgt[i]);
        return access(out, R_OK) == 0;
    }
    return 0;
}
static AP_UNUSED FILE *ap_fopen(const char *path, const char *mode) {
    FILE *f = fopen(path, mode);
    if (f || mode[0] != 'r') return f;
    char t[AP_PATH]; if (ap_resolve(path, t, sizeof t)) return fopen(t, mode);
    return NULL;
}
#pragma GCC diagnostic pop
#endif
