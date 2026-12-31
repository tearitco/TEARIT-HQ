/* house_posix_more_win.c - the calls declared in win-compat/more/house_posix_more.h (2026-12-24). Linked into house_posix.a by the harness build; the taskbar does not link it.
 * Compiled WITHOUT the preludes: this file needs the real CRT names. */
#define WIN32_LEAN_AND_MEAN
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <shellapi.h>
#include <winioctl.h>
#undef IN
#undef OUT
#include <ctype.h>
#include <direct.h>
#include <errno.h>
#include <fcntl.h>
#include <io.h>
#include <process.h>
#include <setjmp.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include "win-compat/more/dirent.h"
#include "win-compat/more/glob.h"
#include "win-compat/more/fnmatch.h"
#define PMAX 4096
#define FDS 32
#define KIDS 256
static void slashes(char *s) { for (; *s; s++) if (*s == '\\') *s = '/'; }

/* ---------------------------------------------------------------- paths */
static const char *tmpdir(void) { static char t[MAX_PATH + 2]; if (!t[0]) { char a[MAX_PATH]; if (GetTempPathA(sizeof a, a) && GetLongPathNameA(a, t, MAX_PATH)) { slashes(t); size_t l = strlen(t); if (l && t[l - 1] != '/') strcpy(t + l, "/"); } else strcpy(t, "C:/Windows/Temp/"); } return t; }
static const char *path_in(const char *p, char *buf, size_t n) {      /* a Linux system path, as the Windows file it means */
    for (const char *q = strchr(p, ':'); q; q = strchr(q + 1, ':')) if (q - p >= 2 && isalpha((unsigned char)q[-1]) && q[-2] == '/' && (q[1] == '/' || q[1] == '\\')) return q - 1;      /* a folder joined to a full path, "./C:/x" or "/C:/x": a Linux op takes only a leading / as a full path */
    if (p[0] == '/' && isalpha((unsigned char)p[1]) && p[2] == '/') { snprintf(buf, n, "%c:%s", p[1], p + 2); return buf; }      /* Git sh: /c/x */
    if (p[0] != '/') return p;
    if (!strcmp(p, "/dev/null")) return "NUL";
    if (!strncmp(p, "/tmp/", 5)) { snprintf(buf, n, "%s%s", tmpdir(), p + 5); return buf; }
    return p;
}
char *house_realpath(const char *in, char *out) {
    char t[PMAX], b[PMAX]; DWORD n;
    if (!in || !*in) { errno = ENOENT; return NULL; }
    n = GetFullPathNameA(path_in(in, b, sizeof b), sizeof t, t, NULL);
    if (!n || n >= sizeof t || GetFileAttributesA(t) == INVALID_FILE_ATTRIBUTES) { errno = ENOENT; return NULL; }
    slashes(t); if (n > 3 && t[n - 1] == '/') t[n - 1] = 0;
    if (!out && !(out = malloc(PMAX))) return NULL;
    return strcpy(out, t);
}
char *house_getcwd(char *b, size_t n) { char *r = _getcwd(b, (int)n); if (r) slashes(r); return r; }
static DWORD link_tag(const char *p);
int house_unlink(const char *p) {
    { char lb[PMAX]; const char *lp = path_in(p, lb, sizeof lb); DWORD a = GetFileAttributesA(lp); if (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) && link_tag(lp)) return RemoveDirectoryA(lp) ? 0 : (errno = EACCES, -1); }      /* a folder link: only the link goes */
    char b[PMAX]; p = path_in(p, b, sizeof b);
    DWORD a = GetFileAttributesA(p); if (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_READONLY) && !(a & FILE_ATTRIBUTE_DIRECTORY)) SetFileAttributesA(p, a & ~(DWORD)FILE_ATTRIBUTE_READONLY);
    return _unlink(p);
}
static ULONGLONG ft(FILETIME f) { return ((ULONGLONG)f.dwHighDateTime << 32 | f.dwLowDateTime) / 100000; }      /* in 1/100 s, like /proc */
/* the few whole-machine files of /proc that ops read, written fresh into a temp file. loadavg is the number of busy cores over the last 0.2 s: Windows keeps no load average */
struct khtpm_stat; static int is_proc(const char *p); static int proc_open_fd(const char *p); static FILE *proc_open_file(const char *p); static int proc_stat(const char *p, struct khtpm_stat *s); static struct sysproc *snap(int fresh); static struct sysproc *nextp(struct sysproc *p); static DWORD sys_pid(struct sysproc *p); static DWORD g_pfd[2048];
static FILE *proc_file(const char *n) {
    FILE *f; FILETIME i, k, u; SYSTEM_INFO si; if (strcmp(n, "loadavg") && strcmp(n, "stat") && strcmp(n, "uptime") && strcmp(n, "meminfo")) { errno = ENOENT; return NULL; }
    if (!GetSystemTimes(&i, &k, &u) || !(f = tmpfile())) return NULL;
    GetSystemInfo(&si);
    if (n[0] == 'l') { ULONGLONG i0 = ft(i), t0 = ft(k) + ft(u), di, dt; double l; Sleep(200); GetSystemTimes(&i, &k, &u); di = ft(i) - i0; dt = ft(k) + ft(u) - t0; l = dt && dt > di ? (double)(dt - di) / (double)dt * si.dwNumberOfProcessors : 0; fprintf(f, "%.2f %.2f %.2f 1/1 1\n", l, l, l); }
    else if (n[0] == 's') fprintf(f, "cpu  %llu 0 %llu %llu 0 0 0 0 0 0\n", ft(u), ft(k) - ft(i), ft(i));      /* kernel time includes idle time on Windows */
    else if (n[0] == 'u') fprintf(f, "%.2f 0.00\n", (double)GetTickCount64() / 1000.0);
    else { MEMORYSTATUSEX m; m.dwLength = sizeof m; GlobalMemoryStatusEx(&m); fprintf(f, "MemTotal: %llu kB\nMemFree: %llu kB\nMemAvailable: %llu kB\n", m.ullTotalPhys / 1024, m.ullAvailPhys / 1024, m.ullAvailPhys / 1024); }
    rewind(f); return f;
}
int house_open(const char *p, int flags, ...) {
    char b[PMAX]; int mode = 0; if (flags & _O_CREAT) { va_list v; va_start(v, flags); mode = va_arg(v, int); va_end(v); }
    if (is_proc(p)) return proc_open_fd(p);
    int fd = _open(path_in(p, b, sizeof b), (flags & ~0x8000000) | ((flags & _O_TEXT) ? 0 : _O_BINARY), mode & 0200 ? _S_IREAD | _S_IWRITE : _S_IREAD);
    if (fd >= 0 && fd < 2048) g_pfd[fd] = 0;
    return fd;
}
FILE *house_fopen(const char *p, const char *mode) { char b[PMAX], m[16]; size_t j = 0; int excl = strchr(mode, 'x') != NULL; if (is_proc(p)) return proc_open_file(p); for (; *mode && j < sizeof m - 1; mode++) if (*mode != 'e' && *mode != 'm' && *mode != 'x') m[j++] = *mode; m[j] = 0;
    if (excl) { int fd = _open(path_in(p, b, sizeof b), _O_RDWR | _O_CREAT | _O_EXCL | _O_BINARY, _S_IREAD | _S_IWRITE); return fd < 0 ? NULL : _fdopen(fd, m); }      /* "wx": only a new file */
    return fopen(path_in(p, b, sizeof b), m); }
FILE *house_freopen(const char *p, const char *mode, FILE *f) { char b[PMAX]; return freopen(p ? path_in(p, b, sizeof b) : NULL, mode, f); }
/* a folder link that needs no special right. It holds a full path, so it does not follow when the house is moved */
static int junction(const char *dir, const char *linkpath) {
    struct { DWORD tag; WORD len, res, so, sl, po, pl; WCHAR w[2 * PMAX + 8]; } r; char abs[PMAX], b[PMAX]; WCHAR wa[PMAX]; int n, l; DWORD got; HANDLE h; BOOL ok; const char *lp = path_in(linkpath, b, sizeof b);
    if (!GetFullPathNameA(dir, sizeof abs, abs, NULL) || !(n = MultiByteToWideChar(CP_UTF8, 0, abs, -1, wa, PMAX))) { errno = EINVAL; return -1; }
    if (!CreateDirectoryA(lp, NULL)) { errno = GetLastError() == ERROR_ALREADY_EXISTS ? EEXIST : ENOENT; return -1; }
    memset(&r, 0, sizeof r); r.tag = IO_REPARSE_TAG_MOUNT_POINT; wcscpy(r.w, L"\\??\\"); wcscat(r.w, wa); l = n + 3; r.sl = (WORD)(l * 2); r.po = (WORD)(r.sl + 2); r.pl = (WORD)((n - 1) * 2); wcscpy(r.w + l + 1, wa); r.len = (WORD)(8 + r.sl + 2 + r.pl + 2);
    h = CreateFileA(lp, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    ok = h != INVALID_HANDLE_VALUE && DeviceIoControl(h, FSCTL_SET_REPARSE_POINT, &r, 8u + r.len, NULL, 0, &got, NULL); if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    if (ok) return 0;
    RemoveDirectoryA(lp); errno = EPERM; return -1;
}
static DWORD link_tag(const char *p) { WIN32_FIND_DATAA d; DWORD a = GetFileAttributesA(p); HANDLE h; if (a == INVALID_FILE_ATTRIBUTES || !(a & FILE_ATTRIBUTE_REPARSE_POINT) || (h = FindFirstFileA(p, &d)) == INVALID_HANDLE_VALUE) return 0; FindClose(h); return d.dwReserved0 == IO_REPARSE_TAG_SYMLINK || d.dwReserved0 == IO_REPARSE_TAG_MOUNT_POINT ? d.dwReserved0 : 0; }      /* a link of either kind; a OneDrive file is a reparse point too, but not a link */
int symlink(const char *target, const char *linkpath) {
    char t[PMAX], full[PMAX]; DWORD a, fl = 0x2; char *s; snprintf(t, sizeof t, "%s", target); for (s = t; *s; s++) if (*s == '/') *s = '\\';
    if (t[0] == '\\' || t[1] == ':') snprintf(full, sizeof full, "%s", t); else { snprintf(full, sizeof full, "%s", linkpath); for (s = full; *s; s++) if (*s == '/') *s = '\\'; s = strrchr(full, '\\'); snprintf(s ? s + 1 : full, sizeof full - (size_t)((s ? s + 1 : full) - full), "%s", t); }
    a = GetFileAttributesA(full); if (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY)) fl |= 0x1;
    if (CreateSymbolicLinkA(linkpath, t, fl)) return 0;      /* needs Developer Mode or an administrator */
    if (fl & 0x1) return junction(full, linkpath);
    errno = EPERM; return -1;
}
char *mkdtemp(char *t) {
    size_t l = strlen(t); static unsigned c; char b[PMAX]; if (l < 6 || strcmp(t + l - 6, "XXXXXX")) { errno = EINVAL; return NULL; }
    for (int i = 0; i < 200; i++) { LARGE_INTEGER q; QueryPerformanceCounter(&q); unsigned long long v = (unsigned long long)q.QuadPart * 2654435761ull + GetCurrentProcessId() * 40503ull + c++ * 7919ull; char x[8]; snprintf(x, sizeof x, "%06llx", v & 0xffffffull); memcpy(t + l - 6, x, 6); if (_mkdir(path_in(t, b, sizeof b)) == 0) return t; }
    return NULL;
}

