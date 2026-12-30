/* dsr_window.h - an open desk window as a person has it: which one it is, the words and places of its buttons (the renderer's own text mirror), and a
 * mouse click or keys sent through the house relay (#.desktop/entity_menu_history/<pid>.txt, append only). Used by dsr_click_op and by the robot players.
 * Taken out of dsr_click_op.c, unchanged, on 2026-12-29. */
#define PB 2048
#define MAXI 160
typedef struct { char label[120], cls[120]; int x, y, w, h, box; } Item;
static int win_boxes;      /* 1 = items() lists the typed boxes too */
static char house[PB], pkg[PB];
static void ms(int n) { struct timespec t = {n / 1000, (n % 1000) * 1000000L}; nanosleep(&t, NULL); }
static char *slurp(const char *p) {
    FILE *f = fopen(p, "rb"); if (!f) return NULL; fseek(f, 0, SEEK_END); long n = ftell(f); rewind(f); if (n < 0) n = 0;
    char *b = malloc((size_t)n + 1); size_t g = fread(b, 1, (size_t)n, f); b[g] = 0; fclose(f); return b;
}
static int same_path(const char *a, const char *b) { for (; *a && *b; a++, b++) { char x = *a == '\\' ? '/' : *a, y = *b == '\\' ? '/' : *b; if (x != y) return 0; } return (*a == 0 || *a == '\r' || *a == '\n') && *b == 0; }
/* the newest window showing <page> of this folder, from the renderer's own receipts */
static int find_pid(const char *page) {
    char dir[PB], p[PB * 2], want[PB * 2]; snprintf(dir, sizeof dir, "%s/#.desktop/ascii_frames", house); snprintf(want, sizeof want, "%s/state/%s", pkg, strstr(page, "popup") ? "pop_ui.txt" : "ui.txt");
    DIR *d = opendir(dir); struct dirent *e; int best = 0; long long at = 0;
    while (d && (e = readdir(d))) {
        int id = 0, n = 0; if (sscanf(e->d_name, "%d.receipt.pdl%n", &id, &n) != 1 || !n || e->d_name[n]) continue;
        snprintf(p, sizeof p, "%s/%s", dir, e->d_name); char *b = slurp(p); if (!b) continue;
        char *c = strstr(b, "\nvars="), *g = strstr(b, "\nchtpm="), *t = strstr(b, "generated_at_epoch="); long long v = t ? atoll(t + 19) : 0;
        if (g) { g += 7; g[strcspn(g, "\r\n")] = 0; size_t lg = strlen(g), lp = strlen(page); g = lg >= lp && !strcmp(g + lg - lp, page) ? g : NULL; }
        if (c && g && same_path(c + 6, want) && v > at) { at = v; best = id; }
        free(b);
    }
    if (d) closedir(d);
    return best;
}
#ifdef _WIN32
static BOOL CALLBACK vis(HWND h, LPARAM l) {
    DWORD p; RECT r; GetWindowThreadProcessId(h, &p); int *a = (int *)l;
    if ((int)p == a[0] && IsWindowVisible(h) && GetWindowRect(h, &r) && r.right - r.left > 200) { a[1] = 1; return FALSE; }
    return TRUE;
}
static int shown(int id) { int a[2] = {id, 0}; if (id) EnumWindows(vis, (LPARAM)a); return a[1]; }      /* can a person see it? */
#else
static int shown(int id) { return id && kill(id, 0) == 0; }      /* not tested on Linux: there a popup is started for each menu */
#endif
/* the words on the window, without the focus mark, so moving the focus does not count as a change */
static char *words(int id) {
    char p[PB * 2]; snprintf(p, sizeof p, "%s/#.desktop/ascii_frames/%d.frame.txt", house, id); char *b = slurp(p); if (!b) return strdup("");
    char *s = strstr(b, "--- page"), *o = strdup(s ? s : ""); free(b); for (char *q = o; (q = strstr(q, "[>]")); q++) q[1] = ' ';
    for (char *q = o; (q = strstr(q, "[^]")); q++) q[1] = ' ';
    return o;
}
static int items(int id, Item *it) {
    char p[PB * 2]; snprintf(p, sizeof p, "%s/#.desktop/ascii_frames/%d.receipt.pdl", house, id); char *r = slurp(p); if (!r) return 0;
    char *o = strstr(r, "objects_pdl="); if (!o) { free(r); return 0; } o += 12; o[strcspn(o, "\r\n")] = 0;
    snprintf(p, sizeof p, "%s/#.desktop/%s", house, o); free(r); char *b = slurp(p); if (!b) return 0; int n = 0;
    for (char *l = strtok(b, "\r\n"); l && n < MAXI; l = strtok(NULL, "\r\n")) {
        Item t; memset(&t, 0, sizeof t); int nav = 0; char *lab = strstr(l, " label="), *x = strstr(l, " x="), *c = strstr(l, " class=");
        int box = !strncmp(l, "OBJECT tag=cli_io ", 18);
        if ((strncmp(l, "OBJECT tag=item ", 16) && !(win_boxes && box)) || !lab || !x || !c || sscanf(x, " x=%d y=%d w=%d h=%d nav=%d", &t.x, &t.y, &t.w, &t.h, &nav) != 5) continue;
        if (nav <= 0 || t.y < 0 || (!lab[7] && !box)) continue; t.box = box;
        sscanf(c, " class=%119s", t.cls); snprintf(t.label, sizeof t.label, "%s", lab + 7); it[n++] = t;
    }
    free(b); return n;
}
static void click(int id, const Item *t) {
    char p[PB * 2]; snprintf(p, sizeof p, "%s/#.desktop/entity_menu_history/%d.txt", house, id); FILE *f = fopen(p, "ab"); if (!f) return;
    int x = t->x + t->w / 2, y = t->y + t->h / 2; fprintf(f, "MOUSE_EVENT: 1 %d %d 1\nMOUSE_EVENT: 1 %d %d 0\n", x, y, x, y); fclose(f);
}
