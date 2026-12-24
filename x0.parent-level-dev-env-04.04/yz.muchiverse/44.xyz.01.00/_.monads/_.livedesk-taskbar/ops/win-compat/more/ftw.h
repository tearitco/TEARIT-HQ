/* win-compat/more/ftw.h - nftw() that never walks through a folder link (2026-12-24).
 * MinGW's nftw() ignores FTW_PHYS for Windows folder links (junctions), so a clean-up that calls remove() on everything it is given emptied the folder BEHIND the link.
 * This one asks lstat() first and hands a link to the caller as FTW_SL. Also included by the harness runner (harness_os_win.c) after the system's own ftw.h. */
#ifndef FTW_PHYS
#include_next <ftw.h>
#endif
#ifndef HOUSE_MORE_FTW_H
#define HOUSE_MORE_FTW_H
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
typedef int (*house_nftw_fn)(const char *, const struct stat *, int, struct FTW *);
static __attribute__((unused)) int house_nftw_in(char *p, size_t l, int level, house_nftw_fn fn, int fl) {
    struct stat s; struct FTW w; DIR *d; struct dirent *e; int r = 0; char *b = strrchr(p, '/'); w.base = b && b[1] ? (int)(b + 1 - p) : 0; w.level = level;
    if ((fl & FTW_PHYS ? lstat(p, &s) : stat(p, &s)) != 0) { memset(&s, 0, sizeof s); return level ? fn(p, &s, FTW_NS, &w) : -1; }
    if (!S_ISDIR(s.st_mode)) return fn(p, &s, S_ISREG(s.st_mode) ? FTW_F : FTW_SL, &w);
    if (!(d = opendir(p))) return fn(p, &s, FTW_DNR, &w);
    if (!(fl & FTW_DEPTH)) r = fn(p, &s, FTW_D, &w);
    while (!r && (e = readdir(d))) {
        size_t n = strlen(e->d_name); if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..") || l + n + 2 > 4096) continue;
        p[l] = '/'; memcpy(p + l + 1, e->d_name, n + 1); r = house_nftw_in(p, l + 1 + n, level + 1, fn, fl); p[l] = 0;
    }
    closedir(d); if (!r && (fl & FTW_DEPTH)) r = fn(p, &s, FTW_DP, &w);
    return r;
}
static __attribute__((unused)) int house_nftw(const char *dir, house_nftw_fn fn, int fds, int fl) { char p[4096]; size_t l = strlen(dir); (void)fds; if (!l || l >= sizeof p) return -1; memcpy(p, dir, l + 1); while (l > 1 && p[l - 1] == '/') p[--l] = 0; return house_nftw_in(p, l, 0, fn, fl); }
#undef nftw
#define nftw house_nftw
#endif
