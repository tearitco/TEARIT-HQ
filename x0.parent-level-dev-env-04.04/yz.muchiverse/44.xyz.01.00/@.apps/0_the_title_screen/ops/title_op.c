/* title_op (2026-12-13, Spike A of RESPONSE-PLAN-MOTHRA-BASE...): the logic of a game START SCREEN and the CLONE ledger. Rows are data, the ledger is the only authority.
 *   title_op <app_dir> <verb> [args]      <app_dir> holds options.pdl; state/ is created when missing
 *   show | new_clone <name...> | load | pick <id> | kill <id> | centroid | stub <name> | replay | shop <dept> | inventory [id] | buggy <id> take/return | order <id> <item> <qty> <dest> <now_ms> | delivered <dest> <now_ms> | blueprints [id]   (STORE 2026-12-14: ledger row BUY | clone | item | qty | unit_price; act buy_<id> buys one; store/stock.pdl is data)
 * DATA options.pdl (" | " separated, '#' comments): OPTION | id | LABEL | action    RULE | key | number   (clone_cost, start_tears, name_max)
 * LEDGER state/clones.ledger, append-only, last field of every row is a chain value h=<8 hex>: 32-bit FNV-1a of (the previous row's h text, "0" for the first) followed by the row text without its h field.
 *   Row kinds: GRANT | tears | n    CLONE_NEW | id | name | cost    CLONE_DEAD | id    ACTIVE | id.   tears = start_tears + GRANT - cost of CLONE_NEW rows.
 *   MOTION AND MISSIONS (2026-12-13): POS | id | x | y (where a clone stands; the LAST row wins)   MISSION_START | mission id | clone id   MISSION_DONE | mission id | clone id (a reward is a separate GRANT row). Missions are DATA: missions.pdl  MISSION | id | title | giver action | goal action | reward.
 *   Verbs: where [id] (prints "<id> POS x y" or "<id> POS none")  place <id> <x> <y> (appends POS; the caller, title_driver, has already asked title_step whether the move is legal)  act <id> <action> (a hotspot action: starts a mission whose giver is the action, or finishes a started mission whose goal is the action and grants its reward; otherwise "ACT <action>: not yet")  missions [id] (each mission and its state for that clone).
 * Exit: 0 ok, 2 usage / bad argument, 3 tampered or unreadable data, 4 not enough tears, 5 no such living clone, 6 centroid refused.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/title_op.+x ops/title_op.c */
#define _POSIX_C_SOURCE 200809L
#define _DEFAULT_SOURCE   /* 2026-12-15: realpath() is hidden by _POSIX_C_SOURCE alone on glibc 2.36 (debil, Debian 12); found by the mirror run */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#define MAXO 16
#define MAXC 64
static char app[3000], lpath[3200];
static struct { char id[40], label[80], action[80]; } opt[MAXO]; static int nopt;
static long clone_cost = 1, start_tears = 3, name_max = 24, busted_pct = 20, ko_pct = 30;   /* busted_pct / ko_pct: the share of tears lost when busted (jail) or killed (hospital), GAME CONVENTION (owner 2026-12-14: "lose some money / items") */
static struct { char id[16], name[100], page[40], mnt[24]; int dead, haspos, px, py, buggy; } cl[MAXC]; static int ncl; static char active[16] = "none"; static long tears; static int nrows;
/* MISSIONS (missions.pdl, data) and their progress (ledger rows MISSION_START / MISSION_DONE) */
static struct { char id[24], title[100], giver[24], goal[24], after[24], need[200]; long reward; } ms[16]; static int nms;
static struct { char mid[24], clone[16]; int done; } pr[128]; static int npr;
/* VEHICLES (vehicles.pdl, data) and recoveries (ledger rows VEHICLE_RECOVERED) */
static struct { char id[24], label[60], cls[16]; } vt[16]; static int nvt;
static struct { char id[24], type[24], name[60], start[8]; int recovered, bought; long price; } vh[32]; static int nvh;
/* THE STORE (2026-12-14, design BOOK 16.game/ITEM-CATALOG-WALMART-...): store/stock.pdl STOCK rows (data) and the BAGS derived from the ledger rows BUY | clone | item | qty | unit_price (the price is IN the row) */
static struct { char id[40], name[64], dept[20]; long price; } st[1200]; static int nst;
/* THE BUGGY AND ORDERS (2026-12-14, design BOOK 16.game/ITEM-CATALOG-... roadmap W3, W4): ledger rows BUGGY | clone | take|return (holding a buggy raises the carry limit) and ORDER | clone | item | qty | unit_price | dest | tick_ms (paid now, DELIVERED when now >= tick + the destination's lead time: nothing about delivery is stored). Destinations are data: destinations.pdl  DEST | id | label | lead_ms. */
static long carry_plain = 5, carry_buggy = 40;   /* RULE rows carry_plain / carry_buggy: GAME CONVENTION, how many items a clone can hold by hand or with a buggy */
static struct { char id[24], label[60]; long lead; } ds[16]; static int nds;
static struct { char clone[16], item[40], dest[24]; long qty, tick; } od[600]; static int nod;
static struct { char clone[16], item[40]; long qty; } inv[600]; static int ninv;
static long bagqty(const char *clone) { long n = 0; for (int i = 0; i < ninv; i++) if (!strcmp(inv[i].clone, clone)) n += inv[i].qty; return n; }
static long carry_limit(int i) { return cl[i].buggy ? carry_buggy : carry_plain; }   /* by hand or with a buggy */
static int id_ok(const char *s) { if (!*s || strlen(s) > 39) return 0; for (; *s; s++) if (!((*s >= 'a' && *s <= 'z') || (*s >= '0' && *s <= '9') || *s == '_')) return 0; return 1; }
static void inv_add(const char *clone, const char *item, long qty) { for (int i = 0; i < ninv; i++) if (!strcmp(inv[i].clone, clone) && !strcmp(inv[i].item, item)) { inv[i].qty += qty; return; } if (ninv < 600) { snprintf(inv[ninv].clone, 16, "%.15s", clone); snprintf(inv[ninv].item, 40, "%.39s", item); inv[ninv].qty = qty; ninv++; } }
/* DRIVING AND NEEDS (2026-12-14, owner: missions "from the base to town, buy supplies for the dorm, test drive and buy a truck"; the rmmc car was looked at and its physics REUSED).
 * A clone MOUNTS a ground vehicle: ledger rows MOUNT | clone | vehicle | test|own and DISMOUNT | clone (a PAGE row ends a drive too). The distance driven is DERIVED from the POS rows written while mounted (nothing stored).
 * Speed: vox_op derive <app>/vehicle_data (the rmmc vehicle rules: PART rows -> mass -> top speed, nothing stored); cells per key = top speed x drive_key_ms / cell_um, clamped to drive_max_cells: a GAME CONVENTION in options.pdl (RULE drive_key_ms, cell_um, drive_max_cells; TOOL | vox_op | path from the app).
 * A MISSION may carry `after` (a mission the clone must have DONE first) and `need` (comma tokens bag:<item>:<n>, owns:<vehicle>, drove:<vehicle>:<cells>), both checked from the ledger. */
