/* win-compat/more/dirent.h - <dirent.h> with d_type, which MinGW's lacks (2026-12-24). Implemented in house_posix_more_win.c. */
#ifndef HOUSE_MORE_DIRENT_H
#define HOUSE_MORE_DIRENT_H
#include <sys/types.h>
#define DT_UNKNOWN 0
#define DT_DIR 4
#define DT_REG 8
#define DT_LNK 10
struct dirent { long d_ino; unsigned char d_type; char d_name[256]; };
typedef struct house_dir DIR;
DIR *house_opendir(const char *path); struct dirent *house_readdir(DIR *d); int house_closedir(DIR *d); void house_rewinddir(DIR *d);
int house_scandir(const char *path, struct dirent ***out, int (*keep)(const struct dirent *), int (*cmp)(const struct dirent **, const struct dirent **));
int alphasort(const struct dirent **a, const struct dirent **b);
#define opendir house_opendir
#define readdir house_readdir
#define closedir house_closedir
#define rewinddir house_rewinddir
#define scandir house_scandir
#endif
