/* win-compat/more/pty.h - forkpty() on the Windows pseudo console (2026-12-24). See house_posix_more_win.c. */
#ifndef HOUSE_MORE_PTY_H
#define HOUSE_MORE_PTY_H
#include <sys/ioctl.h>
#include <termios.h>
int house_pty_open(int *master, const struct winsize *w);
#define forkpty(m, name, tio, w) ((void)(name), (void)(tio), house_pty_open((m), (w)) ? -1 : fork())
#endif
