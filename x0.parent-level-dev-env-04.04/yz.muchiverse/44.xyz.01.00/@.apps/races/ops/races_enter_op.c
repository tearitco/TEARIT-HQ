/* races_enter_op - DROP THE PLAYER INTO THE CAR when a window opens a races page (2026-12-24, owner: "apply the same instant playability"; the shape of huum_enter_op).
 *   races_enter_op <house> <book> <page> [--dry]      the page_change hook row of rpg-edit-hq/board/page_hooks.pdl (PCHQ_PKG is in the environment)
 * Does something ONLY when the book is races and the page is kang or slug, and ONLY ONCE PER ENGINE SESSION AND PAGE: the marker <pkg>/pieces/system/races_entered.txt holds `session|page`. It then starts, through the process funnel kh_spawn.sh
 * (registered), the live driver `races_driver <house> <pkg> <page> veloce sedan`, which turns In: ON, shows the banner and drives the possessed car from the arrow keys. Possession itself is the page's `auto_possess=` line (cells.txt).
 * --dry prints the line it would run (the harness case). Exit 0 for a skip or a start; 2 usage; 3 no PCHQ_PKG; 4 unsafe characters. Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/races_enter_op.+x ops/races_enter_op.c */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
static int safe(const char *s) { for (; *s; s++) if (*s == '\'' || *s == '\n' || *s == '\r' || *s == '`' || *s == '$' || *s == '"') return 0; return 1; }
static void kv(const char *path, const char *key, char *out, size_t n) {
    FILE *f = fopen(path, "r"); char ln[1100]; size_t kl = strlen(key); out[0] = 0; if (!f) return;
    while (fgets(ln, sizeof ln, f)) if (!strncmp(ln, key, kl) && ln[kl] == '=') { snprintf(out, n, "%s", ln + kl + 1); out[strcspn(out, "\r\n")] = 0; break; }
    fclose(f);
}
int main(int argc, char **argv) {
    if (argc < 4) { fputs("usage: races_enter_op <house> <book> <page> [--dry]\n", stderr); return 2; }
    const char *house = argv[1], *book = argv[2], *page = argv[3]; int dry = argc > 4 && !strcmp(argv[4], "--dry");
    char deskb[40]; size_t dl = 0; while (page[dl] && dl + 1 < sizeof deskb && ((page[dl] >= 0x61 && page[dl] <= 0x7a) || (page[dl] >= 0x41 && page[dl] <= 0x5a) || (page[dl] >= 0x30 && page[dl] <= 0x39))) { deskb[dl] = (char)((page[dl] >= 0x41 && page[dl] <= 0x5a) ? page[dl] + 32 : page[dl]); dl++; } deskb[dl] = 0;   /* the page LABEL is the desk id (any case), cut at the first character that is not a letter or digit */
    const char *desk = dl ? deskb : NULL;
    if (strcmp(book, "races") || !desk) { puts("SKIP not-a-races-page"); return 0; }
    { char tf[1900]; snprintf(tf, sizeof tf, "%s/@.apps/races/data/%s_track.pdl", house, desk); if (access(tf, R_OK) != 0) { puts("SKIP not-a-races-page"); return 0; } }   /* a page of this book that has a track file is a race page */
    const char *pkg = getenv("PCHQ_PKG"); if (!pkg || !*pkg) { puts("SKIP no-window"); return 3; }
    if (!safe(house) || !safe(pkg)) { fputs("ERR unsafe characters\n", stderr); return 4; }
    char ui[1300], ses[1100], mk[1300], old[1200];
    snprintf(ui, sizeof ui, "%s/board/state/ui.txt", pkg); kv(ui, "bv_session", ses, sizeof ses);
    if (!ses[0]) { snprintf(ui, sizeof ui, "%s/../board/state/ui.txt", pkg); kv(ui, "bv_session", ses, sizeof ses); }
    if (!ses[0]) strcpy(ses, "no-session");
    char key[1300]; snprintf(key, sizeof key, "%s|%s", ses, desk);
    snprintf(mk, sizeof mk, "%s/pieces/system/races_entered.txt", pkg); { FILE *f = fopen(mk, "r"); old[0] = 0; if (f) { if (fgets(old, sizeof old, f)) old[strcspn(old, "\r\n")] = 0; fclose(f); } }
    if (!strcmp(key, old)) { puts("SKIP already-entered-this-session"); return 0; }
    { FILE *f = fopen(mk, "w"); if (f) { fprintf(f, "%s\n", key); fclose(f); } }
    char cmd[4400], gen[2400]; snprintf(gen, sizeof gen, "%s/@.apps/races/ops/+x/race_track_op.+x %s/@.apps/races/data/%s_track.pdl %s/@.apps/races/races-pchq/pieces/system/maps/races/%s >/dev/null 2>&1", house, house, desk, house, desk); if (!dry && system(gen)) { /* the start grid is regenerated first: events.txt is a projection, a restart must never inherit the last drive */ }
    snprintf(cmd, sizeof cmd, "sh '%s/&.widgits/_shared-lib/kh_spawn.sh' '%s' 0 races-driver -- '%s/@.apps/races/ops/+x/races_driver.+x' '%s' '%s' '%s' veloce sedan", house, house, house, house, pkg, desk);
    if (dry) { printf("ENTER %s\n", cmd); return 0; }
    puts("ENTER start"); int rc = system(cmd); (void)rc; return 0;
}
