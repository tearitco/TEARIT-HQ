/* geom_filter_op (2026-12-21, increment I2 of doc 5y): keep or drop the GEO rows of a model file by a substring of the row's NAME (field 3) or COLOUR (last field). A reusable bisect and LOD tool: make a smaller model, find which rows cause a picture bug, build a model from the full one by name prefix.
 *   geom_filter_op <in> <out> keep|drop name|colour <s1>[,<s2>...]
 * name: the substring is looked for in the row name (use `mall_` for a prefix family); colour: in the last field (`#d4a017`). keep = only rows that match at least one substring; drop = every row except those. Comment and ORIGIN lines are always copied.
 * Prints `kept <n> dropped <m>`. Exit 0, 2 usage, 6 a file failed. Never writes <out> when it equals <in>. Build: gcc -std=gnu11 -Wall -Wextra -O2 -o ops/+x/geom_filter_op.+x ops/geom_filter_op.c */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *trim(char *s) { while (*s == ' ' || *s == '\t') s++; size_t l = strlen(s); while (l && (s[l - 1] == ' ' || s[l - 1] == '\t' || s[l - 1] == '\n' || s[l - 1] == '\r')) s[--l] = 0; return s; }

int main(int argc, char **argv) {
    if (argc != 6 || (strcmp(argv[3], "keep") && strcmp(argv[3], "drop")) || (strcmp(argv[4], "name") && strcmp(argv[4], "colour")) || !strcmp(argv[1], argv[2])) {
        fprintf(stderr, "usage: geom_filter_op <in> <out> keep|drop name|colour <s1>[,<s2>...]  (in and out must differ)\n"); return 2;
    }
    char *subs[32]; int ns = 0; char list[512]; snprintf(list, sizeof list, "%s", argv[5]);
    for (char *p = strtok(list, ","); p && ns < 32; p = strtok(NULL, ",")) subs[ns++] = p;
    if (!ns) return 2;
    FILE *in = fopen(argv[1], "r"), *out = fopen(argv[2], "w"); if (!in || !out) { if (in) fclose(in); if (out) fclose(out); return 6; }
    int keep = !strcmp(argv[3], "keep"), byname = !strcmp(argv[4], "name"), kept = 0, dropped = 0; char ln[1600];
    while (fgets(ln, sizeof ln, in)) {
        if (strncmp(ln, "GEO", 3)) { fputs(ln, out); continue; }
        char copy[1600]; snprintf(copy, sizeof copy, "%s", ln); char *fl[24]; int nf = 0, i;
        for (char *p = copy;;) { char *e = strchr(p, '|'); if (e) *e = 0; if (nf < 24) fl[nf++] = trim(p); if (!e) break; p = e + 1; }
        const char *field = byname ? (nf > 2 ? fl[2] : "") : (nf > 0 ? fl[nf - 1] : "");
        int hit = 0; for (i = 0; i < ns; i++) if (strstr(field, subs[i])) { hit = 1; break; }
        if (hit == keep) { fputs(ln, out); kept++; } else dropped++;
    }
    fclose(in); fclose(out);
    printf("kept %d dropped %d\n", kept, dropped);
    return 0;
}
