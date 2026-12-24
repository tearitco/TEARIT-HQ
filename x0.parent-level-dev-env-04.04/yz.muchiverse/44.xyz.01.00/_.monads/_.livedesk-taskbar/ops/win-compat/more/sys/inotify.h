/* win-compat/more/sys/inotify.h (2026-12-24): folder watches over ReadDirectoryChangesW, read from a pipe, so read, poll and select work on them. A finished write is reported with the write
 * bits that were asked for (IN_MODIFY, IN_CLOSE_WRITE): Windows does not tell the two apart. In house_posix_more_win.c. */
#ifndef HOUSE_MORE_INOTIFY_H
#define HOUSE_MORE_INOTIFY_H
#include <stdint.h>
struct inotify_event { int wd; uint32_t mask, cookie, len; char name[]; };
#define IN_ACCESS 0x1
#define IN_MODIFY 0x2
#define IN_ATTRIB 0x4
#define IN_CLOSE_WRITE 0x8
#define IN_CLOSE_NOWRITE 0x10
#define IN_OPEN 0x20
#define IN_MOVED_FROM 0x40
#define IN_MOVED_TO 0x80
#define IN_CREATE 0x100
#define IN_DELETE 0x200
#define IN_DELETE_SELF 0x400
#define IN_MOVE_SELF 0x800
#define IN_Q_OVERFLOW 0x4000
#define IN_IGNORED 0x8000
#define IN_ISDIR 0x40000000
#define IN_MOVE (IN_MOVED_FROM | IN_MOVED_TO)
#define IN_NONBLOCK 0x800
#define IN_CLOEXEC 0x80000
int inotify_init1(int flags); int inotify_add_watch(int fd, const char *path, uint32_t mask); int inotify_rm_watch(int fd, int wd);
#define inotify_init() inotify_init1(0)
#endif