static long drive_key_ms = 1000, cell_um = 2000000, drive_max_cells = 12, test_cells = 30; static char vox_tool[200] = "";   /* test_cells: the dealer sells a vehicle only to a clone that drove it this many cells (RULE test_drive_cells, GAME CONVENTION) */
static struct { char clone[16], veh[24]; long cells; } dr[64]; static int ndr;
static void dr_add(const char *clone, const char *veh, long n) { for (int i = 0; i < ndr; i++) if (!strcmp(dr[i].clone, clone) && !strcmp(dr[i].veh, veh)) { dr[i].cells += n; return; } if (ndr < 64) { snprintf(dr[ndr].clone, 16, "%.15s", clone); snprintf(dr[ndr].veh, 24, "%.23s", veh); dr[ndr].cells = n; ndr++; } }
static long dr_get(const char *clone, const char *veh) { for (int i = 0; i < ndr; i++) if (!strcmp(dr[i].clone, clone) && !strcmp(dr[i].veh, veh)) return dr[i].cells; return 0; }
static long bagitem(const char *clone, const char *item) { for (int i = 0; i < ninv; i++) if (!strcmp(inv[i].clone, clone) && !strcmp(inv[i].item, item)) return inv[i].qty; return 0; }
static int veh_index(const char *id) { for (int i = 0; i < nvh; i++) if (!strcmp(vh[i].id, id)) return i; return -1; }
static int veh_ground(int vi) { for (int t = 0; t < nvt; t++) if (!strcmp(vt[t].id, vh[vi].type)) return !strcmp(vt[t].cls, "ground"); return 0; }
/* a clone may mount a ground vehicle when it is not mounted already: a TEST drive needs a vehicle still for sale on the lot, an OWN drive needs one bought, recovered or already at the base */
static int can_mount(int hit, int vi, int test) { if (hit < 0 || vi < 0 || cl[hit].mnt[0] || !veh_ground(vi)) return 0; if (test) return !strcmp(vh[vi].start, "lot") && !vh[vi].bought; return vh[vi].bought || !strcmp(vh[vi].start, "base") || vh[vi].recovered; }
static int unmet(const char *clone, const char *need, char *why, size_t wn) {   /* how many needs are not met; `why` lists them in words */
    int bad = 0; size_t o = 0; why[0] = 0; if (!need[0] || !strcmp(need, "-")) return 0;
    char buf[200]; snprintf(buf, sizeof buf, "%.199s", need);
    for (char *t = strtok(buf, ","); t; t = strtok(NULL, ",")) {
        char kind[12] = "", nm[40] = "", one[120]; long n = 0; int c = sscanf(t, "%11[^:]:%39[^:]:%ld", kind, nm, &n); int ok;
        if (!strcmp(kind, "bag") && c == 3) { ok = bagitem(clone, nm) >= n; snprintf(one, sizeof one, "%ld x %s (you have %ld)", n, nm, bagitem(clone, nm)); }
        else if (!strcmp(kind, "owns") && c >= 2) { int vi = veh_index(nm); ok = vi >= 0 && vh[vi].bought; snprintf(one, sizeof one, "to own %s", nm); }
        else if (!strcmp(kind, "drove") && c == 3) { ok = dr_get(clone, nm) >= n; snprintf(one, sizeof one, "to drive %s %ld cells (you drove %ld)", nm, n, dr_get(clone, nm)); }
        else { ok = 0; snprintf(one, sizeof one, "a need this op does not know: %.60s", t); }
        if (!ok) { bad++; o += (size_t)snprintf(why + o, wn - o, "%s%s", o ? ", " : "", one); if (o >= wn) o = wn - 1; } }
    return bad; }
static long veh_cells_per_key(int vi) {   /* 0 = no tool, no model or no answer (the vehicle cannot be driven) */
    if (!vox_tool[0] || vi < 0 || !id_ok(vh[vi].type) || strchr(app, 0x27) || strchr(vox_tool, 0x27)) return 0;
    char cmd[6400]; snprintf(cmd, sizeof cmd, "'%s/%s' derive '%s/vehicle_data' /dev/null %s 2>/dev/null", app, vox_tool, app, vh[vi].type);
    FILE *p = popen(cmd, "r"); if (!p) return 0; char buf[600]; size_t n = fread(buf, 1, sizeof buf - 1, p); buf[n] = 0; pclose(p);
    char *t = strstr(buf, "top_um="); if (!t) return 0; long top = atol(t + 7); if (top <= 0 || cell_um <= 0) return 0;
    long c = top / 1000 * drive_key_ms / cell_um; if (c < 1) c = 1; if (c > drive_max_cells) c = drive_max_cells; return c; }
static void trim(char *s) { char *e = s + strlen(s); while (e > s && (e[-1] == ' ' || e[-1] == '\n' || e[-1] == '\r')) *--e = 0; char *b = s; while (*b == ' ') b++; if (b != s) memmove(s, b, strlen(b) + 1); }
static void load_options(void) {
    char p[3100], ln[400]; snprintf(p, sizeof p, "%s/options.pdl", app); FILE *f = fopen(p, "r"); if (!f) { fprintf(stderr, "title_op: no options.pdl\n"); exit(3); }
    while (fgets(ln, sizeof ln, f)) { char *g[4]; int k = 0; char *c = ln; while (k < 4) { g[k++] = c; char *b = strstr(c, " | "); if (!b) break; *b = 0; c = b + 3; } for (int i = 0; i < k; i++) trim(g[i]);
        if (g[0][0] == '#') continue;
        if (!strcmp(g[0], "OPTION") && k >= 4 && nopt < MAXO) { snprintf(opt[nopt].id, 40, "%.39s", g[1]); snprintf(opt[nopt].label, 80, "%.79s", g[2]); snprintf(opt[nopt].action, 80, "%.79s", g[3]); nopt++; }
        else if (!strcmp(g[0], "RULE") && k >= 3) { long v = atol(g[2]); if (!strcmp(g[1], "clone_cost")) clone_cost = v; else if (!strcmp(g[1], "start_tears")) start_tears = v; else if (!strcmp(g[1], "name_max")) name_max = v; else if (!strcmp(g[1], "busted_pct")) busted_pct = v; else if (!strcmp(g[1], "ko_pct")) ko_pct = v; else if (!strcmp(g[1], "carry_plain")) carry_plain = v; else if (!strcmp(g[1], "carry_buggy")) carry_buggy = v; else if (!strcmp(g[1], "drive_key_ms")) drive_key_ms = v; else if (!strcmp(g[1], "cell_um")) cell_um = v; else if (!strcmp(g[1], "drive_max_cells")) drive_max_cells = v; else if (!strcmp(g[1], "test_drive_cells")) test_cells = v; }
        else if (!strcmp(g[0], "TOOL") && k >= 3 && !strcmp(g[1], "vox_op")) snprintf(vox_tool, sizeof vox_tool, "%.199s", g[2]); }
    fclose(f); }