/* ---------------------------------------------------------------- folders */
struct house_dir { DWORD *pids; int npid, at; HANDLE h; WIN32_FIND_DATAW d; int first; char path[PMAX]; struct dirent e; };
static int dir_first(DIR *d) { wchar_t w[PMAX + 4]; char p[PMAX + 4]; snprintf(p, sizeof p, "%s/*", d->path); if (!MultiByteToWideChar(CP_UTF8, 0, p, -1, w, PMAX + 4)) return 0; d->h = FindFirstFileW(w, &d->d); d->first = 1; return d->h != INVALID_HANDLE_VALUE; }
DIR *house_opendir(const char *path) {
    char b[PMAX]; DIR *d = calloc(1, sizeof *d); if (!d) return NULL;
    if (!path || !*path) { free(d); errno = ENOENT; return NULL; }
    if (!strcmp(path, "/proc") || !strcmp(path, "/proc/")) { int n = 0; for (struct sysproc *p = snap(1); p; p = nextp(p)) n++; d->pids = calloc((size_t)n + 1, sizeof *d->pids); if (!d->pids) { free(d); return NULL; } for (struct sysproc *p = snap(0); p && d->npid < n; p = nextp(p)) if (sys_pid(p)) d->pids[d->npid++] = sys_pid(p); return d; }
    snprintf(d->path, sizeof d->path, "%s", path_in(path, b, sizeof b)); size_t l = strlen(d->path); while (l > 1 && (d->path[l - 1] == '/' || d->path[l - 1] == '\\')) d->path[--l] = 0;
    if (!dir_first(d)) { DWORD a = GetFileAttributesA(d->path); errno = a == INVALID_FILE_ATTRIBUTES ? ENOENT : ENOTDIR; free(d); return NULL; }
    return d;
}
struct dirent *house_readdir(DIR *d) {
    if (d->pids) { if (d->at >= d->npid) return NULL; snprintf(d->e.d_name, sizeof d->e.d_name, "%lu", d->pids[d->at++]); d->e.d_type = DT_DIR; return &d->e; }
    if (d->first) d->first = 0; else if (!FindNextFileW(d->h, &d->d)) return NULL;
    d->e.d_type = (d->d.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && (d->d.dwReserved0 == IO_REPARSE_TAG_SYMLINK || d->d.dwReserved0 == IO_REPARSE_TAG_MOUNT_POINT) ? DT_LNK : (d->d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ? DT_DIR : DT_REG;
    if (!WideCharToMultiByte(CP_UTF8, 0, d->d.cFileName, -1, d->e.d_name, sizeof d->e.d_name, NULL, NULL)) d->e.d_name[0] = 0;
    return &d->e;
}
int house_closedir(DIR *d) { if (!d) return -1; if (d->pids) free(d->pids); else FindClose(d->h); free(d); return 0; }
void house_rewinddir(DIR *d) { if (d->pids) { d->at = 0; return; } FindClose(d->h); dir_first(d); }
int alphasort(const struct dirent **a, const struct dirent **b) { return strcmp((*a)->d_name, (*b)->d_name); }
int house_scandir(const char *path, struct dirent ***out, int (*keep)(const struct dirent *), int (*cmp)(const struct dirent **, const struct dirent **)) {
    DIR *d = house_opendir(path); struct dirent *e, **v = NULL; int n = 0, cap = 0; if (!d) return -1;
    while ((e = house_readdir(d))) { if (keep && !keep(e)) continue; if (n == cap) v = realloc(v, (size_t)(cap = cap ? cap * 2 : 32) * sizeof *v); v[n] = malloc(sizeof *e); *v[n++] = *e; }
    house_closedir(d); if (cmp && n) qsort(v, (size_t)n, sizeof *v, (int (*)(const void *, const void *))cmp); *out = v; return n;
}

int fnmatch(const char *p, const char *s, int fl) {
    for (; *p; p++) {
        if (*p == '*') { while (*p == '*') p++; for (;; s++) { if (!fnmatch(p, s, fl)) return 0; if (!*s || ((fl & 1) && *s == '/')) return 1; } }
        if (!*s) return 1;
        if (*p == '?') { if ((fl & 1) && *s == '/') return 1; s++; continue; }
        if (*p == '[' && strchr(p + 2, ']')) { int no = p[1] == '!' || p[1] == '^', hit = 0; const char *q = p + 1 + no, *q0 = q; for (; *q && (*q != ']' || q == q0); q++) { if (q[1] == '-' && q[2] && q[2] != ']') { if (*s >= q[0] && *s <= q[2]) hit = 1; q += 2; } else if (*q == *s) hit = 1; } if (hit == no) return 1; p = q; s++; continue; }
        if (*p == '\\' && p[1] && !(fl & 2)) p++;
        if (*p != *s++) return 1;
    }
    return *s ? 1 : 0;
}
static int glob_add(glob_t *g, const char *s) { char **v = realloc(g->gl_pathv, (g->gl_pathc + 2) * sizeof *v); if (!v) return 1; g->gl_pathv = v; v[g->gl_pathc++] = _strdup(s); v[g->gl_pathc] = NULL; return 0; }
static void glob_in(const char *done, const char *rest, int fl, glob_t *g) {      /* done: a folder already matched, "" or ending in / */
    char part[1024], p[PMAX]; const char *e = strchr(rest, '/'); size_t l = e ? (size_t)(e - rest) : strlen(rest); DIR *d; struct dirent *x; DWORD a;
    if (l >= sizeof part) return;
    memcpy(part, rest, l); part[l] = 0;
    if (!strpbrk(part, "*?[")) {
        snprintf(p, sizeof p, "%s%s%s", done, part, e ? "/" : ""); if (e) { while (e[1] == '/') e++; if (e[1]) { glob_in(p, e + 1, fl, g); return; } }
        if (GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES) glob_add(g, p);
        return;
    }
    if (!(d = house_opendir(done[0] ? done : "."))) return;
    while ((x = house_readdir(d))) {
        if ((x->d_name[0] == '.' && part[0] != '.') || fnmatch(part, x->d_name, 0)) continue;
        snprintf(p, sizeof p, "%s%s", done, x->d_name); a = GetFileAttributesA(p);
        if (e) { if (a == INVALID_FILE_ATTRIBUTES || !(a & FILE_ATTRIBUTE_DIRECTORY)) continue; strncat(p, "/", sizeof p - strlen(p) - 1); if (e[1]) { glob_in(p, e + 1, fl, g); continue; } }
        else if ((fl & GLOB_MARK) && (a & FILE_ATTRIBUTE_DIRECTORY)) strncat(p, "/", sizeof p - strlen(p) - 1);
        glob_add(g, p);
    }
    house_closedir(d);
}
static int glob_cmp(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }
int glob(const char *pat, int fl, int (*err)(const char *, int), glob_t *g) {
    char b[PMAX]; size_t n0; (void)err; if (!(fl & GLOB_APPEND)) { g->gl_pathc = 0; g->gl_pathv = NULL; }
    n0 = g->gl_pathc; glob_in("", path_in(pat, b, sizeof b), fl, g);
    if (g->gl_pathc == n0) { if (fl & GLOB_NOCHECK) return glob_add(g, pat) ? GLOB_NOSPACE : 0; return GLOB_NOMATCH; }
    if (!(fl & GLOB_NOSORT)) qsort(g->gl_pathv + n0, g->gl_pathc - n0, sizeof *g->gl_pathv, glob_cmp);
    return 0;
}
void globfree(glob_t *g) { for (size_t i = 0; i < g->gl_pathc; i++) free(g->gl_pathv[i]); free(g->gl_pathv); g->gl_pathv = NULL; g->gl_pathc = 0; }

/* ---------------------------------------------------------------- starting programs */
static int isfile(const char *p) { DWORD a = GetFileAttributesA(p); return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY); }
static int on_path(const char *name, char *out, size_t n) {
    char *path = malloc(32768), *save = NULL; int ok = 0; if (!path) return 0; if (!GetEnvironmentVariableA("PATH", path, 32768)) path[0] = 0;
    for (char *d = strtok_s(path, ";", &save); d && !ok; d = strtok_s(NULL, ";", &save)) { snprintf(out, n, "%s\\%s.exe", d, name); if (isfile(out)) ok = 1; else { snprintf(out, n, "%s\\%s", d, name); ok = isfile(out); } }
    free(path); return ok;
}
static int find_sh(char *out, size_t n) {      /* sh on PATH, else the one of Git for Windows */
    char g[PMAX]; if (on_path("sh", out, n)) return 1;
    if (on_path("git", g, sizeof g)) for (int i = 0; i < 4; i++) { char *s = strrchr(g, '\\'); if (!s) break; *s = 0; snprintf(out, n, "%s\\usr\\bin\\sh.exe", g); if (isfile(out)) return 1; }
    snprintf(out, n, "C:\\msys64\\usr\\bin\\sh.exe"); if (isfile(out)) return 1;
    return 0;
}
/* sh started by a Windows program does not add its own folder to PATH, so a script would find no sed, tr or mkdir. Put that folder first on PATH for the
 * shell being started. Returns the PATH to put back after CreateProcess, or NULL when nothing was changed. */
static char *path_for_sh(const char *sh) {
    char dir[PMAX], *old, *both, *d, *e; size_t l; DWORD got;
    snprintf(dir, sizeof dir, "%s", sh); for (d = dir; *d; d++) if (*d == '/') *d = '\\';
    if (!(e = strrchr(dir, '\\'))) return NULL;
    *e = 0; l = strlen(dir);
    if (!(old = malloc(32768))) return NULL;
    got = GetEnvironmentVariableA("PATH", old, 32768); if (got >= 32768) { free(old); return NULL; } if (!got) old[0] = 0;
    for (d = old; *d; d = *e ? e + 1 : e) { if (!(e = strchr(d, ';'))) e = d + strlen(d); if (((size_t)(e - d) == l || ((size_t)(e - d) == l + 1 && d[l] == '\\')) && !_strnicmp(d, dir, l)) { free(old); return NULL; } }
    if (!(both = malloc(32768 + PMAX))) { free(old); return NULL; }
    snprintf(both, 32768 + PMAX, "%s;%s", dir, old); SetEnvironmentVariableA("PATH", both); free(both); return old;
}
static size_t quote(char *o, size_t n, size_t cap, const char *a) {
    size_t bs = 0; if (n + 4 >= cap) return cap; o[n++] = '"';
    for (; *a; a++) { if (n + bs * 2 + 6 >= cap) return cap; if (*a == '\\') { bs++; o[n++] = '\\'; continue; } if (*a == '"') { while (bs--) o[n++] = '\\'; o[n++] = '\\'; } bs = 0; o[n++] = *a; }
    while (bs--) o[n++] = '\\';
    o[n++] = '"'; o[n] = 0; return n;
}
static int resolve(const char *a0, int search, char *out, size_t n) {      /* 2 = a script for sh, 1 = a program, 0 = not found */
    char b[PMAX + 8]; const char *name = strrchr(a0, '/'); FILE *f; char m[2];
    if (!name && !strchr(a0, '\\') && search) { if (!strcmp(a0, "sh")) return find_sh(out, n); if (!on_path(a0, out, n)) return 0; }
    else if (!strcmp(a0, "/bin/sh") || !strcmp(a0, "/bin/bash") || !strcmp(a0, "/usr/bin/env")) { if (name[1] == 'e') return on_path("env", out, n); return find_sh(out, n); }
    else if (!strncmp(a0, "/usr/bin/", 9) || !strncmp(a0, "/bin/", 5)) { if (!on_path(name + 1, out, n)) return 0; }
    else { char t[PMAX]; size_t l; snprintf(b, sizeof b, "%s", path_in(a0, t, sizeof t)); l = strlen(b); if (!isfile(b)) { if (l > 3 && !strcmp(b + l - 3, ".+x")) strcpy(b + l - 3, ".exe"); else strcat(b, ".exe"); if (!isfile(b)) return 0; } snprintf(out, n, "%s", b); }
    if ((f = fopen(out, "rb"))) { size_t k = fread(m, 1, 2, f); fclose(f); if (k == 2 && m[0] == '#' && m[1] == '!') return 2; }
    return 1;
}
static struct kid { DWORD pid; HANDLE h, job, tie; int sig, used, reaped_st; } g_kid[KIDS];
static struct pty { int fd, over; HPCON pc; HANDLE in; DWORD kid; } g_pty[16]; static struct pty *g_ptynext;      /* fd: the master; g_ptynext: opened by forkpty(), waiting for the child's exec */
static struct pty *pty_of(int fd) { for (int i = 0; i < 16; i++) if (g_pty[i].pc && g_pty[i].fd == fd) return &g_pty[i]; return NULL; }
static DWORD WINAPI pty_close(LPVOID a) { ClosePseudoConsole((HPCON)a); return 0; }
static void pty_over(DWORD pid) { for (int i = 0; i < 16; i++) if (g_pty[i].pc && !g_pty[i].over && g_pty[i].kid == pid) { HANDLE t; g_pty[i].over = 1; if ((t = CreateThread(NULL, 0, pty_close, (LPVOID)g_pty[i].pc, 0, NULL))) CloseHandle(t); } }      /* the console sends its last output and then closes the pipe; in a thread, because it can wait for a reader */
static struct kid *kid_new(void) { for (int i = 0; i < KIDS; i++) if (!g_kid[i].used) { memset(&g_kid[i], 0, sizeof g_kid[i]); g_kid[i].used = 1; return &g_kid[i]; } return NULL; }
static struct kid *kid_of(DWORD pid) { for (int i = 0; i < KIDS; i++) if (g_kid[i].used && g_kid[i].pid == pid) return &g_kid[i]; return NULL; }
/* a program with this process's folder, environment and files 0..2 (or the handles given). group: it and everything it starts can be ended together */
static struct kid *start(const char *path, char *const av[], int search, int group, const HANDLE *std) {
    char *cmd = malloc(32768), exe[PMAX + 8], sh[PMAX], *keep = NULL; wchar_t *w = malloc(32768 * sizeof(wchar_t)), wexe[PMAX + 8]; size_t n = 0; struct kid *k = NULL; int kind = resolve(path, search, exe, sizeof exe);
    STARTUPINFOEXW sx; PROCESS_INFORMATION pi; HANDLE mine[3] = { NULL, NULL, NULL }; BOOL ok; struct pty *pt = std ? NULL : g_ptynext; union { LPPROC_THREAD_ATTRIBUTE_LIST l; char b[256]; ULONGLONG a; } at; SIZE_T asz = sizeof at;
    if (!cmd || !w || !kind) { errno = ENOENT; goto out; }
    if (kind == 2) { if (!find_sh(sh, sizeof sh)) { errno = ENOENT; goto out; } n = quote(cmd, n, 32768, "sh"); if (n < 32767) cmd[n++] = ' '; slashes(exe); n = quote(cmd, n, 32768, exe); }
    else n = quote(cmd, n, 32768, av[0] ? av[0] : path);
    for (int i = 1; av[0] && av[i] && n < 32760; i++) { cmd[n++] = ' '; n = quote(cmd, n, 32768, av[i]); }
    if (n >= 32760) { errno = E2BIG; goto out; }
    if (!MultiByteToWideChar(CP_UTF8, 0, kind == 2 ? sh : exe, -1, wexe, PMAX + 8) || !MultiByteToWideChar(CP_UTF8, 0, cmd, -1, w, 32768)) { errno = EINVAL; goto out; }
    if (!(k = kid_new())) { errno = EAGAIN; goto out; }
    memset(&sx, 0, sizeof sx); sx.StartupInfo.cb = sizeof sx.StartupInfo; sx.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    if (pt) {      /* on the pseudo console: its files 0..2 are the console's, not ours */
        sx.StartupInfo.cb = sizeof sx; sx.lpAttributeList = (LPPROC_THREAD_ATTRIBUTE_LIST)(void *)at.b; g_ptynext = NULL;
        ok = InitializeProcThreadAttributeList(sx.lpAttributeList, 1, 0, &asz) && UpdateProcThreadAttribute(sx.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE, (PVOID)pt->pc, sizeof pt->pc, NULL, NULL) && CreateProcessW(wexe, w, NULL, NULL, FALSE, CREATE_SUSPENDED | EXTENDED_STARTUPINFO_PRESENT, NULL, NULL, &sx.StartupInfo, &pi);
        if (ok) pt->kid = pi.dwProcessId;
        goto made;
    }
    if (kind == 2) keep = path_for_sh(sh); else if (!strcmp(path, "sh") || !strcmp(path, "/bin/sh") || !strcmp(path, "/bin/bash")) keep = path_for_sh(exe);
    for (int i = 0; i < 3; i++) { HANDLE h = std ? std[i] : (HANDLE)_get_osfhandle(i); if (h && h != INVALID_HANDLE_VALUE && h != (HANDLE)-2) DuplicateHandle(GetCurrentProcess(), h, GetCurrentProcess(), &mine[i], 0, TRUE, DUPLICATE_SAME_ACCESS); }
    sx.StartupInfo.hStdInput = mine[0]; sx.StartupInfo.hStdOutput = mine[1]; sx.StartupInfo.hStdError = mine[2];
    ok = CreateProcessW(wexe, w, NULL, NULL, TRUE, CREATE_SUSPENDED | (GetConsoleWindow() ? 0 : CREATE_NO_WINDOW), NULL, NULL, &sx.StartupInfo, &pi);
    for (int i = 0; i < 3; i++) if (mine[i]) CloseHandle(mine[i]);
made:
    if (keep) { DWORD err = GetLastError(); SetEnvironmentVariableA("PATH", keep); free(keep); SetLastError(err); }
    if (!ok) { k->used = 0; k = NULL; errno = GetLastError() == ERROR_BAD_EXE_FORMAT ? ENOEXEC : ENOENT; goto out; }
    if (group && (k->job = CreateJobObjectW(NULL, NULL))) AssignProcessToJobObject(k->job, pi.hProcess);
    ResumeThread(pi.hThread); CloseHandle(pi.hThread); k->pid = pi.dwProcessId; k->h = pi.hProcess;
out:
    free(cmd); free(w); return k;
}
static int code_status(const struct kid *k, DWORD c) {      /* a Linux wait status */
    if (k->sig) return k->sig & 0x7f;
    if (c == 0xC0000005u || c == 0xC00000FDu) return 11;
    if (c == 0xC0000094u) return 8;
    if (c == 0xC000013Au) return 2;
    if (c >= 0xC0000000u) return 6;
    return (int)(c & 0xff) << 8;
}
int house_waitpid(int pid, int *status, int options) {
    for (;;) {
        int any = 0;
        for (int i = 0; i < KIDS; i++) {
            struct kid *k = &g_kid[i]; DWORD c = 0, r; if (!k->used || (pid > 0 && k->pid != (DWORD)pid) || (pid < -1 && k->pid != (DWORD)-pid)) continue;
            any = 1; if (k->h) { r = WaitForSingleObject(k->h, pid > 0 && !(options & 1) ? INFINITE : 0); if (r != WAIT_OBJECT_0) continue; GetExitCodeProcess(k->h, &c); CloseHandle(k->h); if (status) *status = code_status(k, c); } else if (status) *status = k->reaped_st;
            if (k->job) CloseHandle(k->job);
            if (k->tie) CloseHandle(k->tie);
            pty_over(k->pid);
            k->used = 0; return (int)k->pid;
        }
        if (!any) { errno = ECHILD; return -1; }
        if (options & 1) return 0;
        Sleep(5);
    }
}

/* ---------------------------------------------------------------- signals and alarm */
typedef void (*sigfn)(int);
static int g_nlv;      /* how many fork() child branches are open */
static sigfn g_sig[32]; static HANDLE g_alarm, g_told; static ULONGLONG g_alarm_at;
typedef struct { int si_signo, si_errno, si_code, pad[28]; } sinfo;      /* the layout of win-compat/signal.h */
static void (*g_sig3[32])(int, sinfo *, void *);
static void sig_run(int s) { if (g_sig3[s]) { sinfo i; memset(&i, 0, sizeof i); i.si_signo = s; g_sig3[s](s, &i, NULL); } else if (g_sig[s] && g_sig[s] != SIG_DFL && g_sig[s] != SIG_IGN) g_sig[s](s); }
/* SIGTERM, SIGINT, SIGHUP, SIGUSR1 and SIGUSR2 between house programs: one that handles them waits on a named event per signal, and house_kill() sets it instead of ending the process */
#define NASK 5
static const int ASK[NASK] = { 15, 2, 1, 10, 12 };
static void ask_name(char *b, size_t n, DWORD pid, int s) { snprintf(b, n, "Local\\house-signal-%lu-%d", pid, s); }
static DWORD WINAPI ask_wait(LPVOID a) { HANDLE *h = a; for (;;) { DWORD r = WaitForMultipleObjects(NASK, h, FALSE, INFINITE); if (r >= NASK) return 0; int s = ASK[r]; if (g_sig3[s] || (g_sig[s] && g_sig[s] != SIG_DFL)) sig_run(s); else TerminateProcess(GetCurrentProcess(), 128u + (UINT)s); } }
static void listen_up(void) { static HANDLE h[NASK]; char b[64]; if (g_told) return; for (int i = 0; i < NASK; i++) { ask_name(b, sizeof b, GetCurrentProcessId(), ASK[i]); h[i] = CreateEventA(NULL, FALSE, FALSE, b); } g_told = CreateThread(NULL, 0, ask_wait, h, 0, NULL); }
static int ask(DWORD pid, int s) { char b[64]; HANDLE h; if (s != 15 && s != 2 && s != 1 && s != 10 && s != 12) return 0; ask_name(b, sizeof b, pid, s); if (!(h = OpenEventA(EVENT_MODIFY_STATE, FALSE, b))) return 0; SetEvent(h); CloseHandle(h); return 1; }
static void crt_sig(int s) { signal(s, crt_sig); sig_run(s); }
sigfn house_signal(int s, sigfn fn) {
    sigfn old; if (s < 1 || s > 31 || s == 9) { errno = EINVAL; return SIG_ERR; }
    if (g_nlv) return SIG_DFL;      /* the child branch of a fork: its handlers must not become the parent's */
    old = g_sig[s] ? g_sig[s] : SIG_DFL; g_sig[s] = fn; g_sig3[s] = NULL;
    if (s == SIGINT || s == SIGILL || s == SIGFPE || s == SIGSEGV || s == SIGTERM || s == 22) signal(s == 6 ? 22 : s, fn == SIG_DFL || fn == SIG_IGN ? fn : crt_sig);
    if ((s == 15 || s == 2 || s == 1 || s == 10 || s == 12) && fn != SIG_DFL) listen_up();
    return old;
}
int house_signal3(int s, void (*fn)(int, sinfo *, void *)) { if (house_signal(s, crt_sig) == SIG_ERR) return -1; if (!g_nlv) g_sig3[s] = fn; return 0; }
static VOID CALLBACK alarm_fire(PVOID a, BOOLEAN b) { (void)a; (void)b; g_alarm_at = 0; if (g_sig[14] == SIG_IGN) return; if (g_sig[14] && g_sig[14] != SIG_DFL) { sig_run(14); return; } TerminateProcess(GetCurrentProcess(), 128 + 14); }
static DWORD WINAPI kid_alarm(LPVOID a) { DWORD *v = a; HANDLE h = OpenProcess(SYNCHRONIZE | PROCESS_TERMINATE, FALSE, v[0]); struct kid *k; if (h) { if (WaitForSingleObject(h, v[1]) == WAIT_TIMEOUT) { if ((k = kid_of(v[0]))) k->sig = 14; TerminateProcess(h, 128 + 14); } CloseHandle(h); } free(v); return 0; }

/* ---------------------------------------------------------------- fork, exec, _exit */
struct house_jmp { jmp_buf jb; };
static struct level { struct house_jmp j; HANDLE fd[FDS]; char cwd[PMAX]; char **env; int nenv, group, tie, result; unsigned alarm_s; } *g_lv[4];
static BOOL (WINAPI *p_same)(HANDLE, HANDLE);
static HANDLE fdh(int fd) { HANDLE h; if (fd > 2 && fd >= FDS) return NULL; h = (HANDLE)_get_osfhandle(fd); return h == INVALID_HANDLE_VALUE || h == (HANDLE)-2 ? NULL : h; }
unsigned alarm(unsigned s) {
    unsigned left = 0; if (g_nlv) { g_lv[g_nlv - 1]->alarm_s = s; return 0; }
    if (g_alarm) { if (g_alarm_at > GetTickCount64()) left = (unsigned)((g_alarm_at - GetTickCount64() + 999) / 1000); (void)!DeleteTimerQueueTimer(NULL, g_alarm, NULL); g_alarm = NULL; g_alarm_at = 0; }
    if (s) { g_alarm_at = GetTickCount64() + s * 1000ull; CreateTimerQueueTimer(&g_alarm, NULL, alarm_fire, NULL, s * 1000, 0, WT_EXECUTEONLYONCE); }
    return left;
}
void house_fork_enter(void) {
    struct level *l; fflush(NULL); if (g_nlv) g_ptynext = NULL; if (g_nlv >= 4 || !(l = calloc(1, sizeof *l))) { fprintf(stderr, "house fork: too deep\n"); TerminateProcess(GetCurrentProcess(), 125); return; }
    if (!p_same) p_same = (BOOL(WINAPI *)(HANDLE, HANDLE))(void *)GetProcAddress(GetModuleHandleA("kernelbase.dll"), "CompareObjectHandles");
    for (int i = 0; i < FDS; i++) { HANDLE h = fdh(i); if (h) DuplicateHandle(GetCurrentProcess(), h, GetCurrentProcess(), &l->fd[i], 0, FALSE, DUPLICATE_SAME_ACCESS); }
    if (!_getcwd(l->cwd, PMAX)) l->cwd[0] = 0;
    while (_environ && _environ[l->nenv]) l->nenv++;
    l->env = calloc((size_t)l->nenv + 1, sizeof *l->env); for (int i = 0; i < l->nenv; i++) l->env[i] = _strdup(_environ[i]);
    g_lv[g_nlv++] = l;
}
struct house_jmp *house_fork_top(void) { return &g_lv[g_nlv - 1]->j; }
static void env_back(struct level *l) {
    char nm[1024];
    for (int again = 1; again;) { again = 0; for (int i = 0; _environ[i]; i++) { char *q = strchr(_environ[i] + 1, '='); size_t n = q ? (size_t)(q - _environ[i]) : 0; int j; if (!n || n >= sizeof nm - 1) continue; for (j = 0; j < l->nenv; j++) if (!strncmp(l->env[j], _environ[i], n + 1)) break; if (j == l->nenv) { memcpy(nm, _environ[i], n); nm[n] = 0; _putenv_s(nm, ""); again = 1; break; } } }
    for (int j = 0; j < l->nenv; j++) { int i; for (i = 0; _environ[i]; i++) if (!strcmp(_environ[i], l->env[j])) break; if (!_environ[i]) _putenv(l->env[j]); }
}
static __attribute__((noreturn)) void leave(int result) {      /* the child branch is over: put everything back, return from fork() again */
    struct level *l = g_lv[g_nlv - 1]; fflush(NULL);
    for (int i = 0; i < FDS; i++) {
        HANDLE h = fdh(i); if (!l->fd[i]) { if (h) _close(i); continue; }
        if (h && p_same && p_same(h, l->fd[i])) { CloseHandle(l->fd[i]); continue; }
        HANDLE inh; int t; DuplicateHandle(GetCurrentProcess(), l->fd[i], GetCurrentProcess(), &inh, 0, TRUE, DUPLICATE_SAME_ACCESS | DUPLICATE_CLOSE_SOURCE); t = _open_osfhandle((intptr_t)inh, _O_BINARY); if (t != i) { _dup2(t, i); _close(t); }
    }
    if (l->cwd[0]) (void)!_chdir(l->cwd);
    env_back(l); l->result = result; longjmp(l->j.jb, 1);
}
int house_fork_result(void) { struct level *l = g_lv[--g_nlv]; int r = l->result; for (int i = 0; i < l->nenv; i++) free(l->env[i]); free(l->env); free(l); return r; }
static int fake_pid(void) { static int n = 0x40000001; return n += 4; }
void __attribute__((noreturn)) house__exit(int c) {
    struct kid *k; if (!g_nlv) _exit(c);
    g_ptynext = NULL;
    if (!(k = kid_new())) leave(-1);
    k->pid = (DWORD)fake_pid(); k->reaped_st = (c & 0xff) << 8; leave((int)k->pid);
}
void __attribute__((noreturn)) house_exit(int c) { if (g_nlv) house__exit(c); exit(c); }
static int exec_any(const char *path, char *const av[], int search) {
    struct kid *k; DWORD c = 127; fflush(NULL);
    if (g_nlv) {
        struct level *l = g_lv[g_nlv - 1]; if (!(k = start(path, av, search, l->group, NULL))) return -1;
        if (l->tie && (k->tie = CreateJobObjectW(NULL, NULL))) { JOBOBJECT_EXTENDED_LIMIT_INFORMATION j; memset(&j, 0, sizeof j); j.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE | JOB_OBJECT_LIMIT_SILENT_BREAKAWAY_OK; SetInformationJobObject(k->tie, JobObjectExtendedLimitInformation, &j, sizeof j); AssignProcessToJobObject(k->tie, k->h); }      /* PR_SET_PDEATHSIG in the child branch: this process holds the only handle, so the program ends with it */
        if (l->alarm_s) { DWORD *v = malloc(2 * sizeof *v); if (v) { HANDLE t; v[0] = k->pid; v[1] = l->alarm_s * 1000; t = CreateThread(NULL, 0, kid_alarm, v, 0, NULL); if (t) CloseHandle(t); } }
        leave((int)k->pid);
    }
    if (!(k = start(path, av, search, 0, NULL))) return -1;      /* exec without fork: this process waits in the program's place */
    WaitForSingleObject(k->h, INFINITE); GetExitCodeProcess(k->h, &c); _exit((int)c);
}
int house_kill(int pid, int sig) {
    DWORD p = (DWORD)(pid < 0 ? -pid : pid); struct kid *k = kid_of(p); HANDLE h; DWORD c; int ok, self = p == GetCurrentProcessId();
    if (!pid) { errno = EPERM; return -1; }
    if (self && sig) { if (g_sig3[sig & 31] || (g_sig[sig & 31] && g_sig[sig & 31] != SIG_DFL)) sig_run(sig & 31); else TerminateProcess(GetCurrentProcess(), 128u + (UINT)sig); return 0; }
    if (k && !k->h) { errno = ESRCH; return sig ? -1 : 0; }
    h = k ? k->h : OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | (sig ? PROCESS_TERMINATE : 0), FALSE, p); if (!h) { errno = GetLastError() == ERROR_ACCESS_DENIED ? EPERM : ESRCH; return -1; }
    ok = GetExitCodeProcess(h, &c) && c == STILL_ACTIVE;
    if (!ok && !(pid < 0 && k && k->job)) { if (!k) CloseHandle(h); if (k && !sig) return 0; errno = ESRCH; return -1; }      /* an unreaped child still answers signal 0 */
    if (ok && k && (sig == 10 || sig == 12)) {      /* SIGUSR1 to a program just started: it may not have set its handler yet, and starting takes far longer here than on Linux */
        FILETIME c0, e, kt, u, now; for (;;) { if (ask(p, sig)) return 0; if (!GetProcessTimes(h, &c0, &e, &kt, &u) || WaitForSingleObject(h, 5) == WAIT_OBJECT_0) break; GetSystemTimeAsFileTime(&now); if (ft(now) - ft(c0) > 200) break; }
    }
    if (sig && ok && ask(p, sig)) { if (!k) CloseHandle(h); return 0; }
    if (sig) { if (k && ok) k->sig = sig; if (pid < 0 && k && k->job) TerminateJobObject(k->job, 128u + (UINT)sig); else TerminateProcess(h, 128u + (UINT)sig); }
    if (!k) CloseHandle(h);
    return 0;
}
int house_execv(const char *p, char *const av[]) { return exec_any(p, av, 0); }
int house_execvp(const char *p, char *const av[]) { return exec_any(p, av, 1); }
int house_execve(const char *p, char *const av[], char *const env[]) {
    if (env && env != _environ) { char nm[1024]; while (_environ[0]) { char *q = strchr(_environ[0] + 1, '='); size_t n = q ? (size_t)(q - _environ[0]) : 0; if (!n || n >= sizeof nm) break; memcpy(nm, _environ[0], n); nm[n] = 0; _putenv_s(nm, ""); } for (int i = 0; env[i]; i++) _putenv(env[i]); if (!getenv("SYSTEMROOT")) _putenv("SYSTEMROOT=C:\\Windows"); }
    return exec_any(p, av, 1);
}
int house_execl(int search, const char *p, const char *a0, ...) { char *av[128]; int n = 0; va_list v; av[n++] = (char *)a0; va_start(v, a0); while (n < 127 && av[n - 1]) av[n++] = va_arg(v, char *); va_end(v); av[n] = NULL; return exec_any(p, av, search); }
int house_setsid(void) { if (g_nlv) g_lv[g_nlv - 1]->group = 1; return (int)GetCurrentProcessId(); }
int house_setpgid(int pid, int pgid) { struct kid *k; (void)pgid; if (g_nlv && !pid) { g_lv[g_nlv - 1]->group = 1; return 0; } if (pid && (k = kid_of((DWORD)pid)) && k->h && !k->job && (k->job = CreateJobObjectW(NULL, NULL))) AssignProcessToJobObject(k->job, k->h); return 0; }
int house_system(const char *cmd) { char *av[] = { "sh", "-c", (char *)cmd, NULL }; struct kid *k; int st = 127 << 8; if (!cmd) return 1; fflush(NULL); if ((k = start("sh", av, 1, 0, NULL))) house_waitpid((int)k->pid, &st, 0); return st; }
static struct { FILE *f; int pid; } g_po[32];
FILE *house_popen(const char *cmd, const char *mode) {
    char *av[] = { "sh", "-c", (char *)cmd, NULL }; HANDLE r, w, std[3]; int rd = mode[0] == 'r', s, fd; struct kid *k; FILE *f; for (s = 0; s < 32 && g_po[s].f; s++) { } if (s == 32) { errno = EMFILE; return NULL; }
    fflush(NULL); if (!CreatePipe(&r, &w, NULL, 65536)) { errno = EMFILE; return NULL; }
    for (int i = 0; i < 3; i++) std[i] = (HANDLE)_get_osfhandle(i);
    std[rd ? 1 : 0] = rd ? w : r; k = start("sh", av, 1, 0, std); CloseHandle(rd ? w : r); if (!k) { CloseHandle(rd ? r : w); return NULL; }
    fd = _open_osfhandle((intptr_t)(rd ? r : w), _O_BINARY | _O_NOINHERIT | (rd ? _O_RDONLY : 0)); f = _fdopen(fd, rd ? "rb" : "wb"); g_po[s].f = f; g_po[s].pid = (int)k->pid; return f;
}
int house_pclose(FILE *f) { int st = -1; for (int i = 0; i < 32; i++) if (g_po[i].f == f) { fclose(f); g_po[i].f = NULL; house_waitpid(g_po[i].pid, &st, 0); return st; } errno = EINVAL; return -1; }

