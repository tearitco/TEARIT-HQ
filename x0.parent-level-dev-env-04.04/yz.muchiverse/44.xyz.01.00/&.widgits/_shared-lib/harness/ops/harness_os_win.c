/* harness_os_win.c - the Windows half of harness_case_op.c and harness_verdict_op.c (2026-12-24). Text-included by both under #ifdef _WIN32, never compiled alone.
 * It gives them the few POSIX calls MinGW lacks and the process functions behind RUN, SPAWN, EXPECT_ALIVE and CLEAN.
 * Differences from Linux that a case can see:
 *   - $T is C:/.../Temp/hc_XXXXXX, not /tmp/hc_XXXXXX. In Git's shell tools /tmp is that same folder, so both spellings reach the same files.
 *   - sh, cp, grep, sed, awk ... are the ones of Git for Windows: its usr/bin goes first on PATH (System32 has other programs called find and sort).
 *   - \r\n in captured output is read as \n, because Windows programs print it.
 *   - a file x.+x that is missing is looked for as x.exe; a file starting with "#!" is run by sh.
 *   - $pid of a SPAWN is a Windows process id. kill and ps of Git's shell use other numbers.
 *   - everything a case starts lives in a job object, so CLEAN ends detached children too (Linux scans /proc for that). */
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#undef OUT      /* the runner has a buffer of that name */
#undef IN
#include <direct.h>
#include <io.h>
#include <fcntl.h>
#include <sys/stat.h>

static void slashes(char *s) { for (; *s; s++) if (*s == '\\') *s = '/'; }
static char *hw_realpath(const char *in, char *out) {
    char t[4096]; DWORD n = GetFullPathNameA(in, sizeof t, t, NULL);
    if (!n || n >= sizeof t || GetFileAttributesA(t) == INVALID_FILE_ATTRIBUTES) return NULL;
    slashes(t); strcpy(out, t); return out;
}
#define realpath(in, out) hw_realpath((in), (out))

#ifdef HARNESS_CASE_OP
#define mkdir(path, mode) _mkdir(path)
static int hw_lstat(const char *p, struct stat *st) {      /* a link to a folder is not a folder: the clean-up must remove the link and never what it points to */
    DWORD a = GetFileAttributesA(p); WIN32_FIND_DATAA d; HANDLE h; int r = stat(p, st);
    if (a == INVALID_FILE_ATTRIBUTES || !(a & FILE_ATTRIBUTE_REPARSE_POINT) || (h = FindFirstFileA(p, &d)) == INVALID_HANDLE_VALUE) return r;
    FindClose(h); if (d.dwReserved0 != IO_REPARSE_TAG_SYMLINK && d.dwReserved0 != IO_REPARSE_TAG_MOUNT_POINT) return r;
    memset(st, 0, sizeof *st); st->st_mode = _S_IFREG | _S_IREAD; return 0;
}
#define lstat(path, st) hw_lstat((path), (st))
#include <ftw.h>
#include "../../../../_.monads/_.livedesk-taskbar/ops/win-compat/more/ftw.h"
#define setenv(k, v, o) _putenv_s((k), (v))
#define unsetenv(k) _putenv_s((k), "")
static int hw_rename(const char *a, const char *b) { return MoveFileExA(a, b, MOVEFILE_REPLACE_EXISTING) ? 0 : -1; }
#define rename(a, b) hw_rename((a), (b))
static int hw_remove(const char *p) {      /* POSIX remove() also takes an empty folder and a read-only file */
    DWORD at = GetFileAttributesA(p); if (at == INVALID_FILE_ATTRIBUTES) return -1;
    if (at & FILE_ATTRIBUTE_READONLY) SetFileAttributesA(p, FILE_ATTRIBUTE_NORMAL);
    return ((at & FILE_ATTRIBUTE_DIRECTORY) ? RemoveDirectoryA(p) : DeleteFileA(p)) ? 0 : -1;
}
#define remove(p) hw_remove(p)

