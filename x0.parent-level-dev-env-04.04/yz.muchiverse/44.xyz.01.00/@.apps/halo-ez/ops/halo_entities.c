/* halo_entities.c - every part on the board is a house ENTITY, so it has a cell in the bottom taskbar (text-included by halo_ez.c).
 * The house way of being on that bar: a package folder (glyph.txt, sprite.csv, meta.pdl), a live process whose argv names that folder, and a row "PID|INDEX|ENTITY|PATH" in #.desktop/livedesk_open.txt,
 * written under the same lock the renderer and khtpm_entity use. A chip lives INSIDE the board, so its process draws no desktop sprite: it only sleeps on its interact_relay.txt.
 * Clicking its cell writes OPEN_CONTEXT there (khtpm_taskbar_manager.c): the board then selects that part. CLOSE (quit) ends it. It also ends when the board does.
 * The folder has an "in_window" file: the taskbar manager leaves such entities out of desk snapshots (they are not desktop items and must not be restored as some).
 *   halo_ez entity <entity dir> <house> <halo pkg>      the holder process */
#include <sys/file.h>
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-truncation"      /* paths are cut at PL on purpose; gcc alone warns */
#endif

/* add (pid > 0) or remove (pid = 0) the row of one entity folder; every other live line is kept as it was */
static void open_row(const char *house, const char *dir, long pid) {
    char lockp[PL + 80], reg[PL + 80], tmp[PL + 90];
    snprintf(lockp, sizeof lockp, "%s/#.desktop/livedesk_registry.lock", house);
    snprintf(reg, sizeof reg, "%s/#.desktop/livedesk_open.txt", house);
    snprintf(tmp, sizeof tmp, "%s.halo%ld", reg, (long)getpid());
    int lk = open(lockp, O_CREAT | O_RDWR, 0666); if (lk >= 0) flock(lk, LOCK_EX);
    FILE *in = fopen(reg, "r"), *out = fopen(tmp, "w");
    if (out) {
        char *l = NULL; size_t cap = 0;
        while (in && getline(&l, &cap, in) > 0) {
            char *pp = strstr(l, "PATH=");
            if (pp && !strncmp(pp + 5, dir, strlen(dir)) && (pp[5 + strlen(dir)] == '\n' || !pp[5 + strlen(dir)])) continue;
            fputs(l, out);
        }
        free(l);
        const char *name = strrchr(dir, '/'); name = name ? name + 1 : dir;
        if (pid > 0) fprintf(out, "PID=%ld|INDEX=0|ENTITY=%s|PATH=%s\n", pid, name, dir);
        fclose(out);
        if (rename(tmp, reg)) unlink(tmp);
    }
    if (in) fclose(in);
    if (lk >= 0) { flock(lk, LOCK_UN); close(lk); }
}

static int entity_main(const char *dir, const char *house, const char *pkg) {
    char relay[PL + 80], cmd[PL + 80];
    snprintf(relay, sizeof relay, "%s/interact_relay.txt", dir);
    snprintf(cmd, sizeof cmd, "%s/state/cmd.txt", pkg);
    FILE *f = fopen(relay, "w"); if (f) fclose(f);
    const char *name = strrchr(dir, '/'); name = name ? name + 1 : dir;
    char part[96]; snprintf(part, sizeof part, "%s", name); char *cut = strrchr(part, '-'); if (cut) *cut = 0;
    pid_t owner = getppid();
    const char *watched[] = { relay };
    wait_setup(watched, 1);
    open_row(house, dir, (long)getpid());
    while (!g_quit && getppid() == owner) {
        f = fopen(relay, "r");
        if (f) {
            char l[200] = ""; int got = fgets(l, sizeof l, f) != NULL; fclose(f);
            if (got) {
                if (truncate(relay, 0)) { /* read again next time */ }
                if (!strncmp(l, "CLOSE", 5)) break;
                if (!strncmp(l, "OPEN_CONTEXT", 12) || !strncmp(l, "ACTIVATE", 8)) { FILE *c = fopen(cmd, "a"); if (c) { fprintf(c, "SEL %s\n", part); fclose(c); } }
            }
        }
        wait_change(1000);
    }
    open_row(house, dir, 0);
    return 0;
}

/* ---- the board's side: one holder per part that is on the board ---- */

