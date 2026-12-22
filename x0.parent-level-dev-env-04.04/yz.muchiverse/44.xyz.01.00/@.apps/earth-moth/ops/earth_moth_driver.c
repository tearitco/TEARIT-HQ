/* Player > Play for earth-moth. The four walk buttons are the same
 * stamp bar and bottom strip tearit-map uses. The rules stay in
 * earth_moth_op. A step is refused off the grass. */
#include <errno.h>
#include <signal.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
/* TILTED EYE (2026-12-21): where the exact eye goes for a frontier copy that the engine anchors on its ball. The engine (bv_render_3d.c, GLOBE SHAPE GROUPS) puts the group's pivot at (ax, ball centre y + sqrt(R^2 - d^2) + 0.0002, az) and turns it by up = (anchor - centre) / R. The eye is the local mall-front offset (128 x scale, 10.9 x scale, 60 x scale: in front of the mall, 1.7 m above the roof line reference) rotated about the pivot. cx,cy = ball cell, R = radius, ax,az = the frontier centre cell, hc = ball centre height before the +93 lift. Checked against the engine's scene_frame pivots on the Moon (250.0, 25.5868, 99.0) and Mars (245.0, 49.7906, 240.0). */
static void tilted_eye(double cx, double cy, double R, double ax, double az, double hc, double s, double *out) {
    double gcx = cx + 0.5, gcy = hc + 93.0, gcz = cy + 0.5, ex = ax - gcx, ez = az - gcz, d2 = ex * ex + ez * ez;
    if (d2 >= R * R) { out[0] = ax; out[1] = gcy + R; out[2] = az; return; }
    double ny = sqrt(R * R - d2), top = gcy + ny + 0.0002, ux = ex / R, uy = ny / R, uz = ez / R;
    double dx = 128.0 * s, dy = 10.9 * s, dz = 60.0 * s, ax_ = uz, az_ = -ux, sl = sqrt(ax_ * ax_ + az_ * az_);
    double c = uy, sn = sqrt(1.0 - c * c), kx, ky, kz, dd;
    if (sl > 1e-12) { ax_ /= sl; az_ /= sl; } else { ax_ = 1.0; az_ = 0.0; }
    kx = -az_ * dy; ky = az_ * dx - ax_ * dz; kz = ax_ * dy; dd = ax_ * dx + az_ * dz;
    out[0] = ax + dx * c + kx * sn + ax_ * dd * (1.0 - c);
    out[1] = top + dy * c + ky * sn;
    out[2] = az + dz * c + kz * sn + az_ * dd * (1.0 - c);
}
/* is <id> (a BODY row field, trailing spaces allowed) in the comma list of SPACE | anchor? */
static int anchored_id(const char *list, const char *id) { char t[48]; snprintf(t, sizeof t, "%.40s", id); size_t n = strlen(t); while (n && (t[n - 1] == 0x20 || t[n - 1] == 0x09)) t[--n] = 0; return t[0] && strstr(list, t) != NULL; }

static volatile sig_atomic_t stop_;
static void on_term(int s) { (void)s; stop_ = 1; }

static int run_op(char *const av[]) {
    pid_t p = fork();
    int st = 0;
    if (p < 0) return 1;
    if (p == 0) { execv(av[0], av); _exit(127); }
    if (waitpid(p, &st, 0) < 0) return 1;
    return WIFEXITED(st) && WEXITSTATUS(st) == 0 ? 0 : 1;
}

static int running(const char *sw) {
    FILE *f = fopen(sw, "r");
    char ln[80];
    int r = 0;
    if (!f) return 0;
    while (fgets(ln, sizeof ln, f)) if (!strncmp(ln, "running=", 8)) r = atoi(ln + 8);
    fclose(f);
    return r;
}

/* Write buf to path only when the bytes differ from what is on disk (temp + rename as before). */
static void put_one(const char *path, const char *buf, size_t n) {
    char tmp[1700];
    FILE *f = fopen(path, "r");
    if (f) {
        char cur[8192]; size_t got = fread(cur, 1, sizeof cur, f);
        int more = fgetc(f) != EOF;
        fclose(f);
        if (!more && got == n && memcmp(cur, buf, n) == 0) return;
    }
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    f = fopen(tmp, "w");
    if (!f) return;
    fwrite(buf, 1, n, f);
    fclose(f);
    rename(tmp, path);
}
/* FEED PER BOOK (2026-12-21, owner: the sidebar and its feed belong to the window, not to the editor): the left bank and the bars of this game are also written to state/feeds/earth-moth/ (the window's projector copies the feed of ITS book into the window), so a second game running in another window no longer overwrites them. The shared state/game_ui.txt and state/stamps_ui.txt are still written for the readers that have not moved (the daemon's liveness check). */
static void put_if_changed(const char *path, const char *buf, size_t n) {
    const char *base = strrchr(path, '/'); base = base ? base + 1 : path;
    put_one(path, buf, n);
    if (!strcmp(base, "game_ui.txt") || !strcmp(base, "stamps_ui.txt")) {
        char d[1500], p2[1600]; size_t dl = (size_t)(base - path);
        if (dl > 0 && dl < sizeof d - 40) { memcpy(d, path, dl); d[dl] = 0; strncat(d, "feeds", sizeof d - strlen(d) - 1); mkdir(d, 0755); strncat(d, "/earth-moth", sizeof d - strlen(d) - 1); mkdir(d, 0755);
            snprintf(p2, sizeof p2, "%s/%s", d, base); put_one(p2, buf, n); }
    }
}

