/* win-compat/more/termios.h - raw and cooked mode of a Windows console (2026-12-24). Only ICANON, ECHO, ISIG and OPOST mean something here. */
#ifndef HOUSE_MORE_TERMIOS_H
#define HOUSE_MORE_TERMIOS_H
typedef unsigned tcflag_t; typedef unsigned char cc_t; typedef unsigned speed_t;
struct termios { tcflag_t c_iflag, c_oflag, c_cflag, c_lflag; cc_t c_cc[32]; };
#define ISIG 1
#define ICANON 2
#define ECHO 010
#define IEXTEN 0100000
#define OPOST 1
#define BRKINT 2
#define INPCK 020
#define ISTRIP 040
#define ICRNL 0400
#define IXON 02000
#define CS8 060
#define VTIME 5
#define VMIN 6
#define TCSANOW 0
#define TCSADRAIN 1
#define TCSAFLUSH 2
int tcgetattr(int fd, struct termios *t); int tcsetattr(int fd, int when, const struct termios *t);
#endif
