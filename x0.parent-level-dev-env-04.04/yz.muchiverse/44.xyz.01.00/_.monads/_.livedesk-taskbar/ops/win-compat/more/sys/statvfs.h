/* win-compat/more/sys/statvfs.h - free disk space (2026-12-24). Implemented in house_posix_more_win.c. */
#ifndef HOUSE_MORE_STATVFS_H
#define HOUSE_MORE_STATVFS_H
struct house_statvfs { unsigned long f_bsize, f_frsize; unsigned long long f_blocks, f_bfree, f_bavail; };
int house_statvfs(const char *path, struct house_statvfs *v);
#define statvfs house_statvfs
#endif
