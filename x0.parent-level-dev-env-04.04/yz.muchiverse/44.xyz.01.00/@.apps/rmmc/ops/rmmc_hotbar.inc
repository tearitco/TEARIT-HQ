/* rmmc_hotbar.inc - the hotbar ASSIGNMENT, text-included by rmmc_pick_op.c and rmmc_driver.c (D234, 2026-12-08, owner: Minecraft's hotbar is 9 slots you choose, the inventory is the bigger grid; the old paged bar made slot 1 mean different things).
 * hotbar.pdl (CONFIG) is the CATALOGUE of items a player may place (SLOT | item | label | sprite). play/hotbar_assign.txt (a PREFERENCE, never a ledger row: it changes no outcome) holds 9 lines, one item per hotbar slot, `-` = empty. Missing file = the first 9 catalogue items.
 * Pure file I/O, no globals of its own beyond the arguments. Needs <stdio.h> <string.h> <limits.h> <stdlib.h> <unistd.h> <sys/stat.h>. */
#define HB_N 9
__attribute__((unused)) static int hb_catalog(const char *book, const char *item, char *label, size_t lz, char *spr, size_t sz) {   /* 1 if item is a SLOT of hotbar.pdl; label and sprite filled when asked */
    char p[PATH_MAX + 32], line[300]; snprintf(p, sizeof p, "%.4000s/hotbar.pdl", book); FILE *f = fopen(p, "r"); int ok = 0; if (!f) return 0;
    while (!ok && fgets(line, sizeof line, f)) { char a[16], it[64], lb[64], sp[128] = ""; int nf = sscanf(line, " %15[^| ] | %63[^| ] | %63[^|\n] | %127[^|\n]", a, it, lb, sp); if (nf < 3 || strcmp(a, "SLOT") || strcmp(it, item)) continue;
        for (char *e = lb + strlen(lb); e > lb && (e[-1] == ' ' || e[-1] == '\t'); ) *--e = 0; for (char *e = sp + strlen(sp); e > sp && (e[-1] == ' ' || e[-1] == '\t'); ) *--e = 0;
        if (label) snprintf(label, lz, "%s", lb); if (spr) snprintf(spr, sz, "%s", nf >= 4 ? sp : ""); ok = 1; }
    fclose(f); return ok; }
__attribute__((unused)) static void hb_assign_load(const char *book, char out[HB_N][64]) {
    for (int i = 0; i < HB_N; i++) snprintf(out[i], 64, "-");
    char p[PATH_MAX + 96], line[300]; snprintf(p, sizeof p, "%.4000s/play/hotbar_assign.txt", book); FILE *f = fopen(p, "r");
    if (f) { int i = 0; while (i < HB_N && fgets(line, sizeof line, f)) { line[strcspn(line, "\r\n")] = 0; if (line[0] && strlen(line) < 64) snprintf(out[i], 64, "%s", line); i++; } fclose(f); return; }
    snprintf(p, sizeof p, "%.4000s/hotbar.pdl", book); f = fopen(p, "r"); int i = 0; if (!f) return;   /* default: the first nine catalogue items */
    while (i < HB_N && fgets(line, sizeof line, f)) { char a[16], it[64]; if (sscanf(line, " %15[^| ] | %63[^| ]", a, it) == 2 && !strcmp(a, "SLOT")) snprintf(out[i++], 64, "%s", it); }
    fclose(f); }
__attribute__((unused)) static int hb_assign_save(const char *book, char in[HB_N][64]) {
    char d[PATH_MAX + 32], p[PATH_MAX + 96], t[PATH_MAX + 112]; snprintf(d, sizeof d, "%.4000s/play", book); mkdir(d, 0755); snprintf(p, sizeof p, "%s/hotbar_assign.txt", d); snprintf(t, sizeof t, "%s.tmp", p);
    FILE *o = fopen(t, "w"); if (!o) return 6; for (int i = 0; i < HB_N; i++) fprintf(o, "%s\n", in[i]); if (fclose(o) || rename(t, p)) { remove(t); return 6; } return 0; }
__attribute__((unused)) static void hb_hold_get(const char *book, char *out, size_t z) { char p[PATH_MAX + 96]; out[0] = 0; snprintf(p, sizeof p, "%.4000s/play/inv_hold.txt", book); FILE *f = fopen(p, "r"); if (f) { if (fgets(out, (int)z, f)) out[strcspn(out, "\r\n")] = 0; fclose(f); } }