/* ---------------------------------------------------------------- text and time */
ssize_t getdelim(char **line, size_t *cap, int delim, FILE *f) {
    size_t n = 0; int c = EOF; if (!line || !cap) { errno = EINVAL; return -1; }
    while ((c = getc(f)) != EOF) { if (!*line || n + 2 > *cap) { size_t nc = *line && *cap ? *cap * 2 : 128; char *p = realloc(*line, nc); if (!p) return -1; *line = p; *cap = nc; } (*line)[n++] = (char)c; if (c == delim) break; }
    if (!n) return -1;
    (*line)[n] = 0; return (ssize_t)n;
}
ssize_t getline(char **line, size_t *cap, FILE *f) { return getdelim(line, cap, '\n', f); }
char *strcasestr(const char *h, const char *n) { size_t l = strlen(n); if (!l) return (char *)h; for (; *h; h++) if (!_strnicmp(h, n, l)) return (char *)h; return NULL; }
char *strsep(char **s, const char *d) { char *b = *s, *e; if (!b) return NULL; e = b + strcspn(b, d); if (*e) *e++ = 0; else e = NULL; *s = e; return b; }
char *strndup(const char *s, size_t n) { size_t l = strnlen(s, n); char *p = malloc(l + 1); if (p) { memcpy(p, s, l); p[l] = 0; } return p; }
char *stpcpy(char *d, const char *s) { size_t l = strlen(s); memcpy(d, s, l + 1); return d + l; }
void *memmem(const void *h, size_t hn, const void *n, size_t nn) { const char *p = h; if (!nn) return (void *)h; for (; hn >= nn; p++, hn--) if (*p == *(const char *)n && !memcmp(p, n, nn)) return (void *)p; return NULL; }
struct tm *house_gmtime_r(const time_t *t, struct tm *o) { return gmtime_s(o, t) ? NULL : o; }
time_t house_timegm(struct tm *tm) { return _mkgmtime(tm); }
static const char *num(const char *s, int max, int *v) { int n = 0; *v = 0; while (*s == ' ') s++; if (!isdigit((unsigned char)*s)) return NULL; while (n++ < max && isdigit((unsigned char)*s)) *v = *v * 10 + *s++ - '0'; return s; }
char *strptime(const char *s, const char *f, struct tm *tm) {      /* the numeric fields and %b */
    int v; for (; *f; f++) {
        if (*f == ' ') { while (*s == ' ') s++; continue; }
        if (*f != '%') { if (*s++ != *f) return NULL; continue; }
        switch (*++f) {
            case 'Y': if (!(s = num(s, 4, &v))) return NULL; tm->tm_year = v - 1900; break;
            case 'm': if (!(s = num(s, 2, &v))) return NULL; tm->tm_mon = v - 1; break;
            case 'd': case 'e': if (!(s = num(s, 2, &v))) return NULL; tm->tm_mday = v; break;
            case 'H': if (!(s = num(s, 2, &v))) return NULL; tm->tm_hour = v; break;
            case 'M': if (!(s = num(s, 2, &v))) return NULL; tm->tm_min = v; break;
            case 'S': if (!(s = num(s, 2, &v))) return NULL; tm->tm_sec = v; break;
            case 'F': if (!(s = strptime(s, "%Y-%m-%d", tm))) return NULL; break;
            case 'T': if (!(s = strptime(s, "%H:%M:%S", tm))) return NULL; break;
            case 'b': { static const char M[] = "JanFebMarAprMayJunJulAugSepOctNovDec"; int i; for (i = 0; i < 12; i++) if (!_strnicmp(s, M + i * 3, 3)) break; if (i == 12) return NULL; tm->tm_mon = i; s += 3; break; }
            case '%': if (*s++ != '%') return NULL; break;
            default: errno = ENOSYS; return NULL;
        }
    }
    return (char *)s;
}
long sysconf(int name) { SYSTEM_INFO si; GetSystemInfo(&si); if (name == 84 || name == 83) return (long)si.dwNumberOfProcessors; if (name == 30) return (long)si.dwPageSize; if (name == 2) return 100; errno = EINVAL; return -1; }