static uint32_t fnv(uint32_t h, const char *s) { for (; *s; s++) { h ^= (unsigned char)*s; h *= 16777619u; } return h; }
/* chain value of a row: FNV-1a over (previous h text) + row text. */
static void chain(const char *prev, const char *row, char out[9]) { uint32_t h = fnv(2166136261u, prev); h = fnv(h, row); snprintf(out, 9, "%08x", h); }
static char lasth[9] = "0";
/* replay the ledger: 0 ok, or the 1-based row number of the first bad row. */
static int replay_ledger(void) {
    for (int i = 0; i < nvh; i++) { vh[i].recovered = 0; vh[i].bought = 0; } ndr = 0;
    nrows = 0; ncl = 0; npr = 0; ninv = 0; nod = 0; tears = start_tears; snprintf(active, sizeof active, "none"); snprintf(lasth, sizeof lasth, "0");
    FILE *f = fopen(lpath, "r"); if (!f) return 0; char ln[600]; int bad = 0;
    while (!bad && fgets(ln, sizeof ln, f)) { ln[strcspn(ln, "\r\n")] = 0; nrows++;
        char *hp = strstr(ln, " | h="); if (!hp || strlen(hp + 5) != 8) { bad = nrows; break; }
        char hv[9]; snprintf(hv, 9, "%s", hp + 5); *hp = 0; char want[9]; chain(lasth, ln, want); if (strcmp(want, hv)) { bad = nrows; break; } snprintf(lasth, sizeof lasth, "%s", hv);
        char *g[8]; int k = 0; char *c = ln; while (k < 8) { g[k++] = c; char *b = strstr(c, " | "); if (!b) break; *b = 0; c = b + 3; }
        if (!strcmp(g[0], "GRANT") && k >= 3) tears += atol(g[2]);
        else if (!strcmp(g[0], "CLONE_NEW") && k >= 4 && ncl < MAXC) { snprintf(cl[ncl].id, 16, "%.15s", g[1]); snprintf(cl[ncl].name, 100, "%.99s", g[2]); snprintf(cl[ncl].page, 40, "mothra_base"); cl[ncl].haspos = 0; cl[ncl].dead = 0; cl[ncl].buggy = 0; cl[ncl].mnt[0] = 0; ncl++; tears -= atol(g[3]); }
        else if (!strcmp(g[0], "CLONE_DEAD") && k >= 2) { for (int i = 0; i < ncl; i++) if (!strcmp(cl[i].id, g[1])) cl[i].dead = 1; if (!strcmp(active, g[1])) snprintf(active, sizeof active, "none"); }
        else if (!strcmp(g[0], "ACTIVE") && k >= 2) snprintf(active, sizeof active, "%.15s", g[1]);
        else if (!strcmp(g[0], "PAGE") && k >= 3) { int hit = -1; for (int i = 0; i < ncl; i++) if (!cl[i].dead && !strcmp(cl[i].id, g[1])) hit = i; if (hit < 0) bad = nrows; else { snprintf(cl[hit].page, 40, "%.39s", g[2]); cl[hit].haspos = 0; cl[hit].mnt[0] = 0; } }
        else if ((!strcmp(g[0], "BUSTED") || !strcmp(g[0], "KO")) && k >= 4) { int hit = -1; for (int i = 0; i < ncl; i++) if (!cl[i].dead && !strcmp(cl[i].id, g[1])) hit = i; long lost = atol(g[2]); if (hit < 0 || lost < 0 || lost > tears) bad = nrows; else { tears -= lost; snprintf(cl[hit].page, 40, "%s", g[0][0] == 'B' ? "jail" : "hospital"); cl[hit].haspos = 0; cl[hit].mnt[0] = 0; } }   /* BUSTED goes to the JAIL page, KO (killed by a cop) to the HOSPITAL page, both teleports; the row IS the move (one fact, one row); g[3] = items lost, always 0 until the bag exists (a hook, owner 2026-12-14) */
        else if (!strcmp(g[0], "VEHICLE_RECOVERED") && k >= 3) { int hit = -1; for (int i = 0; i < nvh; i++) if (!strcmp(vh[i].id, g[1]) && !strcmp(vh[i].start, "garage") && !vh[i].recovered) hit = i; if (hit < 0) bad = nrows; else vh[hit].recovered = 1; }
        else if (!strcmp(g[0], "POS") && k >= 4) { int hit = -1; for (int i = 0; i < ncl; i++) if (!cl[i].dead && !strcmp(cl[i].id, g[1])) hit = i; if (hit < 0) bad = nrows; else { if (cl[hit].mnt[0] && cl[hit].haspos) dr_add(g[1], cl[hit].mnt, labs((long)atoi(g[2]) - cl[hit].px) + labs((long)atoi(g[3]) - cl[hit].py));   /* driving: the distance is the POS rows written while mounted */
            cl[hit].haspos = 1; cl[hit].px = atoi(g[2]); cl[hit].py = atoi(g[3]); } }
        else if (!strcmp(g[0], "DELIVER") && k >= 5) { int hit = -1; for (int i = 0; i < ncl; i++) if (!cl[i].dead && !strcmp(cl[i].id, g[1])) hit = i; long q = atol(g[3]);   /* DELIVER | clone | item | qty | mission: supplies leave the bag when a mission is handed in; more than the bag holds is a tampered ledger */
            if (hit < 0 || !id_ok(g[2]) || q < 1 || q > 99 || bagitem(g[1], g[2]) < q) bad = nrows; else inv_add(g[1], g[2], -q); }
        else if (!strcmp(g[0], "VEHICLE_BOUGHT") && k >= 4) { int hit = -1; for (int i = 0; i < ncl; i++) if (!cl[i].dead && !strcmp(cl[i].id, g[1])) hit = i; int vi = veh_index(g[2]); long pc = atol(g[3]);   /* VEHICLE_BOUGHT | clone | vehicle | price: only a vehicle for sale on the lot, once, within the tears */
            if (hit < 0 || vi < 0 || strcmp(vh[vi].start, "lot") || vh[vi].bought || pc < 1 || pc > tears) bad = nrows; else { tears -= pc; vh[vi].bought = 1; } }
        else if (!strcmp(g[0], "MOUNT") && k >= 4) { int hit = -1; for (int i = 0; i < ncl; i++) if (!cl[i].dead && !strcmp(cl[i].id, g[1])) hit = i; int vi = veh_index(g[2]); int test = !strcmp(g[3], "test");   /* MOUNT | clone | vehicle | test|own */
            if (!test && strcmp(g[3], "own")) bad = nrows; else if (!can_mount(hit, vi, test)) bad = nrows; else snprintf(cl[hit].mnt, sizeof cl[hit].mnt, "%.23s", g[2]); }
        else if (!strcmp(g[0], "DISMOUNT") && k >= 2) { int hit = -1; for (int i = 0; i < ncl; i++) if (!cl[i].dead && !strcmp(cl[i].id, g[1])) hit = i; if (hit < 0 || !cl[hit].mnt[0]) bad = nrows; else cl[hit].mnt[0] = 0; }
        else if (!strcmp(g[0], "MISSION_START") && k >= 3 && npr < 128) { snprintf(pr[npr].mid, 24, "%.23s", g[1]); snprintf(pr[npr].clone, 16, "%.15s", g[2]); pr[npr].done = 0; npr++; }
        else if (!strcmp(g[0], "MISSION_DONE") && k >= 3) { int hit = -1; for (int i = 0; i < npr; i++) if (!pr[i].done && !strcmp(pr[i].mid, g[1]) && !strcmp(pr[i].clone, g[2])) hit = i; if (hit < 0) bad = nrows; else pr[hit].done = 1; }
        else if (!strcmp(g[0], "BUY") && k >= 5) { int hit = -1; for (int i = 0; i < ncl; i++) if (!cl[i].dead && !strcmp(cl[i].id, g[1])) hit = i; long q = atol(g[3]), up = atol(g[4]);   /* BUY | clone | item | qty | unit_price: a living clone, an id, 1..99 of it, a price of at least 1, and the total must be within the tears it has (a hand-edited row that overspends is a tampered ledger) */
            if (hit < 0 || !id_ok(g[2]) || q < 1 || q > 99 || up < 1 || q * up > tears || bagqty(g[1]) + q > carry_limit(hit)) bad = nrows; else { tears -= q * up; inv_add(g[1], g[2], q); } }
        else if (!strcmp(g[0], "BUGGY") && k >= 3) { int hit = -1; for (int i = 0; i < ncl; i++) if (!cl[i].dead && !strcmp(cl[i].id, g[1])) hit = i; int take = !strcmp(g[2], "take"), ret = !strcmp(g[2], "return");   /* BUGGY | clone | take|return: you cannot take a second buggy or return one you do not hold */
            if (hit < 0 || (!take && !ret) || (take && cl[hit].buggy) || (ret && !cl[hit].buggy)) bad = nrows; else if (ret && bagqty(g[1]) > carry_plain) bad = nrows; else cl[hit].buggy = take; }
        else if (!strcmp(g[0], "ORDER") && k >= 7) { int hit = -1; for (int i = 0; i < ncl; i++) if (!cl[i].dead && !strcmp(cl[i].id, g[1])) hit = i; long q = atol(g[3]), up = atol(g[4]), tk = atol(g[6]); int dok = 0; for (int i = 0; i < nds; i++) if (!strcmp(ds[i].id, g[5])) dok = 1;   /* ORDER | clone | item | qty | unit_price | dest | tick_ms: paid now, delivered later (derived); a hand-edited row that overspends or names no destination is a tampered ledger */
            if (hit < 0 || !id_ok(g[2]) || q < 1 || q > 99 || up < 1 || !dok || tk < 0 || q * up > tears || nod >= 600) bad = nrows; else { tears -= q * up; snprintf(od[nod].clone, 16, "%.15s", g[1]); snprintf(od[nod].item, 40, "%.39s", g[2]); snprintf(od[nod].dest, 24, "%.23s", g[5]); od[nod].qty = q; od[nod].tick = tk; nod++; } }
        else bad = nrows; }
    fclose(f); return bad; }
static int append_row(const char *row) { char h[9]; chain(lasth, row, h); char full[1500]; int n = snprintf(full, sizeof full, "%.1400s | h=%s\n", row, h); int fd = open(lpath, O_WRONLY | O_CREAT | O_APPEND, 0644); if (fd < 0) return -1; ssize_t w = write(fd, full, (size_t)n); close(fd); if (w != n) return -1; snprintf(lasth, sizeof lasth, "%s", h); return 0; }
static int living(void) { int n = 0; for (int i = 0; i < ncl; i++) if (!cl[i].dead) n++; return n; }
static int find_living(const char *id) { for (int i = 0; i < ncl; i++) if (!cl[i].dead && !strcmp(cl[i].id, id)) return i; return -1; }
static void load_vehicles(void) {
    char p[3100], ln[500]; snprintf(p, sizeof p, "%s/vehicles.pdl", app); FILE *f = fopen(p, "r"); nvt = 0; nvh = 0; if (!f) return;
    while (fgets(ln, sizeof ln, f)) { char *g[6]; int k = 0; char *c = ln; while (k < 6) { g[k++] = c; char *b = strstr(c, " | "); if (!b) break; *b = 0; c = b + 3; } for (int i = 0; i < k; i++) trim(g[i]);
        if (g[0][0] == 0x23) continue;
        if (!strcmp(g[0], "VTYPE") && k >= 4 && nvt < 16) { snprintf(vt[nvt].id, 24, "%.23s", g[1]); snprintf(vt[nvt].label, 60, "%.59s", g[2]); snprintf(vt[nvt].cls, 16, "%.15s", g[3]); nvt++; }
        else if (!strcmp(g[0], "VEHICLE") && k >= 5 && nvh < 32) { snprintf(vh[nvh].id, 24, "%.23s", g[1]); snprintf(vh[nvh].type, 24, "%.23s", g[2]); snprintf(vh[nvh].name, 60, "%.59s", g[3]); snprintf(vh[nvh].start, 8, "%.7s", g[4]); vh[nvh].recovered = 0; vh[nvh].bought = 0; vh[nvh].price = k >= 6 ? atol(g[5]) : 0; nvh++; } }
    fclose(f); }
/* a generated PAGE description (rooms rows) written next to the ledger as a projection; safe to delete, rebuilt by the verb that wrote it */
static void write_page(const char *name, const char *text) { char p[3300]; snprintf(p, sizeof p, "%s/state/%s", app, name); FILE *f = fopen(p, "w"); if (f) { fputs(text, f); fclose(f); } }
static void load_missions(void) {
    char p[3100], ln[500]; snprintf(p, sizeof p, "%s/missions.pdl", app); FILE *f = fopen(p, "r"); nms = 0; if (!f) return;
    while (fgets(ln, sizeof ln, f)) { char *g[8]; int k = 0; char *c = ln; while (k < 8) { g[k++] = c; char *b = strstr(c, " | "); if (!b) break; *b = 0; c = b + 3; } for (int i = 0; i < k; i++) trim(g[i]);
        if (g[0][0] == 0x23 || strcmp(g[0], "MISSION") || k < 6 || nms >= 16) continue;
        snprintf(ms[nms].id, 24, "%.23s", g[1]); snprintf(ms[nms].title, 100, "%.99s", g[2]); snprintf(ms[nms].giver, 24, "%.23s", g[3]); snprintf(ms[nms].goal, 24, "%.23s", g[4]); ms[nms].reward = atol(g[5]); snprintf(ms[nms].after, 24, "%.23s", k >= 7 ? g[6] : "-"); snprintf(ms[nms].need, 200, "%.199s", k >= 8 ? g[7] : "-"); nms++; }
    fclose(f); }
static void load_dests(void) {   /* destinations.pdl: DEST | id | label | lead_ms (the time an order takes to arrive; GAME CONVENTION numbers in the data) */
    char p[3100], ln[300]; snprintf(p, sizeof p, "%s/destinations.pdl", app); FILE *f = fopen(p, "r"); nds = 0; if (!f) return;
    while (fgets(ln, sizeof ln, f)) { char *g[8]; int k = 0; char *c = ln; while (k < 8) { g[k++] = c; char *b = strstr(c, " | "); if (!b) break; *b = 0; c = b + 3; } for (int i = 0; i < k; i++) trim(g[i]);
        if (g[0][0] == 0x23 || strcmp(g[0], "DEST") || k < 4 || nds >= 16 || !id_ok(g[1]) || atol(g[3]) < 0) continue;
        snprintf(ds[nds].id, 24, "%.23s", g[1]); snprintf(ds[nds].label, 60, "%.59s", g[2]); ds[nds].lead = atol(g[3]); nds++; }
    fclose(f); }
static void load_stock(void) {   /* store/stock.pdl: STOCK | dept | id | name | type | price | unit | source (a bad or duplicate row is skipped: item_op check is the judge) */
    char p[3100], ln[500]; snprintf(p, sizeof p, "%s/store/stock.pdl", app); FILE *f = fopen(p, "r"); nst = 0; if (!f) return;
    while (fgets(ln, sizeof ln, f)) { char *g[8]; int k = 0; char *c = ln; while (k < 8) { g[k++] = c; char *b = strstr(c, " | "); if (!b) break; *b = 0; c = b + 3; } for (int i = 0; i < k; i++) trim(g[i]);
        if (g[0][0] == 0x23 || strcmp(g[0], "STOCK") || k < 8 || nst >= 1200 || !id_ok(g[2]) || atol(g[5]) < 1) continue;
        int dup = 0; for (int i = 0; i < nst; i++) if (!strcmp(st[i].id, g[2])) dup = 1; if (dup) continue;
        snprintf(st[nst].dept, 20, "%.19s", g[1]); snprintf(st[nst].id, 40, "%.39s", g[2]); snprintf(st[nst].name, 64, "%.63s", g[3]); st[nst].price = atol(g[5]); nst++; }
    fclose(f); }
static int pr_find(const char *mid, const char *clone, int want_open) { for (int i = 0; i < npr; i++) if (!strcmp(pr[i].mid, mid) && !strcmp(pr[i].clone, clone) && (!want_open || !pr[i].done)) return i; return -1; }
static int pr_done(const char *mid, const char *clone) { for (int i = 0; i < npr; i++) if (pr[i].done && !strcmp(pr[i].mid, mid) && !strcmp(pr[i].clone, clone)) return 1; return 0; }
static int deliver_needs(const char *clone, const char *need, const char *mid) {   /* handing in a mission: its bag needs leave the bag, one DELIVER row each (0 ok, -1 a write failed) */
    char buf[200]; snprintf(buf, sizeof buf, "%.199s", need);
    if (!need[0] || !strcmp(need, "-")) { return 0; }
    for (char *t = strtok(buf, ","); t; t = strtok(NULL, ",")) { char kind[12] = "", nm[40] = ""; long n = 0;
        if (sscanf(t, "%11[^:]:%39[^:]:%ld", kind, nm, &n) == 3 && !strcmp(kind, "bag")) { char row[300]; snprintf(row, sizeof row, "DELIVER | %.15s | %.39s | %ld | %.23s", clone, nm, n, mid); if (append_row(row)) return -1; inv_add(clone, nm, -n); } }
    return 0; }
static void write_ui(const char *status) {
    char up[3200]; snprintf(up, sizeof up, "%s/state/ui.txt", app); FILE *f = fopen(up, "w"); char buf[3000]; int n = 0;
    n += snprintf(buf + n, sizeof buf - (size_t)n, "title=THE TITLE SCREEN\nn_option=%d\n", nopt);
    for (int i = 0; i < nopt; i++) n += snprintf(buf + n, sizeof buf - (size_t)n, "option_%d_id=%s\noption_%d_label=%s\noption_%d_action=%s\n", i + 1, opt[i].id, i + 1, opt[i].label, i + 1, opt[i].action);
    n += snprintf(buf + n, sizeof buf - (size_t)n, "tears=%ld\nclones=%d\nactive=%s\nstatus=%s\n", tears, living(), active, status);
    fputs(buf, stdout); if (f) { fputs(buf, f); fclose(f); } }
