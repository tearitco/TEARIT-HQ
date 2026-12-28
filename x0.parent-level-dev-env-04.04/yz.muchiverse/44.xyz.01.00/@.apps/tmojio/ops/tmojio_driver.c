/* tmojio_driver - the game side of PLAY for the Tmojio book in rpg-edit-hq (2026-12-27), the same shape as deskopoly_driver.
 *   tmojio_driver <house_root> <book_dir> <editor_dir>
 * Started by the editor's Play (GAME | driver row of game.pdl); one instance (flock). It decides NO rule: every fact comes from <book>/ops/+x/tmojio.+x (fork/exec, one ledger folder
 * <editor>/state/games/tmojio/game). It publishes the generic game feed <editor>/state/game_ui.txt (gm_on, gm_title, gm_nt + gmt_i_text, gm_nb + gmb_i_label / gmb_i_act) that the editor window draws
 * as a popup; each button runs tmojio_ctl, which appends one command line to action.txt that this driver reads. After every change it rewrites the page's events.txt (a PROJECTION: `tmojio desk`) and
 * nudges the board to redraw (key 126 to the session's interact_relay.txt, the house redraw nudge).
 * Commands: new next up down left right boop snack end. The buddy (orange) plays one step every 700 ms (`tmojio ai`) while it is its turn and the editor's switch running=1 (Player > Play).
 * The ACTIVE Tmoji (white base) is a window preference, never a fact. Cost: idle = a stat() and a 250 ms nap; a step costs one fork. Files: game_ui.txt (rewritten), games/tmojio/action.txt (reset past 64 KiB).
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -Wno-misleading-indentation -O2 -o tmojio_driver tmojio_driver.c */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <time.h>
#include <dirent.h>
#include <signal.h>
#include <errno.h>
#include <sys/stat.h>
#include <sys/file.h>
#include <sys/wait.h>
#define P 1024
static char HOUSE[480], BOOK[480], EDIT[480], ENG[P], CTL[P], GDIR[800], GAME[P], FEED[P], ACT[P], SW[P], DESK[P], UIF[P];
static volatile int stop_ = 0;
typedef struct { int team, x, y, h, nap, idx; char role[12]; } UU;
static UU us[16]; static int nu_, turn_ = 0, act_ = 0, round_ = 0, over_ = 0, have_ = 0, winner_ = -1, active_ = -1;
static int poss_unit_ = -1;   /* the Tmoji the window possesses (a rig: token, read from the window xelector), -1 = nobody */
static void close_menus(void); static void take_all(int n);   /* the in-canvas menu (below) */
static char msg[160] = "Press New game to play the buddy";
static long ai_t = 0; static int dirty = 1;
static long now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000L + t.tv_nsec / 1000000L; }
static int running(void) { FILE *f = fopen(SW, "r"); if (!f) return 0; char ln[80]; int r = 0; while (fgets(ln, sizeof ln, f)) if (!strncmp(ln, "running=", 8)) r = atoi(ln + 8); fclose(f); return r; }
static int kv_get(const char *path, const char *key, char *out, size_t cap) { FILE *f = fopen(path, "r"); if (!f) return 0; char ln[P]; size_t kl = strlen(key); int ok = 0; while (fgets(ln, sizeof ln, f)) if (!strncmp(ln, key, kl) && ln[kl] == '=') { snprintf(out, cap, "%s", ln + kl + 1); char *e = strpbrk(out, "\r\n"); if (e) *e = 0; ok = 1; } fclose(f); return ok; }
/* run the engine with args (verb first); stdout+stderr into out; returns the exit code. A 10 s alarm ends a hung child. */
static int eng(char *out, size_t cap, int na, const char **a) {
    int fd[2]; if (pipe(fd)) return -1; if (out) out[0] = 0; pid_t pid = fork(); if (pid < 0) return -1;
    if (pid == 0) { alarm(10); close(fd[0]); dup2(fd[1], 1); dup2(fd[1], 2); close(fd[1]); const char *av[16]; int k = 0; av[k++] = ENG; av[k++] = BOOK; av[k++] = GAME; for (int i = 0; i < na && k < 15; i++) av[k++] = a[i]; av[k] = NULL; execv(ENG, (char *const *)av); _exit(127); }
    close(fd[1]); size_t n = 0; char c[512]; ssize_t r; while ((r = read(fd[0], c, sizeof c)) > 0) if (out && n + (size_t)r < cap) { memcpy(out + n, c, (size_t)r); n += (size_t)r; out[n] = 0; }
    close(fd[0]); int st = 0; waitpid(pid, &st, 0); return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}
