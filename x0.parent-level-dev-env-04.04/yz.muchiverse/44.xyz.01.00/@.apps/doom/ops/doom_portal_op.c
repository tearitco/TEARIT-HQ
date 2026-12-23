/* doom_portal_op - the Doom teleport PORTALS as the right bar's rows (D281, 2026-12-23; owner: "a button to teleport him in the right sidebar, to different locations we will mark with portal sprites").
 *
 *   doom_portal_op <house> list              print the portals (id | label | desk | x | y | facing), one per line
 *   doom_portal_op <house> feed [book]       write the bar feed @.apps/rpg-edit-hq/state/feeds/doom/portals_ui.txt (the editor's projector copies it into each window); a book other than doom writes nothing
 *
 * One authority per fact: the portals are DATA in @.apps/doom/hangar/portals.pdl (read here, by doom_hangar_op.c (the rule) and by hangar_events_op.c (the sprite)). The feed is a PROJECTION: delete it and `feed` rewrites it byte for byte.
 * Feed keys (the same shape as the stamp bar's): portal_on=1, n_portal=<n>, portal_<i>_label, portal_<i>_act. The action of a button is the game's own verb:
 *   sh '<house>/@.apps/piececraft-hq/ops/doom_event.sh' hangar teleport <id>      (a ledger row IN | teleport | <id>; refused when the cell is not free)
 * Exit: 0 ok; 2 usage; 4 no portals file / unreadable; 9 write failed. */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <limits.h>

#define MAXP 16
typedef struct { char id[24], label[48], desk[24], face; int x, y; } Portal;
static Portal P[MAXP];
static int np;

static char *trim(char *s) { char *e; while (*s == ' ') s++; e = s + strlen(s); while (e > s && (e[-1] == ' ' || e[-1] == '\r' || e[-1] == '\n')) *--e = 0; return s; }

static int load(const char *house) {
    char path[PATH_MAX + 64], ln[300];
    FILE *f;
    snprintf(path, sizeof path, "%s/@.apps/doom/hangar/portals.pdl", house);
    f = fopen(path, "r");
    if (!f) return 0;
    while (fgets(ln, sizeof ln, f)) {
        char *fl[8], *p = ln; int k = 0;
        if (ln[0] == '#' || strncmp(ln, "PORTAL", 6)) continue;
        while (k < 8) { char *bar = strchr(p, '|'); if (bar) *bar = 0; fl[k++] = trim(p); if (!bar) break; p = bar + 1; }
        if (k != 7 || np >= MAXP || !fl[1][0] || strpbrk(fl[1], " '\"|")) continue;
        snprintf(P[np].id, sizeof P[0].id, "%.23s", fl[1]);
        snprintf(P[np].label, sizeof P[0].label, "%.47s", fl[2]);
        snprintf(P[np].desk, sizeof P[0].desk, "%.23s", fl[3]);
        P[np].x = atoi(fl[4]); P[np].y = atoi(fl[5]); P[np].face = fl[6][0];
        np++;
    }
    fclose(f);
    return 1;
}

int main(int argc, char **argv) {
    const char *house, *verb;
    if (argc < 3) { fprintf(stderr, "usage: doom_portal_op <house> list | feed [book]\n"); return 2; }
    house = argv[1]; verb = argv[2];
    if (!strcmp(verb, "list")) {
        if (!load(house)) return 4;
        for (int i = 0; i < np; i++) printf("%s | %s | %s | %d | %d | %c\n", P[i].id, P[i].label, P[i].desk, P[i].x, P[i].y, P[i].face);
        return 0;
    }
    if (!strcmp(verb, "feed")) {
        char dir[PATH_MAX + 80], path[PATH_MAX + 120], tmp[PATH_MAX + 130];
        FILE *f;
        if (argc > 3 && strcmp(argv[3], "doom")) return 0;   /* another book: nothing to write */
        if (!load(house)) return 4;
        snprintf(dir, sizeof dir, "%s/@.apps/rpg-edit-hq/state/feeds/doom", house);
        mkdir(dir, 0755);
        snprintf(path, sizeof path, "%s/portals_ui.txt", dir);
        snprintf(tmp, sizeof tmp, "%s.tmp", path);
        f = fopen(tmp, "w");
        if (!f) return 9;
        fprintf(f, "portal_on=1\nn_portal=%d\n", np);
        for (int i = 0; i < np; i++) {
            fprintf(f, "portal_%d_label=%s\n", i, P[i].label);
            fprintf(f, "portal_%d_act=sh '%s/@.apps/piececraft-hq/ops/doom_event.sh' hangar teleport %s\n", i, house, P[i].id);
        }
        if (fclose(f) != 0 || rename(tmp, path) != 0) return 9;
        return 0;
    }
    fprintf(stderr, "usage: doom_portal_op <house> list | feed [book]\n");
    return 2;
}
