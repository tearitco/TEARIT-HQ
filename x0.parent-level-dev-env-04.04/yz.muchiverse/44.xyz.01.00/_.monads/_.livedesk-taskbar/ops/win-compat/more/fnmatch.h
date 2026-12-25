/* win-compat/more/fnmatch.h - <fnmatch.h> for Windows (2026-12-24). In house_posix_more_win.c. */
#ifndef HOUSE_MORE_FNMATCH_H
#define HOUSE_MORE_FNMATCH_H
#define FNM_NOMATCH 1
#define FNM_NOESCAPE 2
#define FNM_PATHNAME 1
#define FNM_PERIOD 4
int fnmatch(const char *pattern, const char *s, int flags);
#endif
