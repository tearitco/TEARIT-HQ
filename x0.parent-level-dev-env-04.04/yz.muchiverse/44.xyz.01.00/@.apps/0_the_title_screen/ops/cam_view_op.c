/* cam_view_op (2026-12-14): apply a named camera VIEW from camera_views.pdl to the editor's debug camera file (cam_look.txt).
 *   cam_view_op list <views.pdl>                          name | page | label, one per line
 *   cam_view_op apply <views.pdl> <name> <cam_look.txt>   writes look_on, eye_x.. at_z (the file's other keys are kept); prints "PAGE <page>" so the caller can switch the page (page - = stay)
 * `follow` writes look_on=0 only. The file is rewritten atomically (temp + rename). Exit 0 ok, 2 usage, 3 file, 5 no such view.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/cam_view_op.+x ops/cam_view_op.c */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static void trim(char *s) { char *e = s + strlen(s); while (e > s && (e[-1] == ' ' || e[-1] == '\n' || e[-1] == '\r')) *--e = 0; char *b = s; while (*b == ' ') b++; if (b != s) memmove(s, b, strlen(b) + 1); }
static int split(char *ln, char **g, int max) { int k = 0; char *c = ln; while (k < max) { g[k++] = c; char *b = strstr(c, " | "); if (!b) break; *b = 0; c = b + 3; } for (int i = 0; i < k; i++) trim(g[i]); return k; }
int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: cam_view_op list <views.pdl> | apply <views.pdl> <name> <cam_look.txt>\n"); return 2; }
    int apply = !strcmp(argv[1], "apply"); if (!apply && strcmp(argv[1], "list")) return 2; if (apply && argc < 5) return 2;
    FILE *f = fopen(argv[2], "r"); if (!f) { fprintf(stderr, "cam_view_op: cannot read %s\n", argv[2]); return 3; }
    char ln[600], *g[12], page[60] = "-", label[120] = "", v[6][40]; int found = 0, k;
    while (fgets(ln, sizeof ln, f)) {
        k = split(ln, g, 12); if (k < 10 || strcmp(g[0], "VIEW")) continue;
        if (!apply) { printf("%s | %s | %s\n", g[1], g[2], g[9]); continue; }
        if (strcmp(g[1], argv[3])) continue;
        found = 1; snprintf(page, sizeof page, "%s", g[2]); snprintf(label, sizeof label, "%s", g[9]); for (int i = 0; i < 6; i++) snprintf(v[i], 40, "%s", g[3 + i]); break; }
    fclose(f);
    if (!apply) return 0;
    if (!found) { fprintf(stderr, "cam_view_op: no such view\n"); return 5; }
    int follow = !strcmp(argv[3], "follow");
    static const char *K[7] = { "look_on", "eye_x", "eye_y", "eye_z", "at_x", "at_y", "at_z" };
    char keep[40][600]; int nk = 0; FILE *c = fopen(argv[4], "r");
    if (c) { while (fgets(ln, sizeof ln, c) && nk < 40) { trim(ln); int own = 0; for (int i = 0; i < 7; i++) { size_t l = strlen(K[i]); if (!strncmp(ln, K[i], l) && ln[l] == '=') own = 1; } if (!own && ln[0]) snprintf(keep[nk++], 600, "%s", ln); } fclose(c); }
    char tmp[3200]; snprintf(tmp, sizeof tmp, "%s.tmp", argv[4]); FILE *o = fopen(tmp, "w"); if (!o) return 3;
    fprintf(o, "look_on=%d\n", follow ? 0 : 1);
    if (!follow) { for (int i = 0; i < 6; i++) fprintf(o, "%s=%s\n", K[i + 1], v[i]); }
    for (int i = 0; i < nk; i++) fprintf(o, "%s\n", keep[i]);
    fclose(o); if (rename(tmp, argv[4])) { remove(tmp); return 3; }
    printf("PAGE %s\nVIEW %s %s\n", page, argv[3], label); return 0; }
