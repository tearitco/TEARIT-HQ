/* doom_start_op — the Doom start verb as an op (replaces the start_game
 * branch of piececraft-hq/ops/doom_event.sh for new callers).
 *
 *   doom_start_op <house> start <desk>   append START rows, project, point the window
 *   doom_start_op <house> project        rebuild state.pdl from the ledger (no other write)
 *
 * The ledger is the authority: <book>/ledger.txt, rows `KIND | key | value`.
 * start appends: START | desk | <desk>, RESET | hp | 100, RESET | ammo | 50,
 * RESET | keys | 0, RESET | battle | 0, RESET | armor | 0.
 * state.pdl is a PROJECTION (declared in @.apps/doom/state.pdl), folded from
 * the ledger's last value per key; deleting it and running project regenerates
 * the same bytes. The window files (inbox, mode, world) are projections too:
 * they are written only by start, from the same desk value.
 *
 * Exit 0 ok. Exit 2 usage. Exit 3 unknown desk (nothing written). Exit 4 ledger
 * line refused (nothing written).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <dirent.h>

#define PB 4096

/* Create every component of p (scratch trees only). */
static void mkdir_p(const char *p) {
    char tmp[PB];
    snprintf(tmp, sizeof tmp, "%s", p);
    for (char *s = tmp + 1; *s; s++) {
        if (*s == '/') { *s = 0; mkdir(tmp, 0775); *s = '/'; }
    }
    mkdir(tmp, 0775);
}
#define NKEY 5
static const char *KEYS[NKEY] = { "hp", "ammo", "keys", "battle", "armor" };
static const char *DEFAULTS[NKEY] = { "100", "50", "0", "0", "0" };

static void usage(void) {
    fprintf(stderr, "usage: doom_start_op <house> start <desk> | project\n");
    exit(2);
}

/* DOOM_BOOK=<name> (2026-12-23, the huum clone): another book's own folder, same ledger and state rules; it never writes the piececraft window files. Default doom = unchanged. */
static const char *other_book(void) {
    const char *bk = getenv("DOOM_BOOK");
    if (!bk || !bk[0] || !strcmp(bk, "doom") || strlen(bk) >= 40) return NULL;
    for (const char *q = bk; *q; q++) if (!((*q >= 'a' && *q <= 'z') || (*q >= 'A' && *q <= 'Z') || (*q >= '0' && *q <= '9') || *q == '_' || *q == '-')) return NULL;
    return bk;
}
static void paths(const char *house, char *book, char *world, char *inbox, char *mode) {
    const char *ob = other_book();
    if (ob) snprintf(book, PB, "%s/@.apps/%s/%s-pchq/pieces/system/maps/%s", house, ob, ob, ob);
    else snprintf(book, PB, "%s/@.apps/piececraft-hq/pieces/system/maps/doom", house);
    snprintf(world, PB, "%s/@.apps/piececraft-hq/pieces/world_01/state.txt", house);
    snprintf(inbox, PB, "%s/@.apps/piececraft-hq/pieces/system/widget_cmds/inbox.txt", house);
    snprintf(mode, PB, "%s/#.desktop/khtpm_play_mode.state.txt", house);
}

static int desk_known(const char *book, const char *desk) {
    char p[PB];
    FILE *f;
    if (!desk[0] || strchr(desk, '/') || strchr(desk, '.')) return 0;
    snprintf(p, sizeof p, "%s/%s/events.pdl", book, desk);
    f = fopen(p, "r");
    if (!f) return 0;
    fclose(f);
    return 1;
}

/* Parse one ledger line. Returns 0 ok, 4 refused. Comments and blanks pass. */
static int check_row(const char *line) {
    char kind[32], key[32], val[64];
    if (line[0] == 0 || line[0] == '#') return 0;
    if (sscanf(line, "%31s | %31s | %63[^\n]", kind, key, val) != 3) return 4;
    if (!strcmp(kind, "START")) return strcmp(key, "desk") ? 4 : 0;
    if (!strcmp(kind, "RESET")) {
        for (int i = 0; i < NKEY; i++) if (!strcmp(key, KEYS[i])) return 0;
    }
    return 4;
}

/* Fold the ledger: last RESET value per key wins; absent keys keep defaults. */
static int fold(const char *ledger, char vals[NKEY][64], int *rc) {
    FILE *f = fopen(ledger, "r");
    char line[256];
    *rc = 0;
    for (int i = 0; i < NKEY; i++) snprintf(vals[i], 64, "%s", DEFAULTS[i]);
    if (!f) return 0;
    while (fgets(line, sizeof line, f)) {
        char kind[32], key[32], val[64];
        if (check_row(line) != 0) { *rc = 4; break; }
        if (sscanf(line, "%31s | %31s | %63[^\n]", kind, key, val) == 3 && !strcmp(kind, "RESET")) {
            for (int i = 0; i < NKEY; i++)
                if (!strcmp(key, KEYS[i])) snprintf(vals[i], 64, "%s", val);
        }
    }
    fclose(f);
    return *rc ? 4 : 0;
}

static int write_state(const char *book) {
    char p[PB], tmp[PB], vals[NKEY][64];
    FILE *f;
    int rc;
    snprintf(p, sizeof p, "%s/ledger.txt", book);
    if (fold(p, vals, &rc) != 0) return 4;
    snprintf(p, sizeof p, "%s/state.pdl", book);
    snprintf(tmp, sizeof tmp, "%s.tmp", p);
    f = fopen(tmp, "w");
    if (!f) return 1;
    for (int i = 0; i < NKEY; i++) fprintf(f, "%s=%s\n", KEYS[i], vals[i]);
    fclose(f);
    return rename(tmp, p) == 0 ? 0 : 1;
}

/* Set key=value in a KEY=VALUE text file, keeping other lines. */
static int set_kv(const char *path, const char *key, const char *value) {
    char lines[256][PB];
    int n = 0, found = 0;
    FILE *f = fopen(path, "r");
    if (f) {
        while (n < 256 && fgets(lines[n], PB, f)) n++;
        fclose(f);
    }
    for (int i = 0; i < n; i++) {
        size_t kl = strlen(key);
        if (!strncmp(lines[i], key, kl) && lines[i][kl] == '=') {
            snprintf(lines[i], PB, "%s=%s\n", key, value);
            found = 1;
        }
    }
    f = fopen(path, "w");
    if (!f) return 1;
    for (int i = 0; i < n; i++) fputs(lines[i], f);
    if (!found) fprintf(f, "%s=%s\n", key, value);
    fclose(f);
    return 0;
}

static int do_start(const char *house, const char *desk) {
    char book[PB], world[PB], inbox[PB], mode[PB], ledger[PB], line[PB];
    FILE *f;
    paths(house, book, world, inbox, mode);
    if (!desk_known(book, desk)) return 3;
    snprintf(ledger, sizeof ledger, "%s/ledger.txt", book);
    /* Refuse before appending: an existing bad ledger must not grow. */
    {
        char vals[NKEY][64];
        int rc;
        if (fold(ledger, vals, &rc) != 0) return 4;
    }
    f = fopen(ledger, "a");
    if (!f) return 1;
    fprintf(f, "START | desk | %s\n", desk);
    for (int i = 0; i < NKEY; i++) fprintf(f, "RESET | %s | %s\n", KEYS[i], DEFAULTS[i]);
    fclose(f);
    if (write_state(book) != 0) return 1;
    if (other_book()) return 0;   /* another book: no piececraft window files */
    /* Window projections, the files the piececraft window reads. */
    snprintf(line, sizeof line, "CONFIRM_SET_DESK:%s\n", desk);
    f = fopen(inbox, "w");
    if (!f) return 1;
    fputs(line, f);
    fclose(f);
    if (set_kv(mode, "mode", "on")) return 1;
    if (set_kv(world, "map_id", "doom")) return 1;
    if (set_kv(world, "desk_id", desk)) return 1;
    return 0;
}

/* Join two path pieces. No snprintf: a format the compiler can prove
 * overflows makes the harness gcc pipe overflow and the case sees exit 2. */
static int join2(char *dst, size_t n, const char *a, const char *b) {
    size_t la = strlen(a), lb = strlen(b);
    if (la + lb + 1 > n) return 1;
    memcpy(dst, a, la);
    memcpy(dst + la, b, lb + 1);
    return 0;
}

static int slurp(const char *p, char *buf, size_t n);