/* ---------------------------------------------------------------- stat, access, priorities */
struct khtpm_stat { unsigned st_dev; unsigned short st_ino, st_mode; short st_nlink, st_uid, st_gid; unsigned st_rdev; __int64 st_size; __time64_t st_atime, st_mtime, st_ctime; struct timespec st_mtim; };      /* the layout of win-compat/sys/stat.h */
int khtpm_stat(const char *path, struct khtpm_stat *out); int khtpm_fstat(int fd, struct khtpm_stat *out);
static int runs(const char *p) {      /* what Linux marks with an x bit: a built op, a program, a script */
    size_t l = strlen(p); FILE *f; char m[2] = ""; if (l > 3 && (!strcmp(p + l - 3, ".+x") || !strcmp(p + l - 3, "+x") || !strcmp(p + l - 3, ".sh"))) return 1; if (l > 4 && !_stricmp(p + l - 4, ".exe")) return 1;
    if ((f = fopen(p, "rb"))) { size_t k = fread(m, 1, 2, f); fclose(f); return k == 2 && ((m[0] == '#' && m[1] == '!') || (m[0] == 'M' && m[1] == 'Z')); } return 0;
}
int house_stat(const char *p, struct khtpm_stat *s) {
    char b[PMAX]; WIN32_FILE_ATTRIBUTE_DATA d; size_t l; if (!p || !*p) { errno = ENOENT; return -1; }
    if (is_proc(p)) return proc_stat(p, s);
    p = path_in(p, b, sizeof b); l = strlen(p); if (l > 1 && !(l == 3 && p[1] == ':') && (p[l - 1] == '/' || p[l - 1] == '\\')) { if (p != b) snprintf(b, sizeof b, "%s", p); while (l > 1 && !(l == 3 && b[1] == ':') && (b[l - 1] == '/' || b[l - 1] == '\\')) b[--l] = 0; p = b; }
    if (khtpm_stat(p, s)) return -1;
    s->st_uid = s->st_gid = 1000;      /* what getuid() says */
    if (GetFileAttributesExA(p, GetFileExInfoStandard, &d)) { ULONGLONG t = ((ULONGLONG)d.ftLastWriteTime.dwHighDateTime << 32 | d.ftLastWriteTime.dwLowDateTime) - 116444736000000000ull; s->st_mtim.tv_sec = s->st_mtime = (time_t)(t / 10000000); s->st_mtim.tv_nsec = (long)(t % 10000000) * 100; }
    if ((s->st_mode & _S_IFMT) == _S_IFREG) { s->st_mode &= (unsigned short)~0111; if (s->st_size > 1 && runs(p)) s->st_mode |= 0111; }
    return 0;
}
int house_lstat(const char *p, struct khtpm_stat *s) { char b[PMAX]; if (house_stat(p, s) && GetFileAttributesA(path_in(p, b, sizeof b)) == INVALID_FILE_ATTRIBUTES) return -1; if (!is_proc(p) && link_tag(path_in(p, b, sizeof b))) s->st_mode = (unsigned short)0120777; return 0; }      /* a delete that walks folders must see a link as a link */
int house_access(const char *p, int mode) { char b[PMAX]; if (is_proc(p)) { struct khtpm_stat s; return proc_stat(p, &s); } p = path_in(p, b, sizeof b); if (_access(p, mode & 6)) return -1; if ((mode & 1) && !(GetFileAttributesA(p) & FILE_ATTRIBUTE_DIRECTORY) && !runs(p)) { errno = EACCES; return -1; } return 0; }
int setpriority(int which, int who, int pr) { HANDLE h = who ? OpenProcess(PROCESS_SET_INFORMATION, FALSE, (DWORD)who) : GetCurrentProcess(); BOOL ok; (void)which; if (!h) { errno = ESRCH; return -1; } ok = SetPriorityClass(h, pr >= 15 ? IDLE_PRIORITY_CLASS : pr > 0 ? BELOW_NORMAL_PRIORITY_CLASS : NORMAL_PRIORITY_CLASS); if (who) CloseHandle(h); return ok ? 0 : -1; }
int getpriority(int which, int who) { HANDLE h = who ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, (DWORD)who) : GetCurrentProcess(); DWORD c; (void)which; if (!h) { errno = ESRCH; return -1; } c = GetPriorityClass(h); if (who) CloseHandle(h); return c == IDLE_PRIORITY_CLASS ? 19 : c == BELOW_NORMAL_PRIORITY_CLASS ? 10 : 0; }
struct house_rusage { struct timeval u, s; long maxrss; };
int getrusage(int who, struct house_rusage *r) { FILETIME c, e, k, u; ULONGLONG a, b; memset(r, 0, sizeof *r); if (who) return 0; if (!GetProcessTimes(GetCurrentProcess(), &c, &e, &k, &u)) return -1; a = ((ULONGLONG)u.dwHighDateTime << 32 | u.dwLowDateTime) / 10; b = ((ULONGLONG)k.dwHighDateTime << 32 | k.dwLowDateTime) / 10; r->u.tv_sec = (long)(a / 1000000); r->u.tv_usec = (long)(a % 1000000); r->s.tv_sec = (long)(b / 1000000); r->s.tv_usec = (long)(b % 1000000); return 0; }

