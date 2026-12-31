/* Windows only: mingw has no strcasestr, which hai_chat_core.c uses. Force-included by build-win.ps1; Linux and macOS builds of hai never see this file. */
#include <string.h>
#include <strings.h>
static inline char *strcasestr(const char *h, const char *n) { size_t k = strlen(n); for (; *h; h++) if (!strncasecmp(h, n, k)) return (char *)h; return 0; }