/* Possess the marine from the events projection hangar_events_op just wrote.
 * The cell is the rig:asa row. No spawn numbers live in this file.
 * 2026-12-22 (owner: the starting position must always be ON the board, never mid air): the window's xelector also gets pos_z = floor_z + 1,
 * floor_z read from that window's own pieces/system/board_manifest.txt (the generator resets pos_z to 0, which is 16 levels BELOW the floor). A window with no manifest keeps its pos_z. */
static int write_xe(const char *house, const char *rel, const char *xs, const char *ys) {
    char dir[PB], xe[PB];
    if (join2(dir, sizeof dir, house, "/")) return 1;
    if (strlen(dir) + strlen(rel) + 1 > sizeof dir) return 1;
    memcpy(dir + strlen(dir), rel, strlen(rel) + 1);
    mkdir_p(dir);
    if (join2(xe, sizeof xe, dir, "/state.txt")) return 1;
    if (set_kv(xe, "pos_x", xs)) return 1;
    if (set_kv(xe, "pos_y", ys)) return 1;
    if (set_kv(xe, "possessed_id", "rig:asa")) return 1;
    {
        char mf[PB], mb[2048];
        const char *q;
        if (!join2(mf, sizeof mf, dir, "/../system/board_manifest.txt") && !slurp(mf, mb, sizeof mb) && (q = strstr(mb, "floor_z=")) != NULL) {
            char zs[16];
            snprintf(zs, sizeof zs, "%d", atoi(q + 8) + 1);
            if (set_kv(xe, "pos_z", zs)) return 1;
        }
    }
    return 0;
}

/* a window root whose own world_01 shows the Doom book */
static int world_is_doom(const char *root) {
    char p[PB], b[512];
    if (join2(p, sizeof p, root, "/pieces/world_01/state.txt")) return 0;
    if (slurp(p, b, sizeof b)) return 0;
    return strstr(b, "map_id=doom\n") != NULL;
}

/* Every window that is showing Doom gets the marine possessed: the main editor package and each editor instance (an editor window opened second has its own root),
 * not only piececraft-hq. A window whose world is another book is never touched. */
static void possess_windows(const char *house, const char *xs, const char *ys) {
    char dir[PB], idir[PB];
    DIR *dp;
    struct dirent *e;
    if (!join2(dir, sizeof dir, house, "/@.apps/rpg-edit-hq/rpg-edit-hq-pchq") && world_is_doom(dir))
        (void)write_xe(house, "@.apps/rpg-edit-hq/rpg-edit-hq-pchq/pieces/xelector_01", xs, ys);
    if (join2(idir, sizeof idir, house, "/@.apps/rpg-edit-hq/instances")) return;
    dp = opendir(idir);
    if (!dp) return;
    while ((e = readdir(dp)) != NULL) {
        char base[PB], root[PB], rl[PB], rel[PB];
        if (e->d_name[0] == '.' || strlen(e->d_name) > 100) continue;
        if (join2(base, sizeof base, idir, "/") || join2(root, sizeof root, base, e->d_name)) continue;
        if (!world_is_doom(root)) continue;
        if (join2(rl, sizeof rl, "@.apps/rpg-edit-hq/instances/", e->d_name) || join2(rel, sizeof rel, rl, "/pieces/xelector_01")) continue;
        (void)write_xe(house, rel, xs, ys);
    }
    closedir(dp);
}

static int do_possess(const char *house, const char *desk) {
    char book[PB], world[PB], inbox[PB], mode[PB], ev[PB], line[256];
    char xs[16], ys[16];
    int x = 0, y = 0, found = 0;
    FILE *f;
    paths(house, book, world, inbox, mode);
    if (!desk[0] || strchr(desk, '/') || strchr(desk, '.')) return 3;
    if (join2(ev, sizeof ev, book, "/")) return 1;
    {
        size_t n = strlen(ev), nd = strlen(desk);
        if (n + nd + 12 > sizeof ev) return 1;
        memcpy(ev + n, desk, nd);
        memcpy(ev + n + nd, "/events.txt", 12);
    }
    f = fopen(ev, "r");
    if (!f) return 4;
    while (fgets(line, sizeof line, f)) {
        if (!strstr(line, "rig:asa")) continue;
        if (sscanf(line, "%d %d", &x, &y) == 2) { found = 1; break; }
    }
    fclose(f);
    if (!found) return 4;
    snprintf(xs, sizeof xs, "%d", x);
    snprintf(ys, sizeof ys, "%d", y);
    if (write_xe(house, "@.apps/piececraft-hq/pieces/xelector_01", xs, ys)) return 1;
    {
        char pchq[PB];
        if (join2(pchq, sizeof pchq, house, "/@.apps/doom/doom-pchq/pieces/xelector_01")) return 1;
        if (access(pchq, F_OK) == 0) {
            if (write_xe(house, "@.apps/doom/doom-pchq/pieces/xelector_01", xs, ys)) return 1;
        }
    }
    possess_windows(house, xs, ys);
    return 0;
}

