/* win-compat/more/unistd.h - MinGW's, plus the dup() that house_hide.h kept back (2026-12-24) */
#include_next <unistd.h>
#ifdef HOUSE_MORE_WANT_DUP
int dup(int fd);
#endif