/* CIV FEED (2026-12-20, owner: the right sidebar shows the game's status and menus; the bottom strip the turn button). Uses the SAME feed keys the Teropoly driver uses: the right bar takes gm_chat_title + gml_i_text lines (the chat is replaced while the game is on), the bottom strip gmbar_*. Built from civ_op ui/cities on the game ledger named in @.apps/civ-planet/play.pdl; rebuilt only when the ledger grew. One button: End turn = civ_op endturn, then the page projections are regenerated (same refresh as the state buttons). Returns 1 when it wrote the civ feed, 0 to use the plain walk strip. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-truncation"   /* the civ feed and state rows build long shell lines from CONFIG paths; every use is bounded by sizeof and a too-long line is dropped (cache check), never overflowed */
static char g_house[1100];
static char g_book[1100];
static int cfg_get(const char *key, char *out, size_t cap) {
    char cfg[1200], ln[1700]; FILE *c; int got = 0;
    snprintf(cfg, sizeof cfg, "%s/../civ-planet/play.pdl", g_book);
    c = fopen(cfg, "r");
    if (!c) return 0;
    while (fgets(ln, sizeof ln, c)) {
        char k[100], v[1500], *p;
        if (strncmp(ln, "PLAY | ", 7) || sscanf(ln + 7, "%99[^|] | %1499[^\n]", k, v) != 2) continue;
        for (p = k + strlen(k); p > k && p[-1] == ' '; ) *--p = 0;
        for (p = v + strlen(v); p > v && (p[-1] == ' ' || p[-1] == '\r'); ) *--p = 0;
        if (strcmp(k, key)) continue;
        { char *h; size_t gl = strlen(g_house); while ((h = strstr(v, "${HOUSE}"))) { size_t tail = strlen(h + 8); if ((size_t)(h - v) + gl + tail + 1 > sizeof v) break; memmove(h + gl, h + 8, tail + 1); memcpy(h, g_house, gl); } }
        if (strpbrk(v, "'\"\\$`;&|")) continue;
        snprintf(out, cap, "%s", v); got = 1;
    }
    fclose(c);
    return got;
}
/* BOOK BUTTONS (2026-12-21, owner: a button the user or the relay can press to change a variable): <book>/buttons.pdl rows `BUTTON | label | command` become game-bar cells after the ones the driver makes itself. The command is data (${HOUSE} is replaced) and is refused if it holds a shell metacharacter, so a button runs ONE op with plain arguments. Writes `<pfx>_<i>_label` (pfx gmbar = bottom bar, stamp = left bar) and `gmbar_<i>_act` from index `first`; returns how many were written. */
static int book_buttons(char *out, size_t cap, int first, const char *pfx) {
    char p[1200], ln[700];
    int n = 0;
    size_t o = 0;
    out[0] = 0;
    snprintf(p, sizeof p, "%s/buttons.pdl", g_book);
    FILE *f = fopen(p, "r");
    if (!f) {
        return 0;
    }
    while (n < 8 && fgets(ln, sizeof ln, f)) {
        char *a, *b;
        const char *tag = strcmp(pfx, "stamp") == 0 ? "LEFTBUTTON" : "BUTTON";   /* BUTTON = the hotbar (bottom bar); LEFTBUTTON = the left bank (2026-12-21: the Mothra scale buttons are the user's fine-tune on the hotbar, the left bank is for jumps) */
        size_t tl = strlen(tag);
        if (strncmp(ln, tag, tl) != 0 || ln[tl] != ' ') {
            continue;
        }
        ln[strcspn(ln, "\r\n")] = 0;
        a = strstr(ln, "| ");
        if (!a) {
            continue;
        }
        a += 2;
        b = strstr(a, " | ");
        if (!b) {
            continue;
        }
        *b = 0;
        b += 3;
        char chk[900];
        snprintf(chk, sizeof chk, "%s", b);
        char *ph;
        while ((ph = strstr(chk, "${HOUSE}")) != NULL) {
            memmove(ph, ph + 8, strlen(ph + 8) + 1);   /* the one allowed placeholder is not checked */
        }
        if (!*a || !*b || strpbrk(a, "'\"\\$`;&|") || strpbrk(chk, "'\"\\$`;&|{}")) {
            continue;
        }
        char cmd[900];
        snprintf(cmd, sizeof cmd, "%s", b);
        char *h;
        size_t gl = strlen(g_house);
        char tmp[900];
        while ((h = strstr(cmd, "${HOUSE}")) != NULL) {
            snprintf(tmp, sizeof tmp, "%.*s%s%s", (int)(h - cmd), cmd, g_house, h + 8);
            snprintf(cmd, sizeof cmd, "%s", tmp);
            if (gl == 0) {
                break;
            }
        }
        char qcmd[1900];   /* the house form of an action: every token in single quotes, like the driver own cells ('op' step 'etopo' ...); the characters refused above make this safe */
        size_t qo = 0;
        char *tok = cmd;
        qcmd[0] = 0;
        while (*tok) {
            while (*tok == ' ') {
                tok++;
            }
            if (!*tok) {
                break;
            }
            char *te = tok;
            while (*te && *te != ' ') {
                te++;
            }
            qo += (size_t)snprintf(qcmd + qo, sizeof qcmd - qo, "%s'%.*s'", qo ? " " : "", (int)(te - tok), tok);
            tok = te;
        }
        o += (size_t)snprintf(out + o, cap - o, "%s_%d_label=%s\n%s_%d_act=%s\n", pfx, first + n, a, pfx, first + n, qcmd);
        n++;
    }
    fclose(f);
    return n;
}
static int civ_feed(FILE *f) {
    char civop[700], planet[700], ledger[700], rules[700], text[700], tech[700], etopo[700], cells[900], page[900], env[5000], cmd[9000], tmp[1200];
    static char cache[12000]; static long cache_n = -1;
    struct stat st; FILE *t; char ln[400]; int nl = 0; char title[120] = "Civilization", turn[40] = "";
    if (!cfg_get("civ_op", civop, sizeof civop) || !cfg_get("planet_op", planet, sizeof planet) || !cfg_get("ledger", ledger, sizeof ledger) || !cfg_get("page_dir", page, sizeof page) || !cfg_get("cells_src", cells, sizeof cells)) return 0;
    cfg_get("rules", rules, sizeof rules); cfg_get("text", text, sizeof text); cfg_get("tech", tech, sizeof tech); cfg_get("etopo", etopo, sizeof etopo);
    if (stat(ledger, &st)) return 0;
    if (cache_n == (long)st.st_size && cache[0]) { fputs(cache, f); return 1; }
    snprintf(env, sizeof env, "env CIV_RULES='%s' CIV_TEXT='%s' CIV_TECH='%s' CIV_ETOPO='%s'", rules, text, tech, etopo);
    snprintf(tmp, sizeof tmp, "%s/state/civ_feed.tmp", g_book);
    {   /* the lines: ui (key=value) then the city rows */
        char body[9000]; size_t bl = 0; body[0] = 0;
        snprintf(cmd, sizeof cmd, "%s '%s' '%s' ui civ1 > '%s' 2>/dev/null; %s '%s' '%s' cities >> '%s' 2>/dev/null", env, civop, ledger, tmp, env, civop, ledger, tmp);
        if (system(cmd) != 0) return 0;
        t = fopen(tmp, "r");
        if (!t) return 0;
        while (nl < 24 && fgets(ln, sizeof ln, t)) {
            char *e = strpbrk(ln, "\r\n"), line[300]; line[0] = 0;
            if (e) *e = 0;
            if (!strncmp(ln, "nick_line=", 10)) snprintf(turn, sizeof turn, "%.39s", ln + 10);
            if (!strncmp(ln, "nick_line=", 10) || !strncmp(ln, "stat_line=", 10) || !strncmp(ln, "stat_line2=", 11) || !strncmp(ln, "score_line=", 11) || !strncmp(ln, "research_line=", 14) || !strncmp(ln, "next=", 5)) snprintf(line, sizeof line, "%.280s", strchr(ln, '=') + 1);
            else if (!strncmp(ln, "city ", 5)) { char id[32], b[32]; int civ, x, y, sz; if (sscanf(ln, "city %31s civ%d %d %d size=%d build=%31s", id, &civ, &x, &y, &sz, b) == 6) snprintf(line, sizeof line, "%s %s at %d,%d size %d making %.20s", civ == 1 ? "blue" : "red", id, x, y, sz, b); }
            if (!line[0] || strpbrk(line, "'\"\\$`;&|")) continue;
            bl += (size_t)snprintf(body + bl, sizeof body - bl, "gml_%d_text=%s\ngml_%d_cls=\n", nl, line, nl); nl++;
        }
        fclose(t);
        if (!nl) return 0;
        {   /* the cache = the whole feed block */
            size_t cl = (size_t)snprintf(cache, sizeof cache, "chat_is_hai=\nchat_is_edit=\nchat_is_net=\nn_chat=0\ngm_chat_title=%s\ngm_nl=%d\n%s", title, nl, body);
            char refresh[7000];
            snprintf(refresh, sizeof refresh, "{ %s '%s' '%s' units; %s '%s' '%s' cities; } > '%s/state/game_points.txt'; '%s' project '%s' 200 '%s/state/game_points.txt' '%s/cells.txt' 7 >/dev/null; '%s' events '%s/state/game_points.txt' '%s/events.txt' >/dev/null; '%s' buttons '%s/state/game_points.txt' '%s/state/game_buttons.txt' >/dev/null",
                     env, civop, ledger, env, civop, ledger, g_book, planet, cells, g_book, page, planet, g_book, page, planet, g_book, g_book);
            char bbuf[3000];
            int nbtn = book_buttons(bbuf, sizeof bbuf, 1, "gmbar");
            if (cl < sizeof cache) cl += (size_t)snprintf(cache + cl, sizeof cache - cl, "gmbar_title=%s\ngmbar_n=%d\ngmbar_0_label=End turn\ngmbar_0_act=%s '%s' '%s' endturn; %s\n%s", turn[0] ? turn : "Civilization", 1 + nbtn, env, civop, ledger, refresh, bbuf);
        }
    }
    cache_n = (long)st.st_size;
    fputs(cache, f);
    return 1;
}