/* ---------------------------------------------------------------- sockets: file numbers SK0 .. SK0+SKN-1 */
#define SK0 1000
#define SKN 512
static SOCKET g_sk[SKN]; static char g_skused[SKN], g_nb[SK0];      /* g_nb: a pipe set to O_NONBLOCK */
static int sk_err(void) { int e = WSAGetLastError(); errno = e == WSAEWOULDBLOCK || e == WSAETIMEDOUT ? EAGAIN : e == WSAECONNREFUSED ? ECONNREFUSED : e == WSAEADDRINUSE ? EADDRINUSE : e == WSAECONNRESET || e == WSAECONNABORTED ? ECONNRESET : e == WSAENOTCONN ? ENOTCONN : e == WSAESHUTDOWN ? EPIPE : e == WSAEINPROGRESS ? EINPROGRESS : e == WSAEISCONN ? EISCONN : e == WSAEACCES ? EACCES : e == WSAENOTSOCK ? ENOTSOCK : EIO; return -1; }
static void sk_up(void) { static int up; WSADATA d; if (!up) { up = 1; WSAStartup(0x0202, &d); } }
static SOCKET sk(int fd) { return fd >= SK0 && fd < SK0 + SKN && g_skused[fd - SK0] ? g_sk[fd - SK0] : INVALID_SOCKET; }
static int sk_new(SOCKET s) { if (s == INVALID_SOCKET) return sk_err(); for (int i = 0; i < SKN; i++) if (!g_skused[i]) { g_skused[i] = 1; g_sk[i] = s; return SK0 + i; } closesocket(s); errno = EMFILE; return -1; }
int hs_socket(int f, int t, int p) { SOCKET s; int fd; sk_up(); s = WSASocketW(f, t & 0xf, p, NULL, 0, WSA_FLAG_OVERLAPPED | WSA_FLAG_NO_HANDLE_INHERIT); fd = sk_new(s); if (fd >= 0 && (t & 0x800)) { u_long on = 1; ioctlsocket(s, FIONBIO, &on); } return fd; }
int hs_connect(int s, const struct sockaddr *a, int n) { if (!connect(sk(s), a, n)) return 0; if (WSAGetLastError() == WSAEWOULDBLOCK) { errno = EINPROGRESS; return -1; } return sk_err(); }
int hs_bind(int s, const struct sockaddr *a, int n) { return bind(sk(s), a, n) ? sk_err() : 0; }
int hs_listen(int s, int n) { return listen(sk(s), n) ? sk_err() : 0; }
int hs_accept(int s, struct sockaddr *a, int *n) { return sk_new(accept(sk(s), a, n)); }
ssize_t hs_send(int s, const void *b, size_t n, int fl) { int r = send(sk(s), b, n > 1 << 30 ? 1 << 30 : (int)n, fl); return r < 0 ? sk_err() : r; }
ssize_t hs_recv(int s, void *b, size_t n, int fl) { int r = recv(sk(s), b, n > 1 << 30 ? 1 << 30 : (int)n, fl); return r < 0 ? sk_err() : r; }
ssize_t hs_sendto(int s, const void *b, size_t n, int fl, const struct sockaddr *a, int al) { int r = sendto(sk(s), b, (int)n, fl, a, al); return r < 0 ? sk_err() : r; }
ssize_t hs_recvfrom(int s, void *b, size_t n, int fl, struct sockaddr *a, int *al) { int r = recvfrom(sk(s), b, (int)n, fl, a, al); return r < 0 ? sk_err() : r; }
int hs_setsockopt(int s, int l, int o, const void *v, int n) {
    DWORD ms; if (l == SOL_SOCKET && (o == SO_RCVTIMEO || o == SO_SNDTIMEO) && n == (int)sizeof(struct timeval)) { const struct timeval *t = v; ms = (DWORD)(t->tv_sec * 1000 + t->tv_usec / 1000); v = &ms; n = sizeof ms; }
    if (l == SOL_SOCKET && o == SO_REUSEADDR) return 0;      /* Windows already lets a server restart on its port; its own SO_REUSEADDR would let two servers share one */
    return setsockopt(sk(s), l, o, v, n) ? sk_err() : 0;
}
int hs_getsockopt(int s, int l, int o, void *v, int *n) { return getsockopt(sk(s), l, o, v, n) ? sk_err() : 0; }
int hs_shutdown(int s, int how) { return shutdown(sk(s), how) ? sk_err() : 0; }
int hs_getsockname(int s, struct sockaddr *a, int *n) { return getsockname(sk(s), a, n) ? sk_err() : 0; }
int hs_getaddrinfo(const char *h, const char *p, const struct addrinfo *hint, struct addrinfo **o) { sk_up(); return getaddrinfo(h, p, hint, o); }
void hs_freeaddrinfo(struct addrinfo *a) { freeaddrinfo(a); }
int hs_getnameinfo(const struct sockaddr *a, int n, char *h, size_t hn, char *s, size_t sn, int fl) { sk_up(); return getnameinfo(a, n, h, (DWORD)hn, s, (DWORD)sn, fl); }
const char *hs_gai_strerror(int e) { static char b[64]; snprintf(b, sizeof b, "name lookup error %d", e); return b; }
int hs_pton(int f, const char *s, void *d) { sk_up(); return inet_pton(f, s, d); }
const char *hs_ntop(int f, const void *s, char *d, int n) { sk_up(); return inet_ntop(f, s, d, (size_t)n); }
unsigned hs_inet_addr(const char *s) { sk_up(); return inet_addr(s); }
char *hs_ntoa(struct in_addr a) { sk_up(); return inet_ntoa(a); }
/* bytes waiting in a pipe; -1 = the other end is closed; -2 = not a pipe */
static long pipe_has(int fd) { HANDLE h = (HANDLE)_get_osfhandle(fd); DWORD n = 0; if (h == INVALID_HANDLE_VALUE || h == (HANDLE)-2 || GetFileType(h) != FILE_TYPE_PIPE) return -2; if (PeekNamedPipe(h, NULL, 0, NULL, &n, NULL)) return (long)n; return GetLastError() == ERROR_BROKEN_PIPE ? -1 : -2; }
ssize_t house_read(int fd, void *b, size_t n) {
    struct pty *pt = fd >= SK0 ? NULL : pty_of(fd); if (fd >= SK0) return hs_recv(fd, b, n, 0);
    if (pt && pt->over) for (int i = 0; i < 400 && pipe_has(fd) == 0; i++) Sleep(5);      /* the program ended: its last output is still on the way */
    if (fd >= 0 && g_nb[fd] && pipe_has(fd) == 0) { errno = EAGAIN; return -1; } return _read(fd, b, n > 1 << 30 ? 1u << 30 : (unsigned)n); }