/* Read a whole small file into buf; returns 0 on success. */
static int slurp(const char *p, char *buf, size_t n) {
    FILE *f = fopen(p, "r");
    size_t k;
    if (!f) { buf[0] = 0; return 1; }
    k = fread(buf, 1, n - 1, f);
    buf[k] = 0;
    fclose(f);
    return 0;
}

static void put(const char *p, const char *text) {
    FILE *f = fopen(p, "w");
    if (f) { fputs(text, f); fclose(f); }
}

static int count_lines(const char *p) {
    char buf[8192];
    int n = 0;
    if (slurp(p, buf, sizeof buf)) return -1;
    for (char *s = buf; *s; s++) if (*s == '\n') n++;
    return n;
}

/* selftest <scratch dir>: builds a tree in the dir and checks the start.
 * VERDICT lines per check, exit 0 when all pass. Scratch only. */
static int selftest(const char *d) {
    char book[PB], world[PB], inbox[PB], mode[PB], buf[8192], first[8192], p[PB];
    int fails = 0, n0;
    paths(d, book, world, inbox, mode);
    mkdir_p(book);
    snprintf(p, sizeof p, "%s/@.apps/piececraft-hq/pieces/world_01", d); mkdir_p(p);
    snprintf(p, sizeof p, "%s/@.apps/piececraft-hq/pieces/system/widget_cmds", d); mkdir_p(p);
    snprintf(p, sizeof p, "%s/#.desktop", d); mkdir_p(p);
    snprintf(p, sizeof p, "%s/title", book); mkdir_p(p);
    snprintf(p, sizeof p, "%s/e1m1_hangar", book); mkdir_p(p);
    snprintf(p, sizeof p, "%s/title/events.pdl", book); put(p, "EVENT | x=3 y=7 | trigger=on-click cmds=start_game\n");
    snprintf(p, sizeof p, "%s/e1m1_hangar/events.pdl", book); put(p, "EVENT | x=9 y=66 | trigger=player-touch cmds=next_level\n");
    put(world, "map_id=doom\ndesk_id=title\n");
    put(mode, "mode=off\n");
    put(inbox, "");
    snprintf(p, sizeof p, "%s/ledger.txt", book); put(p, "# ledger\n");

#define VERDICT(cond, name) do { int _ok = (cond); printf("VERDICT %s | %s\n", _ok ? "PASS" : "FAIL", name); if (!_ok) fails++; } while (0)

    VERDICT(do_start(d, "e1m1_hangar") == 0, "start-ok");
    join2(p, sizeof p, book, "/e1m1_hangar/events.txt");
    put(p, "7 8 200 40 40 rig:asa 0 2 0\n");
    /* 2026-12-22: the floor is z 16, so a start must stand at 17 (never 0, which is under the floor); a Doom editor instance is possessed too, a window showing another book is not */
    snprintf(p, sizeof p, "%s/@.apps/piececraft-hq/pieces/system", d); mkdir_p(p);
    snprintf(p, sizeof p, "%s/@.apps/piececraft-hq/pieces/system/board_manifest.txt", d); put(p, "floor_z=16\n");
    snprintf(p, sizeof p, "%s/@.apps/rpg-edit-hq/instances/a1/pieces/world_01", d); mkdir_p(p);
    snprintf(p, sizeof p, "%s/@.apps/rpg-edit-hq/instances/a1/pieces/system", d); mkdir_p(p);
    snprintf(p, sizeof p, "%s/@.apps/rpg-edit-hq/instances/a1/pieces/world_01/state.txt", d); put(p, "map_id=doom\ndesk_id=e1m1_hangar\n");
    snprintf(p, sizeof p, "%s/@.apps/rpg-edit-hq/instances/a1/pieces/system/board_manifest.txt", d); put(p, "floor_z=16\n");
    snprintf(p, sizeof p, "%s/@.apps/rpg-edit-hq/instances/b2/pieces/world_01", d); mkdir_p(p);
    snprintf(p, sizeof p, "%s/@.apps/rpg-edit-hq/instances/b2/pieces/world_01/state.txt", d); put(p, "map_id=cdda\ndesk_id=x\n");
    VERDICT(do_possess(d, "e1m1_hangar") == 0, "possess-reads-asa-row");
    join2(p, sizeof p, d, "/@.apps/piececraft-hq/pieces/xelector_01/state.txt");
    slurp(p, buf, sizeof buf);
    VERDICT(strstr(buf, "possessed_id=rig:asa\n") && strstr(buf, "pos_x=7\n") && strstr(buf, "pos_y=8\n"), "possess-cell-is-the-row");
    VERDICT(strstr(buf, "pos_z=17\n") != NULL, "possess-stands-on-the-floor-z17");
    join2(p, sizeof p, d, "/@.apps/rpg-edit-hq/instances/a1/pieces/xelector_01/state.txt");
    slurp(p, buf, sizeof buf);
    VERDICT(strstr(buf, "possessed_id=rig:asa\n") && strstr(buf, "pos_z=17\n"), "doom-editor-instance-possessed-on-the-floor");
    join2(p, sizeof p, d, "/@.apps/rpg-edit-hq/instances/b2/pieces/xelector_01/state.txt");
    VERDICT(access(p, F_OK) != 0, "other-book-window-untouched");
    join2(p, sizeof p, book, "/e1m1_hangar/events.txt");
    put(p, "SECTION | KEY | VALUE\n");
    VERDICT(do_possess(d, "e1m1_hangar") == 4, "possess-absent-refused");
    snprintf(p, sizeof p, "%s/state.pdl", book); slurp(p, first, sizeof first);
    VERDICT(!strcmp(first, "hp=100\nammo=50\nkeys=0\nbattle=0\narmor=0\n"), "state-projection");
    slurp(inbox, buf, sizeof buf);
    VERDICT(!strcmp(buf, "CONFIRM_SET_DESK:e1m1_hangar\n"), "inbox-set-desk");
    slurp(mode, buf, sizeof buf);
    VERDICT(!strcmp(buf, "mode=on\n"), "mode-on");
    slurp(world, buf, sizeof buf);
    VERDICT(strstr(buf, "desk_id=e1m1_hangar\n") != NULL && strstr(buf, "map_id=doom\n") != NULL, "world-desk");
    snprintf(p, sizeof p, "%s/ledger.txt", book);
    n0 = count_lines(p);
    VERDICT(n0 == 7, "ledger-rows-start-plus-five-resets");
    snprintf(p, sizeof p, "%s/state.pdl", book);
    remove(p);
    VERDICT(write_state(book) == 0, "project-runs");
    snprintf(p, sizeof p, "%s/state.pdl", book); slurp(p, buf, sizeof buf);
    VERDICT(!strcmp(buf, first), "project-regenerates-identical-bytes");
    VERDICT(do_start(d, "nope") == 3, "unknown-desk-refused");
    snprintf(p, sizeof p, "%s/ledger.txt", book);
    VERDICT(count_lines(p) == n0, "refused-start-appends-nothing");
    put(p, "# ledger\nBOGUS | hp | 1\n");
    VERDICT(do_start(d, "e1m1_hangar") == 4, "bad-ledger-refused");
    VERDICT(count_lines(p) == 2, "bad-ledger-not-grown");
#undef VERDICT
    printf("VERDICT %s | summary fails=%d\n", fails ? "FAIL" : "PASS", fails);
    return fails ? 1 : 0;
}

int main(int argc, char **argv) {
    char book[PB], world[PB], inbox[PB], mode[PB];
    if (argc == 3 && !strcmp(argv[1], "selftest")) return selftest(argv[2]);
    if (argc < 3) usage();
    paths(argv[1], book, world, inbox, mode);
    if (!strcmp(argv[2], "start") && argc == 4) return do_start(argv[1], argv[3]);
    if (!strcmp(argv[2], "possess") && argc == 4) return do_possess(argv[1], argv[3]);
    if (!strcmp(argv[2], "project") && argc == 3) return write_state(book);
    usage();
    return 2;
}
