/* win_gcc_op.c - the `gcc` a harness case finds on Windows (2026-12-24). Built as +x/win-path/gcc.exe; harness_os_win.c puts that folder first on PATH.
 * Cases build Linux C with plain gcc rows. This front passes every argument on to the real gcc and adds what MinGW lacks, so neither the case nor the op changes:
 *   compile: the taskbar's win-compat headers and prelude;   link: house_posix.a (the shim objects, text files written as \n, UTF-8 file names), after the case's own arguments.
 * An output name without .exe is kept exactly (MinGW would write prisc.exe for `-o prisc`). With HARNESS_PLAIN_GCC=1 it adds nothing. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <ctype.h>
#include <process.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static char *q(const char *a) {      /* quote one argument for the C runtime */
    char *o = malloc(strlen(a) * 2 + 3), *p = o; size_t bs = 0; *p++ = '"';
    for (; *a; a++) { if (*a == '\\') { bs++; *p++ = '\\'; continue; } if (*a == '"') { while (bs--) *p++ = '\\'; *p++ = '\\'; } bs = 0; *p++ = *a; }
    while (bs--) *p++ = '\\';
    *p++ = '"'; *p = 0; return o;
}
static const char *winpath(const char *a) {      /* /tmp/x and /c/x, also behind -I or -L, as Windows paths: Git sh passes them on unchanged */
    static char tmp[MAX_PATH]; size_t p = a[0] == '-' && (a[1] == 'I' || a[1] == 'L') ? 2 : 0; const char *b = a + p; char *o;
    if (!strncmp(b, "/tmp/", 5)) { if (!tmp[0]) GetTempPathA(sizeof tmp, tmp); o = malloc(strlen(a) + sizeof tmp); sprintf(o, "%.*s%s%s", (int)p, a, tmp, b + 5); return o; }
    if (b[0] == '/' && isalpha((unsigned char)b[1]) && b[2] == '/') { o = malloc(strlen(a) + 2); sprintf(o, "%.*s%c:%s", (int)p, a, b[1], b + 2); return o; }
    return a;
}
int main(int argc, char **argv) {
    for (int i = 1; i < argc; i++) argv[i] = (char *)winpath(argv[i]);
    char self[MAX_PATH], real[MAX_PATH * 2] = "", inc[MAX_PATH * 2], pre[MAX_PATH * 2], lib[MAX_PATH * 2], outexe[4096]; static char path[32768];
    char **av = calloc((size_t)argc + 40, sizeof *av); int n = 0, link = 1, src = 0, oi = -1, plain = getenv("HARNESS_PLAIN_GCC") != NULL; intptr_t rc; char *save = NULL, *s;
    GetModuleFileNameA(NULL, self, sizeof self); if ((s = strrchr(self, '\\'))) *s = 0;
    GetEnvironmentVariableA("PATH", path, sizeof path);
    for (char *d = strtok_s(path, ";", &save); d; d = strtok_s(NULL, ";", &save)) { size_t l = strlen(d); while (l && (d[l - 1] == '\\' || d[l - 1] == '/')) d[--l] = 0; if (!_stricmp(d, self)) continue; snprintf(real, sizeof real, "%s\\gcc.exe", d); if (GetFileAttributesA(real) != INVALID_FILE_ATTRIBUTES) break; real[0] = 0; }
    if (!real[0]) { fprintf(stderr, "win_gcc_op: no other gcc on PATH\n"); return 127; }
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i], *dot = strrchr(a, '.');
        if (!strcmp(a, "-c") || !strcmp(a, "-E") || !strcmp(a, "-S") || !strcmp(a, "-fsyntax-only") || !strcmp(a, "-shared") || !strcmp(a, "-M") || !strcmp(a, "-MM")) link = 0;
        if (!strcmp(a, "-o") && i + 1 < argc) oi = ++i; else if (a[0] != '-' && dot && (!strcmp(dot, ".c") || !strcmp(dot, ".o") || !strcmp(dot, ".a"))) src = 1; else if (!strcmp(a, "-")) src = 1;
    }
    if (!src) plain = 1;
    av[n++] = q(real);      /* the full path: gcc looks for cc1 beside argv[0], and a bare "gcc" would find this folder */
    if (!plain) {
        snprintf(inc, sizeof inc, "%s\\win-compat", self); snprintf(pre, sizeof pre, "khtpm_win_compat_prelude.h");      /* by bare name, so it is found in the -isystem folder and its warnings do not count under -Werror */
        snprintf(lib, sizeof lib, "%s\\more", inc);
        av[n++] = q("-D__USE_MINGW_ANSI_STDIO=1"); av[n++] = q("-DNOMINMAX"); av[n++] = q("-isystem"); av[n++] = q(lib); av[n++] = q("-isystem"); av[n++] = q(inc);
        av[n++] = q("-include"); av[n++] = q("house_hide.h"); av[n++] = q("-include"); av[n++] = q(pre); av[n++] = q("-include"); av[n++] = q("house_posix_more.h");
    }
    for (int i = 1; i < argc; i++) {
        if (i == oi && link) { const char *b = strrchr(argv[i], '/'); if (!strrchr(b ? b : argv[i], '.')) { snprintf(outexe, sizeof outexe, "%s.new.exe", argv[i]); av[n++] = q(outexe); continue; } }
        if (!strcmp(argv[i], "-lutil") || !strcmp(argv[i], "-lrt") || !strcmp(argv[i], "-ldl") || !strcmp(argv[i], "-rdynamic") || !strcmp(argv[i], "-lXext")) continue;      /* part of libc or absent here */
        if (!strcmp(argv[i], "-lX11")) { snprintf(lib, sizeof lib, "%s\\house_x11.a", self); if (GetFileAttributesA(lib) == INVALID_FILE_ATTRIBUTES) continue; av[n++] = q(lib); av[n++] = q("-lgdi32"); av[n++] = q("-luser32"); av[n++] = q("-lshlwapi"); av[n++] = q("-lshell32"); av[n++] = q("-lcomctl32"); av[n++] = q("-lcomdlg32"); av[n++] = q("-lm"); continue; }
        av[n++] = q(argv[i]);
    }
    if (!plain) av[n++] = q("-Wno-clobbered");      /* the shim's fork() holds a setjmp */
    if (!plain && link) { snprintf(lib, sizeof lib, "%s\\house_posix.a", self); av[n++] = q("-Wl,--whole-archive"); av[n++] = q(lib); av[n++] = q("-Wl,--no-whole-archive"); av[n++] = q("-Wl,--stack,0x800000"); av[n++] = q("-lshell32"); av[n++] = q("-lws2_32"); av[n++] = q("-lm"); }
    av[n] = NULL; rc = _spawnv(_P_WAIT, real, (const char *const *)av);
    if (rc && (s = getenv("HARNESS_GCC_LOG")) && freopen(s, "a", stderr)) { fprintf(stderr, "== %s\n", GetCommandLineA()); fflush(stderr); _spawnv(_P_WAIT, real, (const char *const *)av); }      /* a case shows only exit=1; this keeps the reason */
    if (rc == 0 && oi > 0 && link) { const char *b = strrchr(argv[oi], '/'); if (!strrchr(b ? b : argv[oi], '.')) { snprintf(outexe, sizeof outexe, "%s.new.exe", argv[oi]); if (!MoveFileExA(outexe, argv[oi], MOVEFILE_REPLACE_EXISTING)) { fprintf(stderr, "win_gcc_op: cannot name %s\n", argv[oi]); return 1; } } }
    return rc < 0 ? 127 : (int)rc;
}