ssize_t house_write(int fd, const void *b, size_t n) { int r; if (fd >= SK0) return hs_send(fd, b, n, 0); if (pty_of(fd)) { DWORD k; if (WriteFile(pty_of(fd)->in, b, (DWORD)n, &k, NULL)) return (ssize_t)k; errno = EIO; return -1; } r = _write(fd, b, n > 1 << 30 ? 1u << 30 : (unsigned)n); if (r < 0 && errno == EINVAL && pipe_has(fd) != -2) errno = EPIPE; return r; }
int house_close(int fd) { struct pty *pt = fd >= SK0 ? NULL : pty_of(fd); if (pt) { CloseHandle(pt->in); if (!pt->over) { pt->over = 1; HANDLE t = CreateThread(NULL, 0, pty_close, (LPVOID)pt->pc, 0, NULL); if (t) CloseHandle(t); } pt->pc = NULL; } if (fd >= SK0) { SOCKET s = sk(fd); if (s == INVALID_SOCKET) { errno = EBADF; return -1; } g_skused[fd - SK0] = 0; return closesocket(s) ? sk_err() : 0; } if (fd >= 0 && fd < SK0) g_nb[fd] = 0; if (fd >= 0 && fd < 2048) g_pfd[fd] = 0; return _close(fd); }
int flock(int fd, int operation);
int house_fcntl(int fd, int cmd, ...) {
    va_list v; int a; va_start(v, cmd); if (cmd >= 5 && cmd <= 7) { struct flk { short type, whence; long long start, len; int pid; } *k = va_arg(v, struct flk *); int r; va_end(v);      /* record locks: only the whole file, which is how the house uses them */
        if (k->start || k->len || k->whence) { errno = EINVAL; return -1; }
        r = flock(fd, k->type == 2 ? 8 : (k->type ? 2 : 1) | (cmd == 7 ? 0 : 4)); if (cmd != 5) { if (r && errno == EWOULDBLOCK) errno = EAGAIN; return r; }
        if (r) k->type = 1; else { flock(fd, 8); k->type = 2; } return 0; }
    a = va_arg(v, int); va_end(v);
    if (cmd == 4) { u_long on = (a & 0x8000000) != 0; if (fd >= SK0) return ioctlsocket(sk(fd), FIONBIO, &on) ? sk_err() : 0; if (fd >= 0) g_nb[fd] = (char)on; return 0; }
    if (cmd == 3) return fd < SK0 && fd >= 0 && g_nb[fd] ? 0x8000000 : 0;
    if (cmd == 2 && fd >= 0 && fd < SK0) SetHandleInformation((HANDLE)_get_osfhandle(fd), HANDLE_FLAG_INHERIT, a & 1 ? 0 : HANDLE_FLAG_INHERIT);
    return 0;
}
/* ---------------------------------------------------------------- terminals: a pseudo console (Windows 10 1809 or newer) behind forkpty() */
struct winsz { unsigned short row, col, xp, yp; };
int house_pty_open(int *master, const struct winsz *w) {
    HANDLE ir, iw, or, ow; COORD c; struct pty *p = NULL; for (int i = 0; i < 16 && !p; i++) if (!g_pty[i].pc) p = &g_pty[i];
    if (!p) { errno = EAGAIN; return -1; }
    c.X = (SHORT)(w && w->col ? w->col : 80); c.Y = (SHORT)(w && w->row ? w->row : 24);
    if (!CreatePipe(&ir, &iw, NULL, 65536)) { errno = EMFILE; return -1; }
    if (!CreatePipe(&or, &ow, NULL, 65536)) { CloseHandle(ir); CloseHandle(iw); errno = EMFILE; return -1; }
    memset(p, 0, sizeof *p); if (CreatePseudoConsole(c, ir, ow, 0, &p->pc) != S_OK) { p->pc = NULL; CloseHandle(iw); CloseHandle(or); }
    CloseHandle(ir); CloseHandle(ow); if (!p->pc) { errno = ENOSYS; return -1; }
    p->in = iw; p->fd = *master = _open_osfhandle((intptr_t)or, _O_BINARY | _O_NOINHERIT | _O_RDONLY); g_ptynext = p; return 0;
}
int house_ioctl(int fd, unsigned long what, void *arg) {
    struct winsz *w = arg; struct pty *p = pty_of(fd); COORD c; CONSOLE_SCREEN_BUFFER_INFO i; HANDLE h = fdh(fd);
    if (what == 0x5414 && p && !p->over) { c.X = (SHORT)w->col; c.Y = (SHORT)w->row; if (ResizePseudoConsole(p->pc, c) == S_OK) return 0; errno = EINVAL; return -1; }
    if (what == 0x5413 && h) { if (!GetConsoleScreenBufferInfo(h, &i)) { HANDLE o = CreateFileA("CONOUT$", GENERIC_READ | GENERIC_WRITE, 3, NULL, OPEN_EXISTING, 0, NULL); BOOL ok = _isatty(fd) && o != INVALID_HANDLE_VALUE && GetConsoleScreenBufferInfo(o, &i); if (o != INVALID_HANDLE_VALUE) CloseHandle(o); if (!ok) { errno = ENOTTY; return -1; } } memset(w, 0, sizeof *w); w->col = (unsigned short)(i.srWindow.Right - i.srWindow.Left + 1); w->row = (unsigned short)(i.srWindow.Bottom - i.srWindow.Top + 1); return 0; }
    errno = ENOTTY; return -1;
}
struct tios { unsigned i, o, c, l; unsigned char cc[32]; };
int tcgetattr(int fd, struct tios *t) { DWORD m; HANDLE h = fdh(fd); if (!h || !GetConsoleMode(h, &m)) { errno = ENOTTY; return -1; } memset(t, 0, sizeof *t); t->i = 0400 | 02000; t->o = 1; t->c = 060; t->l = (m & ENABLE_LINE_INPUT ? 2u : 0) | (m & ENABLE_ECHO_INPUT ? 010u : 0) | (m & ENABLE_PROCESSED_INPUT ? 1u : 0); t->cc[6] = 1; return 0; }
int tcsetattr(int fd, int when, const struct tios *t) {
    DWORD m; HANDLE h = fdh(fd); (void)when; if (!h || !GetConsoleMode(h, &m)) { errno = ENOTTY; return -1; }
    m &= ~(DWORD)(ENABLE_LINE_INPUT | ENABLE_ECHO_INPUT | ENABLE_PROCESSED_INPUT | ENABLE_VIRTUAL_TERMINAL_INPUT); if (t->l & 2) m |= ENABLE_LINE_INPUT | (t->l & 010 ? ENABLE_ECHO_INPUT : 0); else m |= ENABLE_VIRTUAL_TERMINAL_INPUT;      /* raw: arrow keys arrive as escape sequences */
    if (t->l & 1) m |= ENABLE_PROCESSED_INPUT;
    if (!SetConsoleMode(h, m)) { errno = EINVAL; return -1; }
    return 0;
}
struct pollfd_h { int fd; short events, revents; };      /* the layout of win-compat/poll.h: IN 1, OUT 4, ERR 8, HUP 16, NVAL 32 */
static short ready1(int fd, short ev) {
    if (fd >= SK0) { WSAPOLLFD p; short r = 0; p.fd = sk(fd); if (p.fd == INVALID_SOCKET) return 32; p.events = (short)((ev & 1 ? POLLRDNORM : 0) | (ev & 4 ? POLLWRNORM : 0)); p.revents = 0; if (WSAPoll(&p, 1, 0) <= 0) return 0; if (p.revents & POLLRDNORM) r |= 1; if (p.revents & POLLWRNORM) r |= 4; if (p.revents & POLLHUP) r |= (short)(16 | (ev & 1)); if (p.revents & POLLERR) r |= 8; return r; }
    long n = pipe_has(fd); if (n > 0) return (short)(ev & 5); if (n == 0) return (short)(ev & 4); if (n == -1) return 16;
    HANDLE h = (HANDLE)_get_osfhandle(fd); if (h == INVALID_HANDLE_VALUE) return 32;
    if (GetFileType(h) == FILE_TYPE_CHAR) { DWORD m, c = 0; if (GetConsoleMode(h, &m) && (ev & 1)) return (short)((GetNumberOfConsoleInputEvents(h, &c) && c ? 1 : 0) | (ev & 4)); }
    return (short)(ev & 5);
}
int house_poll(struct pollfd_h *p, unsigned long n, int ms) {
    ULONGLONG t0 = GetTickCount64(); for (int turn = 0;; turn++) {
        int k = 0; for (unsigned long i = 0; i < n; i++) { p[i].revents = p[i].fd < 0 ? 0 : ready1(p[i].fd, p[i].events); if (p[i].revents) k++; }
        ULONGLONG gone = GetTickCount64() - t0; if (k || (ms >= 0 && gone >= (ULONGLONG)ms)) return k;
        DWORD z = turn < 40 ? 2 : 15; if (ms >= 0 && (ULONGLONG)ms - gone < z) z = (DWORD)((ULONGLONG)ms - gone); Sleep(z ? z : 1);
    }
}
#define HBIT(s, i) ((s) && ((s)[(i) / 8] >> ((i) % 8) & 1))
int house_select(int n, unsigned char *r, unsigned char *w, unsigned char *e, struct timeval *tv) {      /* an unknown number, such as the shim's X connection, is never ready: the call then only waits */
    ULONGLONG t0 = GetTickCount64(); long ms = tv ? (long)(tv->tv_sec * 1000 + (tv->tv_usec + 999) / 1000) : -1; unsigned char ro[256] = { 0 }, wo[256] = { 0 }; if (n > 2048) n = 2048;
    for (int turn = 0;; turn++) {
        int k = 0, live = 0; for (int i = 0; i < n; i++) { int a = HBIT(r, i), b = HBIT(w, i); short v; if (!a && !b) continue; v = ready1(i, (short)(a | b << 2)); if (v == 32) continue; live++; if (a && (v & 25)) { ro[i / 8] |= (unsigned char)(1u << (i % 8)); k++; } if (b && (v & 12)) { wo[i / 8] |= (unsigned char)(1u << (i % 8)); k++; } }
        ULONGLONG gone = GetTickCount64() - t0; if (k || (ms >= 0 && gone >= (ULONGLONG)ms) || (ms < 0 && !live)) { if (r) memcpy(r, ro, 256); if (w) memcpy(w, wo, 256); if (e) memset(e, 0, 256); return k; }
        DWORD z = !live ? (DWORD)((ULONGLONG)ms - gone) : turn < 40 ? 2 : 15; if (ms >= 0 && (ULONGLONG)ms - gone < z) z = (DWORD)((ULONGLONG)ms - gone); Sleep(z ? z : 1);
    }
}