#pragma GCC diagnostic pop
static void publish(const char *feed, int on, const char *op, const char *etopo, const char *ledger) {
    char *mb = NULL; size_t ml = 0;
    FILE *f = open_memstream(&mb, &ml);
    if (!f) return;
    if (!on) fputs("gm_on=\ngm_pop=\ngmbar_on=\n", f);
    else {
        fprintf(f, "gm_on=1\ngm_pid=%ld\ngm_pop=\ngmbar_on=1\n", (long)getpid());
        if (!civ_feed(f)) {   /* no civ game configured: the plain Earth walk strip */
        char bbuf2[3000];
        int nbtn2 = book_buttons(bbuf2, sizeof bbuf2, 4, "gmbar");
        fprintf(f, "gmbar_title=Sphere walk\ngmbar_n=%d\n", 4 + nbtn2);
        fprintf(f, "gmbar_0_label=North\ngmbar_0_act='%s' step '%s' '%s' n\n", op, etopo, ledger);
        fprintf(f, "gmbar_1_label=East\ngmbar_1_act='%s' step '%s' '%s' e\n", op, etopo, ledger);
        fprintf(f, "gmbar_2_label=South\ngmbar_2_act='%s' step '%s' '%s' s\n", op, etopo, ledger);
        fprintf(f, "gmbar_3_label=West\ngmbar_3_act='%s' step '%s' '%s' w\n", op, etopo, ledger);
        fputs(bbuf2, f);
        }
    }
    fclose(f);
    put_if_changed(feed, mb, ml);
    free(mb);
}

