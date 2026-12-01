/* rmmc_pick_op <item>   choose the block Asa will place (the hotbar slot click). A PREFERENCE, never the ledger: play/pick.txt holds one line, the item kind.
 * The item must be a SLOT row of <book>/hotbar.pdl (CONFIG): anything else exits 2 and writes nothing. House and book are found from this binary's own path
 * (<house>/@.apps/rmmc/ops/+x/rmmc_pick_op.+x), so a feed can put the bare path in a button action (no environment word needed).
 * Exit: 0 written (or already picked) | 2 usage / unknown item / bad characters | 3 hotbar.pdl missing | 6 not written. Output: "picked <item>".
 * Build: gcc -std=gnu11 -Wall -Wextra -O2 -o ops/+x/rmmc_pick_op.+x ops/rmmc_pick_op.c */
#define _POSIX_C_SOURCE 200809L
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
int main(int argc, char **argv) {
    if (argc != 2 && !(argc == 3 && !strcmp(argv[1], "__slot"))) { fprintf(stderr, "usage: rmmc_pick_op <item> | __page | __slot <1..9>\n"); return 2; }
    const char *item = argv[1]; int slotn = argc == 3 ? atoi(argv[2]) : 0;   /* __slot N = the Nth slot of the CURRENT hotbar page (the number keys 1..9) */
    int flip = !strcmp(item, "__page");   /* the hotbar page flip: not an item, a PREFERENCE (play/page.txt) */
    if (!*item || strlen(item) > 40) { fprintf(stderr, "rmmc_pick_op: bad item\n"); return 2; }
    for (const char *c = item; *c; c++) if (!((*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9') || *c == '_')) { fprintf(stderr, "rmmc_pick_op: bad item\n"); return 2; }
    char self[PATH_MAX]; if (!realpath(argv[0], self)) return 2;
    char book[PATH_MAX + 8]; snprintf(book, sizeof book, "%s", self);
    for (int i = 0; i < 3; i++) { char *s = strrchr(book, '/'); if (!s) return 2; *s = 0; }          /* <book>/ops/+x/<this> */
    if (!strncmp(item, "__craft_", 8) || !strncmp(item, "__helm_", 7)) {   /* D208: the HELM popup is a second marker beside the craft panel, same code: play/helm_ask.txt (words __helm_open | __helm_close | __helm_toggle) */
        int hm = !strncmp(item, "__helm_", 7); const char *sfx = item + (hm ? 7 : 8);   /* the CRAFT panel switch (D192): a PREFERENCE (play/craft_panel.txt exists = open, absent = closed); __craft_open | __craft_close | __craft_toggle. It decides nothing in the game, only whether the driver draws the panel */
        char dir3[PATH_MAX + 32], p3[PATH_MAX + 56], t3[PATH_MAX + 64]; snprintf(dir3, sizeof dir3, "%s/play", book); mkdir(dir3, 0755); snprintf(p3, sizeof p3, "%s/%s", dir3, hm ? "helm_ask.txt" : "craft_panel.txt"); snprintf(t3, sizeof t3, "%s.tmp", p3);
        int isopen = access(p3, F_OK) == 0, want = !strcmp(sfx, "open") ? 1 : !strcmp(sfx, "close") ? 0 : !strcmp(sfx, "toggle") ? !isopen : -1; if (want < 0) { fprintf(stderr, "rmmc_pick_op: unknown panel word\n"); return 2; }
        if (want && !isopen) { FILE *o3 = fopen(t3, "w"); if (!o3) return 6; fputs("open\n", o3); if (fclose(o3) || rename(t3, p3)) { remove(t3); return 6; } } else if (!want && isopen && remove(p3)) return 6;
        printf("%s %s\n", hm ? "helm popup" : "craft panel", want ? "open" : "closed"); return 0; }
    if (!strncmp(item, "__panel_", 8)) {   /* D215 (2026-12-01): the CABIN panel popup, the same marker pattern as the helm popup: play/panel_ask.txt (words __panel_open | __panel_close | __panel_toggle). A PREFERENCE: it only shows the floor menu; the press itself is the panel verb (rmmc_verb panel <floor>), which writes the CALL row. */
        const char *sfx = item + 8; char dir4[PATH_MAX + 32], p4[PATH_MAX + 56], t4[PATH_MAX + 64]; snprintf(dir4, sizeof dir4, "%s/play", book); mkdir(dir4, 0755); snprintf(p4, sizeof p4, "%s/panel_ask.txt", dir4); snprintf(t4, sizeof t4, "%s.tmp", p4);
        int isopen = access(p4, F_OK) == 0, want = !strcmp(sfx, "open") ? 1 : !strcmp(sfx, "close") ? 0 : !strcmp(sfx, "toggle") ? !isopen : -1; if (want < 0) { fprintf(stderr, "rmmc_pick_op: unknown panel word\n"); return 2; }
        if (want && !isopen) { FILE *o4 = fopen(t4, "w"); if (!o4) return 6; fputs("open\n", o4); if (fclose(o4) || rename(t4, p4)) { remove(t4); return 6; } } else if (!want && isopen && remove(p4)) return 6;
        printf("cabin panel %s\n", want ? "open" : "closed"); return 0; }
    char hp[PATH_MAX + 32]; snprintf(hp, sizeof hp, "%s/hotbar.pdl", book);
    FILE *f = fopen(hp, "r"); if (!f) { fprintf(stderr, "rmmc_pick_op: %s missing\n", hp); return 3; }
    char line[256]; int ok = 0; static char names[64][64];
    int nslots = 0;
    while (fgets(line, sizeof line, f)) {
        char a[16], b[64]; if (sscanf(line, " %15[^| ] | %63[^| ]", a, b) != 2 || strcmp(a, "SLOT")) continue; if (nslots < 64) snprintf(names[nslots], 64, "%s", b); nslots++;
        if (!strcmp(b, item)) { ok = 1; break; }
    }
    fclose(f);
    if (slotn) { int pg0 = 0; char p0[PATH_MAX + 48]; snprintf(p0, sizeof p0, "%s/play/page.txt", book); FILE *rf0 = fopen(p0, "r"); if (rf0) { if (fscanf(rf0, "%d", &pg0) != 1) pg0 = 0; fclose(rf0); } int idx = pg0 * 9 + slotn - 1; if (slotn < 1 || slotn > 9 || idx < 0 || idx >= nslots || idx >= 64) { fprintf(stderr, "rmmc_pick_op: no slot %d on this page\n", slotn); return 2; } item = names[idx]; ok = 1; }
    if (flip) { char dir2[PATH_MAX + 32], p2[PATH_MAX + 48], t2[PATH_MAX + 56]; snprintf(dir2, sizeof dir2, "%s/play", book); mkdir(dir2, 0755); snprintf(p2, sizeof p2, "%s/page.txt", dir2); snprintf(t2, sizeof t2, "%s.tmp", p2); int pg = 0; FILE *rf = fopen(p2, "r"); if (rf) { if (fscanf(rf, "%d", &pg) != 1) pg = 0; fclose(rf); } int pages = (nslots + 8) / 9; if (pages < 1) pages = 1; pg = (pg + 1) % pages;
        FILE *o2 = fopen(t2, "w"); if (!o2) return 6; fprintf(o2, "%d\n", pg); if (fclose(o2) || rename(t2, p2)) { remove(t2); return 6; } printf("page %d\n", pg); return 0; }
    if (!ok) { fprintf(stderr, "rmmc_pick_op: %s is not a hotbar slot\n", item); return 2; }
    char dir[PATH_MAX + 32], p[PATH_MAX + 48], t[PATH_MAX + 56]; snprintf(dir, sizeof dir, "%s/play", book); mkdir(dir, 0755);
    snprintf(p, sizeof p, "%s/pick.txt", dir); snprintf(t, sizeof t, "%s.tmp", p);
    FILE *o = fopen(t, "w"); if (!o) return 6; fprintf(o, "%s\n", item); if (fclose(o) || rename(t, p)) { remove(t); return 6; }
    printf("picked %s\n", item); return 0;
}