static int eng1(char *out, size_t cap, const char *v, const char *a1, const char *a2, const char *a3) { const char *a[4]; int n = 0; a[n++] = v; if (a1) a[n++] = a1; if (a2) a[n++] = a2; if (a3) a[n++] = a3; return eng(out, cap, n, a); }
static void load_state(void) {
    static char out[4096]; int rc = eng1(out, sizeof out, "state", NULL, NULL, NULL); have_ = 0; nu_ = 0; if (rc != 0 || !strncmp(out, "NOGAME", 6)) return;
    for (char *p = out; *p; ) { char *e = strchr(p, '\n'); if (e) *e = 0;
        if (!strncmp(p, "STATE", 5)) { char w[16] = "none", t[16] = "blue"; sscanf(strstr(p, "round="), "round=%d", &round_); char *q = strstr(p, "turn="); if (q) sscanf(q, "turn=%15[a-z]", t); q = strstr(p, "actions="); if (q) sscanf(q, "actions=%d", &act_); q = strstr(p, "winner="); if (q) sscanf(q, "winner=%15[a-z]", w);
            turn_ = !strcmp(t, "orange"); winner_ = !strcmp(w, "none") ? -1 : !strcmp(w, "orange"); over_ = winner_ >= 0; have_ = 1; }
        else if (!strncmp(p, "U |", 3) && nu_ < 16) { int id; char tm[12], ro[12]; UU *u = &us[nu_]; if (sscanf(p, "U | %d | %11[a-z] | %d | %d | %d | %d | %11[a-z] | %d", &id, tm, &u->x, &u->y, &u->h, &u->nap, ro, &u->idx) == 8) { u->team = !strcmp(tm, "orange"); snprintf(u->role, sizeof u->role, "%s", ro); nu_++; } }
        if (!e) break; p = e + 1; }
    if (active_ < 0 || active_ >= nu_ || us[active_].team != 0 || us[active_].nap) { active_ = -1; for (int i = 0; i < nu_; i++) if (us[i].team == 0 && !us[i].nap) { active_ = i; break; } }
}
/* The windows that SHOW this book: the base window when its world map is tmojio, and every extra window (instances/<id>/ with a live board_window.pid) whose world map is tmojio. Each one's board session gets the redraw nudge (126). */
static int base_is_mine(void) { char wp[P + 64], v[96] = ""; snprintf(wp, sizeof wp, "%s/rpg-edit-hq-pchq/pieces/world_01/state.txt", EDIT); return kv_get(wp, "map_id", v, sizeof v) && !strcmp(v, "tmojio"); }
static void nudge_ui(const char *ui) { char ses[P] = "", rl[P + 64]; if (!kv_get(ui, "bv_session", ses, sizeof ses) || !ses[0]) return; snprintf(rl, sizeof rl, "%s/pieces/apps/player_app/interact_relay.txt", ses); FILE *r = fopen(rl, "a"); if (r) { fputs("126\n", r); fclose(r); } }
static void nudge(void) {
    if (base_is_mine()) nudge_ui(UIF);
    char idir[P + 16]; snprintf(idir, sizeof idir, "%s/instances", EDIT); DIR *dd = opendir(idir); if (!dd) return; struct dirent *de;
    while ((de = readdir(dd))) { if (de->d_name[0] == '.') continue; char pp[P + 400], v[96] = ""; snprintf(pp, sizeof pp, "%s/%s/pieces/system/board_window.pid", idir, de->d_name);
        char pb[32] = ""; FILE *f = fopen(pp, "r"); if (!f) continue; if (fgets(pb, sizeof pb, f)) { long w = atol(pb); fclose(f); if (w <= 1 || kill((pid_t)w, 0) != 0) continue; } else { fclose(f); continue; }
        snprintf(pp, sizeof pp, "%s/%s/pieces/world_01/state.txt", idir, de->d_name); if (!kv_get(pp, "map_id", v, sizeof v) || strcmp(v, "tmojio")) continue;
        snprintf(pp, sizeof pp, "%s/%s/board/state/ui.txt", idir, de->d_name); nudge_ui(pp); }
    closedir(dd);
}
static void sync_xel(void);   /* the cursor follows the possessed Tmoji (the 3D engine does this each frame, and it is idle in the flat view) */
static void project(void) { char id[16]; snprintf(id, sizeof id, "%d", active_); const char *a[3] = { "desk", DESK, id }; static char o[256]; eng(o, sizeof o, 3, a); sync_xel(); nudge(); }
static void hearts(char *b, size_t cap, const UU *u) { if (u->nap) snprintf(b, cap, "zZ"); else { size_t i = 0; for (; i < (size_t)u->h && i + 1 < cap; i++) b[i] = '*'; b[i] = 0; } }
/* FEED PER BOOK (the same rule as earth_moth_driver, 2026-12-21): the window's projector reads state/feeds/tmojio/game_ui.txt. The SHARED state/game_ui.txt belongs to the base window's book: this driver writes it ONLY when
 * that base window shows tmojio, so it can never blank another game's feed (found live 2026-12-27: Play ran this driver next to the owner's earth-moth driver). */
