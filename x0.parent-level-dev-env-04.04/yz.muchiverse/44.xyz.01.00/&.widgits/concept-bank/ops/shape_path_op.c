/* shape_path_op - check that every SHAPE row whose rig is a path names a file that exists under a root directory. It draws nothing and edits nothing.
 * The bank (shapes.pdl) names every shape a game can draw; rig=- means no file (an engine row or a concept), so it is skipped.
 *   shape_path_op <shapes.pdl> <root>
 * Input:  SHAPE | name | kind | concept | rig=<path|-> | status=<...> | notes    (other lines are ignored; fields split on '|', trimmed)
 * Output: stdout one line on success: paths=<rows with a rig path> missing=0
 * Exit:   0 ok | 2 usage, unreadable shapes file or no SHAPE rows (stdout empty) | 3 a named path is missing under root, one FAIL line on stderr
 * Build:  gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o shape_path_op shape_path_op.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
static char *trim(char *s) {
    char *e; while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') s++;
    e = s + strlen(s); while (e > s && strchr(" \t\r\n", e[-1])) *--e = '\0'; return s; }
static char *field(char **p) {
    char *s = *p, *bar; if (!s) return NULL; bar = strchr(s, '|');
    if (bar) { *bar = '\0'; *p = bar + 1; } else *p = NULL; return trim(s); }
static int has_dotdot(const char *path) {
    return strstr(path, "..") != NULL; }
static int file_under(const char *root, const char *path) {
    size_t rl = strlen(root), pl = strlen(path), o = rl;
    int slash = rl > 0 && root[rl - 1] == '/';
    char *full = malloc(rl + (slash ? 0 : 1) + pl + 1);
    struct stat st; int ok;
    if (!full) return 0;
    memcpy(full, root, rl);
    if (!slash) full[o++] = '/';
    memcpy(full + o, path, pl + 1);
    ok = stat(full, &st) == 0 && S_ISREG(st.st_mode);
    free(full);
    return ok; }
int main(int argc, char **argv) {
    if (argc != 3) { fprintf(stderr, "usage: shape_path_op <shapes.pdl> <root>\n"); return 2; }
    FILE *in = fopen(argv[1], "r"); if (!in) { fprintf(stderr, "shape_path_op: cannot read %s\n", argv[1]); return 2; }
    long rows = 0, paths = 0; char *line = NULL, *f; size_t cap = 0;
    while (getline(&line, &cap, in) >= 0) {
        if (strncmp(line, "SHAPE", 5)) continue;
        char c = line[5]; if (c && c != '|' && c != ' ' && c != '\t' && c != '\r' && c != '\n') continue;
        rows++; char *name = "", *rig = NULL, *rest = line; int i = 0;
        while ((f = field(&rest))) {
            if (i == 1) name = f;
            if (!strncmp(f, "rig=", 4) && !rig) rig = f + 4;
            i++; }
        if (!rig || !strcmp(rig, "-")) continue;
        paths++;
        if (has_dotdot(rig) || !file_under(argv[2], rig)) {
            fprintf(stderr, "FAIL %s %s\n", *name ? name : "-", rig);
            free(line); fclose(in); return 3;
        }
    }
    free(line); fclose(in);
    if (!rows) { fprintf(stderr, "shape_path_op: no SHAPE rows in %s\n", argv[1]); return 2; }
    printf("paths=%ld missing=0\n", paths);
    return 0; }