/* PAGE MODE (verbgen pages, 2026-12-13): an event page runs  title_op <verb>  with the argument in env GAME_ARG and the app found from this binary's own path (<app>/ops/+x/title_op.+x), like rmmc_verb. */
static int is_app_dir(const char *d) { char p[3300]; snprintf(p, sizeof p, "%s/options.pdl", d); return access(p, R_OK) == 0; }
int main(int argc, char **argv) {
    char *xv[8]; char gbuf[400]; /* page mode: first argument is a verb, not a folder */
    if (argc >= 2 && !is_app_dir(argv[1])) { char rp[4200]; if (!realpath(argv[0], rp)) return 3; for (int k = 0; k < 3; k++) { char *sl = strrchr(rp, '/'); if (!sl) return 3; *sl = 0; }
        if (!is_app_dir(rp)) { fprintf(stderr, "title_op: no options.pdl beside the op\n"); return 3; }
        int n = 0; xv[n++] = argv[0]; xv[n++] = rp; xv[n++] = argv[1]; const char *ga = getenv("GAME_ARG"); if (ga && ga[0]) { snprintf(gbuf, sizeof gbuf, "%s", ga); for (char *t = strtok(gbuf, " "); t && n < 8; t = strtok(NULL, " ")) xv[n++] = t; }
        argc = n; argv = xv; }
    if (argc < 3) { fprintf(stderr, "usage: title_op <app_dir> show|new_clone <name>|load|pick <id>|kill <id>|centroid|stub <name>|replay|clones|arrest <id> busted/ko|where [id]|place <id> <x> <y>|act <id> <action>|missions [id]\n"); return 2; }
    snprintf(app, sizeof app, "%.2900s", argv[1]); const char *v = argv[2]; char sd[3100]; snprintf(sd, sizeof sd, "%s/state", app); mkdir(sd, 0755); snprintf(lpath, sizeof lpath, "%s/clones.ledger", sd);
    load_options(); load_missions(); load_vehicles(); load_stock(); load_dests(); int bad = replay_ledger();
    if (!strcmp(v, "replay")) { if (bad) { printf("LEDGER TAMPERED at row %d\n", bad); return 3; } printf("tears=%ld clones=%d active=%s\n", tears, living(), active); return 0; }
    if (bad) { printf("LEDGER TAMPERED at row %d\n", bad); return 3; }
    if (!strcmp(v, "show")) { write_ui("ready"); return 0; }
    if (!strcmp(v, "stub")) { printf("%s: not yet\n", argc > 3 ? argv[3] : "this"); return 0; }
    if (!strcmp(v, "load")) { if (!living()) { printf("no clones yet\n"); return 0; } for (int i = 0; i < ncl; i++) if (!cl[i].dead) printf("%s %s%s\n", cl[i].id, cl[i].name, !strcmp(cl[i].id, active) ? " *" : ""); return 0; }
    if (!strcmp(v, "centroid")) { if (!living()) { printf("you cannot possess anyone: no clone and no faith\n"); return 6; } printf("CENTROID OPEN\n"); return 0; }
    /* ENTITIES (entities.pdl, CONFIG): anything you can possess. `entities` lists them (* = active); `possess <id>` makes the entity's clone on first use (CLONE_NEW cost 0, a ledger row) and then ACTIVE (a ledger row), so who you play is a ledger fact. Written 2026-12-14. */
    if (!strcmp(v, "entities") || !strcmp(v, "possess") || !strcmp(v, "next")) {
        char ep[3100], ln[500]; snprintf(ep, sizeof ep, "%s/entities.pdl", app); FILE *ef = fopen(ep, "r"); if (!ef) { fprintf(stderr, "no entities.pdl\n"); return 5; }
        char eid[40][16], enm[40][100]; int ne = 0;
        while (fgets(ln, sizeof ln, ef) && ne < 40) { char *g[10]; int k = 0; char *c = ln; while (k < 10) { g[k++] = c; char *b = strstr(c, " | "); if (!b) break; *b = 0; c = b + 3; } for (int i = 0; i < k; i++) trim(g[i]);
            if (k >= 3 && !strcmp(g[0], "ENTITY") && id_ok(g[1]) && strlen(g[1]) <= 15) { snprintf(eid[ne], 16, "%s", g[1]); snprintf(enm[ne], 100, "%.99s", g[2]); ne++; } }
        fclose(ef);
        if (!strcmp(v, "entities")) { for (int i = 0; i < ne; i++) { int ci = find_living(eid[i]); printf("%s %s%s%s\n", eid[i], enm[i], ci >= 0 ? " (clone)" : "", !strcmp(eid[i], active) ? " *" : ""); } return 0; }
        int e = -1;
        if (!strcmp(v, "next")) { int cur = -1; for (int i = 0; i < ne; i++) { if (!strcmp(eid[i], active)) cur = i; } if (ne > 0) e = (cur + 1) % ne; }
        else {
            if (argc < 4) return 2;
            for (int i = 0; i < ne; i++) { if (!strcmp(eid[i], argv[3])) e = i; }
        }
        if (e < 0) { fprintf(stderr, "no such entity\n"); return 5; }
        char row[600]; if (find_living(eid[e]) < 0) { if (ncl >= MAXC) return 2; snprintf(row, sizeof row, "CLONE_NEW | %s | %.99s | 0", eid[e], enm[e]); if (append_row(row)) return 3; }
        snprintf(row, sizeof row, "ACTIVE | %s", eid[e]); if (append_row(row)) return 3; printf("POSSESS %s %s\n", eid[e], enm[e]); return 0; }
    if (!strcmp(v, "pick") || !strcmp(v, "kill")) {
        if (argc < 4) return 2;
        int pick = !strcmp(v, "pick"); int i = find_living(argv[3]); if (i < 0) { fprintf(stderr, "no such living clone\n"); return 5; }
        char row[400]; snprintf(row, sizeof row, "%s | %.40s", pick ? "ACTIVE" : "CLONE_DEAD", cl[i].id); if (append_row(row)) return 3; printf("%s %s\n", pick ? "ACTIVE" : "DEAD", cl[i].id); return 0; }
    if (!strcmp(v, "where")) { const char *w = argc > 3 ? argv[3] : active; int i = find_living(w); if (i < 0) { fprintf(stderr, "no such living clone\n"); return 5; }
        if (cl[i].haspos) printf("%s POS %d %d PAGE %s%s%s\n", cl[i].id, cl[i].px, cl[i].py, cl[i].page, cl[i].mnt[0] ? " MOUNT " : "", cl[i].mnt); else printf("%s POS none PAGE %s%s%s\n", cl[i].id, cl[i].page, cl[i].mnt[0] ? " MOUNT " : "", cl[i].mnt); return 0; }
    if (!strcmp(v, "place")) { if (argc < 6) return 2; int i = find_living(argv[3]); if (i < 0) { fprintf(stderr, "no such living clone\n"); return 5; }
        int x = atoi(argv[4]), y = atoi(argv[5]); if (x < 0 || y < 0 || x > 9999 || y > 9999) return 2; char row[300]; snprintf(row, sizeof row, "POS | %.15s | %d | %d", cl[i].id, x, y); if (append_row(row)) return 3; printf("%s POS %d %d\n", cl[i].id, x, y); return 0; }
    if (!strcmp(v, "goto")) { if (argc < 5) return 2; int i = find_living(argv[3]); if (i < 0) { fprintf(stderr, "no such living clone\n"); return 5; }
        for (const char *c = argv[4]; *c; c++) if (!((*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9') || *c == '_')) { fprintf(stderr, "bad page name\n"); return 2; }
        if (!argv[4][0] || strlen(argv[4]) > 39) return 2;
        char row[300]; snprintf(row, sizeof row, "PAGE | %.15s | %.39s", cl[i].id, argv[4]); if (append_row(row)) return 3; printf("%s PAGE %s\n", cl[i].id, argv[4]); return 0; }
    if (!strcmp(v, "clones")) {   /* the LOAD CLONE chooser PAGE: one hotspot per living clone (verb pick), a PROJECTION of the ledger (room_op build state/load_clone.pdl load_clone <desk>) */
        char pb[8000]; int pn = 0, n = 0; for (int j = 0; j < ncl; j++) if (!cl[j].dead) n++;
        pn += snprintf(pb + pn, sizeof pb - (size_t)pn, "# GENERATED by title_op clones: the LOAD CLONE page, a PROJECTION of the ledger\nROOM | load_clone | 13 | %d | 3\n", 8 + 2 * n); int k = 0;
        for (int j = 0; j < ncl; j++) { if (cl[j].dead) continue; printf("%s %s%s\n", cl[j].id, cl[j].name, !strcmp(cl[j].id, active) ? " *" : "");
            pn += snprintf(pb + pn, sizeof pb - (size_t)pn, "CELL | load_clone | 1 | %d | hotspot | %.60s (%s)%s | pick | %s\n", 2 + 2 * k, cl[j].name, cl[j].id, !strcmp(cl[j].id, active) ? " *" : "", cl[j].id); k++; }
        if (!n) printf("no clones yet\n");
        pn += snprintf(pb + pn, sizeof pb - (size_t)pn, "CELL | load_clone | 11 | %d | hotspot | BACK | goto | menu_base\nCELL | load_clone | 6 | %d | spawn | start | - | -\n", 4 + 2 * n, 4 + 2 * n);
        write_page("load_clone.pdl", pb); return 0; }
    if (!strcmp(v, "arrest")) {   /* arrest <id> busted|ko: GTA style. BUSTED -> the jail page, KO (killed by a cop) -> the hospital page; you lose busted_pct / ko_pct percent of your tears (at least 1 when you have any); items: 0 until a bag exists (the column is reserved). The row moves the clone (replay derives the page). */
        if (argc < 5) { fprintf(stderr, "usage: title_op <app_dir> arrest <id> busted|ko\n"); return 2; }
        int ko = !strcmp(argv[4], "ko"); if (!ko && strcmp(argv[4], "busted")) { fprintf(stderr, "kind must be busted or ko\n"); return 2; }
        int hit = -1; for (int i = 0; i < ncl; i++) if (!cl[i].dead && !strcmp(cl[i].id, argv[3])) hit = i; if (hit < 0) { fprintf(stderr, "no such living clone\n"); return 5; }
        long lost = tears * (ko ? ko_pct : busted_pct) / 100; if (lost < 1 && tears > 0) lost = 1; if (lost > tears) lost = tears;
        char row[200]; snprintf(row, sizeof row, "%s | %s | %ld | 0", ko ? "KO" : "BUSTED", cl[hit].id, lost); if (append_row(row)) return 3;
        printf("%s %s lost %ld tears -> %s\n", ko ? "KO" : "BUSTED", cl[hit].id, lost, ko ? "hospital" : "jail"); return 0; }
    if (!strcmp(v, "missions")) { const char *w = argc > 3 ? argv[3] : active; int i = find_living(w); if (i < 0 && argc > 3) { fprintf(stderr, "no such living clone\n"); return 5; } const char *cid = i >= 0 ? cl[i].id : "";
        char pb[8000]; int pn = 0, shown = 0; pn += snprintf(pb + pn, sizeof pb - (size_t)pn, "# GENERATED by title_op missions: the MISSION LIST page, a PROJECTION of missions.pdl and the ledger (room_op build state/menu_missions.pdl menu_missions <desk>)\nROOM | menu_missions | 13 | %d | 3\n", 6 + 2 * (nms + 1));
        for (int m = 0; m < nms; m++) { int p = pr_find(ms[m].id, cid, 0); const char *st = p < 0 ? "OFFERED" : (pr[p].done ? "DONE" : "STARTED"); printf("%s %s reward=%ld %s\n", ms[m].id, st, ms[m].reward, ms[m].title);
            pn += snprintf(pb + pn, sizeof pb - (size_t)pn, "CELL | menu_missions | 1 | %d | hotspot | [%s] %.60s | stub | %.23s\n", 2 + 2 * shown, st, ms[m].title, ms[m].id); shown++; }
        pn += snprintf(pb + pn, sizeof pb - (size_t)pn, "CELL | menu_missions | 11 | %d | hotspot | BACK | goto | menu_base\nCELL | menu_missions | 6 | %d | spawn | start | - | -\n", 4 + 2 * nms, 4 + 2 * nms);
        write_page("menu_missions.pdl", pb); return 0; }
    if (!strcmp(v, "vehicles")) {   /* the base STATS screen: vehicles AT THE BASE by type (the base ones plus the recovered ones) */
        char pb[8000]; int pn = 0, total = 0, rows = 0; int at_base[32]; for (int j = 0; j < nvh; j++) at_base[j] = !strcmp(vh[j].start, "base") || vh[j].recovered || vh[j].bought;
        for (int t = 0; t < nvt; t++) { int cnt = 0; for (int j = 0; j < nvh; j++) if (at_base[j] && !strcmp(vh[j].type, vt[t].id)) cnt++; if (cnt) rows++; }
        pn += snprintf(pb + pn, sizeof pb - (size_t)pn, "# GENERATED by title_op vehicles: the VEHICLE STATS page, a PROJECTION of vehicles.pdl and the ledger (room_op build state/menu_vehicles.pdl menu_vehicles <desk>)\nROOM | menu_vehicles | 13 | %d | 3\n", 8 + 2 * rows);
        printf("VEHICLES AT THE BASE\n"); int line = 0;
        for (int t = 0; t < nvt; t++) { int cnt = 0; for (int j = 0; j < nvh; j++) if (at_base[j] && !strcmp(vh[j].type, vt[t].id)) cnt++; if (!cnt) continue; total += cnt;
            printf("TYPE %s %s x%d\n", vt[t].cls, vt[t].label, cnt);
            for (int j = 0; j < nvh; j++) if (at_base[j] && !strcmp(vh[j].type, vt[t].id)) printf("  %s %s\n", vh[j].id, vh[j].name);
            pn += snprintf(pb + pn, sizeof pb - (size_t)pn, "CELL | menu_vehicles | 1 | %d | hotspot | %s: %.40s x%d | stub | %.23s\n", 2 + 2 * line, vt[t].cls, vt[t].label, cnt, vt[t].id); line++; }
        printf("TOTAL %d\n", total);
        pn += snprintf(pb + pn, sizeof pb - (size_t)pn, "CELL | menu_vehicles | 1 | %d | hotspot | TOTAL %d | stub | total\nCELL | menu_vehicles | 11 | %d | hotspot | BACK | goto | menu_base\nCELL | menu_vehicles | 6 | %d | spawn | start | - | -\n", 2 + 2 * line, total, 4 + 2 * line, 4 + 2 * line);
        write_page("menu_vehicles.pdl", pb); return 0; }
    if (!strcmp(v, "shop")) {   /* shop <dept>: the DEPARTMENT PAGE of the Walmart, a PROJECTION of store/stock.pdl: one hotspot per item (verb stub, action buy_<id>: Enter beside it buys one), two columns, BACK to the store page (room_op build state/shop_<dept>.pdl shop_<dept> <desk>) */
        if (argc < 4 || !id_ok(argv[3]) || strlen(argv[3]) > 16) { fprintf(stderr, "usage: title_op <app_dir> shop <dept>\n"); return 2; }
        char pb[12000]; int pn = 0, n = 0; for (int j = 0; j < nst; j++) if (!strcmp(st[j].dept, argv[3])) n++;
        int rows = (n + 1) / 2; pn += snprintf(pb + pn, sizeof pb - (size_t)pn, "# GENERATED by title_op shop: the %s DEPARTMENT page, a PROJECTION of store/stock.pdl\nROOM | shop_%s | 34 | %d | 3\n", argv[3], argv[3], 6 + 2 * rows); int k = 0;
        for (int j = 0; j < nst; j++) { if (strcmp(st[j].dept, argv[3])) continue; printf("%s %s %ld\n", st[j].id, st[j].name, st[j].price);
            pn += snprintf(pb + pn, sizeof pb - (size_t)pn, "CELL | shop_%s | %d | %d | hotspot | %.28s  %ld tears | stub | buy_%s\n", argv[3], k % 2 ? 19 : 2, 2 + 2 * (k / 2), st[j].name, st[j].price, st[j].id); k++; }
        if (!n) printf("nothing in stock in %s\n", argv[3]);
        pn += snprintf(pb + pn, sizeof pb - (size_t)pn, "CELL | shop_%s | 17 | %d | hotspot | BACK TO THE STORE | goto | walmart\nCELL | shop_%s | 17 | %d | spawn | start | - | -\n", argv[3], 4 + 2 * rows, argv[3], 3 + 2 * rows);
        char fn[60]; snprintf(fn, sizeof fn, "shop_%.16s.pdl", argv[3]); write_page(fn, pb); return 0; }
    if (!strcmp(v, "inventory")) {   /* inventory [id]: the BAG of a clone, derived from its BUY rows (nothing else is a fact) */
        const char *w = argc > 3 ? argv[3] : active; int i = find_living(w); if (i < 0) { fprintf(stderr, "no such living clone\n"); return 5; } int any = 0;
        for (int j = 0; j < ninv; j++) if (!strcmp(inv[j].clone, cl[i].id) && inv[j].qty > 0) { const char *nm = inv[j].item; for (int s = 0; s < nst; s++) if (!strcmp(st[s].id, inv[j].item)) nm = st[s].name; printf("BAG %s %s x%ld\n", inv[j].item, nm, inv[j].qty); any = 1; }
        if (!any) printf("the bag is empty\n");
        return 0; }
    if (!strcmp(v, "blueprints")) {   /* blueprints [id]: the build list with its cost in tears, DERIVED from store/blueprints.pdl (BLUEPRINT and NEED rows) and the stock prices: no cost is stored anywhere */
        char p[3100], ln[400]; snprintf(p, sizeof p, "%s/store/blueprints.pdl", app); FILE *f = fopen(p, "r"); if (!f) { printf("no blueprints\n"); return 0; }
        static char bid[64][40], bname[64][60]; static long bcost[64]; static int bn[64]; int nb = 0; int missing = 0;
        while (fgets(ln, sizeof ln, f)) { char *g[6]; int k = 0; char *c = ln; while (k < 6) { g[k++] = c; char *b = strstr(c, " | "); if (!b) break; *b = 0; c = b + 3; } for (int j = 0; j < k; j++) trim(g[j]);
            if (g[0][0] == 0x23) continue;
            if (!strcmp(g[0], "BLUEPRINT") && k >= 5 && nb < 64) { snprintf(bid[nb], 40, "%.39s", g[1]); snprintf(bname[nb], 60, "%.59s", g[2]); bcost[nb] = 0; bn[nb] = 0; nb++; }
            else if (!strcmp(g[0], "NEED") && k >= 4) { int bi = -1; for (int j = 0; j < nb; j++) if (!strcmp(bid[j], g[1])) bi = j; int si = -1; for (int j = 0; j < nst; j++) if (!strcmp(st[j].id, g[2])) si = j; if (bi < 0) continue; if (si < 0) { missing++; continue; } bcost[bi] += atol(g[3]) * st[si].price; bn[bi]++; } }
        fclose(f); for (int j = 0; j < nb; j++) { if (argc > 3 && strcmp(argv[3], bid[j])) continue; printf("BLUEPRINT %s %s needs %d items costs %ld tears\n", bid[j], bname[j], bn[j], bcost[j]); }
        if (missing) printf("WARNING %d NEED rows name an item that is not in the stock\n", missing);
        return 0; }
    if (!strcmp(v, "buggy")) {   /* buggy <id> take|return: the shopping buggy (a cart): while you hold one you can carry carry_buggy items instead of carry_plain */
        if (argc < 5 || (strcmp(argv[4], "take") && strcmp(argv[4], "return"))) { fprintf(stderr, "usage: title_op <app_dir> buggy <id> take|return\n"); return 2; }
        int i = find_living(argv[3]); if (i < 0) { fprintf(stderr, "no such living clone\n"); return 5; } int take = !strcmp(argv[4], "take");
        if (take && cl[i].buggy) { printf("you already hold a buggy\n"); return 0; } if (!take && !cl[i].buggy) { printf("you hold no buggy\n"); return 0; }
        if (!take && bagqty(cl[i].id) > carry_plain) { printf("BAG TOO FULL to return the buggy: %ld items, %ld by hand\n", bagqty(cl[i].id), carry_plain); return 0; }
        char row[200]; snprintf(row, sizeof row, "BUGGY | %.15s | %s", cl[i].id, argv[4]); if (append_row(row)) return 3; cl[i].buggy = take; printf("BUGGY %s %s (carry %ld)\n", cl[i].id, argv[4], carry_limit(i)); return 0; }
    if (!strcmp(v, "order")) {   /* order <id> <item> <qty> <dest> <now_ms>: pay now (price in the row), delivered at now_ms + the destination's lead time: nothing is stored about delivery */
        if (argc < 8) { fprintf(stderr, "usage: title_op <app_dir> order <id> <item> <qty> <dest> <now_ms>\n"); return 2; }
        int i = find_living(argv[3]); if (i < 0) { fprintf(stderr, "no such living clone\n"); return 5; } int hit = -1; for (int s = 0; s < nst; s++) if (!strcmp(st[s].id, argv[4])) hit = s; if (hit < 0) { printf("ORDER %s: not in stock\n", argv[4]); return 0; }
        int dok = -1; for (int d = 0; d < nds; d++) if (!strcmp(ds[d].id, argv[6])) dok = d; if (dok < 0) { printf("ORDER: no such destination %s\n", argv[6]); return 2; }
        long q = atol(argv[5]), now = atol(argv[7]); if (q < 1 || q > 99 || now < 0) { fprintf(stderr, "bad quantity or time\n"); return 2; }
        long total = q * st[hit].price; if (tears < total) { printf("NOT ENOUGH TEARS to order %ld x %s: %ld needed, %ld left\n", q, st[hit].name, total, tears); return 4; }
        char row[300]; snprintf(row, sizeof row, "ORDER | %.15s | %.39s | %ld | %ld | %.23s | %ld", cl[i].id, st[hit].id, q, st[hit].price, ds[dok].id, now); if (append_row(row)) return 3; tears -= total;
        printf("ORDERED %ld x %s to %s -%ld tears (%ld left), arrives at %ld\n", q, st[hit].name, ds[dok].label, total, tears, now + ds[dok].lead); return 0; }
    if (!strcmp(v, "delivered")) {   /* delivered <dest> <now_ms>: what has ARRIVED at a destination (orders whose time is up) and what is still on the way: both derived from the ORDER rows */
        if (argc < 5) { fprintf(stderr, "usage: title_op <app_dir> delivered <dest> <now_ms>\n"); return 2; } long now = atol(argv[4]); int dok = -1; for (int d = 0; d < nds; d++) if (!strcmp(ds[d].id, argv[3])) dok = d; if (dok < 0) { fprintf(stderr, "no such destination\n"); return 2; }
        int any = 0; for (int j = 0; j < nod; j++) { if (strcmp(od[j].dest, argv[3])) continue; long eta = od[j].tick + ds[dok].lead; if (eta <= now) printf("HAS %s x%ld\n", od[j].item, od[j].qty); else printf("PENDING %s x%ld eta %ld\n", od[j].item, od[j].qty, eta); any = 1; }
        if (!any) printf("nothing ordered to %s\n", argv[3]);
        return 0; }
    if (!strcmp(v, "mount")) {   /* mount <id> <vehicle> test|own: get into a ground vehicle (a MOUNT row); refused when already driving, not a ground vehicle, a test drive of one not on the lot, or an own drive of one that is not yours */
        if (argc < 6 || (strcmp(argv[5], "test") && strcmp(argv[5], "own"))) { fprintf(stderr, "usage: title_op <app_dir> mount <id> <vehicle> test|own\n"); return 2; }
        int i = find_living(argv[3]); if (i < 0) { fprintf(stderr, "no such living clone\n"); return 5; } int vi = veh_index(argv[4]); if (vi < 0) { printf("no such vehicle %s\n", argv[4]); return 0; }
        if (!can_mount(i, vi, !strcmp(argv[5], "test"))) { printf("MOUNT refused: %s cannot be driven that way now\n", vh[vi].name); return 0; }
        long cpk = veh_cells_per_key(vi); if (cpk < 1) { printf("MOUNT refused: %s has no drive rules\n", vh[vi].name); return 0; }
        char row[200]; snprintf(row, sizeof row, "MOUNT | %.15s | %.23s | %s", cl[i].id, vh[vi].id, argv[5]); if (append_row(row)) return 3; snprintf(cl[i].mnt, sizeof cl[i].mnt, "%.23s", vh[vi].id); printf("MOUNT %s %s (%s): %ld cells per key\n", cl[i].id, vh[vi].id, argv[5], cpk); return 0; }
    if (!strcmp(v, "dismount")) { if (argc < 4) return 2; int i = find_living(argv[3]); if (i < 0) { fprintf(stderr, "no such living clone\n"); return 5; }
        if (!cl[i].mnt[0]) { printf("you are not driving\n"); return 0; } char row[100]; snprintf(row, sizeof row, "DISMOUNT | %.15s", cl[i].id); if (append_row(row)) return 3; printf("DISMOUNT %s %s: drove %ld cells in all\n", cl[i].id, cl[i].mnt, dr_get(cl[i].id, cl[i].mnt)); cl[i].mnt[0] = 0; return 0; }
    if (!strcmp(v, "speed")) {   /* speed [id]: cells per key press of the vehicle the clone drives, from the rmmc physics (vox_op derive on vehicle_data) */
        const char *w = argc > 3 ? argv[3] : active; int i = find_living(w); if (i < 0) { fprintf(stderr, "no such living clone\n"); return 5; } if (!cl[i].mnt[0]) { printf("SPEED none\n"); return 0; }
        long cpk = veh_cells_per_key(veh_index(cl[i].mnt)); printf("SPEED %s %ld\n", cl[i].mnt, cpk); return 0; }
    if (!strcmp(v, "drove")) { if (argc < 5) return 2; int i = find_living(argv[3]); if (i < 0) { fprintf(stderr, "no such living clone\n"); return 5; } printf("DROVE %s %s %ld\n", cl[i].id, argv[4], dr_get(cl[i].id, argv[4])); return 0; }
    if (!strcmp(v, "act")) { if (argc < 5) return 2; int i = find_living(argv[3]); if (i < 0) { fprintf(stderr, "no such living clone\n"); return 5; } const char *a = argv[4];
        if (!strcmp(a, "buggy_take") || !strcmp(a, "buggy_return")) {   /* the two Walmart hotspots (entrance rack): the same rules as the buggy verb */
            int take = a[6] == 't'; if (take && cl[i].buggy) { printf("you already hold a buggy\n"); return 0; } if (!take && !cl[i].buggy) { printf("you hold no buggy\n"); return 0; }
            if (!take && bagqty(cl[i].id) > carry_plain) { printf("BAG TOO FULL to return the buggy: %ld items, %ld by hand\n", bagqty(cl[i].id), carry_plain); return 0; }
            char row[200]; snprintf(row, sizeof row, "BUGGY | %.15s | %s", cl[i].id, take ? "take" : "return"); if (append_row(row)) return 3; cl[i].buggy = take; printf("BUGGY %s %s (carry %ld)\n", cl[i].id, take ? "take" : "return", carry_limit(i)); return 0; }
        if (!strncmp(a, "buy_", 4)) {   /* buy one of a STOCK item: a BUY row with the price in it, or a message when there are not enough tears (nothing is written then) */
            int hit = -1; for (int s = 0; s < nst; s++) if (!strcmp(st[s].id, a + 4)) hit = s;
            if (hit < 0) { printf("ACT %s: not in stock\n", a); return 0; }
            if (tears < st[hit].price) { printf("NOT ENOUGH TEARS for %s: %ld needed, %ld left\n", st[hit].name, st[hit].price, tears); return 0; }
            if (bagqty(cl[i].id) + 1 > carry_limit(i)) { printf("BAG FULL: you carry %ld of %ld (take a buggy to carry more)\n", bagqty(cl[i].id), carry_limit(i)); return 0; }
            char row[300]; snprintf(row, sizeof row, "BUY | %.15s | %.39s | 1 | %ld", cl[i].id, st[hit].id, st[hit].price); if (append_row(row)) return 3; tears -= st[hit].price; inv_add(cl[i].id, st[hit].id, 1);
            printf("BOUGHT %s x1 -%ld tears (%ld left)\n", st[hit].name, st[hit].price, tears); return 0; }
        if (!strncmp(a, "drive_", 6)) {   /* the car lot hotspot: get in. A vehicle for sale is a TEST drive, one you bought is an OWN drive */
            int vi = veh_index(a + 6); if (vi < 0) { printf("ACT %s: no such vehicle\n", a); return 0; }
            if (cl[i].mnt[0]) { printf("you are driving %s already\n", cl[i].mnt); return 0; }
            int test = !vh[vi].bought && !strcmp(vh[vi].start, "lot"); if (!can_mount(i, vi, test)) { printf("%s cannot be driven now\n", vh[vi].name); return 0; }
            long cpk = veh_cells_per_key(vi); if (cpk < 1) { printf("%s has no drive rules: it cannot be driven\n", vh[vi].name); return 0; }
            char row[200]; snprintf(row, sizeof row, "MOUNT | %.15s | %.23s | %s", cl[i].id, vh[vi].id, test ? "test" : "own"); if (append_row(row)) return 3; snprintf(cl[i].mnt, sizeof cl[i].mnt, "%.23s", vh[vi].id);
            printf("MOUNT %s %s (%s drive): %ld cells per key, Enter away from a hotspot to get out\n", cl[i].id, vh[vi].id, test ? "test" : "own", cpk); return 0; }
        if (!strcmp(a, "dismount")) { if (!cl[i].mnt[0]) { printf("you are not driving\n"); return 0; } char row[100]; snprintf(row, sizeof row, "DISMOUNT | %.15s", cl[i].id); if (append_row(row)) return 3; printf("DISMOUNT %s %s: drove %ld cells in all\n", cl[i].id, cl[i].mnt, dr_get(cl[i].id, cl[i].mnt)); cl[i].mnt[0] = 0; return 0; }
        if (!strncmp(a, "buyveh_", 7)) {   /* the sales desk: buy a vehicle that is for sale on the lot; it is delivered to the base (the base vehicle page lists it) */
            int vi = veh_index(a + 7); if (vi < 0 || strcmp(vh[vi].start, "lot")) { printf("ACT %s: not for sale\n", a); return 0; }
            if (vh[vi].bought) { printf("%s is already sold\n", vh[vi].name); return 0; }
            if (dr_get(cl[i].id, vh[vi].id) < test_cells) { printf("TEST DRIVE FIRST: the dealer sells %s only after you drove it %ld cells (you drove %ld)\n", vh[vi].name, test_cells, dr_get(cl[i].id, vh[vi].id)); return 0; }
            if (tears < vh[vi].price) { printf("NOT ENOUGH TEARS for %s: %ld needed, %ld left\n", vh[vi].name, vh[vi].price, tears); return 0; }
            char row[200]; snprintf(row, sizeof row, "VEHICLE_BOUGHT | %.15s | %.23s | %ld", cl[i].id, vh[vi].id, vh[vi].price); if (append_row(row)) return 3; tears -= vh[vi].price; vh[vi].bought = 1;
            printf("BOUGHT %s -%ld tears (%ld left): delivered to the base\n", vh[vi].name, vh[vi].price, tears); }   /* falls through: a mission whose goal is this action is finished below */
        if (!strncmp(a, "fulton_", 7)) {   /* recovery of a yard vehicle to the base */
            int hit = -1; for (int j = 0; j < nvh; j++) if (!strcmp(vh[j].id, a + 7) && !strcmp(vh[j].start, "garage")) hit = j;
            if (hit < 0) { printf("ACT %s: nothing to recover\n", a); return 0; }
            if (vh[hit].recovered) { printf("%s is already at the base\n", vh[hit].id); return 0; }
            char row[300]; snprintf(row, sizeof row, "VEHICLE_RECOVERED | %.23s | %.15s", vh[hit].id, cl[i].id); if (append_row(row)) return 3; vh[hit].recovered = 1; printf("RECOVERED %s %s\n", vh[hit].id, vh[hit].name); }
        for (int m = 0; m < nms; m++) { size_t gl = strlen(ms[m].goal); int wild = gl > 0 && ms[m].goal[gl - 1] == '*'; if (!(wild ? !strncmp(ms[m].goal, a, gl - 1) : !strcmp(ms[m].goal, a))) continue; if (pr_find(ms[m].id, cl[i].id, 1) < 0) continue;   /* finishing wins over starting when one hotspot is both */
            { char why[300]; if (unmet(cl[i].id, ms[m].need, why, sizeof why)) { printf("MISSION %s: not yet, you still need %s\n", ms[m].id, why); return 0; } }   /* the needs are read from the ledger: bag, owned vehicle, distance driven */
            if (deliver_needs(cl[i].id, ms[m].need, ms[m].id)) return 3;   /* supplies leave the bag as DELIVER rows, before the mission is done */
            char row[300]; snprintf(row, sizeof row, "MISSION_DONE | %.23s | %.15s", ms[m].id, cl[i].id); if (append_row(row)) return 3;
            snprintf(row, sizeof row, "GRANT | tears | %ld", ms[m].reward); if (append_row(row)) return 3; printf("MISSION DONE %s +%ld tears\n", ms[m].id, ms[m].reward); return 0; }
        const char *blocked = NULL;
        for (int m = 0; m < nms; m++) if (!strcmp(ms[m].giver, a) && pr_find(ms[m].id, cl[i].id, 0) < 0 && strcmp(ms[m].after, "-") && !pr_done(ms[m].after, cl[i].id)) { if (!blocked) blocked = ms[m].after; }   /* a mission with an `after` waits for that mission to be DONE */
        for (int m = 0; m < nms; m++) if (!strcmp(ms[m].giver, a) && pr_find(ms[m].id, cl[i].id, 0) < 0 && (!strcmp(ms[m].after, "-") || pr_done(ms[m].after, cl[i].id))) {
            char row[300]; snprintf(row, sizeof row, "MISSION_START | %.23s | %.15s", ms[m].id, cl[i].id); if (append_row(row)) return 3; printf("MISSION START %s: %s\n", ms[m].id, ms[m].title); return 0; }
        if (!strncmp(a, "fulton_", 7) || !strncmp(a, "buyveh_", 7)) return 0;
        if (blocked) { printf("MISSION: finish %s first\n", blocked); return 0; }
        printf("ACT %s: not yet\n", a); return 0; }
    if (!strcmp(v, "new_clone")) { char name[200] = ""; for (int i = 3; i < argc; i++) { if (i > 3) strncat(name, " ", sizeof name - strlen(name) - 1); strncat(name, argv[i], sizeof name - strlen(name) - 1); } trim(name);
        /* owner 2026-12-15: a clone is a NEW numbered entity, named clone_<#> until it is named (the start screen passes the placeholder "Clone"; an empty name means the same) */
        if (!name[0] || !strcmp(name, "Clone")) snprintf(name, sizeof name, "clone_%d", ncl + 1);
        if (!name[0] || (long)strlen(name) > name_max) { fprintf(stderr, "bad clone name\n"); return 2; } for (char *c = name; *c; c++) if (*c == '|' || (unsigned char)*c < 32) { fprintf(stderr, "bad clone name\n"); return 2; }
        if (tears < clone_cost) { fprintf(stderr, "not enough tears\n"); return 4; }
        if (ncl >= MAXC) return 2;
        char id[16], row[600]; snprintf(id, sizeof id, "c%d", ncl + 1); snprintf(row, sizeof row, "CLONE_NEW | %s | %.200s | %ld", id, name, clone_cost); if (append_row(row)) return 3;
        snprintf(row, sizeof row, "ACTIVE | %s", id); if (append_row(row)) return 3; printf("CLONE %s %s\n", id, name); return 0; }
    fprintf(stderr, "title_op: unknown verb %s\n", v); return 2; }
