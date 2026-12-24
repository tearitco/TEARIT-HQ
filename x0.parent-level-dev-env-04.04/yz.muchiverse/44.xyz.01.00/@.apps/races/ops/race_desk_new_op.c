/* race_desk_new_op - make a NEW races page (desk) from a track file (2026-12-24; the generator, so no page is ever copied by hand).
 * Usage: race_desk_new_op <house> <desk_id> <track.pdl> [<template_desk> default kang]
 * What it does: creates maps/races/<desk_id>/, copies the TEMPLATE desk's fixed files (camera.pdl, cells.rgba, extrusion.pdl, parallax.*, view.pdl, rig_* with their skins, voxedit.txt; NOT its generated map.txt, cells.txt, events.txt, route.pdl, race_ledger.txt),
 *   runs race_track_op (ops/+x/race_track_op.+x) on the track file into the new folder (map, cells, events, route are PROJECTIONS of the track file), and appends the desk to game.pdl (`GAME | n_desks`, `desk_<n>_id`, `desk_<n>_label`).
 * The page-to-event row (data/desks.pdl) is a separate decision: add `DESK | <desk_id> | <event id>` yourself.
 * Exit 0 ok | 2 usage | 3 bad desk id (lowercase letters and digits only) or the desk or the template state is wrong | 4 the track op failed | 6 a write failed.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/race_desk_new_op.+x ops/race_desk_new_op.c */
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
static int copy_file(const char *from, const char *to) {
    FILE *a = fopen(from, "rb"); if (!a) return 1; FILE *b = fopen(to, "wb"); if (!b) { fclose(a); return 1; }
    char buf[65536]; size_t n; int bad = 0; while ((n = fread(buf, 1, sizeof buf, a)) > 0) if (fwrite(buf, 1, n, b) != n) { bad = 1; break; }
    fclose(a); if (fclose(b)) bad = 1; return bad;
}
static int generated(const char *n) { return !strcmp(n, "map.txt") || !strcmp(n, "cells.txt") || !strcmp(n, "events.txt") || !strcmp(n, "route.pdl") || !strcmp(n, "race_ledger.txt") || !strcmp(n, "race_ledger.txt.old") || strstr(n, ".tmp") || strstr(n, ".rtmp"); }
int main(int argc, char **argv) {
    if (argc < 4) { fputs("usage: race_desk_new_op <house> <desk_id> <track.pdl> [template_desk]\n", stderr); return 2; }
    const char *house = argv[1], *id = argv[2], *track = argv[3], *tpl = argc > 4 ? argv[4] : "kang";
    if (!*id || strlen(id) > 24) { fputs("race_desk_new_op: bad desk id\n", stderr); return 3; }
    for (const char *c = id; *c; c++) if (!((*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9'))) { fputs("race_desk_new_op: a desk id is lowercase letters and digits\n", stderr); return 3; }
    for (const char *c = tpl; *c; c++) if (!((*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9'))) return 3;
    char book[1800], from[2300], to[2300], dd[1900], td[1900], cmd[4200];
    snprintf(book, sizeof book, "%s/@.apps/races/races-pchq/pieces/system/maps/races", house); snprintf(dd, sizeof dd, "%s/%s", book, id); snprintf(td, sizeof td, "%s/%s", book, tpl);
    struct stat st; if (stat(td, &st) != 0 || !S_ISDIR(st.st_mode)) { fputs("race_desk_new_op: no template desk\n", stderr); return 3; }
    if (stat(dd, &st) == 0) { fputs("race_desk_new_op: that desk already exists\n", stderr); return 3; }
    if (access(track, R_OK) != 0) { fputs("race_desk_new_op: cannot read the track file\n", stderr); return 3; }
    if (mkdir(dd, 0755) != 0) return 6;
    DIR *d = opendir(td); if (!d) return 6; struct dirent *e; int copied = 0;
    while ((e = readdir(d))) { if (e->d_name[0] == '.' || generated(e->d_name)) continue; snprintf(from, sizeof from, "%s/%s", td, e->d_name); if (stat(from, &st) != 0 || !S_ISREG(st.st_mode)) continue;
        snprintf(to, sizeof to, "%s/%s", dd, e->d_name); if (copy_file(from, to)) { closedir(d); return 6; } copied++; }
    closedir(d);
    snprintf(cmd, sizeof cmd, "'%s/@.apps/races/ops/+x/race_track_op.+x' '%s' '%s' > /dev/null", house, track, dd);
    int rc = system(cmd); if (rc != 0) { fprintf(stderr, "race_desk_new_op: the track op failed (%d)\n", WEXITSTATUS(rc)); return 4; }
    char gp[1900], gt[2000]; snprintf(gp, sizeof gp, "%s/game.pdl", book); snprintf(gt, sizeof gt, "%s.tmp", gp);
    FILE *g = fopen(gp, "r"), *o = fopen(gt, "w"); if (!g || !o) return 6; char ln[400]; int n = 0;
    while (fgets(ln, sizeof ln, g)) { int v; if (sscanf(ln, "GAME | n_desks | %d", &v) == 1) { n = v; fprintf(o, "GAME         | n_desks            | %d\n", v + 1); } else fputs(ln, o); }
    fprintf(o, "GAME         | desk_%d_id       | %s\nGAME         | desk_%d_label    | %s\n", n + 1, id, n + 1, id); fclose(g); if (fclose(o) || rename(gt, gp)) return 6;
    printf("desk=%s files_copied=%d desks=%d\n", id, copied, n + 1); return 0;
}