/* STATE MODE (2026-12-20, owner: "when jumped to we could also show ... a sidebar with state options"). After a jump to a game entity the left bar shows what that unit or city can do. The marker is the last line of <book>/state/state_target.txt (`earth_moth_op target`, id or "none"); the rows come from `civ_planet_op statebar` over <book>/state/game_points.txt (a projection the refresh writes). Each button runs civ_op on the game ledger, then REFRESHES the page projections (cells, events, points, jump rows), so the ledger stays the one authority. Config (data): @.apps/civ-planet/play.pdl, rows `PLAY | key | value` (civ_op, planet_op, ledger, rules, text, tech, etopo, cells_src, page_dir; ${HOUSE} is replaced). Returns 1 when it wrote the bar, 0 to fall back to the list. */
static int state_rows(FILE *f, const char *book, const char *op, const char *id) {
    char cfg[1100], ln[1700], key[24][2][1500], out[1100], pts[1100], cmd[8000], env[7000], refresh[30000];
    int nk = 0, i, n = 0;
    FILE *c;
    char rowl[16][120], rowa[16][100];
    snprintf(cfg, sizeof cfg, "%s/../civ-planet/play.pdl", book);
    c = fopen(cfg, "r");
    if (!c) return 0;
    while (nk < 24 && fgets(ln, sizeof ln, c)) {
        char k[700], v[1500], *p;
        if (strncmp(ln, "PLAY | ", 7) || sscanf(ln + 7, "%699[^|] | %1499[^\n]", k, v) != 2) continue;
        for (p = k + strlen(k); p > k && p[-1] == ' '; ) *--p = 0;
        for (p = v + strlen(v); p > v && (p[-1] == ' ' || p[-1] == '\r'); ) *--p = 0;
        { char *h; size_t gl = strlen(g_house); while ((h = strstr(v, "${HOUSE}"))) { size_t tail = strlen(h + 8); if ((size_t)(h - v) + gl + tail + 1 > sizeof v) break; memmove(h + gl, h + 8, tail + 1); memcpy(h, g_house, gl); } }
        if (strpbrk(v, "'\"\\$`;&|")) continue;
        snprintf(key[nk][0], 1500, "%s", k); snprintf(key[nk][1], 1500, "%s", v); nk++;
    }
    fclose(c);
#define PV(name) ({ const char *r_ = ""; for (int q_ = 0; q_ < nk; q_++) if (!strcmp(key[q_][0], name)) r_ = key[q_][1]; r_; })
    if (!PV("civ_op")[0] || !PV("planet_op")[0] || !PV("ledger")[0] || !PV("page_dir")[0]) return 0;
    snprintf(pts, sizeof pts, "%s/state/game_points.txt", book);
    snprintf(out, sizeof out, "%s/state/state_buttons.txt", book);
    snprintf(cmd, sizeof cmd, "'%s' statebar '%.40s' '%s' '%s' >/dev/null 2>&1", PV("planet_op"), id, pts, out);
    if (system(cmd) != 0) return 0;
    c = fopen(out, "r");
    if (!c) return 0;
    while (n < 16 && fgets(ln, sizeof ln, c)) {
        char l[120], a[100];
        if (strncmp(ln, "ACT | ", 6) || sscanf(ln + 6, "%119[^|] | %99[^\n]", l, a) != 2) continue;
        { size_t L = strlen(l); while (L && l[L - 1] == ' ') l[--L] = 0; }
        if (strpbrk(l, "'\"\\$`;&|") || strpbrk(a, "'\"\\$`;&|")) continue;
        snprintf(rowl[n], sizeof rowl[n], "%s", l); snprintf(rowa[n], sizeof rowa[n], "%s", a); n++;
    }
    fclose(c);
    if (!n) return 0;
    snprintf(env, sizeof env, "env CIV_RULES='%s' CIV_TEXT='%s' CIV_TECH='%s' CIV_ETOPO='%s'", PV("rules"), PV("text"), PV("tech"), PV("etopo"));
    snprintf(refresh, sizeof refresh, "{ %s '%s' '%s' units; %s '%s' '%s' cities; } > '%s'; '%s' project '%s' 200 '%s' '%s/cells.txt' 7 >/dev/null; '%s' events '%s' '%s/events.txt' >/dev/null; '%s' buttons '%s' '%s/state/game_buttons.txt' >/dev/null",
             env, PV("civ_op"), PV("ledger"), env, PV("civ_op"), PV("ledger"), pts, PV("planet_op"), PV("cells_src"), pts, PV("page_dir"), PV("planet_op"), pts, PV("page_dir"), PV("planet_op"), pts, book);
    fprintf(f, "stamp_on=1\nstamp_search=\nn_stamp=%d\n", 1 + n);
    fprintf(f, "stamp_0_label=< back to the list (%.30s)\nstamp_0_act='%s' target '%s' none\n", id, op, g_house);
    for (i = 0; i < n; i++) {
        fprintf(f, "stamp_%d_label=> %s\n", 1 + i, rowl[i]);
        fprintf(f, "stamp_%d_act=%s '%s' '%s' %s; %s\n", 1 + i, env, PV("civ_op"), PV("ledger"), rowa[i], refresh);
    }
    return 1;
}

