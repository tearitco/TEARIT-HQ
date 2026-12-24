/* win-compat/more/sys/ioctl.h - the window size of a terminal (2026-12-24) */
#ifndef HOUSE_MORE_IOCTL_H
#define HOUSE_MORE_IOCTL_H
struct winsize { unsigned short ws_row, ws_col, ws_xpixel, ws_ypixel; };
#define TIOCGWINSZ 0x5413
#define TIOCSWINSZ 0x5414
int house_ioctl(int fd, unsigned long what, void *arg);
#define ioctl(fd, what, ...) house_ioctl((fd), (what), (void *)(__VA_ARGS__))
#endif
