/* win_snapshot_op.c - save the live HQ windows to a .pdl and plan which must be started again.
 *   win_snapshot_op snapshot <desktop_dir> <proc_dir> <out.pdl>
 *   win_snapshot_op plan     <saved.pdl>   <desktop_dir> <proc_dir>
 * <desktop_dir> holds livedesk_hq_windows_<pid>.txt (one registry line per window process);
 * <proc_dir> is /proc (a test passes a fake). Never starts anything: the caller runs the RUN rows.
 * Written 2026-12-21 (owner: "they should be saved and auto restart"). Judge: _shared-lib/jobs/win_snapshot_judge.txt */
#define _GNU_SOURCE
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define MAXW 256
typedef struct { int pid; char title[256]; char x[24], y[24], w[24], h[24], min[8]; char cwd[2048]; char argv[8192]; } Win;

static void enc(const unsigned char *s, size_t n, char *out, size_t cap, size_t *o) {
    if (n == 0) { if (*o + 1 < cap) out[(*o)++] = '~'; return; }
    for (size_t i = 0; i < n; i++) {
        unsigned char c = s[i];
        if (c == ' ' || c == '|' || c == '%' || c == '~' || c < 0x20 || c == 0x7f) {
            if (*o + 3 < cap) { snprintf(out + *o, 4, "%%%02X", c); *o += 3; }
        } else if (*o + 1 < cap) out[(*o)++] = (char)c;
    }
}
static const char *field(const char *line, const char *key, char *out, size_t cap) {
    out[0] = 0;
    size_t kl = strlen(key);
    const char *p = line;
    while (p && *p) {
        if (strncmp(p, key, kl) == 0 && p[kl] == '=') {
            const char *v = p + kl + 1; const char *e = strchr(v, '|'); size_t l = e ? (size_t)(e - v) : strlen(v);
            if (l >= cap) l = cap - 1;
            memcpy(out, v, l); out[l] = 0; return out;
        }
        p = strchr(p, '|'); if (p) p++;
    }
    return NULL;
}
static int cmpw(const void *a, const void *b) { return ((const Win *)a)->pid - ((const Win *)b)->pid; }

static int alive(const char *proc, int pid) {
    char p[4352]; snprintf(p, sizeof p, "%s/%d/cmdline", proc, pid);
    FILE *f = fopen(p, "r"); if (!f) return 0; fclose(f); return 1;
}
static int load(const char *desk, const char *proc, Win *w, int cap) {
    DIR *d = opendir(desk); if (!d) return -1;
    int n = 0; struct dirent *e;
    while ((e = readdir(d)) && n < cap) {
        const char *nm = e->d_name; const char *pre = "livedesk_hq_windows_";
        if (strncmp(nm, pre, strlen(pre)) != 0) continue;
        const char *q = nm + strlen(pre); const char *dig = q;
        while (isdigit((unsigned char)*q)) q++;
        if (q == dig || strcmp(q, ".txt") != 0) continue;
        char path[4352]; snprintf(path, sizeof path, "%s/%s", desk, nm);
        FILE *f = fopen(path, "r"); if (!f) continue;
        char line[2048]; if (!fgets(line, sizeof line, f)) { fclose(f); continue; } fclose(f);
        line[strcspn(line, "\r\n")] = 0;
        Win *c = &w[n]; memset(c, 0, sizeof *c);
        char tmp[32];
        if (!field(line, "title", c->title, sizeof c->title)) continue;
        c->pid = field(line, "pid", tmp, sizeof tmp) ? atoi(tmp) : atoi(dig);
        if (c->pid <= 0 || !alive(proc, c->pid)) continue;
        if (!field(line, "x", c->x, sizeof c->x)) strcpy(c->x, "0");
        if (!field(line, "y", c->y, sizeof c->y)) strcpy(c->y, "0");
        if (!field(line, "w", c->w, sizeof c->w)) strcpy(c->w, "0");
        if (!field(line, "h", c->h, sizeof c->h)) strcpy(c->h, "0");
        if (!field(line, "minimized", c->min, sizeof c->min)) strcpy(c->min, "0");
        char lp[4352]; snprintf(lp, sizeof lp, "%s/%d/cwd", proc, c->pid);
        char tg[2048]; ssize_t r = readlink(lp, tg, sizeof tg - 1);
        size_t o = 0;
        if (r > 0) enc((unsigned char *)tg, (size_t)r, c->cwd, sizeof c->cwd, &o); else { c->cwd[0] = '-'; o = 1; }
        c->cwd[o] = 0;
        snprintf(lp, sizeof lp, "%s/%d/cmdline", proc, c->pid);
        FILE *cf = fopen(lp, "r"); static unsigned char buf[65536]; size_t bn = cf ? fread(buf, 1, sizeof buf, cf) : 0; if (cf) fclose(cf);
        o = 0; size_t st = 0;
        for (size_t i = 0; i < bn; i++) if (buf[i] == 0) {
            if (o && o + 1 < sizeof c->argv) c->argv[o++] = ' ';
            enc(buf + st, i - st, c->argv, sizeof c->argv, &o); st = i + 1;
        }
        c->argv[o] = 0; n++;
    }
    closedir(d);
    qsort(w, (size_t)n, sizeof *w, cmpw);
    return n;
}
static int isdir(const char *p) { struct stat s; return stat(p, &s) == 0 && S_ISDIR(s.st_mode); }