static void stamps(const char *edit, const char *book, int on, const char *op, const char *etopo, const char *ledger) {
    char path[1000];
    char *mb = NULL; size_t ml = 0;
    FILE *f = open_memstream(&mb, &ml);
    snprintf(path, sizeof path, "%s/state/stamps_ui.txt", edit);
    if (!f) return;
    if (!on) fputs("stamp_on=\nstamp_search=\nn_stamp=0\n", f);
    else {
        { char tgp[1100], tg[40] = ""; FILE *tf; snprintf(tgp, sizeof tgp, "%s/state/state_target.txt", book); tf = fopen(tgp, "r");
          if (tf) { char l3[64]; while (fgets(l3, sizeof l3, tf)) { l3[strcspn(l3, "\r\n")] = 0; if (l3[0]) snprintf(tg, sizeof tg, "%.39s", l3); } fclose(tf); }
          if (tg[0] && strcmp(tg, "none") && state_rows(f, book, op, tg)) goto state_done; }
        /* HOTPOINTS (2026-12-20, owner: "a button for each hotpoint that would teleport us there"): one button per PLACE row of <book>/places.pdl
         * (PLACE | name | lat | lon | note), up to 16, each runs `earth_moth_op goto`. The list is data: add a row, get a button. */
        char pp[1100], ln[300], nm[16][64], la[16][24], lo[16][24];
        int np = 0, i;
        FILE *pf;
        char flt[64] = "", fp[1100]; double flat = 0, flon = 0; int fcoord = 0;
        /* SEARCH (2026-12-20): the typed text is the last line of <book>/state/place_filter.txt (append-only marker, written by `earth_moth_op find`). Empty = every place; "lat,lon" = one coordinate button; else a case-insensitive substring of the place name, underscores as spaces. */
        snprintf(fp, sizeof fp, "%s/state/place_filter.txt", book);
        { FILE *ff = fopen(fp, "r"); char l2[64]; if (ff) { while (fgets(l2, sizeof l2, ff)) { l2[strcspn(l2, "\r\n")] = 0; snprintf(flt, sizeof flt, "%.63s", l2); } fclose(ff); } }
        { int k; for (k = 0; flt[k]; k++) if (flt[k] >= 'A' && flt[k] <= 'Z') flt[k] += 32; }
        { double a, b; char tail; if (flt[0] && sscanf(flt, "%lf , %lf %c", &a, &b, &tail) == 2 && a >= -90 && a <= 90 && b >= -180 && b <= 180) { fcoord = 1; flat = a; flon = b; } }
        snprintf(pp, sizeof pp, "%s/places.pdl", book);
        pf = fopen(pp, "r");
        while (pf && np < 16 && fgets(ln, sizeof ln, pf)) {
            char *fld[5]; int nf = 0; char *p = ln, *bar;
            if (strncmp(ln, "PLACE", 5)) continue;
            while (nf < 5) {
                fld[nf++] = p;
                bar = strchr(p, '|');
                if (!bar) break;
                *bar = 0; p = bar + 1;
            }
            if (nf < 4) continue;
            for (i = 1; i <= 3; i++) {
                char *s = fld[i], *t;
                while (*s == ' ') s++;
                t = s + strlen(s);
                while (t > s && (t[-1] == ' ' || t[-1] == '\n' || t[-1] == '\r')) *--t = 0;
                fld[i] = s;
            }
            if (!fld[1][0] || !fld[2][0] || !fld[3][0] || strlen(fld[1]) > 60 || strlen(fld[2]) > 20 || strlen(fld[3]) > 20) continue;
            if (strpbrk(fld[1], "'\"\\$`;&|") || strpbrk(fld[2], "'\"\\$`;&|") || strpbrk(fld[3], "'\"\\$`;&|")) continue;   /* the action is a shell line: refuse odd characters */
            snprintf(nm[np], sizeof nm[np], "%s", fld[1]);
            for (i = 0; nm[np][i]; i++) if (nm[np][i] == '_') nm[np][i] = ' ';
            if (fcoord) continue;   /* a typed coordinate shows only its own button */
            if (flt[0]) { char low[64]; int k; for (k = 0; nm[np][k] && k < 63; k++) low[k] = (nm[np][k] >= 'A' && nm[np][k] <= 'Z') ? nm[np][k] + 32 : nm[np][k]; low[k] = 0; if (!strstr(low, flt)) continue; }
            snprintf(la[np], sizeof la[np], "%s", fld[2]);
            snprintf(lo[np], sizeof lo[np], "%s", fld[3]);
            np++;
        }
        if (pf) fclose(pf);
        /* GAME ENTITIES (2026-12-20, owner: every planet's game reuses the jump bar for its entities and states): rows `BTN | label | x | y` of <book>/state/game_buttons.txt, a PROJECTION written by `civ_planet_op buttons` from the civ ledger (delete it and the buttons go). Up to 12, same search filter as the places, each button runs `earth_moth_op goto_cell x y`. */
        char gl[12][72]; int gx[12], gy[12], ng = 0;
        char sbuf[3000];
        int nbtn = book_buttons(sbuf, sizeof sbuf, 4, "stamp");   /* the book buttons sit right under the walk cells (2026-12-21) */
        int nb = nbtn + 1;   /* + the jump-to switch cell */
        int hide = 0;   /* the jump-to list can be hidden by its own button (bank_places_op, owner 2026-12-21: charlie does not need it): last line of <book>/state/bank_hide_places.txt is 1 */
        {
            char hp[1100], hl[16];
            FILE *hf;
            snprintf(hp, sizeof hp, "%s/state/bank_hide_places.txt", book);
            hf = fopen(hp, "r");
            while (hf && fgets(hl, sizeof hl, hf)) {
                if (hl[0] == '0' || hl[0] == '1') {
                    hide = hl[0] - '0';
                }
            }
            if (hf) {
                fclose(hf);
            }
        }
        if (hide) {
            np = 0;
            fcoord = 0;
        }
        /* BOOK JUMPS (2026-12-21, owner: charlie wants a jump entry for Mothra base): rows `JUMP | label | x | y` of <book>/jumps.pdl, up to 8, shown right under the switch cell; same filter and the same hide switch as the places. A jump only moves the camera (goto_cell); it never sets a game target. */
        char jl[48][72];
        int jx[48], jy[48], jv[48], nj = 0; double jgnd[48] = { 0 }, jeye[48][3] = {{ 0 }}; int jabs[48] = { 0 };   /* jgnd > 0 = a FRONTIER jump: the ground height (scene coordinates) for goto_eye, roadmap 5u */
        if (!fcoord && !hide) {
            char jp[1100];
            FILE *jf;
            snprintf(jp, sizeof jp, "%s/jumps.pdl", book);
            jf = fopen(jp, "r");
            while (jf && nj < 32 && fgets(ln, sizeof ln, jf)) {
                char lab[72];
                int x, y, lv = 0;
                double ee[3] = { 0, 0, 0 }; int nsc = strncmp(ln, "JUMP | ", 7) ? 0 : sscanf(ln + 7, "%71[^|] | %d | %d | %d | %lf | %lf | %lf", lab, &x, &y, &lv, &ee[0], &ee[1], &ee[2]);
                if (nsc < 3) {
                    continue;
                }
                if (lv != 0 && (lv > -1 || lv < -200)) {
                    continue;
                }
                size_t L = strlen(lab);
                while (L && lab[L - 1] == ' ') {
                    lab[--L] = 0;
                }
                if (!lab[0] || strpbrk(lab, "'\"\\$`;&|") || x < 0 || y < 0 || x > 2000 || y > 2000) {
                    continue;
                }
                if (flt[0]) {
                    char low[72];
                    int k;
                    for (k = 0; lab[k] && k < 71; k++) {
                        low[k] = (lab[k] >= 'A' && lab[k] <= 'Z') ? lab[k] + 32 : lab[k];
                    }
                    low[k] = 0;
                    if (!strstr(low, flt)) {
                        continue;
                    }
                }
                snprintf(jl[nj], sizeof jl[nj], "%s", lab);
                jx[nj] = x;
                jy[nj] = y;
                jv[nj] = lv; jabs[nj] = (nsc == 7); if (jabs[nj]) { jeye[nj][0] = ee[0]; jeye[nj][1] = ee[1]; jeye[nj][2] = ee[2]; }
                nj++;
            }
            if (jf) {
                fclose(jf);
            }
            /* every BODY of <book>/space.pdl is a jump too (one place per body: ops/space_bodies_op.c): the ball centre, camera level -1 */
            snprintf(jp, sizeof jp, "%s/space.pdl", book);
            jf = fopen(jp, "r");
            double hcen = -92.0, fdx = 5.0, fdy = 0.0, fsc = 0.0010; char anch[256] = "";   /* SPACE rows of space.pdl: the ball centre height and the frontier offset from the pole */
            while (jf && nj < 46 && fgets(ln, sizeof ln, jf)) {
                char id[40], lab[72] = "";
                int fr = 0;
                if (strncmp(ln, "SPACE | frontier_scale | ", 25) == 0) { fsc = atof(ln + 25); }
                if (strncmp(ln, "SPACE | anchor | ", 17) == 0) { snprintf(anch, sizeof anch, "%.250s", ln + 17); anch[strcspn(anch, "\r\n")] = 0; while (anch[0] && anch[strlen(anch) - 1] == 0x20) anch[strlen(anch) - 1] = 0; }
                if (strncmp(ln, "SPACE | centre_height | ", 24) == 0) {
                    hcen = atof(ln + 24);
                }
                if (strncmp(ln, "SPACE | frontier_offset | ", 26) == 0) {
                    sscanf(ln + 26, "%lf | %lf", &fdx, &fdy);
                }
                int cx, cy, rr;
                char col[12];
                int bs;
                if (strncmp(ln, "BODY | ", 7) != 0 || sscanf(ln + 7, "%39[^|] | %d | %d | %d | %11[^|] | %d | %71[^|\n] | %d", id, &cx, &cy, &rr, col, &bs, lab, &fr) < 6) {
                    continue;
                }
                if (!lab[0]) {
                    snprintf(lab, sizeof lab, "%s", id);
                }
                {
                    size_t L = strlen(lab);
                    while (L && (lab[L - 1] == ' ' || lab[L - 1] == '\r')) {
                        lab[--L] = 0;
                    }
                }
                if (strpbrk(lab, "'\"\\$`;&|") || cx < 0 || cy < 0 || cx > 2000 || cy > 2000) {
                    continue;
                }
                if (flt[0]) {
                    char low[72];
                    int k;
                    for (k = 0; lab[k] && k < 71; k++) {
                        low[k] = (lab[k] >= 'A' && lab[k] <= 'Z') ? lab[k] + 32 : lab[k];
                    }
                    low[k] = 0;
                    if (!strstr(low, flt)) {
                        continue;
                    }
                }
                snprintf(jl[nj], sizeof jl[nj], "%s", lab);
                jx[nj] = cx;
                jy[nj] = cy;
                jv[nj] = -1;
                nj++;
                if (fr == 1 && cx + (int)fdx >= 0 && cy + (int)fdy >= 0 ) {
                    char fl2[72];
                    double up = hcen + sqrt((double)rr * rr - fdx * fdx - fdy * fdy);
                    int lv2 = (int)ceil((up + 0.8 - 104.0) / 2.0);   /* the lowest eye (level step = 2 units) that is at least 0.8 above the frontier floor: the frontier is one globe cell wide, its car museum (about 0.4 cell from the jump point) and buildings are only a few pixels, so the eye must be as low as the integer levels allow */
                    snprintf(fl2, sizeof fl2, "Frontier on %.58s", lab);
                    if (lv2 > -1) lv2 = -1;
                    if (lv2 < -35) lv2 = -35;      /* 2026-12-21: never closer than level -35 (eye 34 over a body top near -67): a ball seen from closer than about 60 units above it was NOT drawn (black field, photos of the Moon at levels -84..-55), the owner called it a see-through effect; at -35 and above the Moon disc shows. Unverified exactly where it starts. */
                    if (lv2 < -200) lv2 = -200;
                    if (!flt[0] || strstr(fl2, flt) || strstr(lab, flt)) {
                        snprintf(jl[nj], sizeof jl[nj], "%s", fl2);
                        jx[nj] = cx + (int)fdx;
                        jy[nj] = cy + (int)fdy;
                        jv[nj] = lv2; jgnd[nj] = up + 93.0;
                        if (anch[0] && anchored_id(anch, id)) { double te[3]; tilted_eye((double)cx, (double)cy, (double)rr, (double)(cx + (int)fdx), (double)(cy + (int)fdy), hcen, fsc, te); jabs[nj] = 1; jeye[nj][0] = te[0]; jeye[nj][1] = te[1]; jeye[nj][2] = te[2]; }   /* an ANCHORED copy is tilted: its eye is computed from the engine rule (tilted_eye) */   /* 93 = zoff + 1: the lift of every page shape on the globe pages (the Moon top at the frontier measured 25.5 = -67.5 + 93) */
                        nj++;
                    }
                }
            }
            if (jf) {
                fclose(jf);
            }
        }
        nb += nj;
        if (!fcoord && !hide) {
            char gp[1100]; FILE *gf; snprintf(gp, sizeof gp, "%s/state/game_buttons.txt", book); gf = fopen(gp, "r");
            while (gf && ng < 12 && fgets(ln, sizeof ln, gf)) {
                char lab[72]; int x, y;
                if (strncmp(ln, "BTN | ", 6) || sscanf(ln + 6, "%71[^|] | %d | %d", lab, &x, &y) != 3) continue;
                { size_t L = strlen(lab); while (L && lab[L - 1] == ' ') lab[--L] = 0; }
                if (!lab[0] || strpbrk(lab, "'\"\\$`;&|") || x < 0 || y < 0 || x > 2000 || y > 2000) continue;
                if (flt[0]) { char low[72]; int k; for (k = 0; lab[k] && k < 71; k++) low[k] = (lab[k] >= 'A' && lab[k] <= 'Z') ? lab[k] + 32 : lab[k]; low[k] = 0; if (!strstr(low, flt)) continue; }
                snprintf(gl[ng], sizeof gl[ng], "%s", lab); gx[ng] = x; gy[ng] = y; ng++;
            }
            if (gf) fclose(gf);
        }
        fprintf(f, "stamp_on=1\nstamp_search=1\nn_stamp=%d\n", 4 + nb + np + (fcoord ? 1 : 0) + ng);
        fprintf(f, "stamp_0_label=North\nstamp_0_act='%s' step '%s' '%s' n\n", op, etopo, ledger);
        fprintf(f, "stamp_1_label=East\nstamp_1_act='%s' step '%s' '%s' e\n", op, etopo, ledger);
        fprintf(f, "stamp_2_label=South\nstamp_2_act='%s' step '%s' '%s' s\n", op, etopo, ledger);
        fprintf(f, "stamp_3_label=West\nstamp_3_act='%s' step '%s' '%s' w\n", op, etopo, ledger);
        fputs(sbuf, f);
        fprintf(f, "stamp_%d_label=Jump-to list: %s\nstamp_%d_act='%s/@.apps/earth-moth/ops/+x/bank_places_op.+x' '%s' 'toggle'\n", 4 + nbtn, hide ? "show" : "hide", 4 + nbtn, g_house, book);
        for (i = 0; i < nj; i++) {
            if (jabs[i]) { fprintf(f, "stamp_%d_label=> %s\nstamp_%d_act='%s' goto_eye_abs %d %d '%s' '%.4f' '%.4f' '%.4f'\n", 5 + nbtn + i, jl[i], 5 + nbtn + i, op, jx[i], jy[i], edit, jeye[i][0], jeye[i][1], jeye[i][2]); } else if (jgnd[i] > 0) { fprintf(f, "stamp_%d_label=> %s\nstamp_%d_act='%s' goto_eye_abs %d %d '%s' '%.4f' '%.4f' '%.4f'\n", 5 + nbtn + i, jl[i], 5 + nbtn + i, op, jx[i], jy[i], edit, jx[i] + 0.6, jgnd[i] + 0.0109, jy[i] + 0.6);   /* 2026-12-21: eye level on the baked frontier: centre + 0.6 cells, ground + 10.9 cells x frontier_scale 0.0010 (roof 7.5 + human 3.4); matched on the Moon, Mars, Venus */ } else if (jv[i] != 0) {
                fprintf(f, "stamp_%d_label=> %s\nstamp_%d_act='%s' goto_cell %d %d '%s' '%d'\n", 5 + nbtn + i, jl[i], 5 + nbtn + i, op, jx[i], jy[i], edit, jv[i]);
            } else {
                fprintf(f, "stamp_%d_label=> %s\nstamp_%d_act='%s' goto_cell %d %d '%s'\n", 5 + nbtn + i, jl[i], 5 + nbtn + i, op, jx[i], jy[i], edit);
            }
        }
        if (fcoord) {
            fprintf(f, "stamp_%d_label=> %.2f, %.2f\n", 4 + nb + np, flat, flon);
            fprintf(f, "stamp_%d_act='%s' goto '%s' '%s' %.4f %.4f '%s/earth-moth-pchq/pieces/system/maps/earth-moth/planet alpha/walker.txt' '%s'\n", 4 + nb + np, op, etopo, ledger, flat, flon, book, edit);
        }
        for (i = 0; i < np; i++) {
            fprintf(f, "stamp_%d_label=> %s\n", 4 + nb + i, nm[i]);
            fprintf(f, "stamp_%d_act='%s' goto '%s' '%s' %s %s '%s/earth-moth-pchq/pieces/system/maps/earth-moth/planet alpha/walker.txt' '%s'\n", 4 + nb + i, op, etopo, ledger, la[i], lo[i], book, edit);
        }
        for (i = 0; i < ng; i++) {
            int base = 4 + nb + np + (fcoord ? 1 : 0) + i;
            fprintf(f, "stamp_%d_label=> %s\n", base, gl[i]);
            { char gid[40] = "none"; sscanf(gl[i], "%*s %39s", gid); fprintf(f, "stamp_%d_act='%s' goto_cell %d %d '%s'; '%s' target '%s' %s\n", base, op, gx[i], gy[i], edit, op, g_house, gid); }
        }
        state_done: ;
    }
    fclose(f);
    put_if_changed(path, mb, ml);
    free(mb);
}