static char g_tprefix[MAX_PATH + 8];                 /* C:/Users/x/AppData/Local/Temp/hc_ */
static HANDLE g_run_job, g_sp_job[64], g_sp_proc[64]; static DWORD g_sp_pid[64]; static int g_nsp;

static HANDLE hw_job(void) {
    HANDLE j = CreateJobObjectW(NULL, NULL); JOBOBJECT_EXTENDED_LIMIT_INFORMATION li; memset(&li, 0, sizeof li);
    li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (j) SetInformationJobObject(j, JobObjectExtendedLimitInformation, &li, sizeof li);
    return j;
}
static int hw_isfile(const char *p) { DWORD a = GetFileAttributesA(p); return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY); }
static int hw_on_path(const char *name, char *out, size_t n) {
    static char path[32768]; char *save = NULL; if (!GetEnvironmentVariableA("PATH", path, sizeof path)) return 0;
    for (char *d = strtok_s(path, ";", &save); d; d = strtok_s(NULL, ";", &save)) {
        snprintf(out, n, "%s\\%s.exe", d, name); if (hw_isfile(out)) return 1;
        snprintf(out, n, "%s\\%s", d, name); if (hw_isfile(out)) return 1;
    }
    return 0;
}
static void os_init(void) {
    char tmp[MAX_PATH], full[MAX_PATH], git[MAX_PATH * 2], self[MAX_PATH]; static char path[32768], np[33800], front[MAX_PATH + 32] = "";
    _set_fmode(_O_BINARY); _setmode(1, _O_BINARY);
    if (GetTempPathA(sizeof tmp, tmp) && GetLongPathNameA(tmp, full, sizeof full)) { slashes(full); snprintf(g_tprefix, sizeof g_tprefix, "%s%shc_", full, full[strlen(full) - 1] == '/' ? "" : "/"); }
    /* the gcc front (win_gcc_op.c) sits in win-path/ beside this program */
    if (GetModuleFileNameA(NULL, self, sizeof self)) { char *s = strrchr(self, '\\'); if (s) { *s = 0; snprintf(front, sizeof front, "%s\\win-path;", self); } }
    if (hw_on_path("git", git, sizeof git)) {        /* <Git>\cmd\git.exe or <Git>\mingw64\bin\git.exe */
        for (int up = 0; up < 4; up++) {
            char *s = strrchr(git, '\\'), t[MAX_PATH * 3]; if (!s) break; *s = 0;
            snprintf(t, sizeof t, "%s\\usr\\bin\\sh.exe", git); if (!hw_isfile(t)) continue;
            if (!GetEnvironmentVariableA("PATH", path, sizeof path)) path[0] = 0;
            snprintf(np, sizeof np, "PATH=%s%s\\usr\\bin;%s", front, git, path); _putenv(np); break;
        }
    }
    _putenv("MSYS_NO_PATHCONV=1");      /* Git sh would turn an argument such as /o or / into a Windows folder; the ops read /tmp and /c/ paths themselves (house_posix_more_win.c) */
    g_run_job = hw_job();
}
/* one argument, quoted for the C runtime: always in quotes, so no program expands a wildcard in it */
static size_t hw_quote(char *o, size_t n, size_t cap, const char *a) {
    size_t bs = 0; if (n + 2 >= cap) return n; o[n++] = '"';
    for (; *a && n + bs * 2 + 4 < cap; a++) {
        if (*a == '\\') { bs++; o[n++] = '\\'; continue; }
        if (*a == '"') { while (bs--) o[n++] = '\\'; o[n++] = '\\'; }
        bs = 0; o[n++] = *a;
    }
    while (bs-- && n + 2 < cap) o[n++] = '\\';
    o[n++] = '"'; o[n] = 0; return n;
}
/* the file execvp() would run; 2 = a script for sh, 1 = a program, 0 = not found */
static int hw_resolve(const char *a0, const char *cwd, char *out, size_t n) {
    char t[4096 + 16]; const char *name = strrchr(a0, '/'); size_t l; FILE *f; char m[2] = "";
    if (!strchr(a0, '/') && !strchr(a0, '\\')) { if (!hw_on_path(a0, out, n)) return 0; }
    else {
        if ((!strncmp(a0, "/usr/bin/", 9) || !strncmp(a0, "/bin/", 5)) && name) return hw_on_path(name + 1, out, n);
        if (!strncmp(a0, "/tmp/", 5)) snprintf(t, sizeof t, "%.*s%s", (int)(strlen(g_tprefix) - 3), g_tprefix, a0 + 5);
        else if (a0[0] == '/' || a0[1] == ':') snprintf(t, sizeof t, "%s", a0);
        else snprintf(t, sizeof t, "%s/%s", cwd && *cwd ? cwd : ".", a0);
        l = strlen(t);
        if (!hw_isfile(t)) { if (l > 3 && !strcmp(t + l - 3, ".+x")) strcpy(t + l - 3, ".exe"); else strcat(t, ".exe"); if (!hw_isfile(t)) return 0; }
        snprintf(out, n, "%s", t);
    }
    if ((f = fopen(out, "rb"))) { size_t k = fread(m, 1, 2, f); fclose(f); if (k == 2 && m[0] == '#' && m[1] == '!') return 2; }
    return 1;
}
static HANDLE hw_start(char **av, const char *cwd, HANDLE out, HANDLE job, DWORD *pid) {
    static char cmd[32768]; static wchar_t wcmd[32768]; wchar_t wexe[4200], wcwd[4200]; char exe[4200], sh[4200]; size_t n = 0; int kind = hw_resolve(av[0], cwd, exe, sizeof exe);
    STARTUPINFOW si; PROCESS_INFORMATION pi; SECURITY_ATTRIBUTES sa = { sizeof sa, NULL, TRUE }; HANDLE nul;
    if (!kind) return NULL;
    if (kind == 2) { if (!hw_on_path("sh", sh, sizeof sh)) return NULL; n = hw_quote(cmd, n, sizeof cmd, "sh"); cmd[n++] = ' '; slashes(exe); n = hw_quote(cmd, n, sizeof cmd, exe); }
    else n = hw_quote(cmd, n, sizeof cmd, av[0]);
    for (int i = 1; av[i]; i++) { cmd[n++] = ' '; n = hw_quote(cmd, n, sizeof cmd, av[i]); if (n + 8 > sizeof cmd) return NULL; }
    if (!MultiByteToWideChar(CP_ACP, 0, kind == 2 ? sh : exe, -1, wexe, 4200) || !MultiByteToWideChar(CP_ACP, 0, cmd, -1, wcmd, 32768)) return NULL;
    MultiByteToWideChar(CP_ACP, 0, cwd ? cwd : "", -1, wcwd, 4200);
    nul = CreateFileW(L"NUL", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, NULL);
    memset(&si, 0, sizeof si); si.cb = sizeof si; si.dwFlags = STARTF_USESTDHANDLES; si.hStdInput = nul; si.hStdOutput = si.hStdError = out ? out : nul;
    if (!CreateProcessW(wexe, wcmd, NULL, NULL, TRUE, CREATE_SUSPENDED | CREATE_NO_WINDOW, NULL, wcwd[0] ? wcwd : NULL, &si, &pi)) { CloseHandle(nul); return NULL; }
    CloseHandle(nul); if (job) AssignProcessToJobObject(job, pi.hProcess);
    ResumeThread(pi.hThread); CloseHandle(pi.hThread); if (pid) *pid = pi.dwProcessId;
    return pi.hProcess;
}
/* RUN: returns the exit code, 127 when the program cannot start */
static int os_run(char **av, const char *cwd, char *out, size_t cap) {
    HANDLE r, w, p; DWORD got, code = 127; size_t k = 0, j = 0; SECURITY_ATTRIBUTES sa = { sizeof sa, NULL, TRUE };
    out[0] = 0; if (!CreatePipe(&r, &w, &sa, 0)) return 127;
    SetHandleInformation(r, HANDLE_FLAG_INHERIT, 0);
    p = hw_start(av, cwd, w, g_run_job, NULL); CloseHandle(w);
    if (p) while (k < cap - 1 && ReadFile(r, out + k, (DWORD)(cap - 1 - k), &got, NULL) && got) k += got;
    CloseHandle(r); if (!p) return 127;
    for (size_t i = 0; i < k; i++) if (!(out[i] == '\r' && i + 1 < k && out[i + 1] == '\n')) out[j++] = out[i];
    out[j] = 0;
    WaitForSingleObject(p, INFINITE); GetExitCodeProcess(p, &code); CloseHandle(p);
    return code > 255 ? 128 + (int)(code & 127) : (int)code;      /* a crash code (0xC0000005 ...) is never read as a small exit code */
}
static long os_spawn(char **av, const char *cwd) {
    if (g_nsp >= 64) return -1;
    g_sp_job[g_nsp] = hw_job(); g_sp_proc[g_nsp] = hw_start(av, cwd, NULL, g_sp_job[g_nsp], &g_sp_pid[g_nsp]);
    if (!g_sp_proc[g_nsp]) { CloseHandle(g_sp_job[g_nsp]); return -1; }
    return (long)g_sp_pid[g_nsp++];
}
static int os_alive(long pid) {
    DWORD c = 0; HANDLE h = NULL; int own = 0, ok;
    for (int i = 0; i < g_nsp; i++) if ((long)g_sp_pid[i] == pid) { h = g_sp_proc[i]; own = 1; }
    if (!h && !(h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, (DWORD)pid))) return 0;
    ok = GetExitCodeProcess(h, &c) && c == STILL_ACTIVE; if (!own) CloseHandle(h); return ok;
}
static void os_kill_all(void) {
    for (int i = 0; i < g_nsp; i++) { TerminateJobObject(g_sp_job[i], 137); WaitForSingleObject(g_sp_proc[i], 5000); CloseHandle(g_sp_proc[i]); CloseHandle(g_sp_job[i]); }
    g_nsp = 0; if (g_run_job) TerminateJobObject(g_run_job, 137);
}
static int os_shell(const char *cmd) { static char o[4096]; char *av[] = { (char *)"sh", (char *)"-c", (char *)cmd, NULL }; return os_run(av, NULL, o, sizeof o); }
static int os_mktemp(char *t, size_t n) {
    static unsigned c; LARGE_INTEGER q; QueryPerformanceCounter(&q);
    for (int i = 0; i < 100; i++) { unsigned long long v = (unsigned long long)q.QuadPart * 2654435761ull + GetCurrentProcessId() * 40503ull + c++ * 7919ull; snprintf(t, n, "%s%06llx", g_tprefix, v & 0xffffffull); if (_mkdir(t) == 0) return 1; }
    return 0;
}
static int os_is_scratch(const char *t) { size_t l = strlen(g_tprefix); return l > 6 && !strncmp(t, g_tprefix, l) && strlen(t) > l + 3; }
static int os_is_abs(const char *a) { return a[0] == '/' || (isalpha((unsigned char)a[0]) && a[1] == ':'); }
/* what an absolute path of a case file means here: /tmp/... is the Temp folder */
static void os_abs(char *o, size_t cap, const char *a) { if (!strncmp(a, "/tmp/", 5)) snprintf(o, cap, "%.*s%s", (int)(strlen(g_tprefix) - 3), g_tprefix, a + 5); else snprintf(o, cap, "%s", a); }
#endif
