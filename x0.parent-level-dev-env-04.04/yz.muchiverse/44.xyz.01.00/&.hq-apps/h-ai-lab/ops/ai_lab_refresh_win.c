/* ai_lab_refresh_win.c - Windows module wrapper for h-ai-lab.
 * REAL WIN FIX 2026-12-18: the xhtpm names ai_lab_refresh.sh as its
 * module; .sh is not spawnable via CreateProcessW. This tiny exe is
 * spawned instead (khtpm_strip_posix_win.c falls back .sh -> ops/+x/
 * <stem>.exe) and runs the real refresh loop under MSYS/Git sh so the
 * existing publish logic (awk/sed/flock) stays the single source of
 * truth. No network, no renderer dependency. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
static void fwd(char *s) { for (; s && *s; s++) if (*s == '\\') *s = '/'; }
static int file_exists(const char *p) { DWORD a = GetFileAttributesA(p); return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY); }
static const char *find_sh(void) {
    static char buf[512];
    const char *cands[] = {
        "C:\\msys64\\usr\\bin\\sh.exe",
        "C:\\Program Files\\Git\\usr\\bin\\sh.exe",
        "C:\\Program Files\\Git\\bin\\sh.exe",
        NULL
    };
    for (int i = 0; cands[i]; i++) {
        if (file_exists(cands[i])) { snprintf(buf, sizeof(buf), "%s", cands[i]); return buf; }
    }
    return "sh.exe";
}
#endif
int main(int argc, char **argv) {
    const char *house = (argc > 1 && argv[1] && argv[1][0]) ? argv[1] : getenv("KHTPM_HOUSE");
    const char *pkg   = (argc > 2 && argv[2] && argv[2][0]) ? argv[2] : getenv("KHTPM_PKG");
    if (!house || !house[0] || !pkg || !pkg[0]) {
        fprintf(stderr, "ai_lab_refresh: need <house_root> <package_dir>\n");
        return 2;
    }
#ifdef _WIN32
    char house_f[1024], pkg_f[1024], script[1200];
    snprintf(house_f, sizeof(house_f), "%s", house);
    snprintf(pkg_f, sizeof(pkg_f), "%s", pkg);
    fwd(house_f); fwd(pkg_f);
    snprintf(script, sizeof(script), "%s/ai_lab_refresh.sh", pkg_f);
    {
        char script2[1200]; snprintf(script2, sizeof(script2), "%s", script);
        for (char *p = script2; *p; p++) if (*p == '/') *p = '\\';
        if (!file_exists(script2)) { fprintf(stderr, "ai_lab_refresh: missing %s\n", script); return 3; }
    }
    const char *sh = find_sh();
    char cmdline[4096];
    snprintf(cmdline, sizeof(cmdline), "\"%s\" \"%s\" \"%s\" \"%s\"", sh, script, house_f, pkg_f);
    STARTUPINFOA si; PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si)); si.cb = sizeof(si);
    ZeroMemory(&pi, sizeof(pi));
    BOOL ok = CreateProcessA(NULL, cmdline, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi);
    if (!ok) { fprintf(stderr, "ai_lab_refresh: CreateProcess failed %lu\n", GetLastError()); return 4; }
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD rc = 0; GetExitCodeProcess(pi.hProcess, &rc);
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    return (int)rc;
#else
    char cmd[4096];
    snprintf(cmd, sizeof(cmd), "sh '%s/ai_lab_refresh.sh' '%s' '%s'", pkg, house, pkg);
    return system(cmd);
#endif
}