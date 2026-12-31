/* open_with_op - the house apps in the desktop's "Open With" list (JB 2026-12-30). Data: <house>/$.crypts/open-with.pdl.
 *   open_with_op install <house>            write ~/.local/share/applications/lyfedesk-open-<id>.desktop for each APP row (only when it differs); never changes anyone's default app
 *   open_with_op open <house> <id> [file]   run that app on the file
 * Self-contained, no shared headers. Exit 0 ok, 1 failed, 2 usage. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/wait.h>
#define PL 4096
static char *trim(char *s) { while (*s == ' ') s++; size_t n = strlen(s); while (n && (s[n - 1] == ' ' || s[n - 1] == '\n' || s[n - 1] == '\r')) s[--n] = 0; return s; }
/* one argument of an Exec= line: quoted, with the characters the desktop file format reserves inside quotes escaped (the house has a folder named $.crypts) */
static void quote(char *out, size_t cap, const char *s) {
    size_t o = 0; out[o++] = '"';
    for (; *s && o + 6 < cap; s++) { if (strchr("\"`$\\", *s)) { out[o++] = '\\'; out[o++] = '\\'; } if (*s == '%') out[o++] = '%'; out[o++] = *s; }
    out[o++] = '"'; out[o] = 0;
}
int main(int c, char **v) {
    int inst = c == 3 && !strcmp(v[1], "install"), run = c >= 4 && !strcmp(v[1], "open");
    if (!inst && !run) { fprintf(stderr, "usage: open_with_op install <house> | open <house> <id> [file]\n"); return 2; }
    char house[PL], pdl[PL + 64], l[1024], dir[PL], me[PL + 64];
    if (!realpath(v[2], house)) { perror("open_with_op: house"); return 1; }
    snprintf(pdl, sizeof pdl, "%s/$.crypts/open-with.pdl", house); FILE *f = fopen(pdl, "r"); if (!f) { perror(pdl); return 1; }
    const char *home = getenv("HOME"), *xdg = getenv("XDG_DATA_HOME"); if (!home) return 1;
    if (xdg && xdg[0]) snprintf(dir, sizeof dir, "%s/applications", xdg); else snprintf(dir, sizeof dir, "%s/.local/share/applications", home);
    if (inst) { char m[PL + 8]; snprintf(m, sizeof m, "%s", dir); for (char *p = m + 1; *p; p++) if (*p == '/') { *p = 0; mkdir(m, 0755); *p = '/'; } mkdir(m, 0755); }
    snprintf(me, sizeof me, "%s/$.crypts/ops/+x/open_with_op.+x", house);
    int changed = 0, found = 0;
    while (fgets(l, sizeof l, f)) {
        if (strncmp(l, "APP |", 5)) continue;
        char *save = NULL, *x[5]; int n = 0; strtok_r(l, "|", &save); for (char *t; n < 5 && (t = strtok_r(NULL, "|", &save));) x[n++] = trim(t);
        if (n < 5 || strspn(x[0], "abcdefghijklmnopqrstuvwxyz0123456789-") != strlen(x[0])) continue;
        char script[PL + 512]; snprintf(script, sizeof script, "%s/%s", house, x[3]);
        if (run) {
            if (strcmp(x[0], v[3])) continue;
            found = 1; const char *file = c > 4 ? v[4] : "";
            char sdir[PL + 512]; snprintf(sdir, sizeof sdir, "%s", script); char *q = strrchr(sdir, '/'); if (q) *q = 0;
            if (chdir(sdir)) { perror(sdir); return 1; }
            if (!strcmp(x[2], "env")) { if (file[0]) setenv("HOUSE_OPEN", file, 1); else unsetenv("HOUSE_OPEN"); execlp("sh", "sh", script, "run", (char *)NULL); }
            else if (file[0]) execlp("sh", "sh", script, file, (char *)NULL); else execlp("sh", "sh", script, (char *)NULL);
            perror("sh"); return 1;
        }
        if (access(script, R_OK)) continue;      /* a row whose app is not in this checkout gets no entry */
        char a[PL * 2], b[PL * 2], body[PL * 5], path[PL + 128], old[PL * 5]; quote(a, sizeof a, me); quote(b, sizeof b, house);
        snprintf(body, sizeof body, "[Desktop Entry]\nType=Application\nName=%s\nComment=Open with the LyfeDesk app\nExec=%s open %s %s %%f\nIcon=lyfedesk\nTerminal=false\nStartupNotify=false\nNoDisplay=false\nCategories=Utility;\nMimeType=%s\n", x[1], a, b, x[0], x[4]);
        snprintf(path, sizeof path, "%s/lyfedesk-open-%s.desktop", dir, x[0]);
        FILE *r = fopen(path, "r"); size_t got = 0; if (r) { got = fread(old, 1, sizeof old - 1, r); fclose(r); } old[got] = 0; found++;
        if (!strcmp(old, body)) continue;
        FILE *w = fopen(path, "w"); if (!w) { perror(path); continue; } fputs(body, w); fclose(w); chmod(path, 0755); changed++;
    }
    fclose(f);
    if (run) { if (!found) fprintf(stderr, "open_with_op: no such app %s\n", v[3]); return 1; }
    if (changed) { pid_t k = fork(); if (k == 0) { execlp("update-desktop-database", "update-desktop-database", dir, (char *)NULL); _exit(0); } if (k > 0) waitpid(k, NULL, 0); }
    printf("open_with_op: %d apps, %d written\n", found, changed); return found ? 0 : 1;
}
