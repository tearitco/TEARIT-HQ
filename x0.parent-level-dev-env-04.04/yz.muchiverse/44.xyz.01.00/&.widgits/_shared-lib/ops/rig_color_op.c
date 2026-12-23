/* rig_color_op <rig.pdl> <role>: prints the rig's colour for a role as "r,g,b" (the form the first-person viewmodel's held.txt uses for skin= / sleeve=).
 * A rig file has rows `RIG | <role> | r g b` (D140). Owner 2026-12-23: the first-person arm must be the same colour as the voxel arm, so the viewmodel colours are DERIVED from the
 * rig rows (one authority per fact), never typed again in a driver.
 * Exit 0 printed, 2 usage, 3 file unreadable, 4 role not found or not three 0..255 numbers. Nothing is written. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static void trim(char *s) { char *a = s; while (*a == ' ' || *a == '\t') a++; memmove(s, a, strlen(a) + 1); size_t n = strlen(s); while (n && (s[n-1] == ' ' || s[n-1] == '\t' || s[n-1] == '\n' || s[n-1] == '\r')) s[--n] = 0; }
int main(int argc, char **argv) {
    if (argc != 3) { fprintf(stderr, "ERR usage: rig_color_op <rig.pdl> <role>\n"); return 2; }
    FILE *f = fopen(argv[1], "r");
    if (!f) { fprintf(stderr, "ERR cannot read %s\n", argv[1]); return 3; }
    char line[512];
    while (fgets(line, sizeof line, f)) {
        if (strncmp(line, "RIG", 3)) continue;
        char *c1 = strchr(line, '|'); if (!c1) continue;
        char *c2 = strchr(c1 + 1, '|'); if (!c2) continue;
        *c2 = 0;
        char role[64]; snprintf(role, sizeof role, "%s", c1 + 1); trim(role);
        if (strcmp(role, argv[2])) continue;
        char rest[128]; snprintf(rest, sizeof rest, "%s", c2 + 1); trim(rest);
        int r, g, b; char junk;
        if (sscanf(rest, "%d %d %d %c", &r, &g, &b, &junk) != 3 || r < 0 || r > 255 || g < 0 || g > 255 || b < 0 || b > 255) break;
        fclose(f);
        printf("%d,%d,%d\n", r, g, b);
        return 0;
    }
    fclose(f);
    fprintf(stderr, "ERR role %s not found or not r g b\n", argv[2]);
    return 4;
}