static void put_file(const char *path, const char *buf) { char tmp[P + 8]; snprintf(tmp, sizeof tmp, "%s.tmp", path); FILE *f = fopen(tmp, "w"); if (!f) return; fputs(buf, f); fclose(f); rename(tmp, path); }
static void put_feed(const char *buf) {
    char d[P + 32], p[P + 64]; snprintf(d, sizeof d, "%s/state/feeds", EDIT); mkdir(d, 0755); snprintf(d, sizeof d, "%s/state/feeds/tmojio", EDIT); mkdir(d, 0755);
    snprintf(p, sizeof p, "%s/game_ui.txt", d); put_file(p, buf); if (base_is_mine()) put_file(FEED, buf);
}
static char OUT[20000]; static int nt_, nb_;
/* the right sidebar lines (gml_*, the chat gives way while the game is on) and the bottom button strip (gmbar_*): the shape earth_moth_driver and the civ feed use */
static void add_text(const char *s) { char b[300]; snprintf(b, sizeof b, "gml_%d_text=%s\ngml_%d_cls=\n", nt_, s[0] ? s : " ", nt_); nt_++; strncat(OUT, b, sizeof OUT - strlen(OUT) - 1); }
static void add_btn(const char *label, const char *cmd) { char b[P * 3]; snprintf(b, sizeof b, "gmbar_%d_label=%s\ngmbar_%d_act='%s' %s '%s'\n", nb_, label, nb_, CTL, cmd, GDIR); nb_++; strncat(OUT, b, sizeof OUT - strlen(OUT) - 1); }
/* The strip title is the "who am I driving" line (the HUD text of rmmc and Doom, here in the game feed because the flat view draws no engine HUD). */
static void title(char *t, size_t cap) {
    if (!have_) { snprintf(t, cap, "Tmojio: press New game to begin"); return; }
    if (over_) { snprintf(t, cap, "%s Press New game to play again", winner_ == 0 ? "You win!" : "The buddy won."); return; }
    if (poss_unit_ >= 0 && poss_unit_ < nu_ && us[poss_unit_].team == 0) { char h[16]; hearts(h, sizeof h, &us[poss_unit_]); snprintf(t, cap, "You are driving: %s %s  |  arrows hop, B boop, G snack, Space end turn, ] [ switch, 1-4 pick", us[poss_unit_].role, h); return; }
    snprintf(t, cap, "Nobody yet: press ] or 1-4 to take a Tmoji (the cursor is the square on the map)");
}
static void publish(void) {
    OUT[0] = 0; nt_ = nb_ = 0; strncat(OUT, "gm_on=1\n", sizeof OUT - 1); { char gp[40]; snprintf(gp, sizeof gp, "gm_pid=%ld\n", (long)getpid()); strncat(OUT, gp, sizeof OUT - strlen(OUT) - 1); }
    strncat(OUT, "gm_pop=\ngmbar_on=1\n", sizeof OUT - strlen(OUT) - 1); { char tt[400]; title(tt, sizeof tt); strncat(OUT, "gmbar_title=", sizeof OUT - strlen(OUT) - 1); strncat(OUT, tt, sizeof OUT - strlen(OUT) - 1); } strncat(OUT, "\ngm_chat_title=TMOJIO\nside_pal=\nside_left=\nn_chat=0\nchat_is_hai=\nchat_is_edit=\nchat_is_net=\nn_party=0\nnick_line=Tmojio\nstat_line=blue = you, orange = buddy\nstat_line2=boop, hop, nap: nobody leaves\n", sizeof OUT - strlen(OUT) - 1);
    char b[200], h[16];
    add_text(msg);
    if (!have_) { add_text("Two teams of four Tmojis. Put the other team to sleep!"); add_btn("New game", "new"); }
    else {
        snprintf(b, sizeof b, "Round %d  %s  %s", round_, over_ ? (winner_ == 0 ? "YOU WIN!" : "The buddy wins") : (turn_ == 0 ? "your turn" : "buddy's turn"), over_ ? "" : (turn_ == 0 ? "" : "..."));
        add_text(b); if (!over_) { snprintf(b, sizeof b, "Actions left: %d", act_); add_text(b); }
        add_text("YOU (blue)"); for (int i = 0; i < nu_; i++) if (us[i].team == 0) { hearts(h, sizeof h, &us[i]); snprintf(b, sizeof b, "%s%s %s", i == active_ ? "> " : "  ", us[i].role, h); add_text(b); }
        add_text("BUDDY (orange)"); for (int i = 0; i < nu_; i++) if (us[i].team == 1) { hearts(h, sizeof h, &us[i]); snprintf(b, sizeof b, "  %s %s", us[i].role, h); add_text(b); }
        if (!over_ && turn_ == 0 && running()) { add_btn("Next Tmoji", "next"); add_btn("Hop up", "up"); add_btn("Hop down", "down"); add_btn("Hop left", "left"); add_btn("Hop right", "right"); add_btn("Boop!", "boop"); add_btn("Snack", "snack"); add_btn("End turn", "end"); }
        else if (!running() && !over_) add_text("Stopped: press Player > Play");
        add_btn("New game", "new"); }
    char c[96]; snprintf(c, sizeof c, "gm_nl=%d\ngmbar_n=%d\n", nt_, nb_); strncat(OUT, c, sizeof OUT - strlen(OUT) - 1);
    put_feed(OUT); dirty = 0;
}
static const char *CAP(const char *r) { static char b[160]; snprintf(b, sizeof b, "%s", r); if (b[0] >= 'a' && b[0] <= 'z') b[0] = (char)(b[0] - 32); return b; }
static void after(void) {   /* refresh, auto-end a spent turn, project, redraw */
    load_state();
    if (have_ && !over_ && turn_ == 0 && act_ <= 0) { static char o[300]; eng1(o, sizeof o, "end", NULL, NULL, NULL); load_state(); snprintf(msg, sizeof msg, "Out of actions: the buddy plays"); }
    if (have_ && !over_ && turn_ == 1) ai_t = now_ms() + 700;
    if (over_) snprintf(msg, sizeof msg, winner_ == 0 ? "You put the buddy's Tmojis to sleep. You win!" : "The buddy won this time. Try again!");
    if (have_) project(); dirty = 1;
}
static void run_verb(const char *v, const char *a1, const char *a2, const char *a3) { static char o[1024]; int rc = eng1(o, sizeof o, v, a1, a2, a3); if (rc == 3) { char *r = strstr(o, "REFUSED | "); snprintf(msg, sizeof msg, "%s", r ? CAP(r + 10) : "Not allowed"); char *e = strpbrk(msg, "\r\n"); if (e) *e = 0; } else if (rc != 0) snprintf(msg, sizeof msg, "Something went wrong (%d)", rc); else msg[0] = 0; after(); }
static void hop_dir(int dx, int dy) {
    if (active_ < 0) { snprintf(msg, sizeof msg, "Pick a Tmoji with Next Tmoji"); dirty = 1; return; } UU *u = &us[active_]; char id[16], xs[16], ys[16], o[512]; snprintf(id, sizeof id, "%d", active_);
    for (int d = 2; d >= 1; d--) { snprintf(xs, sizeof xs, "%d", u->x + dx * d); snprintf(ys, sizeof ys, "%d", u->y + dy * d); int rc = eng1(o, sizeof o, "hop", id, xs, ys); if (rc == 0) { msg[0] = 0; after(); return; } if (d == 1) { char *r = strstr(o, "REFUSED | "); snprintf(msg, sizeof msg, "%s", r ? CAP(r + 10) : "Not allowed"); char *e = strpbrk(msg, "\r\n"); if (e) *e = 0; after(); } }
}
static void handle(const char *c) {
    close_menus();   /* any command closes this driver's in-canvas menu */
    if (!strcmp(c, "new")) { char lg[P + 24], keep[P + 24]; snprintf(lg, sizeof lg, "%s/ledger.txt", GAME); snprintf(keep, sizeof keep, "%s/last_ledger.txt", GDIR); mkdir(GAME, 0755); rename(lg, keep); char sd[16]; snprintf(sd, sizeof sd, "%ld", (long)(time(NULL) % 100000)); active_ = -1; run_verb("new", sd, NULL, NULL); snprintf(msg, sizeof msg, "New game! Pick a Tmoji, then hop and boop"); dirty = 1; return; }
    if (!have_) { snprintf(msg, sizeof msg, "Press New game first"); dirty = 1; return; }
    if (!running()) { snprintf(msg, sizeof msg, "Stopped: press Player > Play"); dirty = 1; return; }
    if (over_) { snprintf(msg, sizeof msg, "The game is over: New game?"); dirty = 1; return; }
    if (turn_ != 0) { snprintf(msg, sizeof msg, "Wait for the buddy"); dirty = 1; return; }
    if (!strcmp(c, "next")) { int s = active_ < 0 ? 0 : active_ + 1; for (int k = 0; k < nu_; k++) { int i = (s + k) % nu_; if (us[i].team == 0 && !us[i].nap) { active_ = i; break; } } msg[0] = 0; project(); dirty = 1; }
    else if (!strcmp(c, "up")) hop_dir(0, -1); else if (!strcmp(c, "down")) hop_dir(0, 1); else if (!strcmp(c, "left")) hop_dir(-1, 0); else if (!strcmp(c, "right")) hop_dir(1, 0);
    else if (!strcmp(c, "boop")) { if (active_ < 0) { snprintf(msg, sizeof msg, "Pick a Tmoji first"); dirty = 1; return; } int best = -1; for (int i = 0; i < nu_; i++) if (us[i].team == 1 && !us[i].nap && abs(us[i].x - us[active_].x) + abs(us[i].y - us[active_].y) == 1 && (best < 0 || us[i].h < us[best].h)) best = i;
        if (best < 0) { snprintf(msg, sizeof msg, "Nobody is next to you: hop closer"); dirty = 1; return; } char a[16], t[16]; snprintf(a, sizeof a, "%d", active_); snprintf(t, sizeof t, "%d", best); run_verb("boop", a, t, NULL); }
    else if (!strcmp(c, "snack")) { char a[16]; snprintf(a, sizeof a, "%d", active_); run_verb("snack", a, NULL, NULL); }
    else if (!strcmp(c, "end")) run_verb("end", NULL, NULL, NULL);
    else if (!strncmp(c, "take_", 5)) { int n = atoi(c + 5); if (n >= 0 && n < nu_ && us[n].team == 0 && !us[n].nap) { take_all(n); msg[0] = 0; project(); } else snprintf(msg, sizeof msg, "That Tmoji is napping"); dirty = 1; }
    else if (!strncmp(c, "snack_", 6)) { int n = atoi(c + 6); if (n >= 0 && n < nu_ && us[n].team == 0) { char a[16]; take_all(n); snprintf(a, sizeof a, "%d", n); run_verb("snack", a, NULL, NULL); } }
    else if (!strncmp(c, "boop_", 5)) { int n = atoi(c + 5); if (active_ < 0) { snprintf(msg, sizeof msg, "Take a Tmoji first"); dirty = 1; } else { char a[16], t[16]; snprintf(a, sizeof a, "%d", active_); snprintf(t, sizeof t, "%d", n); run_verb("boop", a, t, NULL); } }
    else if (!strncmp(c, "hopto_", 6)) { int x = 0, y = 0; if (active_ < 0 || sscanf(c + 6, "%d_%d", &x, &y) != 2) { snprintf(msg, sizeof msg, "Take a Tmoji first"); dirty = 1; } else { char a[16], xs[16], ys[16]; snprintf(a, sizeof a, "%d", active_); snprintf(xs, sizeof xs, "%d", x); snprintf(ys, sizeof ys, "%d", y); run_verb("hop", a, xs, ys); } }
    else { snprintf(msg, sizeof msg, "unknown command"); dirty = 1; }
}
/* KEYBOARD (2026-12-28, owner: "no controls yet? kbd or mouse?"): each window's engine writes the last key it received to <session>/pieces/display/last_key.txt (key=, count=; the same file the HUD key line shows). The driver reads ONLY that file, per window that shows this book (no possession, no shared relay, no cross-talk with another game). New count = one key: arrows hop, 1-4 pick a blue Tmoji, B boop, G snack, N next, Space end turn. A key is a request to handle(), which refuses what the rules refuse. */
#define Q 2400
static char kui[8][Q]; static int nkui; static long kui_t; static struct { char ses[P]; long cnt; } kw[8]; static int nkw;
static void kui_refresh(void) {
    nkui = 0; if (base_is_mine()) snprintf(kui[nkui++], Q, "%s", UIF);
    char idir[P + 16]; snprintf(idir, sizeof idir, "%s/instances", EDIT); DIR *dd = opendir(idir); if (!dd) return; struct dirent *de;
    while ((de = readdir(dd)) && nkui < 8) { char pp[Q], v[96] = ""; if (de->d_name[0] == '.') continue; snprintf(pp, sizeof pp, "%s/%.200s/pieces/world_01/state.txt", idir, de->d_name); if (!kv_get(pp, "map_id", v, sizeof v) || strcmp(v, "tmojio")) continue; snprintf(kui[nkui++], Q, "%s/%.200s/board/state/ui.txt", idir, de->d_name); }
    closedir(dd);
}
/* POSSESSION (2026-12-28, owner: use the house xelector and possession): a Tmoji is a rig: token (rig:<team>_<role>_<id>, written by `tmojio desk`). The window's own xelector state (<window>/pieces/xelector_01/state.txt, a cursor preference, never game state) names who the player controls: `]` and `[` and Enter on a Tmoji are the ENGINE's, this driver only READS possessed_id. Digits 1-4 take a blue Tmoji the way `]` does (the same four keys possess_cycle writes). Arrows hop only whoever is possessed, like rmmc. */
static void xel_path(const char *ui, char *out, size_t cap) { const char *m = strstr(ui, "/instances/"); if (m) { const char *e = strstr(m, "/board/state/ui.txt"); snprintf(out, cap, "%.*s/pieces/xelector_01/state.txt", e ? (int)(e - ui) : 0, ui); } else snprintf(out, cap, "%s/rpg-edit-hq-pchq/pieces/xelector_01/state.txt", EDIT); }
static int poss_read(const char *ui) { char xp[Q], v[96] = ""; xel_path(ui, xp, sizeof xp); if (!kv_get(xp, "possessed_id", v, sizeof v) || strncmp(v, "rig:", 4)) return -1; char *us_ = strrchr(v, '_'); if (!us_) return -1; int n = atoi(us_ + 1); return (n >= 0 && n < nu_) ? n : -1; }
static void kv_put(const char *path, const char *key, const char *val) { static char b[4096], o[4200]; size_t n = 0; FILE *f = fopen(path, "r"); if (f) { n = fread(b, 1, sizeof b - 1, f); fclose(f); } b[n] = 0; o[0] = 0; int done = 0; size_t kl = strlen(key);
    for (char *l = strtok(b, "\n"); l; l = strtok(NULL, "\n")) { char t[300]; if (!strncmp(l, key, kl) && l[kl] == '=') { snprintf(t, sizeof t, "%s=%s\n", key, val); done = 1; } else snprintf(t, sizeof t, "%.280s\n", l); strncat(o, t, sizeof o - strlen(o) - 1); }
    if (!done) { char t[300]; snprintf(t, sizeof t, "%s=%s\n", key, val); strncat(o, t, sizeof o - strlen(o) - 1); } put_file(path, o); }