/* the chip's own little picture for its taskbar cell: a tile with its letter, 24 x 24 */
static void write_entity_files(const char *dir, const Part *p) {
    char f[PL + 160];
    const char *k = kind_of(p);
    char letter = p->kind == P_GATE ? (inverter_like(p) ? '!' : '&') : p->look == L_SWITCH ? 'S' : p->look == L_BUTTON ? 'B' : p->look == L_LED ? 'L' : p->kind == P_IN ? 'I' : 'O';
    FILE *o;
    snprintf(f, sizeof f, "%s/glyph.txt", dir); if ((o = fopen(f, "w"))) { fprintf(o, "%c\n", letter); fclose(o); }
    snprintf(f, sizeof f, "%s/in_window", dir); if ((o = fopen(f, "w"))) { fputs("this entity lives inside the halo-ez window\n", o); fclose(o); }
    snprintf(f, sizeof f, "%s/meta.pdl", dir); if ((o = fopen(f, "w"))) { fprintf(o, "SECTION      | KEY                | VALUE\n----------------------------------------\nMETA         | piece_id           | %s\nMETA         | kind               | %s\nMETHOD       | Close              | CLOSE\n", p->name, k); fclose(o); }
    snprintf(f, sizeof f, "%s/sprite.csv", dir);
    if (!(o = fopen(f, "w"))) return;
    fputs("# resolution=24\n", o);
    for (int y = 0; y < 24; y++) for (int x = 0; x < 24; x++) {
        int edge = x < 2 || y < 2 || x > 21 || y > 21, gx = (x - 7) / 2, gy = (y - 5) / 2;
        int ink = x >= 7 && y >= 5 && gx < 5 && gy < 7 && (F57[letter - 32][gx] & (1 << gy));
        unsigned c = ink ? 0xffffff : edge ? 0xffe14d : T_BODY;
        fprintf(o, "%u,%u,%u,255\n", c >> 16 & 255, c >> 8 & 255, c & 255);
    }
    fclose(o);
}
/* make the holders match the parts on the board. Nothing changes = nothing is done. */
static void ent_sync(void) {
    if (!g_entities_on) return;
    int want = g_stamped >= 0 ? g_npart : 0;
    char names[64][96]; if (want > 64) want = 64;
    for (int i = 0; i < want; i++) snprintf(names[i], sizeof names[0], "%.31s-%.31s", g_part[i].name, g_chip[g_stamped].id);      /* the part first: the bar cell is narrow */
    for (int e = 0; e < g_nent; e++) {
        int keep = 0; for (int i = 0; i < want; i++) if (!strcmp(g_ent[e].name, names[i])) keep = 1;
        if (keep) continue;
        kill(g_ent[e].pid, SIGTERM); waitpid(g_ent[e].pid, NULL, 0);
        g_ent[e--] = g_ent[--g_nent];
    }
    char root[PL + 40]; snprintf(root, sizeof root, "%s/entities", g_state); if (want) mkdir(root, 0777);
    for (int i = 0; i < want; i++) {
        int have = 0; for (int e = 0; e < g_nent; e++) if (!strcmp(g_ent[e].name, names[i])) have = 1;
        if (have || g_nent >= 64) continue;
        char dir[PL + 150], self[PL + 80]; snprintf(dir, sizeof dir, "%s/%s", root, names[i]); mkdir(dir, 0777);
        write_entity_files(dir, &g_part[i]);
        snprintf(self, sizeof self, "%s", g_self);
        pid_t pid = fork();
        if (pid == 0) { execl(self, self, "entity", dir, g_house, g_pkg, (char *)NULL); _exit(127); }
        if (pid > 0) {      /* every process the house starts is registered */
            snprintf(g_ent[g_nent].name, sizeof g_ent[0].name, "%s", names[i]); g_ent[g_nent++].pid = pid;
            char reg[PL + 80], ps[32], me[32]; snprintf(reg, sizeof reg, "%s/&.widgits/_shared-lib/ops/+x/proc_reg_op.+x", g_house); snprintf(ps, sizeof ps, "%ld", (long)pid); snprintf(me, sizeof me, "%ld", (long)getpid());
            if (!access(reg, X_OK)) { pid_t r = fork(); if (r == 0) { execl(reg, reg, g_house, "register", ps, "owner", me, "window", "halo-ez", names[i], (char *)NULL); _exit(127); } if (r > 0) waitpid(r, NULL, 0); }
        }
    }
}
static void ent_end(void) {
    for (int e = 0; e < g_nent; e++) kill(g_ent[e].pid, SIGTERM);
    for (int e = 0; e < g_nent; e++) waitpid(g_ent[e].pid, NULL, 0);
    g_nent = 0;
}
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif
