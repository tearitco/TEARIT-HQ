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
#include "rmmc_hotbar.inc"
int main(int argc, char **argv) {
    if (argc != 2 && !(argc == 3 && (!strcmp(argv[1], "__slot") || !strcmp(argv[1], "__assign") || !strcmp(argv[1], "__hold")))) { fprintf(stderr, "usage: rmmc_pick_op <item> | __page | __slot <1..9> | __hold <item> | __assign <1..9> | __inv_open|close|toggle\n"); return 2; }
    const char *item = argv[1]; int slotn = argc == 3 ? atoi(argv[2]) : 0;   /* __slot N = the Nth slot of the CURRENT hotbar page (the number keys 1..9) */
    int flip = !strcmp(item, "__page");   /* the hotbar page flip: not an item, a PREFERENCE (play/page.txt) */
    if (!*item || strlen(item) > 40) { fprintf(stderr, "rmmc_pick_op: bad item\n"); return 2; }
    for (const char *c = item; *c; c++) if (!((*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9') || *c == '_')) { fprintf(stderr, "rmmc_pick_op: bad item\n"); return 2; }
    char self[PATH_MAX]; if (!realpath(argv[0], self)) return 2;
    char book[PATH_MAX + 8]; snprintf(book, sizeof book, "%s", self);
    for (int i = 0; i < 3; i++) { char *s = strrchr(book, '/'); if (!s) return 2; *s = 0; }          /* <book>/ops/+x/<this> */
    if (!strcmp(item, "__hold") || !strcmp(item, "__assign") || !strcmp(item, "__unhold") || !strncmp(item, "__inv_", 6) || !strncmp(item, "__keys_", 7)) {   /* D234: the INVENTORY panel's two-step move (pick an item up, put it in a hotbar slot) and its open switch: all PREFERENCES (play/inv_hold.txt, play/hotbar_assign.txt, play/inv_panel.txt), never the ledger */
        char d6[PATH_MAX + 32], h6[PATH_MAX + 96]; snprintf(d6, sizeof d6, "%s/play", book); mkdir(d6, 0755); snprintf(h6, sizeof h6, "%s/inv_hold.txt", d6);
        if (!strcmp(item, "__unhold")) { remove(h6); printf("nothing held\n"); return 0; }
        if (!strcmp(item, "__hold")) { const char *it = argv[2]; if (!*it || strlen(it) > 40) return 2; for (const char *c = it; *c; c++) if (!((*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9') || *c == '_')) return 2;
            if (!hb_catalog(book, it, NULL, 0, NULL, 0)) { fprintf(stderr, "rmmc_pick_op: %s is not a catalogue item (hotbar.pdl)\n", it); return 2; }
            char t6[PATH_MAX + 112]; snprintf(t6, sizeof t6, "%s.tmp", h6); FILE *o6 = fopen(t6, "w"); if (!o6) return 6; fprintf(o6, "%s\n", it); if (fclose(o6) || rename(t6, h6)) { remove(t6); return 6; } printf("holding %s\n", it); return 0; }
        if (!strcmp(item, "__assign")) { int n6 = atoi(argv[2]); if (n6 < 1 || n6 > HB_N) { fprintf(stderr, "rmmc_pick_op: slot 1..9\n"); return 2; } char hold[64]; hb_hold_get(book, hold, sizeof hold); if (!hold[0]) { fprintf(stderr, "rmmc_pick_op: nothing is held\n"); return 2; }
            char as[HB_N][64]; hb_assign_load(book, as); int m = -1; for (int i = 0; i < HB_N; i++) if (!strcmp(as[i], hold)) m = i;
            char old[64]; snprintf(old, sizeof old, "%s", as[n6 - 1]); if (m >= 0 && m != n6 - 1) snprintf(as[m], 64, "%s", old);   /* Minecraft: the item that was in the target slot swaps into the slot the held one came from */
            snprintf(as[n6 - 1], 64, "%s", hold); int rc = hb_assign_save(book, as); if (rc) return rc; remove(h6); printf("slot %d = %s\n", n6, hold); return 0; }
        { char p7[PATH_MAX + 96], t7[PATH_MAX + 112]; int kp = !strncmp(item, "__keys_", 7); snprintf(p7, sizeof p7, "%s/%s", d6, kp ? "keys_panel.txt" : "inv_panel.txt"); snprintf(t7, sizeof t7, "%s.tmp", p7); const char *sfx = item + (kp ? 7 : 6); int isopen = access(p7, F_OK) == 0;
            int want = !strcmp(sfx, "open") ? 1 : !strcmp(sfx, "close") ? 0 : !strcmp(sfx, "toggle") ? !isopen : -1; if (want < 0) { fprintf(stderr, "rmmc_pick_op: unknown panel word\n"); return 2; }
            if (want && !isopen) { FILE *o7 = fopen(t7, "w"); if (!o7) return 6; fputs("open\n", o7); if (fclose(o7) || rename(t7, p7)) { remove(t7); return 6; } } else if (!want) { if (isopen && remove(p7)) return 6; remove(h6); }
            if (want) { char o8[PATH_MAX + 96]; const char *others[3] = { kp ? "inv_panel.txt" : "keys_panel.txt", "craft_panel.txt", kp ? "inv_hold.txt" : "" }; for (int i = 0; i < 3; i++) if (others[i][0]) { snprintf(o8, sizeof o8, "%s/%s", d6, others[i]); remove(o8); } }   /* one popup at a time: opening this one closes the others (D236) */   /* closing drops what was held */
            printf("%s %s\n", kp ? "keys" : "inventory", want ? "open" : "closed"); return 0; } }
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
    if (slotn) { char as[HB_N][64]; if (slotn < 1 || slotn > HB_N) { fprintf(stderr, "rmmc_pick_op: slot 1..9\n"); return 2; } hb_assign_load(book, as);   /* D234: the number keys pick the ASSIGNED slot (no pages): an empty slot changes nothing */
        if (!strcmp(as[slotn - 1], "-")) { printf("slot %d is empty\n", slotn); return 0; } item = as[slotn - 1]; if (!hb_catalog(book, item, NULL, 0, NULL, 0)) { fprintf(stderr, "rmmc_pick_op: %s is not a catalogue item\n", item); return 2; }
        char d5[PATH_MAX + 32], p5[PATH_MAX + 96], t5[PATH_MAX + 112]; snprintf(d5, sizeof d5, "%s/play", book); mkdir(d5, 0755); snprintf(p5, sizeof p5, "%s/pick.txt", d5); snprintf(t5, sizeof t5, "%s.tmp", p5);
        FILE *o5 = fopen(t5, "w"); if (!o5) return 6; fprintf(o5, "%s\n", item); if (fclose(o5) || rename(t5, p5)) { remove(t5); return 6; } printf("picked %s\n", item); return 0; }
    if (flip) { printf("the hotbar has no pages now: press e for the inventory\n"); return 0; }
    if (!ok) { fprintf(stderr, "rmmc_pick_op: %s is not a hotbar slot\n", item); return 2; }
    char dir[PATH_MAX + 32], p[PATH_MAX + 48], t[PATH_MAX + 56]; snprintf(dir, sizeof dir, "%s/play", book); mkdir(dir, 0755);
    snprintf(p, sizeof p, "%s/pick.txt", dir); snprintf(t, sizeof t, "%s.tmp", p);
    FILE *o = fopen(t, "w"); if (!o) return 6; fprintf(o, "%s\n", item); if (fclose(o) || rename(t, p)) { remove(t); return 6; }
    printf("picked %s\n", item); return 0;
}