/* ---------------------------------------------------------------- inotify: one waiting thread per watched folder, events come through a pipe */
struct watch { int wfd, wd; HANDLE dir, ready; unsigned mask; char only[256]; };
static struct { int r, w; } g_in[16]; static int g_nin, g_wd; static CRITICAL_SECTION g_incs;
static DWORD WINAPI watch_run(LPVOID a) {
    struct watch *w = a; DWORD *buf = malloc(65536), n; OVERLAPPED ov;
    memset(&ov, 0, sizeof ov); ov.hEvent = CreateEventA(NULL, FALSE, FALSE, NULL);
    while (buf && ReadDirectoryChangesW(w->dir, buf, 65536, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME | FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_SIZE, NULL, &ov, NULL)) {
        if (w->ready) { SetEvent(w->ready); w->ready = NULL; }      /* Windows records changes from the first request on: only now may inotify_add_watch return */
        if (!GetOverlappedResult(w->dir, &ov, &n, TRUE)) break;
        FILE_NOTIFY_INFORMATION *f = (void *)buf; if (!n) { unsigned ev[4] = { (unsigned)w->wd, 0x4000, 0, 0 }; if (_write(w->wfd, ev, 16) < 0) break; continue; }
        for (;; f = (void *)((char *)f + f->NextEntryOffset)) {
            struct { unsigned wd, mask, cookie, len; char name[1024]; } ev; unsigned m = f->Action == FILE_ACTION_ADDED ? 0x100 : f->Action == FILE_ACTION_REMOVED ? 0x200 : f->Action == FILE_ACTION_MODIFIED ? 0xA : f->Action == FILE_ACTION_RENAMED_OLD_NAME ? 0x40 : 0x80; int l;
            memset(&ev, 0, sizeof ev); l = WideCharToMultiByte(CP_UTF8, 0, f->FileName, (int)(f->FileNameLength / 2), ev.name, 1000, NULL, NULL); m &= w->mask;
            if (m && (!w->only[0] || !_stricmp(w->only, ev.name))) { ev.wd = (unsigned)w->wd; ev.mask = m; ev.len = w->only[0] ? 0 : ((unsigned)l + 16) & ~15u; EnterCriticalSection(&g_incs); l = _write(w->wfd, &ev, 16 + ev.len); LeaveCriticalSection(&g_incs); if (l < 0) goto out; }
            if (!f->NextEntryOffset) break;
        }
    }
out:
    if (w->ready) SetEvent(w->ready);
    CloseHandle(ov.hEvent); free(buf); CloseHandle(w->dir); free(w); return 0;
}
int inotify_init1(int fl) { int p[2]; if (!g_nin) InitializeCriticalSection(&g_incs); if (g_nin >= 16 || _pipe(p, 1 << 18, _O_BINARY | _O_NOINHERIT)) { errno = EMFILE; return -1; } g_in[g_nin].r = p[0]; g_in[g_nin++].w = p[1]; g_nb[p[0]] = (fl & 0x800) != 0; return p[0]; }
int inotify_add_watch(int fd, const char *path, unsigned mask) {
    char b[PMAX], d[PMAX]; struct watch *w; DWORD a; HANDLE t; HANDLE up; int i; for (i = 0; i < g_nin && g_in[i].r != fd; i++) { } if (i == g_nin) { errno = EBADF; return -1; }
    snprintf(d, sizeof d, "%s", path_in(path, b, sizeof b)); if ((a = GetFileAttributesA(d)) == INVALID_FILE_ATTRIBUTES) { errno = ENOENT; return -1; }
    if (!(w = calloc(1, sizeof *w))) return -1;
    if (!(a & FILE_ATTRIBUTE_DIRECTORY)) { char *s; slashes(d); s = strrchr(d, '/'); snprintf(w->only, sizeof w->only, "%s", s ? s + 1 : d); if (s) *s = 0; else strcpy(d, "."); }
    w->dir = CreateFileA(d, FILE_LIST_DIRECTORY, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, NULL); if (w->dir == INVALID_HANDLE_VALUE) { free(w); errno = EACCES; return -1; }
    w->wfd = g_in[i].w; w->wd = ++g_wd; w->mask = mask; i = w->wd; up = w->ready = CreateEventA(NULL, FALSE, FALSE, NULL); if (!(t = CreateThread(NULL, 0, watch_run, w, 0, NULL))) { CloseHandle(up); CloseHandle(w->dir); free(w); errno = EAGAIN; return -1; }
    WaitForSingleObject(up, INFINITE); CloseHandle(up); CloseHandle(t); return i;
}
int inotify_rm_watch(int fd, int wd) { (void)fd; (void)wd; return 0; }      /* the watch ends with the program */

/* ---------------------------------------------------------------- the other calls that take a path */
int house_rename(const char *a, const char *b) {
    char x[PMAX], y[PMAX]; a = path_in(a, x, sizeof x); b = path_in(b, y, sizeof y);
    for (int i = 0;; i++) { DWORD e; if (MoveFileExA(a, b, MOVEFILE_REPLACE_EXISTING)) return 0; e = GetLastError(); if ((e == ERROR_ACCESS_DENIED || e == ERROR_SHARING_VIOLATION) && i < 20 && GetFileAttributesA(a) != INVALID_FILE_ATTRIBUTES) { Sleep(5); continue; } errno = e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND ? ENOENT : EACCES; return -1; }      /* a reader that has the target open holds it for a moment; Linux does not care */
}
int house_mkdir(const char *p) { char b[PMAX]; return _mkdir(path_in(p, b, sizeof b)); }
int house_rmdir(const char *p) { char b[PMAX]; return _rmdir(path_in(p, b, sizeof b)); }
int house_chdir(const char *p) { char b[PMAX]; return _chdir(path_in(p, b, sizeof b)); }
int house_chmod(const char *p, int m) { char b[PMAX]; return _chmod(path_in(p, b, sizeof b), m & 0200 ? _S_IREAD | _S_IWRITE : _S_IREAD); }
int house_remove(const char *p) { char b[PMAX]; DWORD a; p = path_in(p, b, sizeof b); a = GetFileAttributesA(p); return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) ? _rmdir(p) : house_unlink(p); }

/* ---------------------------------------------------------------- /proc: the process list
 * One call to the system gives every process with its times, so a scan of /proc costs one snapshot (kept 100 ms) and one small pipe per file read. Names follow Linux: comm is the program
 * without ".exe" (a house program in a +x folder keeps its Linux name, x.+x), at most 15 letters; cmdline has NUL between arguments and / in paths; a process of another user has uid 0 and,
 * as on Linux, no readable exe or cwd. There are no process groups, so pgrp is the pid itself, and the state is always S. */
