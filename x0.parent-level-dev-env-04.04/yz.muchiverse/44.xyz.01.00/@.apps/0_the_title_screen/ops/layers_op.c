/* layers_op (2026-12-13): merge the ENABLED layers of a page into one biome file and one geometry file. Written by hand.
 * Why: owner 2026-12-13 "layer by using different files and toggle it in .pdl": each layer (terrain, structure, vehicles, voxel buildings, markers) is its own
 * file; a LAYER row in the layers file says on or off; this op only concatenates, so a disabled layer is simply absent and nothing else changes.
 * Usage:  layers_op <layers.pdl> <out_biomes.pdl> <out_geometry.pdl> [list]
 *   layers file rows:  LAYER | name | on|off | biome|geometry | file     (file is relative to the layers file; # lines and blanks ignored; columns split on '|', trimmed)
 *   out files:  a comment header naming every layer and its state, then the rows of each enabled layer in file order (the first line of each file is kept: comments are harmless).
 *   With "list" nothing is written; one line per layer: "<name> <on|off> <kind>".
 * Exit: 0 ok | 1 usage, unreadable layers file or layer file, a bad row (unknown state or kind), the same name twice, or no enabled biome layer (terrain is required).
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/layers_op.+x ops/layers_op.c */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MAXL 32
#define LB 4096
static char *trim(char *s) { while (*s == ' ' || *s == '\t') s++; char *e = s + strlen(s); while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\n' || e[-1] == '\r')) *--e = 0; return s; }
typedef struct { char name[64], kind[16], file[LB]; int on; } Layer;
static int copy_rows(FILE *out, const char *path) {
    FILE *f = fopen(path, "r"); char ln[LB];
    if (!f) { fprintf(stderr, "layers_op: cannot read %s\n", path); return 1; }
    while (fgets(ln, sizeof ln, f)) fputs(ln, out);
    fclose(f); return 0; }
int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "usage: layers_op <layers.pdl> <out_biomes.pdl> <out_geometry.pdl> [list]\n"); return 1; }
    int list = argc >= 5 && !strcmp(argv[4], "list");
    FILE *f = fopen(argv[1], "r"); if (!f) { fprintf(stderr, "layers_op: cannot read %s\n", argv[1]); return 1; }
    char dir[LB]; snprintf(dir, sizeof dir, "%s", argv[1]); char *sl = strrchr(dir, '/'); if (sl) *sl = 0; else strcpy(dir, ".");
    static Layer L[MAXL]; int n = 0; char ln[LB];
    while (fgets(ln, sizeof ln, f)) {
        char *s = trim(ln); if (!*s || *s == '#') continue;
        char *fl[6]; int k = 0; for (char *t = strtok(s, "|"); t && k < 6; t = strtok(NULL, "|")) fl[k++] = trim(t);
        if (k < 5 || strcmp(fl[0], "LAYER")) continue;
        if (n >= MAXL) { fprintf(stderr, "layers_op: more than %d layers\n", MAXL); fclose(f); return 1; }
        if (strcmp(fl[2], "on") && strcmp(fl[2], "off")) { fprintf(stderr, "layers_op: state of %s must be on or off, got '%s'\n", fl[1], fl[2]); fclose(f); return 1; }
        if (strcmp(fl[3], "biome") && strcmp(fl[3], "geometry")) { fprintf(stderr, "layers_op: kind of %s must be biome or geometry, got '%s'\n", fl[1], fl[3]); fclose(f); return 1; }
        for (int i = 0; i < n; i++) if (!strcmp(L[i].name, fl[1])) { fprintf(stderr, "layers_op: layer %s listed twice\n", fl[1]); fclose(f); return 1; }
        snprintf(L[n].name, sizeof L[n].name, "%s", fl[1]); snprintf(L[n].kind, sizeof L[n].kind, "%s", fl[3]); L[n].on = !strcmp(fl[2], "on");
        snprintf(L[n].file, sizeof L[n].file, "%s/%s", dir, fl[4]); n++; }
    fclose(f);
    int nb = 0; for (int i = 0; i < n; i++) if (L[i].on && !strcmp(L[i].kind, "biome")) nb++;
    if (!nb) { fprintf(stderr, "layers_op: no enabled biome layer (terrain is required)\n"); return 1; }
    if (list) { for (int i = 0; i < n; i++) printf("%s %s %s\n", L[i].name, L[i].on ? "on" : "off", L[i].kind); return 0; }
    FILE *ob = fopen(argv[2], "w"), *og = fopen(argv[3], "w");
    if (!ob || !og) { fprintf(stderr, "layers_op: cannot write outputs\n"); if (ob) fclose(ob); if (og) fclose(og); return 1; }
    fprintf(ob, "# MERGED by layers_op from %s - do not edit; regenerate. Layers:", argv[1]); fprintf(og, "# MERGED by layers_op from %s - do not edit; regenerate. Layers:", argv[1]);
    for (int i = 0; i < n; i++) { fprintf(strcmp(L[i].kind, "biome") ? og : ob, " %s=%s", L[i].name, L[i].on ? "on" : "off"); }
    fprintf(ob, "\n"); fprintf(og, "\n");
    int rc = 0;
    for (int i = 0; i < n && !rc; i++) { if (!L[i].on) continue; FILE *o = strcmp(L[i].kind, "biome") ? og : ob; fprintf(o, "# --- layer %s (%s)\n", L[i].name, L[i].file); rc = copy_rows(o, L[i].file); }
    fclose(ob); fclose(og); return rc; }
