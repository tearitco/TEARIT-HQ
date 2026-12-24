/* harness_posix_init_win.c - linked into every op a harness case builds on Windows (2026-12-24): files and output are written as on Linux, \n and not \r\n, so hashes and exact-text checks compare. */
#include <fcntl.h>
#include <io.h>
#include <stdlib.h>
__attribute__((constructor)) static void house_posix_init(void) { _set_fmode(_O_BINARY); _setmode(0, _O_BINARY); _setmode(1, _O_BINARY); _setmode(2, _O_BINARY); }
