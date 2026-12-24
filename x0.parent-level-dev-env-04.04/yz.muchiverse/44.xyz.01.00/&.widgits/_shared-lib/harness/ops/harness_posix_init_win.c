/* harness_posix_init_win.c - linked into every op a harness case builds on Windows (2026-12-24): files and output are written as on Linux, \n and not \r\n, so hashes and exact-text checks compare. */
#include <fcntl.h>
#include <io.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
/* Git's shells hand a program SHELL=/bin/bash.exe or C:\...\bash.exe; the house shows it as bash */
static void shell_name(void) { const char *s = getenv("SHELL"); char b[1024]; size_t l = s ? strlen(s) : 0; if (l < 5 || l >= sizeof b) return; memcpy(b, s, l + 1); for (char *p = b; *p; p++) if (*p == '\\') *p = '/'; if (!strcmp(b + l - 4, ".exe")) b[l - 4] = 0; if (strcmp(b, s)) _putenv_s("SHELL", b); }
/* A program started without a console or with only some files given has holes in 0..2; the next pipe() would land there and be closed again by the usual dup2 and close. A parent that lets nothing be inherited still passes the NUMBERS of its own files, which mean nothing here. NUL replaces both. */
static void fill_std(void) { for (int i = 0; i < 3; i++) { intptr_t h = _get_osfhandle(i); if (h == -1 || h == -2 || !h || GetFileType((HANDLE)h) == FILE_TYPE_UNKNOWN) { int n = _open("NUL", _O_RDWR | _O_BINARY); if (n >= 0 && n != i) { _dup2(n, i); if (n > 2) _close(n); } } } }
__attribute__((constructor)) static void house_posix_init(void) { fill_std(); _set_fmode(_O_BINARY); _setmode(0, _O_BINARY); _setmode(1, _O_BINARY); _setmode(2, _O_BINARY); shell_name(); }
