/* win-compat/more/glob.h - <glob.h> for Windows (2026-12-24): * ? and [..] in every part of the path, sorted, as on Linux. In house_posix_more_win.c. */
#ifndef HOUSE_MORE_GLOB_H
#define HOUSE_MORE_GLOB_H
#include <stddef.h>
typedef struct { size_t gl_pathc; char **gl_pathv; size_t gl_offs; } glob_t;
#define GLOB_ERR 1
#define GLOB_MARK 2
#define GLOB_NOSORT 4
#define GLOB_NOCHECK 16
#define GLOB_APPEND 32
#define GLOB_ONLYDIR 8192
#define GLOB_NOSPACE 1
#define GLOB_ABORTED 2
#define GLOB_NOMATCH 3
int glob(const char *pattern, int flags, int (*err)(const char *, int), glob_t *g);
void globfree(glob_t *g);
#endif