typedef struct { USHORT len, max; WCHAR *text; } UStr;
struct sysproc { ULONG next, threads; LARGE_INTEGER priv; ULONG hard, high; ULONGLONG cycles; LARGE_INTEGER create, user, kernel; UStr name; LONG prio; HANDLE pid, ppid; ULONG handles, session; ULONG_PTR key; SIZE_T peakvirt, virt; ULONG faults; SIZE_T peakws, ws; };
typedef LONG (WINAPI *QSys)(int, PVOID, ULONG, PULONG); typedef LONG (WINAPI *QProc)(HANDLE, int, PVOID, ULONG, PULONG);
static QSys q_sys; static QProc q_proc; static BYTE *g_snap; static ULONG g_snapcap; static ULONGLONG g_snapt;
static void nt_up(void) { HMODULE m; FARPROC a; if (q_sys) return; m = GetModuleHandleA("ntdll.dll"); a = GetProcAddress(m, "NtQueryInformationProcess"); memcpy(&q_proc, &a, sizeof q_proc); a = GetProcAddress(m, "NtQuerySystemInformation"); memcpy(&q_sys, &a, sizeof q_sys); }
static struct sysproc *snap(int fresh) {
    ULONG need = 0; LONG rc; nt_up(); if (g_snap && !fresh && GetTickCount64() - g_snapt < 100) return (struct sysproc *)g_snap;
    for (int i = 0; i < 6; i++) {
        if (!g_snap && !(g_snap = malloc(g_snapcap = g_snapcap ? g_snapcap : 1u << 20))) return NULL;
        rc = q_sys(5, g_snap, g_snapcap, &need); if (rc >= 0) { g_snapt = GetTickCount64(); return (struct sysproc *)g_snap; }
        free(g_snap); g_snap = NULL; g_snapcap = need + (256u << 10);
    }
    return NULL;
}
static struct sysproc *nextp(struct sysproc *p) { return p->next ? (struct sysproc *)((BYTE *)p + p->next) : NULL; }
static struct sysproc *procp(DWORD pid) { for (int f = 0; f < 2; f++) for (struct sysproc *p = snap(f); p; p = nextp(p)) if ((DWORD)(ULONG_PTR)p->pid == pid && pid) return p; return NULL; }
static DWORD sys_pid(struct sysproc *p) { return (DWORD)(ULONG_PTR)p->pid; }
static HANDLE p_open(DWORD pid, DWORD acc) { return OpenProcess(acc, FALSE, pid); }
static int p_mine(DWORD pid) { HANDLE h = p_open(pid, PROCESS_TERMINATE | PROCESS_QUERY_LIMITED_INFORMATION); if (!h) return 0; CloseHandle(h); return 1; }
static int p_exe(DWORD pid, char *b, int n) { WCHAR w[PMAX]; DWORD l = PMAX; HANDLE h = p_open(pid, PROCESS_QUERY_LIMITED_INFORMATION); int ok; if (!h) return 0; ok = QueryFullProcessImageNameW(h, 0, w, &l); CloseHandle(h); if (!ok || (ok = WideCharToMultiByte(CP_UTF8, 0, w, (int)l, b, n - 1, NULL, NULL)) <= 0) return 0; b[ok] = 0; slashes(b); return ok; }
static void p_comm(struct sysproc *p, char *out) {
    char b[600], ex[PMAX]; int l = p->name.text ? WideCharToMultiByte(CP_UTF8, 0, p->name.text, p->name.len / 2, b, sizeof b - 8, NULL, NULL) : 0; b[l > 0 ? l : 0] = 0;
    if (l > 4 && !_stricmp(b + l - 4, ".exe")) { b[l - 4] = 0; if (p_exe((DWORD)(ULONG_PTR)p->pid, ex, sizeof ex) && strstr(ex, "/+x/") && !strstr(b, ".+x")) strcat(b, ".+x"); }
    snprintf(out, 16, "%.15s", b[0] ? b : "system");
}
static size_t p_cmdline(DWORD pid, char *b, size_t cap) {
    static union { UStr u; BYTE raw[70000]; } r; ULONG got; LONG rc; int argc = 0; size_t n = 0; WCHAR **av; HANDLE h = p_open(pid, PROCESS_QUERY_LIMITED_INFORMATION); if (!h) return 0;
    nt_up(); rc = q_proc(h, 60, &r, sizeof r - 2, &got); CloseHandle(h); if (rc < 0 || !r.u.text || !r.u.len) return 0;
    r.u.text[r.u.len / 2] = 0; if (!(av = CommandLineToArgvW(r.u.text, &argc))) return 0;
    for (int i = 0; i < argc && n + 1 < cap; i++) { int l = WideCharToMultiByte(CP_UTF8, 0, av[i], -1, b + n, (int)(cap - n), NULL, NULL); if (l <= 0) break; if (isalpha((unsigned char)b[n]) && b[n + 1] == ':' && b[n + 2] == '\\') slashes(b + n); n += (size_t)l; }
    LocalFree(av); return n;
}
static int p_cwd(DWORD pid, char *b, int n) {
    struct { LONG_PTR st; BYTE *peb; ULONG_PTR r[4]; } bi; BYTE *pp; UStr u; WCHAR w[PMAX]; SIZE_T g; int ok = 0; HANDLE h = p_open(pid, PROCESS_QUERY_INFORMATION | PROCESS_VM_READ); if (!h) return 0; nt_up();
    if (q_proc(h, 0, &bi, sizeof bi, NULL) >= 0 && ReadProcessMemory(h, bi.peb + 0x20, &pp, sizeof pp, &g) && ReadProcessMemory(h, pp + 0x38, &u, sizeof u, &g) && u.len && u.len < sizeof w && ReadProcessMemory(h, u.text, w, u.len, &g)) ok = WideCharToMultiByte(CP_UTF8, 0, w, u.len / 2, b, n - 1, NULL, NULL);
    CloseHandle(h); if (ok <= 0) return 0;
    b[ok] = 0; slashes(b); if (ok > 3 && b[ok - 1] == '/') b[--ok] = 0; return ok;
}
static ULONGLONG boot_time(void) { static ULONGLONG t; struct { LARGE_INTEGER boot, now, zone; ULONG id, r; ULONGLONG a, b; } s; if (!t) { nt_up(); if (q_sys(3, &s, sizeof s, NULL) >= 0) t = (ULONGLONG)s.boot.QuadPart; } return t; }
/* "self/x" or "123/x": the pid and what comes after; 0 = not a path about one process */
static DWORD proc_pid(const char *n, const char **rest) { char *e; DWORD p; if (!strncmp(n, "self", 4) && (!n[4] || n[4] == '/')) { *rest = n[4] ? n + 5 : n + 4; return GetCurrentProcessId(); } if (*n < '1' || *n > '9') return 0; p = strtoul(n, &e, 10); if (*e && *e != '/') return 0; *rest = *e ? e + 1 : e; return p; }
static long proc_text(DWORD pid, const char *what, char *b, size_t cap) {
    struct sysproc *p = procp(pid); char c[16]; ULONGLONG st; if (!p) return -1;
    if (!strcmp(what, "cmdline")) return (long)p_cmdline(pid, b, cap);
    p_comm(p, c); st = (ULONGLONG)p->create.QuadPart > boot_time() ? ((ULONGLONG)p->create.QuadPart - boot_time()) / 100000 : 0;
    if (!strcmp(what, "comm")) return snprintf(b, cap, "%s\n", c);
    if (!strcmp(what, "stat")) return snprintf(b, cap, "%lu (%s) S %lu %lu %lu 0 -1 0 %lu 0 0 0 %llu %llu 0 0 20 %d %lu 0 %llu %llu %llu 18446744073709551615 0 0 0 0 0 0 0 0 0 0 0 0 17 0 0 0 0 0 0\n", pid, c, (DWORD)(ULONG_PTR)p->ppid, pid, pid, p->faults, (ULONGLONG)p->user.QuadPart / 100000, (ULONGLONG)p->kernel.QuadPart / 100000, p->prio <= 4 ? 19 : p->prio <= 6 ? 10 : p->prio < 10 ? 0 : -5, p->threads, st, (ULONGLONG)p->virt, (ULONGLONG)p->ws / 4096);
    if (!strcmp(what, "statm")) return snprintf(b, cap, "%llu %llu 0 0 0 0 0\n", (ULONGLONG)p->virt / 4096, (ULONGLONG)p->ws / 4096);
    if (!strcmp(what, "status")) { int u = p_mine(pid) ? 1000 : 0; return snprintf(b, cap, "Name:\t%s\nState:\tS (sleeping)\nTgid:\t%lu\nPid:\t%lu\nPPid:\t%lu\nUid:\t%d\t%d\t%d\t%d\nVmSize:\t%llu kB\nVmRSS:\t%llu kB\nThreads:\t%lu\n", c, pid, pid, (DWORD)(ULONG_PTR)p->ppid, u, u, u, u, (ULONGLONG)p->virt / 1024, (ULONGLONG)p->ws / 1024, p->threads); }
    return -1;
}
static DWORD g_pfd[2048];      /* file number -> the process whose /proc file it reads, for fstat */
static int proc_fd(const char *n) {      /* a pipe that already holds the whole text */
    static char b[60000]; const char *what; int fd[2]; long l; DWORD pid = proc_pid(n, &what); if (!pid || !*what || (l = proc_text(pid, what, b, sizeof b)) < 0) { errno = ENOENT; return -1; }
    if (_pipe(fd, (unsigned)l + 512, _O_BINARY | _O_NOINHERIT)) return -1;
    if (l) _write(fd[1], b, (unsigned)l);
    _close(fd[1]); if (fd[0] < 2048) g_pfd[fd[0]] = pid;
    return fd[0];
}
static int whole_fd(const char *n) {
    FILE *f = proc_file(n); char b[4096]; int l, fd[2]; if (!f) return -1; l = (int)fread(b, 1, sizeof b, f); fclose(f);
    if (_pipe(fd, 8192, _O_BINARY | _O_NOINHERIT)) return -1;
    _write(fd[1], b, (unsigned)l); _close(fd[1]); return fd[0];
}
static int is_proc(const char *p) { return !strncmp(p, "/proc", 5) && (!p[5] || p[5] == '/'); }
static int proc_open_fd(const char *p) { const char *r; p += p[5] ? 6 : 5; return proc_pid(p, &r) ? proc_fd(p) : whole_fd(p); }
static FILE *proc_open_file(const char *p) { const char *r; int fd; p += p[5] ? 6 : 5; if (!proc_pid(p, &r)) return proc_file(p); fd = proc_fd(p); if (fd < 0) return NULL; if (fd < 2048) g_pfd[fd] = 0; return _fdopen(fd, "rb"); }
static int proc_stat(const char *p, struct khtpm_stat *s) {
    const char *what = ""; DWORD pid; struct sysproc *q; memset(s, 0, sizeof *s); p += p[5] ? 6 : 5; s->st_nlink = 1; s->st_mode = _S_IFDIR | 0555; if (!*p) return 0;
    pid = proc_pid(p, &what); if (!pid) { if (strcmp(p, "stat") && strcmp(p, "loadavg") && strcmp(p, "uptime") && strcmp(p, "meminfo")) { errno = ENOENT; return -1; } s->st_mode = _S_IFREG | 0444; return 0; }
    if (!(q = procp(pid))) { errno = ENOENT; return -1; }
    s->st_uid = s->st_gid = p_mine(pid) ? 1000 : 0; s->st_mtim.tv_sec = s->st_mtime = s->st_ctime = (time_t)(((ULONGLONG)q->create.QuadPart - 116444736000000000ull) / 10000000);
    if (*what) s->st_mode = _S_IFREG | 0444;
    return 0;
}
ssize_t house_readlink(const char *p, char *out, size_t cap) {
    char b[PMAX]; const char *what; int l = 0; DWORD pid;
    if (is_proc(p)) { pid = proc_pid(p + 6, &what); if (pid && !strcmp(what, "exe")) l = p_exe(pid, b, sizeof b); else if (pid && !strcmp(what, "cwd")) l = p_cwd(pid, b, sizeof b); if (l <= 0) { errno = pid && procp(pid) ? EACCES : ENOENT; return -1; } }
    else {
        struct { DWORD tag; WORD len, res, so, sl, po, pl; DWORD fl; WCHAR w[8000]; } r; DWORD got, a; HANDLE h; p = path_in(p, b, sizeof b); a = GetFileAttributesA(p); if (a == INVALID_FILE_ATTRIBUTES) { errno = ENOENT; return -1; }
        errno = EINVAL; if (!(a & FILE_ATTRIBUTE_REPARSE_POINT)) return -1;
        h = CreateFileA(p, 0, 7, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL); if (h == INVALID_HANDLE_VALUE) return -1;
        a = DeviceIoControl(h, 0x900A8, NULL, 0, &r, sizeof r, &got, NULL); CloseHandle(h); if (!a || (r.tag != IO_REPARSE_TAG_SYMLINK && r.tag != IO_REPARSE_TAG_MOUNT_POINT)) return -1;
        l = WideCharToMultiByte(CP_UTF8, 0, r.w + r.po / 2 - (r.tag == IO_REPARSE_TAG_MOUNT_POINT ? 2 : 0), r.pl / 2, b, sizeof b - 1, NULL, NULL); if (l <= 0) return -1; b[l] = 0; slashes(b);
    }
    if ((size_t)l > cap) l = (int)cap;
    memcpy(out, b, (size_t)l); return l;
}
int house_fstat(int fd, struct khtpm_stat *s) { if (fd >= 0 && fd < 2048 && g_pfd[fd]) { char p[40]; snprintf(p, sizeof p, "/proc/%lu/stat", g_pfd[fd]); return proc_stat(p, s); } if (khtpm_fstat(fd, s)) return -1; s->st_uid = s->st_gid = 1000; return 0; }

/* ---- reading and writing at a place, disk space */
static ssize_t at(int fd, void *b, size_t n, long long off, int wr) { long long was = _lseeki64(fd, 0, SEEK_CUR); int r; if (was < 0 || _lseeki64(fd, off, SEEK_SET) < 0) return -1; r = wr ? _write(fd, b, (unsigned)n) : _read(fd, b, (unsigned)n); _lseeki64(fd, was, SEEK_SET); return r; }
ssize_t house_pread(int fd, void *b, size_t n, long long off) { return at(fd, b, n, off, 0); }
ssize_t house_pwrite(int fd, const void *b, size_t n, long long off) { return at(fd, (void *)(uintptr_t)b, n, off, 1); }
struct house_statvfs { unsigned long f_bsize, f_frsize; unsigned long long f_blocks, f_bfree, f_bavail; };
int house_statvfs(const char *p, struct house_statvfs *v) { char b[PMAX]; ULARGE_INTEGER av, all, fr; if (!GetDiskFreeSpaceExA(path_in(p, b, sizeof b), &av, &all, &fr)) { errno = ENOENT; return -1; } v->f_bsize = v->f_frsize = 4096; v->f_blocks = all.QuadPart / 4096; v->f_bfree = fr.QuadPart / 4096; v->f_bavail = av.QuadPart / 4096; return 0; }
FILE *house_stdout;
static void __attribute__((constructor)) stdout_up(void) { house_stdout = stdout; }

int house_getppid(void) { struct sysproc *me = procp(GetCurrentProcessId()), *up; DWORD p = me ? (DWORD)(ULONG_PTR)me->ppid : 0; LONGLONG born = me ? me->create.QuadPart : 0; up = p ? procp(p) : NULL; return up && up->create.QuadPart <= born ? (int)p : 1; }      /* a parent that ended is 1, like on Linux; Windows keeps its old number */
static VOID CALLBACK parent_gone(PVOID a, BOOLEAN b) { (void)b; house_kill((int)GetCurrentProcessId(), (int)(INT_PTR)a); }
int house_prctl(int option, unsigned long arg) {
    struct sysproc *me; HANDLE h, w; if (option == 15) return 0; if (option != 1) { errno = EINVAL; return -1; }
    if (g_nlv) { g_lv[g_nlv - 1]->tie = arg != 0; return 0; }
    if (!arg || !(me = procp(GetCurrentProcessId())) || !(h = OpenProcess(SYNCHRONIZE, FALSE, (DWORD)(ULONG_PTR)me->ppid))) return 0;
    return RegisterWaitForSingleObject(&w, h, parent_gone, (PVOID)(INT_PTR)arg, INFINITE, WT_EXECUTEONLYONCE) ? 0 : -1;
}