static void bars(const char *house, const char *book, const char *edit, const char *mode) {
    /* 2026-12-21 (owner: the sidebar is specific per board window, rmmc-0000 must never get a second left panel): this driver no longer writes the shared first-window sides.txt at all (the ui_mode_op call below put the earth-moth layout, stamp bank on, into the file the rmmc windows read). Each window gets its bars from its own sides.txt and the page layout hook. */
    (void)house; (void)book; (void)edit; (void)mode; return;
    char sides[1100], elay[1100], blay[1100], uiop[1100];
    snprintf(sides, sizeof sides, "%s/board/state/sides.txt", edit);
    snprintf(elay, sizeof elay, "%s/layouts.pdl", edit);
    snprintf(blay, sizeof blay, "%s/layouts.pdl", book);
    snprintf(uiop, sizeof uiop, "%s/&.widgits/_shared-lib/ops/+x/ui_mode_op.+x", house);
    /* 2026-12-21: no pal_side call here any more. It had no window context, so it wrote the SHARED first-window sides.txt (stamp bank on) and every rmmc window on that file showed a stamp bank beside its pets bar (the second left panel). The earth-moth layout row (layout.pdl LAYOUT left stamps) sets the bank per window on its page change. */
    if (access(uiop, X_OK) != 0 || access(elay, R_OK) != 0) return;
    if (access(blay, R_OK) == 0) {
        char *av[] = { uiop, sides, "--bars", blay, "--bars", elay, "--no-settings", (char *)mode, NULL };
        run_op(av);
    } else {
        char *av[] = { uiop, sides, "--bars", elay, "--no-settings", (char *)mode, NULL };
        run_op(av);
    }
}