static void possess_write(const char *ui, int n) { char xp[Q], id[64], c[16]; xel_path(ui, xp, sizeof xp); snprintf(id, sizeof id, "rig:%s_%s_%d", us[n].team ? "orange" : "blue", us[n].role, n);
    kv_put(xp, "possessed_id", id); kv_put(xp, "last_possessed_id", id); snprintf(c, sizeof c, "%d", us[n].x); kv_put(xp, "pos_x", c); snprintf(c, sizeof c, "%d", us[n].y); kv_put(xp, "pos_y", c); poss_unit_ = n; }
static void take(const char *ui, int n) { if (n < 0 || n >= nu_ || us[n].team != 0) return; if (us[n].nap) { snprintf(msg, sizeof msg, "That Tmoji is napping"); dirty = 1; return; } possess_write(ui, n); active_ = n; msg[0] = 0; project(); dirty = 1; }
static void key_one(const char *ui) {
    char ses[P] = "", kp[P + 64], k[16] = "", c[24] = ""; if (!kv_get(ui, "bv_session", ses, sizeof ses) || !ses[0]) return;
    if (have_) { int pu = poss_read(ui); if (pu != poss_unit_) { poss_unit_ = pu; if (pu >= 0) { if (us[pu].team == 0 && !us[pu].nap) { active_ = pu; msg[0] = 0; project(); } else { snprintf(msg, sizeof msg, us[pu].team ? "That one is the buddy's: press ] for a blue Tmoji" : "That Tmoji is napping"); } } dirty = 1; } }
    snprintf(kp, sizeof kp, "%s/pieces/display/last_key.txt", ses); if (!kv_get(kp, "count", c, sizeof c) || !kv_get(kp, "key", k, sizeof k)) return;
    long cnt = atol(c), key = atol(k); int i; for (i = 0; i < nkw; i++) if (!strcmp(kw[i].ses, ses)) break;
    if (i == nkw) { if (nkw >= 8) return; snprintf(kw[i].ses, sizeof kw[i].ses, "%s", ses); kw[i].cnt = cnt; nkw++; return; }   /* first sight of a window: remember its count, act on nothing */
    if (cnt == kw[i].cnt) return; kw[i].cnt = cnt;
    if (!have_ || over_ || turn_ != 0 || !running()) return;
    if (key >= '1' && key <= '4') { take(ui, (int)key - '1'); return; }
    if (key == 'n' || key == 'N' || key == 9) { int s = active_ < 0 ? 0 : active_ + 1; for (int j = 0; j < nu_; j++) { int u2 = (s + j) % nu_; if (us[u2].team == 0 && !us[u2].nap) { take(ui, u2); break; } } return; }
    int arrow = key >= 1000 && key <= 1003;
    if (arrow && (poss_unit_ < 0 || us[poss_unit_].team != 0)) { snprintf(msg, sizeof msg, "Take a Tmoji first: ] or 1-4 (arrows move the cursor until then)"); dirty = 1; return; }
    const char *cmd = key == 1000 ? "left" : key == 1001 ? "right" : key == 1002 ? "up" : key == 1003 ? "down" : (key == 'b' || key == 'B') ? "boop" : (key == 'g' || key == 'G') ? "snack" : key == 32 ? "end" : NULL;
    if (cmd) handle(cmd);
}
static void sync_xel(void) { for (int i = 0; i < nkui; i++) { int n = poss_read(kui[i]); if (n >= 0 && n < nu_) { char xp[Q], c[16]; xel_path(kui[i], xp, sizeof xp); snprintf(c, sizeof c, "%d", us[n].x); kv_put(xp, "pos_x", c); snprintf(c, sizeof c, "%d", us[n].y); kv_put(xp, "pos_y", c); } } }
/* IN-CANVAS CONTEXT MENU + CLICK (2026-12-28, owner: a left click highlights the entity, a right click opens the board's own in-canvas menu, thin, on the right, clear of the strip). The house standard is the board layout's `ctx` row (canvas-overlay-at, fed by <window>/board/state/ctx_menu.chtpm and ctx.txt: ctx_visible, ctx_x, ctx_y in canvas pixels, clamped inside the canvas); pc_entity_ctx.sh fills it for pieces from pick.txt. For Tmojis the game driver fills it itself with game verbs (a Tmoji is a row, not an event package, so the house EVENTS verb has nothing to open yet). The click arrives as pieces/display/pick.txt (written by the flat 2D painter: sel_x, sel_y, id, button, click stamp). ctx.txt carries `tmojio=1` so only this driver's menus are closed by it. */
static void root_of(const char *ui, char *out, size_t cap) { const char *m = strstr(ui, "/instances/"); if (m) { const char *e = strstr(m, "/board/state/ui.txt"); snprintf(out, cap, "%.*s", e ? (int)(e - ui) : 0, ui); } else snprintf(out, cap, "%s/rpg-edit-hq-pchq", EDIT); }
static void state_of(const char *ui, char *out, size_t cap) { const char *e = strrchr(ui, '/'); snprintf(out, cap, "%.*s", e ? (int)(e - ui) : 0, ui); }
static void ctx_close_one(const char *ui) { char sd[Q], p[Q + 20], v[16] = ""; state_of(ui, sd, sizeof sd); snprintf(p, sizeof p, "%s/ctx.txt", sd); if (kv_get(p, "tmojio", v, sizeof v)) put_file(p, "ctx_visible=0\n"); }
static void close_menus(void) { for (int i = 0; i < nkui; i++) ctx_close_one(kui[i]); }
static void menu_item(char *o, size_t cap, const char *label, const char *cmd) { char b[P * 3]; snprintf(b, sizeof b, "  <item class=\"tm-row theme-2\" label=\"%s\" action=\"'%s' %s '%s'\"/>\n", label, CTL, cmd, GDIR); strncat(o, b, cap - strlen(o) - 1); }
static int unit_of(const char *id) { if (strncmp(id, "rig:", 4)) return -1; const char *u2 = strrchr(id, '_'); int n = u2 ? atoi(u2 + 1) : -1; return (n >= 0 && n < nu_) ? n : -1; }
static void open_menu(const char *ui, int bx, int by, const char *id) {
    static char m[4000]; char t[160], c[64], h[16], sd[Q], p[Q + 40], p2[Q + 48]; m[0] = 0; int n = unit_of(id);
    strncat(m, "<window class=\"entity-menu\"><page name=\"main\">\n", sizeof m - strlen(m) - 1);
    if (n >= 0) { hearts(h, sizeof h, &us[n]); snprintf(t, sizeof t, "  <text label=\" \"/>\n  <text class=\"ov-line\" label=\"%s %s %s\"/>\n", us[n].role, h, us[n].team ? "(buddy)" : "(blue)"); strncat(m, t, sizeof m - strlen(m) - 1);
        if (us[n].team == 0) { snprintf(c, sizeof c, "take_%d", n); menu_item(m, sizeof m, "Take it", c); snprintf(c, sizeof c, "snack_%d", n); menu_item(m, sizeof m, "Snack", c); }
        else { snprintf(c, sizeof c, "boop_%d", n); menu_item(m, sizeof m, "Boop it", c); } }
    else { snprintf(t, sizeof t, "  <text label=\" \"/>\n  <text class=\"ov-line\" label=\"square %d,%d\"/>\n", bx, by); strncat(m, t, sizeof m - strlen(m) - 1); snprintf(c, sizeof c, "hopto_%d_%d", bx, by); menu_item(m, sizeof m, "Hop here", c); }
    strncat(m, "</page></window>\n", sizeof m - strlen(m) - 1);
    state_of(ui, sd, sizeof sd); snprintf(p, sizeof p, "%s/ctx_menu.chtpm", sd); put_file(p, m); snprintf(p2, sizeof p2, "%s/ctx.txt", sd); put_file(p2, "ctx_visible=1\nctx_x=2000\nctx_y=8\ntmojio=1\n");
}
static struct { char ui[Q]; long click; char cc[64]; } pw[8]; static int npw;
/* A click on the board (owner 2026-12-28: "left click should hop or boop too"): LEFT on a blue Tmoji takes it (the engine's frame), LEFT on an enemy boops it with the active Tmoji, LEFT on a square hops the active Tmoji there; the rules refuse what is illegal and the strip says why. RIGHT opens the in-canvas menu. The driver also nudges the painter when the shared renderer publishes a new canvas click, so a click is answered without waiting for another redraw. */
static void pick_one(const char *ui) {
    char rt[Q], pp[Q + 40], c[32] = "", b[8] = "", id[96] = "", x[16] = "", y[16] = "", ses[P] = "", cp[P + 64], cc[64] = ""; root_of(ui, rt, sizeof rt); snprintf(pp, sizeof pp, "%s/pieces/display/pick.txt", rt);
    int i; for (i = 0; i < npw; i++) if (!strcmp(pw[i].ui, ui)) break;
    if (kv_get(ui, "bv_session", ses, sizeof ses) && ses[0]) { snprintf(cp, sizeof cp, "%s/pieces/display/canvas_click.txt", ses); FILE *f = fopen(cp, "r"); if (f) { if (!fgets(cc, sizeof cc, f)) cc[0] = 0; fclose(f); } }
    if (!kv_get(pp, "click", c, sizeof c)) c[0] = 0; long ck = atol(c);
    if (i == npw) { if (npw >= 8) return; snprintf(pw[i].ui, sizeof pw[i].ui, "%.2300s", ui); pw[i].click = ck; snprintf(pw[i].cc, sizeof pw[i].cc, "%s", cc); npw++; return; }   /* first sight: remember, act on nothing */
    if (cc[0] && strcmp(cc, pw[i].cc)) { snprintf(pw[i].cc, sizeof pw[i].cc, "%s", cc); nudge_ui(ui); }
    if (ck == pw[i].click) return; pw[i].click = ck;
    kv_get(pp, "button", b, sizeof b); kv_get(pp, "id", id, sizeof id); kv_get(pp, "sel_x", x, sizeof x); kv_get(pp, "sel_y", y, sizeof y);
    if (!have_) return; int btn = atoi(b), bx = atoi(x), by = atoi(y), n = unit_of(id);
    if (btn == 3) { open_menu(ui, bx, by, id); return; }
    close_menus(); if (over_ || turn_ != 0 || !running()) return;
    if (n >= 0 && us[n].team == 0) { take(ui, n); return; }
    char cmd[48]; if (n >= 0) snprintf(cmd, sizeof cmd, "boop_%d", n); else snprintf(cmd, sizeof cmd, "hopto_%d_%d", bx, by);
    handle(cmd);
}
static void take_all(int n) { for (int i = 0; i < nkui; i++) possess_write(kui[i], n); active_ = n; }
static void poll_keys(void) { long t = now_ms(); if (t - kui_t > 2000) { kui_t = t; kui_refresh(); } for (int i = 0; i < nkui; i++) { key_one(kui[i]); pick_one(kui[i]); } }
static volatile int sig_ = 0;
static void on_term(int s) { sig_ = s; stop_ = 1; }
int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "usage: tmojio_driver <house_root> <book_dir> <editor_dir>\n"); return 2; }
    snprintf(HOUSE, sizeof HOUSE, "%s", argv[1]); snprintf(BOOK, sizeof BOOK, "%s", argv[2]); snprintf(EDIT, sizeof EDIT, "%s", argv[3]);
    snprintf(ENG, sizeof ENG, "%s/ops/+x/tmojio.+x", BOOK); snprintf(CTL, sizeof CTL, "%s/ops/+x/tmojio_ctl.+x", BOOK); snprintf(GDIR, sizeof GDIR, "%s/state/games/tmojio", EDIT); snprintf(GAME, sizeof GAME, "%s/game", GDIR);
    snprintf(FEED, sizeof FEED, "%s/state/game_ui.txt", EDIT); snprintf(ACT, sizeof ACT, "%s/action.txt", GDIR); snprintf(SW, sizeof SW, "%s/state/world/switches.txt", EDIT); snprintf(UIF, sizeof UIF, "%s/board/state/ui.txt", EDIT);
    snprintf(DESK, sizeof DESK, "%s/tmojio-pchq/pieces/system/maps/tmojio/meadow7/events.txt", BOOK);
    char d[P]; snprintf(d, sizeof d, "%s/state/games", EDIT); mkdir(d, 0755); mkdir(GDIR, 0755); mkdir(GAME, 0755);
    long owner = 0; { const char *ow = getenv("GAME_OWNER_PID"); owner = ow ? atol(ow) : 0; }
    char lk[P]; snprintf(lk, sizeof lk, "%s/driver.lock", GDIR); int lf = open(lk, O_RDWR | O_CREAT, 0644); if (lf < 0) { fprintf(stderr, "tmojio_driver: cannot open %s\n", lk); return 1; }
    if (flock(lf, LOCK_EX | LOCK_NB)) { fprintf(stderr, "tmojio_driver: already running\n"); return 0; }
    struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_handler = on_term; sigaction(SIGTERM, &sa, NULL); sigaction(SIGINT, &sa, NULL); sigaction(SIGHUP, &sa, NULL);
    if (access(ENG, X_OK) || access(CTL, X_OK)) { fprintf(stderr, "tmojio_driver: build the engine and the ctl first (%s)\n", ENG); return 1; }
    struct stat s; long cursor = stat(ACT, &s) ? 0 : (long)s.st_size; load_state(); if (have_) { snprintf(msg, sizeof msg, "A game was in progress"); project(); } publish();
    while (!stop_) {
        if (owner > 0 ? (kill((pid_t)owner, 0) != 0 && errno == ESRCH) : getppid() == 1) break;
        if (!stat(ACT, &s) && s.st_size > cursor) { FILE *f = fopen(ACT, "r"); if (f) { fseek(f, cursor, SEEK_SET); char ln[64]; while (fgets(ln, sizeof ln, f)) { char *e = strpbrk(ln, "\r\n"); if (e) *e = 0; if (ln[0]) handle(ln); } cursor = ftell(f); fclose(f); if (cursor > 65536 && truncate(ACT, 0) == 0) cursor = 0; } }
        else if (!stat(ACT, &s) && s.st_size < cursor) cursor = 0;
        static int was_run = -1; int run = running(); if (run != was_run) { was_run = run; dirty = 1; }
        if (have_ && run && !over_ && turn_ == 1 && now_ms() >= ai_t) { static char o[512]; eng1(o, sizeof o, "ai", NULL, NULL, NULL); ai_t = now_ms() + 700; load_state(); if (!over_ && turn_ == 0) snprintf(msg, sizeof msg, "Your turn: pick a Tmoji, hop and boop"); else if (!over_) snprintf(msg, sizeof msg, "The buddy is playing..."); after(); }
        if (have_ && running()) poll_keys();
        if (dirty) publish();
        usleep(run && have_ && !over_ ? 100000 : 250000);
    }
    { char lg[P + 16]; snprintf(lg, sizeof lg, "%s/driver.log", GDIR); FILE *lf2 = fopen(lg, "a"); if (lf2) { fprintf(lf2, "%ld exit pid=%ld signal=%d owner=%ld ppid=%ld\n", (long)time(NULL), (long)getpid(), (int)sig_, owner, (long)getppid()); fclose(lf2); } }   /* why the driver ended (found 2026-12-27: it was restarted every 30 s) */
    put_feed("gm_on=\n");
    (void)HOUSE; return 0;
}