int main(int argc, char **argv) {
    static Win w[MAXW];
    if (argc == 5 && strcmp(argv[1], "snapshot") == 0) {
        if (!isdir(argv[2]) || !isdir(argv[3])) { fprintf(stderr, "win_snapshot_op: not a directory\n"); return 2; }
        int n = load(argv[2], argv[3], w, MAXW); if (n < 0) return 2;
        char tmp[4352]; snprintf(tmp, sizeof tmp, "%s.tmp", argv[4]);
        FILE *o = fopen(tmp, "w"); if (!o) { fprintf(stderr, "win_snapshot_op: cannot write %s\n", argv[4]); return 2; }
        fprintf(o, "# win_snapshot_op snapshot (generated): one WINDOW row per live window\n");
        for (int i = 0; i < n; i++)
            fprintf(o, "WINDOW | %s | %s | %s | %s | %s | %s | %s | %s\n", w[i].title, w[i].x, w[i].y, w[i].w, w[i].h, w[i].min, w[i].cwd, w[i].argv);
        if (fclose(o) != 0 || rename(tmp, argv[4]) != 0) { remove(tmp); fprintf(stderr, "win_snapshot_op: write failed\n"); return 2; }
        printf("snapshot windows=%d\n", n); return 0;
    }
    if (argc == 5 && strcmp(argv[1], "plan") == 0) {
        if (!isdir(argv[3]) || !isdir(argv[4])) { fprintf(stderr, "win_snapshot_op: not a directory\n"); return 2; }
        FILE *f = fopen(argv[2], "r"); if (!f) { fprintf(stderr, "win_snapshot_op: cannot read %s\n", argv[2]); return 2; }
        int n = load(argv[3], argv[4], w, MAXW); if (n < 0) { fclose(f); return 2; }
        int keep = 0, run = 0; char line[16384];
        while (fgets(line, sizeof line, f)) {
            line[strcspn(line, "\r\n")] = 0;
            if (strncmp(line, "WINDOW | ", 9) != 0) continue;
            char *fl[9]; int k = 0; char *p = line + 9; fl[k++] = p;
            while (k < 9 && (p = strstr(p, " | "))) { *p = 0; p += 3; fl[k++] = p; }
            if (k < 8) continue;
            int hit = 0;
            for (int i = 0; i < n; i++) if (strcmp(w[i].title, fl[0]) == 0 && strcmp(w[i].argv, k > 7 ? fl[7] : "") == 0) { hit = w[i].pid; break; }
            if (hit) { printf("KEEP %d\n", hit); keep++; } else { printf("RUN %s %s\n", fl[6], fl[7]); run++; }
        }
        fclose(f); printf("plan keep=%d run=%d\n", keep, run); return 0;
    }
    fprintf(stderr, "usage: win_snapshot_op snapshot <desktop_dir> <proc_dir> <out.pdl> | plan <saved.pdl> <desktop_dir> <proc_dir>\n");
    return 2;
}
