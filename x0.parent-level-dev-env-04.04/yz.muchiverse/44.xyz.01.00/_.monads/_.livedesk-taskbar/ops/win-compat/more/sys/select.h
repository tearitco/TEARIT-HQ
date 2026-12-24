/* win-compat/more/sys/select.h - select() on sockets, pipes and inotify files (2026-12-24). Socket files are numbered from 1000, so a set is larger than MinGW's. In house_posix_more_win.c. */
#ifndef KHTPM_WINCOMPAT_SYS_SELECT_H
#define KHTPM_WINCOMPAT_SYS_SELECT_H
#include <string.h>
#include <sys/time.h>
#define FD_SETSIZE 2048
typedef struct { unsigned char b[FD_SETSIZE / 8]; } fd_set;
#define FD_ZERO(s) ((void)memset((s), 0, sizeof *(s)))
#define FD_SET(f, s) ((void)((unsigned)(f) < FD_SETSIZE ? ((s)->b[(f) / 8] |= (unsigned char)(1u << ((f) % 8))) : 0))
#define FD_CLR(f, s) ((void)((unsigned)(f) < FD_SETSIZE ? ((s)->b[(f) / 8] &= (unsigned char)~(1u << ((f) % 8))) : 0))
#define FD_ISSET(f, s) ((unsigned)(f) < FD_SETSIZE && ((s)->b[(f) / 8] >> ((f) % 8) & 1))
int house_select(int n, fd_set *r, fd_set *w, fd_set *e, struct timeval *tv);
#define select house_select
#endif