static char hb_was[8] = "0";
static void hotbar_read(const char *edit) {
    char hb[1100], ln[16];
    FILE *hf;
    snprintf(hb, sizeof hb, "%s/state/flag_hb.txt", edit);
    hf = fopen(hb, "r");
    hb_was[0] = '0'; hb_was[1] = 0;
    if (!hf) return;
    if (fgets(ln, sizeof ln, hf) && ln[0] == '1') { hb_was[0] = '1'; hb_was[1] = 0; }
    fclose(hf);
}
static void hotbar(const char *edit, const char *v) {
    char hb[1100];
    FILE *hf;
    snprintf(hb, sizeof hb, "%s/state/flag_hb.txt", edit);
    hf = fopen(hb, "w");
    if (!hf) return;
    fprintf(hf, "%s\n", v);
    fclose(hf);
}

static int desk(const char *op, const char *etopo, const char *mine, const char *ledger, const char *dir) {
    char *av[] = { (char *)op, "desk", (char *)etopo, (char *)mine, (char *)ledger, (char *)dir, NULL };
    return run_op(av);
}

int main(int argc, char **argv) {
    char op[1100], sw[1100], feed[1100], ledger[1100], deskdir[1100], act[1100], lk[1100];
    char etopo[1100], mine[1100];
    const char *house, *book, *edit;
    int lf;
    long cursor = 0;
    struct sigaction sa;
    struct stat st;
    if (argc < 4) { fprintf(stderr, "usage: earth_moth_driver <house> <book> <editor>\n"); return 2; }
    house = argv[1]; book = argv[2]; edit = argv[3]; snprintf(g_house, sizeof g_house, "%s", house); snprintf(g_book, sizeof g_book, "%s", book);
    snprintf(op, sizeof op, "%s/ops/+x/earth_moth_op.+x", book);
    snprintf(etopo, sizeof etopo, "%s/../../../#.NNEST_ASSETS/rta-sources/earth-moth/ETOPO5.DAT", house);
    if (access(etopo, R_OK) != 0) snprintf(etopo, sizeof etopo, "%s/&.hq-apps/plus-phone/deps/etopo5/ETOPO5.DAT", house);      /* D168: the file is not in git; a fresh install gets it as the etopo5 dep of the approved-apps store (data-only package, tree hash verified) */
    snprintf(mine, sizeof mine, "%s/../../../#.NNEST_ASSETS/mineclonia/mods", house);
    snprintf(sw, sizeof sw, "%s/state/world/switches.txt", edit);
    snprintf(feed, sizeof feed, "%s/state/game_ui.txt", edit);
    snprintf(ledger, sizeof ledger, "%s/state/ledger.txt", book);
    snprintf(deskdir, sizeof deskdir, "%s/earth-moth-pchq/pieces/system/maps/earth-moth/earth", book);
    snprintf(act, sizeof act, "%s/state/games/earth-moth/action.txt", edit);
    snprintf(lk, sizeof lk, "%s/state/games/earth-moth/driver.lock", edit);
    {
        char d[1100];
        snprintf(d, sizeof d, "%s/state", edit); mkdir(d, 0755);
        snprintf(d, sizeof d, "%s/state/games", edit); mkdir(d, 0755);
        snprintf(d, sizeof d, "%s/state/games/earth-moth", edit); mkdir(d, 0755);
        snprintf(d, sizeof d, "%s/state", book); mkdir(d, 0755);
    }
    lf = open(lk, O_RDWR | O_CREAT, 0644);
    if (lf < 0) { fprintf(stderr, "earth_moth_driver: cannot open lock\n"); return 1; }
    if (flock(lf, LOCK_EX | LOCK_NB)) { fprintf(stderr, "earth_moth_driver: already running\n"); return 0; }
    memset(&sa, 0, sizeof sa); sa.sa_handler = on_term;
    sigaction(SIGTERM, &sa, NULL); sigaction(SIGINT, &sa, NULL);
    cursor = stat(act, &st) ? 0 : (long)st.st_size;
    { char fp[1100]; FILE *ff; snprintf(fp, sizeof fp, "%s/state/place_filter.txt", book); ff = fopen(fp, "a"); if (ff) { fputc('\n', ff); fclose(ff); } }   /* a new play session starts with every place shown (an empty line is the newest filter) */
    bars(house, book, edit, "play");
    hotbar_read(edit);
    hotbar(edit, "0");
    stamps(edit, book, 1, op, etopo, ledger);
    publish(feed, 1, op, etopo, ledger);
    {
        const char *ow = getenv("GAME_OWNER_PID");
        long owner = ow ? atol(ow) : 0;
        long led_m = 0;
        if (!stat(ledger, &st)) led_m = (long)st.st_size;
        while (!stop_) {
            if (owner > 1 && kill((pid_t)owner, 0) != 0 && errno == ESRCH) break;
            if (!stat(act, &st) && (long)st.st_size > cursor && running(sw)) {
                FILE *f = fopen(act, "r");
                if (f) {
                    char ln[128];
                    if (fseek(f, cursor, SEEK_SET) == 0) while (fgets(ln, sizeof ln, f)) {
                        char *e = strpbrk(ln, "\r\n");
                        char *av[6];
                        if (e) *e = 0;
                        if (ln[0] == 'n' || ln[0] == 'e' || ln[0] == 's' || ln[0] == 'w') {
                            av[0] = op; av[1] = "step"; av[2] = etopo; av[3] = ledger; av[4] = ln; av[5] = NULL;
                            run_op(av);
                        }
                    }
                    cursor = ftell(f);
                    fclose(f);
                }
                if (cursor > 65536 && truncate(act, 0) == 0) cursor = 0;
            } else if (!stat(act, &st) && (long)st.st_size < cursor) cursor = 0;
            if (!stat(ledger, &st) && (long)st.st_size != led_m) {
                led_m = (long)st.st_size;
                desk(op, etopo, mine, ledger, deskdir);
            }
            publish(feed, 1, op, etopo, ledger);
            stamps(edit, book, 1, op, etopo, ledger); publish(feed, 1, op, etopo, ledger);
            usleep(250000);
        }
    }
    bars(house, book, edit, "edit");
    hotbar(edit, hb_was);
    stamps(edit, book, 0, op, etopo, ledger);
    publish(feed, 0, op, etopo, ledger);
    return 0;
}
