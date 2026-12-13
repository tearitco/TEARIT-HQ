/* transfer_op (2026-12-13): the TRANSFER ledger: where every THING is. Presence is DERIVED from ledger rows; there is no other state.
 *   transfer_op <dir> <verb> [args]      <dir> holds state/transfers.ledger; state/ is created when missing
 *   place <thing> <page> <x> <y> <z> | move <thing> <to_page> <x> <y> <z> [via] | board <thing> <vehicle> | unboard <thing> <x> <y> <z> | where <thing> | replay
 * LEDGER state/transfers.ledger, append-only, last field of every row is a chain value h=<8 hex>: 32-bit FNV-1a of (the previous row's h text, "0" for the first) followed by the row text without its h field.
 *   Row kinds (" | " separated): PLACE | thing | page | x | y | z    TRANSFER | thing | from_page | to_page | x | y | z | via    BOARD | thing | vehicle    UNBOARD | thing | page | x | y | z
 * Exit: 0 ok, 2 usage / bad argument, 3 tampered, 4 already placed, 5 no such thing, 6 aboard a vehicle: move the vehicle, 7 not on the same page, 8 not aboard, 9 invariant broken.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/transfer_op.+x ops/transfer_op.c */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#define MAXT 512
static char dirp[3000], lpath[3200];
static struct { char name[64], page[64], aboard[64], xs[32], ys[32], zs[32]; } th[MAXT];
static int nth, nrows;
static char broken[64];
static uint32_t fnv(uint32_t h, const char *s) { for (; *s; s++) { h ^= (unsigned char)*s; h *= 16777619u; } return h; }
/* chain value of a row: FNV-1a over (previous h text) + row text. */
static void chain(const char *prev, const char *row, char out[9]) { uint32_t h = fnv(2166136261u, prev); h = fnv(h, row); snprintf(out, 9, "%08x", h); }
static char lasth[9] = "0";
static int find_thing(const char *name) { for (int i = 0; i < nth; i++) if (!strcmp(th[i].name, name)) return i; return -1; }
static const char *eff_page(int i) { int cur = i; for (int s = 0; s < nth + 2; s++) { if (!th[cur].aboard[0]) break; int vndi = find_thing(th[cur].aboard); if (vndi < 0) break; cur = vndi; } return th[cur].page; }
static int valid_name(const char *s) { if (!s || !*s || strlen(s) >= 64) return 0; for (const char *p = s; *p; p++) if (*p == '|' || (unsigned char)*p < 32) return 0; return 1; }
static int valid_coord(const char *s) { if (!s || !*s || strlen(s) >= 32 || !((*s >= '0' && *s <= '9') || *s == '-' || *s == '+' || *s == '.')) return 0; char *e = NULL; strtod(s, &e); return e && e != s && *e == 0; }
static void mark_broken(const char *name) { if (!broken[0] && name && *name) snprintf(broken, sizeof broken, "%.63s", name); }
/* replay the ledger: 0 ok, or the 1-based row number of the first bad row. */
static int replay_ledger(void) {
    nth = 0; nrows = 0; broken[0] = 0; snprintf(lasth, sizeof lasth, "0");
    FILE *f = fopen(lpath, "r"); if (!f) return 0; char ln[2048]; int bad = 0;
    while (!bad && fgets(ln, sizeof ln, f)) { ln[strcspn(ln, "\r\n")] = 0; nrows++;
        char *hp = strstr(ln, " | h="); if (!hp || strlen(hp + 5) != 8) { bad = nrows; break; }
        char hv[9]; snprintf(hv, 9, "%s", hp + 5); *hp = 0; char want[9]; chain(lasth, ln, want); if (strcmp(want, hv)) { bad = nrows; break; } snprintf(lasth, sizeof lasth, "%s", hv);
        char *g[9]; int k = 0; char *c = ln; while (k < 9) { g[k++] = c; char *b = strstr(c, " | "); if (!b) break; *b = 0; c = b + 3; }
        if (!strcmp(g[0], "PLACE")) {
            if (k < 6) { bad = nrows; break; }
            if (find_thing(g[1]) >= 0) mark_broken(g[1]);
            else if (nth >= MAXT) { bad = nrows; break; }
            else { snprintf(th[nth].name, 64, "%.63s", g[1]); snprintf(th[nth].page, 64, "%.63s", g[2]); snprintf(th[nth].xs, 32, "%.31s", g[3]); snprintf(th[nth].ys, 32, "%.31s", g[4]); snprintf(th[nth].zs, 32, "%.31s", g[5]); th[nth].aboard[0] = 0; nth++; if (!g[1][0] || !g[2][0]) mark_broken(g[1]); } }
        else if (!strcmp(g[0], "TRANSFER")) {
            if (k < 8) { bad = nrows; break; }
            int i = find_thing(g[1]); if (i < 0) mark_broken(g[1]);
            else { snprintf(th[i].page, 64, "%.63s", g[3]); snprintf(th[i].xs, 32, "%.31s", g[4]); snprintf(th[i].ys, 32, "%.31s", g[5]); snprintf(th[i].zs, 32, "%.31s", g[6]); if (!g[3][0]) mark_broken(g[1]); } }
        else if (!strcmp(g[0], "BOARD")) {
            if (k < 3) { bad = nrows; break; }
            int i = find_thing(g[1]), vndi = find_thing(g[2]); if (i < 0 || vndi < 0 || i == vndi || !g[2][0]) mark_broken(g[1]);
            else snprintf(th[i].aboard, 64, "%.63s", g[2]); }
        else if (!strcmp(g[0], "UNBOARD")) {
            if (k < 6) { bad = nrows; break; }
            int i = find_thing(g[1]); if (i < 0) mark_broken(g[1]);
            else { th[i].aboard[0] = 0; snprintf(th[i].page, 64, "%.63s", g[2]); snprintf(th[i].xs, 32, "%.31s", g[3]); snprintf(th[i].ys, 32, "%.31s", g[4]); snprintf(th[i].zs, 32, "%.31s", g[5]); if (!g[2][0]) mark_broken(g[1]); } }
        else bad = nrows; }
    fclose(f); return bad; }
static int append_row(const char *row) { char h[9]; chain(lasth, row, h); char full[2600]; int n = snprintf(full, sizeof full, "%.2500s | h=%s\n", row, h); int fd = open(lpath, O_WRONLY | O_CREAT | O_APPEND, 0644); if (fd < 0) return -1; ssize_t w = write(fd, full, (size_t)n); close(fd); if (w != n) return -1; snprintf(lasth, sizeof lasth, "%s", h); return 0; }
/* first thing breaking the invariant (one page each; aboard things share their vehicle's page), or NULL. */
static const char *invariant_broken(void) {
    if (broken[0]) return broken;
    for (int i = 0; i < nth; i++) {
        if (!th[i].page[0]) return th[i].name;
        if (th[i].aboard[0]) {
            if (!strcmp(th[i].aboard, th[i].name)) return th[i].name;
            int vndi = find_thing(th[i].aboard); if (vndi < 0) return th[i].name;
            if (strcmp(th[i].page, th[vndi].page)) return th[i].name;
            int cur = i; for (int s = 0; s < nth + 1; s++) { int w = find_thing(th[cur].aboard); if (w < 0) break; cur = w; if (cur == i) return th[i].name; } } }
    return NULL; }
static void make_dirs(const char *path) { char tmp[3200]; snprintf(tmp, sizeof tmp, "%.3199s", path); for (char *p = tmp + 1; *p; p++) if (*p == '/') { *p = 0; mkdir(tmp, 0755); *p = '/'; } mkdir(tmp, 0755); }
int main(int argc, char **argv) {
    if (argc < 3 || !argv[1][0]) { fprintf(stderr, "usage: transfer_op <dir> place <thing> <page> <x> <y> <z>|move <thing> <to_page> <x> <y> <z> [via]|board <thing> <vehicle>|unboard <thing> <x> <y> <z>|where <thing>|replay\n"); return 2; }
    snprintf(dirp, sizeof dirp, "%.2900s", argv[1]); const char *v = argv[2];
    make_dirs(dirp); char sd[3100]; snprintf(sd, sizeof sd, "%s/state", dirp); make_dirs(sd); snprintf(lpath, sizeof lpath, "%s/transfers.ledger", sd);
    int bad = replay_ledger();
    if (!strcmp(v, "replay")) {
        if (bad) { printf("LEDGER TAMPERED at row %d\n", bad); return 3; }
        if (argc != 3) { fprintf(stderr, "usage: transfer_op <dir> replay\n"); return 2; }
        const char *bn = invariant_broken(); if (bn) { printf("INVARIANT BROKEN %s\n", bn); return 9; }
        int ab = 0; for (int i = 0; i < nth; i++) if (th[i].aboard[0]) ab++;
        printf("things=%d aboard=%d\n", nth, ab); return 0; }
    if (bad) { printf("LEDGER TAMPERED at row %d\n", bad); return 3; }
    if (!strcmp(v, "place")) {
        if (argc != 8 || !valid_name(argv[3]) || !valid_name(argv[4]) || !valid_coord(argv[5]) || !valid_coord(argv[6]) || !valid_coord(argv[7])) { fprintf(stderr, "bad argument\n"); return 2; }
        if (find_thing(argv[3]) >= 0) { fprintf(stderr, "already placed\n"); return 4; }
        if (nth >= MAXT) { fprintf(stderr, "bad argument\n"); return 2; }
        char row[600]; snprintf(row, sizeof row, "PLACE | %s | %s | %s | %s | %s", argv[3], argv[4], argv[5], argv[6], argv[7]);
        if (append_row(row)) return 3;
        printf("PLACED %s %s\n", argv[3], argv[4]); return 0; }
    if (!strcmp(v, "move")) {
        if ((argc != 8 && argc != 9) || !valid_name(argv[3]) || !valid_name(argv[4]) || !valid_coord(argv[5]) || !valid_coord(argv[6]) || !valid_coord(argv[7]) || (argc == 9 && !valid_name(argv[8]))) { fprintf(stderr, "bad argument\n"); return 2; }
        const char *via = argc == 9 ? argv[8] : "door"; int i = find_thing(argv[3]);
        if (i < 0) { fprintf(stderr, "no such thing\n"); return 5; }
        if (th[i].aboard[0]) { fprintf(stderr, "aboard a vehicle: move the vehicle\n"); return 6; }
        char from[64]; snprintf(from, sizeof from, "%s", eff_page(i));
        int pass[MAXT], queue[MAXT], np = 0, nq = 0; queue[nq++] = i;
        for (int qh = 0; qh < nq; qh++) { const char *veh = th[queue[qh]].name;
            for (int j = 0; j < nth; j++) { if (j == i || !th[j].aboard[0] || strcmp(th[j].aboard, veh)) continue; int seen = 0; for (int t = 0; t < np; t++) if (pass[t] == j) seen = 1; if (!seen && np < MAXT) { pass[np++] = j; queue[nq++] = j; } } }
        char row[800]; snprintf(row, sizeof row, "TRANSFER | %s | %s | %s | %s | %s | %s | %s", argv[3], from, argv[4], argv[5], argv[6], argv[7], via);
        if (append_row(row)) return 3;
        for (int t = 0; t < np; t++) { int p = pass[t]; snprintf(row, sizeof row, "TRANSFER | %s | %s | %s | %s | %s | %s | %s", th[p].name, th[p].page, argv[4], argv[5], argv[6], argv[7], th[p].aboard); if (append_row(row)) return 3; }
        printf("MOVED %s %s %s\n", argv[3], from, argv[4]); return 0; }
    if (!strcmp(v, "board")) {
        if (argc != 5 || !valid_name(argv[3]) || !valid_name(argv[4])) { fprintf(stderr, "bad argument\n"); return 2; }
        int ti = find_thing(argv[3]), vi = find_thing(argv[4]);
        if (ti < 0 || vi < 0 || ti == vi || th[ti].aboard[0] || th[vi].aboard[0] || strcmp(eff_page(ti), eff_page(vi))) { fprintf(stderr, "not on the same page\n"); return 7; }
        char row[300]; snprintf(row, sizeof row, "BOARD | %s | %s", argv[3], argv[4]); if (append_row(row)) return 3; printf("BOARDED\n"); return 0; }
    if (!strcmp(v, "unboard")) {
        if (argc != 7 || !valid_name(argv[3]) || !valid_coord(argv[4]) || !valid_coord(argv[5]) || !valid_coord(argv[6])) { fprintf(stderr, "bad argument\n"); return 2; }
        int ti = find_thing(argv[3]); if (ti < 0 || !th[ti].aboard[0]) { fprintf(stderr, "not aboard\n"); return 8; }
        char veh[64], page[64]; snprintf(veh, sizeof veh, "%s", th[ti].aboard); int vi = find_thing(veh); snprintf(page, sizeof page, "%s", vi >= 0 ? eff_page(vi) : th[ti].page);
        char row[500]; snprintf(row, sizeof row, "UNBOARD | %s | %s | %s | %s | %s", argv[3], page, argv[4], argv[5], argv[6]);
        if (append_row(row)) return 3;
        printf("UNBOARDED %s %s\n", argv[3], page); return 0; }
    if (!strcmp(v, "where")) {
        if (argc != 4 || !valid_name(argv[3])) { fprintf(stderr, "bad argument\n"); return 2; }
        int i = find_thing(argv[3]); if (i < 0) { fprintf(stderr, "no such thing\n"); return 5; }
        if (th[i].aboard[0]) { int vi = find_thing(th[i].aboard); printf("%s is aboard %s on %s\n", th[i].name, th[i].aboard, vi >= 0 ? eff_page(vi) : th[i].page); }
        else printf("%s\n", eff_page(i));
        return 0; }
    fprintf(stderr, "usage: transfer_op <dir> <verb> [args]\n"); return 2; }
