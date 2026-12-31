/* tmojio_driver - the game side of PLAY for the Tmojio book in rpg-edit-hq (2026-12-27), the same shape as deskopoly_driver.
 *   tmojio_driver <house_root> <book_dir> <editor_dir>
 * Started by the editor's Play (GAME | driver row of game.pdl); one instance (flock). It decides NO rule: every fact comes from <book>/ops/+x/tmojio.+x (fork/exec, one ledger folder
 * <editor>/state/games/tmojio/game). It publishes the generic game feed <editor>/state/game_ui.txt (gm_on, gm_title, gm_nt + gmt_i_text, gm_nb + gmb_i_label / gmb_i_act) that the editor window draws
 * as a popup; each button runs tmojio_ctl, which appends one command line to action.txt that this driver reads. After every change it rewrites the page's events.txt (a PROJECTION: `tmojio desk`) and
 * nudges the board to redraw (key 126 to the session's interact_relay.txt, the house redraw nudge).
 * Commands: new next up down left right boop snack end. The buddy (orange) plays one step every 700 ms (`tmojio ai`) while it is its turn and the editor's switch running=1 (Player > Play).
 * VOICE ORDERS (off until voice_on): new rows of the listener's heard file go to tmojio_say_op, and the command it prints goes to the same handle() the buttons use.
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
#include <ctype.h>
#include <errno.h>
#include <sys/stat.h>
#include <sys/file.h>
#include <sys/wait.h>
#define P 1024
static char HOUSE[480], BOOK[480], EDIT[480], ENG[P], CTL[P], GDIR[800], GAME[P], FEED[P], ACT[P], SW[P], DESK[P], UIF[P];
static char PAGEID[64] = "tactics", SHEET_B[40] = "Monster", SHEET_O[40] = "Monster";   /* the page being played and the two teams' character sheets (see page_paths) */
static volatile int stop_ = 0;
typedef struct { int team, x, y, h, nap, idx; char role[12]; int lv, xp; } UU;   /* lv 0 = a match without levels */
static UU us[16]; static int nu_, turn_ = 0, act_ = 0, round_ = 0, over_ = 0, have_ = 0, winner_ = -1, active_ = -1;
static int lv_xp_ = 0, lv_max_ = 0;   /* this match's points per level and top level (the STATE row), 0 = no levels */
static int poss_unit_ = -1;   /* the Tmoji the window possesses (a rig: token, read from the window xelector), -1 = nobody */
static void close_menus(void); static void take_all(int n); static void take(const char *ui, int n);   /* the in-canvas menu (below) */
static void sel_step(int dx, int dy);
static int sel_x = -1, sel_y = -1;   /* Move: the green selector the arrows walk; Enter hops there (owner 2026-12-28: "I want to move the selector, click enter and then the monster moves") */
static int look_ = -1;   /* mode 3: the buddy's Tmoji whose reach is shown, to look at only (owner 2026-12-28: "it's showing the move arrows on the wrong entity, I clicked a different entity") */
static int drawn_ = 0;   /* the mode whose squares are on screen now (set by hilite_refresh): mode_ 0 with drawn_ set = squares left behind */
static int mode_ = 0; static char cur_ui[2400]; static int hl_n, hl_x[64], hl_y[64], hl_t[64];   /* tactics: 0 none, 1 Move (green squares), 2 Skill Boop (red foes); cur_ui = the window that last acted; hl_* = the squares the RULES say are legal now */
static void hilite_refresh(void); static void open_cmd_menu(const char *ui, int n); static void open_sub_menu(int which);
static void cancel_range(void); static void range_log(const char *what, const char *arg); static int esc_pressed(const char *ses);
static char msg[160] = "Press New game to play the buddy";
static long ai_t = 0; static int dirty = 1;
static int auto_ = 0; static long hold_;   /* auto_ = the game plays your team (the STATE row, from a SEAT ledger row); hold_ = the player just did something, auto play waits until then */
#define HOLD_MS 6000
#define AUTO_STEP_MS 1500   /* slower than the buddy (700): your own team moving is something you watch and may want to interrupt */
static int voice_ = 0, no_ = 0;   /* voice_ = listening to the room (voice_orders.txt); no_ = the last handle() was refused, so a heard order stops there */
static char HEARD[P], VOICE[P], SAY[P], WORDS[P]; static long vpos, vsize; static int vcut;   /* heard file: bytes used, size last seen, vcut = drop the rest of a half-written row */
static void handle(const char *c);
static char shout_[96];   /* the last advantage boop, "SPLOOSH! Your splash booped buddy's flame": its own line, so the buddy's next step does not wipe it. Cleared by your next action. */
static char heard_[200];   /* the last spoken order and what came of it: stays by the voice button until the next one (msg is overwritten by the game) */
static long now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000L + t.tv_nsec / 1000000L; }
/* no running= line = running: the editor reads it so (petslike_core flag_on("running",1), "Player: playing"), and a house that never pressed Play or Stop has none. Reading it as stopped made New game look dead (2026-12-30). Stop writes running=0. */
static int running(void) { FILE *f = fopen(SW, "r"); if (!f) return 1; char ln[80]; int r = 1; while (fgets(ln, sizeof ln, f)) if (!strncmp(ln, "running=", 8)) r = atoi(ln + 8); fclose(f); return r; }
static int kv_get(const char *path, const char *key, char *out, size_t cap) { FILE *f = fopen(path, "r"); if (!f) return 0; char ln[P]; size_t kl = strlen(key); int ok = 0; while (fgets(ln, sizeof ln, f)) if (!strncmp(ln, key, kl) && ln[kl] == '=') { snprintf(out, cap, "%s", ln + kl + 1); char *e = strpbrk(out, "\r\n"); if (e) *e = 0; ok = 1; } fclose(f); return ok; }
/* run the engine with args (verb first); stdout+stderr into out; returns the exit code. A 10 s alarm ends a hung child. */
static int eng(char *out, size_t cap, int na, const char **a) {
    int fd[2]; if (pipe(fd)) return -1; if (out) out[0] = 0; pid_t pid = fork(); if (pid < 0) return -1;
    if (pid == 0) { alarm(10); close(fd[0]); dup2(fd[1], 1); dup2(fd[1], 2); close(fd[1]); const char *av[16]; int k = 0; av[k++] = ENG; av[k++] = "--page"; av[k++] = PAGEID; av[k++] = BOOK; av[k++] = GAME; for (int i = 0; i < na && k < 15; i++) av[k++] = a[i]; av[k] = NULL; execv(ENG, (char *const *)av); _exit(127); }
    close(fd[1]); size_t n = 0; char c[512]; ssize_t r; while ((r = read(fd[0], c, sizeof c)) > 0) if (out && n + (size_t)r < cap) { memcpy(out + n, c, (size_t)r); n += (size_t)r; out[n] = 0; }
    close(fd[0]); int st = 0; waitpid(pid, &st, 0); return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}
static int eng1(char *out, size_t cap, const char *v, const char *a1, const char *a2, const char *a3) { const char *a[4]; int n = 0; a[n++] = v; if (a1) a[n++] = a1; if (a2) a[n++] = a2; if (a3) a[n++] = a3; return eng(out, cap, n, a); }
static void load_state(void) {
    static char out[4096]; int rc = eng1(out, sizeof out, "state", NULL, NULL, NULL); have_ = 0; nu_ = 0; auto_ = 0; if (rc != 0 || !strncmp(out, "NOGAME", 6)) return;
    for (char *p = out; *p; ) { char *e = strchr(p, '\n'); if (e) *e = 0;
        if (!strncmp(p, "STATE", 5)) { char w[16] = "none", t[16] = "blue"; sscanf(strstr(p, "round="), "round=%d", &round_); char *q = strstr(p, "turn="); if (q) sscanf(q, "turn=%15[a-z]", t); q = strstr(p, "actions="); if (q) sscanf(q, "actions=%d", &act_); q = strstr(p, "winner="); if (q) sscanf(q, "winner=%15[a-z]", w);
            q = strstr(p, "level_xp="); lv_xp_ = q ? atoi(q + 9) : 0; q = strstr(p, "level_max="); lv_max_ = q ? atoi(q + 10) : 0;
            auto_ = strstr(p, "| auto=1") != NULL; turn_ = !strcmp(t, "orange"); winner_ = !strcmp(w, "none") ? -1 : !strcmp(w, "orange"); over_ = winner_ >= 0; have_ = 1; }
        else if (!strncmp(p, "U |", 3) && nu_ < 16) { int id; char tm[12], ro[12]; UU *u = &us[nu_]; u->lv = u->xp = 0; if (sscanf(p, "U | %d | %11[a-z] | %d | %d | %d | %d | %11[a-z] | %d | %d | %d", &id, tm, &u->x, &u->y, &u->h, &u->nap, ro, &u->idx, &u->lv, &u->xp) >= 8) { u->team = !strcmp(tm, "orange"); snprintf(u->role, sizeof u->role, "%s", ro); nu_++; } }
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
static void project(void) { char id[16]; snprintf(id, sizeof id, "%d", active_); const char *a[3] = { "desk", DESK, id }; static char o[256]; eng(o, sizeof o, 3, a); hilite_refresh(); sync_xel(); nudge(); }
static void hearts(char *b, size_t cap, const UU *u) { if (u->nap) snprintf(b, cap, "zZ"); else { size_t i = 0; for (; i < (size_t)u->h && i + 1 < cap; i++) b[i] = '*'; b[i] = 0; } }
/* a team row is ONE side bar row (SAY_COLS): more than 3 hearts are written as a count, "*x9" */
static void row_hearts(char *b, size_t cap, const UU *u) { if (!u->nap && u->h > 3) snprintf(b, cap, "*x%d", u->h); else hearts(b, cap, u); }
static char OUT[20000]; static int nt_, nb_;
/* FEED PER BOOK (the same rule as earth_moth_driver, 2026-12-21): the window's projector reads state/feeds/tmojio/game_ui.txt. The SHARED state/game_ui.txt belongs to the base window's book: this driver writes it ONLY when
 * that base window shows tmojio, so it can never blank another game's feed (found live 2026-12-27: Play ran this driver next to the owner's earth-moth driver). */
static void put_file(const char *path, const char *buf) { char tmp[P + 8]; snprintf(tmp, sizeof tmp, "%s.tmp", path); FILE *f = fopen(tmp, "w"); if (!f) return; fputs(buf, f); fclose(f); rename(tmp, path); }
/* the SHARED file is also the fallback for every book that has no feed of its own (the projector's feed_sync), so the turn box rows (tb_*) never go there: only the Tmojio feed has them, so only a Tmojio board draws the box (JB 2026-12-28: it showed on all boards). */
static void put_shared(const char *buf) { static char s[sizeof OUT]; size_t n = 0; for (const char *l = buf; *l; ) { const char *e = strchr(l, '\n'); size_t k = e ? (size_t)(e - l) + 1 : strlen(l); if (strncmp(l, "tb_", 3) && n + k < sizeof s) { memcpy(s + n, l, k); n += k; } l += k; } s[n] = 0; put_file(FEED, s); }
static void put_feed(const char *buf) {
    char d[P + 32], p[P + 64]; snprintf(d, sizeof d, "%s/state/feeds", EDIT); mkdir(d, 0755); snprintf(d, sizeof d, "%s/state/feeds/tmojio", EDIT); mkdir(d, 0755);
    snprintf(p, sizeof p, "%s/game_ui.txt", d); put_file(p, buf); if (base_is_mine()) put_shared(buf);
}
/* the right sidebar lines (gml_*, the chat gives way while the game is on) and the bottom button strip (gmbar_*): the shape earth_moth_driver and the civ feed use */
static void add_text(const char *s) { char b[300]; snprintf(b, sizeof b, "gml_%d_text=%s\ngml_%d_cls=\n", nt_, s[0] ? s : " ", nt_); nt_++; strncat(OUT, b, sizeof OUT - strlen(OUT) - 1); }
/* A SENTENCE goes on as many rows as it needs, SAY_COLS characters each, split at spaces. The board's side bar gives every text row ONE row of height, so a line the renderer wrapped by itself was painted over by the Voice button: "buddy's leaf" showed as glyph tops (JB 2026-12-28). 20 is what a photo showed fitting in the 160 px bar (side_style.pdl pin_width): 22 and 23 wrapped. Team rows are kept short enough to stay whole ("> helper *** Lv3 top" = 20). */
#define SAY_COLS 20
static void add_say(const char *s) {
    while (*s) {
        size_t i = 0, cut = 0; int cols = 0;
        for (; s[i]; i++) { if (((unsigned char)s[i] & 0xC0) != 0x80 && ++cols > SAY_COLS) break; if (s[i] == ' ') cut = i; }   /* UTF-8: count characters, never cut inside one */
        if (!s[i]) { add_text(s); return; }
        if (s[i] == ' ' || !cut) cut = i;
        char row[160]; snprintf(row, sizeof row, "%.*s", (int)cut, s); add_text(row);
        for (s += cut; *s == ' '; s++) {}
    }
}
static void add_btn(const char *label, const char *cmd) { char b[P * 3]; snprintf(b, sizeof b, "gmbar_%d_label=%s\ngmbar_%d_act='%s' %s '%s'\n", nb_, label, nb_, CTL, cmd, GDIR); nb_++; strncat(OUT, b, sizeof OUT - strlen(OUT) - 1); }
static const char *CAP(const char *r);
/* THE GAZETTE (2026-12-28): when the match is over, tmojio_gazette_op turns its ledger into a few headlines (words in gazette.pdl). Asked once per finished match; a missing op or rows file = no paper. */
static char gz_[1600]; static int gz_done_;
static void gazette_read(void) {
    char op[P], rows[P], led[P + 24], r1[P], r2[P + 160], rn[16]; snprintf(op, sizeof op, "%s/ops/+x/tmojio_gazette_op.+x", BOOK); snprintf(rows, sizeof rows, "%s/gazette.pdl", BOOK); snprintf(led, sizeof led, "%s/ledger.txt", GAME);
    snprintf(r1, sizeof r1, "%s/rules.pdl", BOOK); snprintf(r2, sizeof r2, "%s/tmojio-pchq/pieces/system/maps/tmojio/%s/rules.pdl", BOOK, PAGEID); snprintf(rn, sizeof rn, "%d", round_);
    gz_[0] = 0; gz_done_ = 1; int fd[2]; if (access(op, X_OK) || pipe(fd)) return; pid_t pid = fork(); if (pid < 0) { close(fd[0]); close(fd[1]); return; }
    if (pid == 0) { alarm(5); close(fd[0]); dup2(fd[1], 1); close(fd[1]); execl(op, op, rows, led, winner_ == 1 ? "orange" : "blue", rn, r1, r2, (char *)NULL); _exit(127); }
    close(fd[1]); size_t n = 0; ssize_t r; while (n + 1 < sizeof gz_ && (r = read(fd[0], gz_ + n, sizeof gz_ - 1 - n)) > 0) n += (size_t)r; gz_[n] = 0; close(fd[0]); int st = 0; waitpid(pid, &st, 0); if (!WIFEXITED(st) || WEXITSTATUS(st)) gz_[0] = 0;
}
static void gazette_add(void) {   /* "HEAD | headline | small print" rows go on the side bar, wrapped like any sentence */
    if (!gz_[0]) return; add_text("THE TMOJIO GAZETTE");
    static char c[sizeof gz_]; snprintf(c, sizeof c, "%s", gz_);
    for (char *l = c, *e; *l; l = e + 1) { e = strchr(l, '\n'); if (e) *e = 0; if (!strncmp(l, "HEAD | ", 7)) { char *h = l + 7, *sm = strstr(h, " | "); if (sm) { *sm = 0; add_say(h); add_say(sm + 3); } } if (!e) break; }
}
/* Whose monster: "Your flame" / "Buddy's leaf" (start = 1), "your flame" / "buddy's leaf" inside a sentence. Two results can be used in one message. */
static const char *who(int n, int start) { static char b[2][32]; static int k; k ^= 1; snprintf(b[k], sizeof b[k], "%s %s", us[n].team ? (start ? "Buddy's" : "buddy's") : (start ? "Your" : "your"), us[n].role); return b[k]; }
/* The strip title is the "who am I driving" line (the HUD text of rmmc and Doom, here in the game feed because the flat view draws no engine HUD). */
static void title(char *t, size_t cap) {
    if (!have_) { snprintf(t, cap, "Tmojio: press New game to begin"); return; }
    if (over_) { snprintf(t, cap, "%s Press New game to play again", winner_ == 0 ? "You win!" : "The buddy won."); return; }
    if (mode_ == 3 && look_ >= 0 && look_ < nu_) { snprintf(t, cap, "The buddy's %s can go to the orange squares", us[look_].role); return; }
    if (strstr(msg, "is the buddy's: you")) { snprintf(t, cap, "That one is the buddy's: look only. Yours are blue"); return; }   /* titles: 58 characters at most (the strip's box) */
    if (mode_ == 1) { snprintf(t, cap, "Move: arrows, then Enter. Or click yellow. Esc: back"); return; }
    if (mode_ == 2) { snprintf(t, cap, "SKILL BOOP: click a red Tmoji (right-click cancels)"); return; }
    if (poss_unit_ >= 0 && poss_unit_ < nu_ && us[poss_unit_].team == 0) { char h[16]; hearts(h, sizeof h, &us[poss_unit_]); snprintf(t, cap, "%s %s: arrows and Enter move. Right-click: menu", who(poss_unit_, 1), h); return; }
    snprintf(t, cap, "Pick with 1-4 or right-click. Then arrows and Enter");
}
/* CLOCK (2026-12-28; the rule and the derivation are in tmojio.c, the model is chim_clock_op's): the driver only ASKS the engine `clock` once a second while a game is live (never per tick: one short-lived child a second, the same cost as a 1 Hz wakeup; house CPU pitfalls 24-26), shows the two banks in the sidebar, pauses the clock when the game is stopped and resumes it when it plays again, and appends the FLAG row when the side to move is out of time. */
static long long ck_b = -1, ck_o = -1; static int ck_md = 0, ck_pd = 0; static long ck_next;
static int waiting_ = 0;   /* the clock waits for the player: set when it becomes their turn, cleared by their first input */
static void fmt_ck(char *b, size_t cap, long long ms) { if (ms < 0) { snprintf(b, cap, "--:--"); return; } long long s = (ms + 999) / 1000; if (s > 5999) s = 5999; snprintf(b, cap, "%d:%02d", (int)(s / 60), (int)(s % 60)); }   /* shown up to 99:59 */
static void clock_poll(void) {
    static char o[400]; const char *a[1] = { "clock" }; eng(o, sizeof o, 1, a); long long b = -1, ob = -1; int p = 0, md = 0; char *s;
    if ((s = strstr(o, "mode="))) md = atoi(s + 5); if ((s = strstr(o, "blue_ms="))) b = atoll(s + 8); if ((s = strstr(o, "orange_ms="))) ob = atoll(s + 10); if ((s = strstr(o, "paused="))) p = atoi(s + 7);
    long long sb = b < 0 ? -1 : (b + 999) / 1000, so = ob < 0 ? -1 : (ob + 999) / 1000, cb = ck_b < 0 ? -1 : (ck_b + 999) / 1000, co = ck_o < 0 ? -1 : (ck_o + 999) / 1000;
    if (sb != cb || so != co || p != ck_pd || md != ck_md) dirty = 1; ck_b = b; ck_o = ob; ck_pd = p; ck_md = md;
    long long cur = turn_ == 0 ? b : ob; if (md && !p && !over_ && cur == 0) { static char fo[256]; const char *fa[1] = { "flag" }; eng(fo, sizeof fo, 1, fa); load_state(); snprintf(msg, sizeof msg, turn_ == 0 ? "Out of time! The buddy wins" : "The buddy ran out of time: you win!"); project(); dirty = 1; }
}
static int menu_open(void);
/* paused = the game is stopped, or it is the player's turn and they have not touched it yet or a Tmoji menu is open. The engine's own paused= is read first, so it is never asked to pause or resume twice in a row. */
static void clock_sync(void) {
    if (!have_ || over_) return; clock_poll(); if (!ck_md || over_) return;
    int want = !running() || (turn_ == 0 && (waiting_ || menu_open())); if (want == ck_pd) return;
    static char o[200]; const char *a[1] = { want ? "pause" : "resume" }; eng(o, sizeof o, 1, a); clock_poll(); dirty = 1;
}
static void wait_for_player(void) { waiting_ = have_ && !over_ && turn_ == 0 && !auto_; clock_sync(); dirty = 1; }
/* a real input (click, key, button): resume BEFORE it is handled, the engine refuses END on a paused clock */
static void wake(void) { hold_ = now_ms() + HOLD_MS; if (!have_ || over_ || turn_ != 0 || !running() || (!waiting_ && !ck_pd)) return; waiting_ = 0; clock_sync(); dirty = 1; }
static const char *lv_tag(const UU *u) { static char b[24]; b[0] = 0; if (u->lv > 0) snprintf(b, sizeof b, " Lv%d", u->lv); return b; }
static int tb_small;   /* the turn box is minimized: a window preference, lasts as long as the driver */
static void publish(void) {
    OUT[0] = 0; nt_ = nb_ = 0; strncat(OUT, "gm_on=1\n", sizeof OUT - 1); { char gp[40]; snprintf(gp, sizeof gp, "gm_pid=%ld\n", (long)getpid()); strncat(OUT, gp, sizeof OUT - strlen(OUT) - 1); }
    strncat(OUT, (!have_ || over_) ? "gm_pop=\ngmbar_on=1\ngmbar_side=ov-right\n" : "gm_pop=\ngmbar_on=\ngmbar_side=ov-right\n", sizeof OUT - strlen(OUT) - 1);   /* no strip while a game runs (owner 2026-12-28: a distraction, and it hid two enemies): the menu of a Tmoji has every command, the strip is there only to start a new game */   /* the strip sits at the right edge (owner 2026-12-28: it covered the board): ov-left or empty (centre) is one word here */ { char tt[400]; title(tt, sizeof tt); strncat(OUT, "gmbar_title=", sizeof OUT - strlen(OUT) - 1); strncat(OUT, tt, sizeof OUT - strlen(OUT) - 1); } strncat(OUT, "\ngm_chat_title=TMOJIO\nside_pal=\nside_left=\nn_chat=0\nchat_is_hai=\nchat_is_edit=\nchat_is_net=\nn_party=0\nnick_line=Tmojio\nstat_line=blue = you, orange = buddy\nstat_line2=boop, hop, nap: nobody leaves\n", sizeof OUT - strlen(OUT) - 1);
    char b[200], h[16];
    add_text(voice_ ? "Voice orders: on" : "Voice orders: off");
    { char vb[P * 2 + 200]; snprintf(vb, sizeof vb, "vo_label=♨ Voice: %s\nvo_act='%s' %s '%s'\n", voice_ ? "ON" : "off", CTL, voice_ ? "voice_off" : "voice_on", GDIR); strncat(OUT, vb, sizeof OUT - strlen(OUT) - 1); snprintf(vb, sizeof vb, "vo_heard=%s\n", !voice_ ? "" : heard_[0] ? heard_ : "Say: slime, go down two"); strncat(OUT, vb, sizeof OUT - strlen(OUT) - 1); }   /* the button in the top bar and in the chat (owner 2026-12-28) */
    /* THE TURN BOX (2026-12-28, owner: a chess clock and the turn): tb_* rows drawn inside the board canvas, top left (row turn-box, the context menu's overlay kind), minimized = tb_turn only; all empty (hidden) with no game or a stopped one. "<" marks the clock that is running now. */
    if (have_ && running()) {
        { char mb[P * 2 + 100]; snprintf(mb, sizeof mb, "tb_min_act='%s' tb_min '%s'\n", CTL, GDIR); strncat(OUT, mb, sizeof OUT - strlen(OUT) - 1); }
        char t1[16] = "", t2[16] = "", tb[400], al[40] = "", you[80] = "", bud[64] = ""; if (!over_) snprintf(al, sizeof al, "Actions left: %d", act_);
        if (ck_md && ck_b >= 0 && ck_o >= 0) { fmt_ck(t1, sizeof t1, ck_b); fmt_ck(t2, sizeof t2, ck_o); snprintf(you, sizeof you, "YOU    %s%s%s", t1, !over_ && !ck_pd && turn_ == 0 ? " <" : "", !over_ && waiting_ && turn_ == 0 ? " (waiting)" : ck_pd ? " (paused)" : ""); snprintf(bud, sizeof bud, "BUDDY  %s%s", t2, !over_ && !ck_pd && turn_ == 1 ? " <" : ""); }
        if (tb_small) you[0] = bud[0] = al[0] = 0;
        snprintf(tb, sizeof tb, "tb_turn=%s  Round %d\ntb_you=%s\ntb_buddy=%s\ntb_acts=%s\n", over_ ? (winner_ == 0 ? "YOU WIN!" : "THE BUDDY WON") : (turn_ == 0 ? (auto_ ? "AUTO PLAY" : "YOUR TURN") : "BUDDY'S TURN"), round_, you, bud, al); strncat(OUT, tb, sizeof OUT - strlen(OUT) - 1);
    }
    if (!have_) { add_say("Two teams of four Tmojis. Put the other team to sleep!"); add_btn("New game", "new"); }
    else {
        add_text("YOU (blue)"); for (int i = 0; i < nu_; i++) if (us[i].team == 0) { row_hearts(h, sizeof h, &us[i]); char pr[32] = ""; if (us[i].lv > 0 && lv_xp_ > 0) { if (us[i].lv >= lv_max_) snprintf(pr, sizeof pr, " top"); else snprintf(pr, sizeof pr, " %d/%d", us[i].xp % lv_xp_, lv_xp_); } snprintf(b, sizeof b, "%s%s %s%s%s", i == active_ ? "> " : "  ", us[i].role, h, lv_tag(&us[i]), pr); add_say(b); }
        add_text("BUDDY (orange)"); for (int i = 0; i < nu_; i++) if (us[i].team == 1) { row_hearts(h, sizeof h, &us[i]); snprintf(b, sizeof b, "  %s %s%s", us[i].role, h, lv_tag(&us[i])); add_say(b); }
        if (!over_ && turn_ == 0 && running()) { add_btn("Next Tmoji", "next"); add_btn("Move", "cmd_move"); add_btn("Skills", "cmd_skills"); add_btn("Items", "cmd_items"); add_btn("Wait", "end"); }
        else if (!running() && !over_ && strcmp(msg, "Stopped: press Player > Play")) add_say("Stopped: press Player > Play");   /* not twice: msg may say the same */
        if (!over_) add_say(auto_ ? "Auto play is on: your team plays itself. Click to step in" : "Right-click a Tmoji for Auto play");
        if (!over_ && running()) add_btn(auto_ ? "Stop auto" : "Auto play", auto_ ? "auto_off" : "auto_on");
        add_btn("New game", "new"); }
    /* the side panel is scrolled to the BOTTOM: what the player must read goes LAST */
    if (msg[0]) add_say(msg);
    if (have_ && shout_[0]) add_say(shout_);
    if (have_ && over_) add_say("Press New game to play again");   /* who won is in the turn box */
    /* the paper goes under everything, so the bar (scrolled to the bottom) opens on it */
    if (have_ && over_) { if (!gz_done_) gazette_read(); gazette_add(); } else gz_done_ = 0;
    add_btn(voice_ ? "Voice off" : "Voice on", voice_ ? "voice_off" : "voice_on");
    char c[96]; snprintf(c, sizeof c, "gm_nl=%d\ngmbar_n=%d\n", nt_, nb_); strncat(OUT, c, sizeof OUT - strlen(OUT) - 1);
    put_feed(OUT); dirty = 0;
}
static const char *CAP(const char *r) { static char b[160]; snprintf(b, sizeof b, "%s", r); if (b[0] >= 'a' && b[0] <= 'z') b[0] = (char)(b[0] - 32); return b; }
/* THE WALK (2026-12-28, owner: "it should have a move animation"): one Tmoji changed squares = it glides there with its walking frames (MV step order 0 1 2 1). The ledger row is already written; <desk>/slide.txt only says how far off its new square the 2D painter draws it. Timed by the clock, 260 ms a square, so a slow painter shows fewer frames, never a longer walk. */
static void slide_path(char *p, size_t cap) { snprintf(p, cap, "%s", DESK); char *sl = strrchr(p, '/'); if (sl) snprintf(sl + 1, cap - (size_t)(sl + 1 - p), "slide.txt"); }
static void slide_write(int n, int fx, int fy, long t, long T) {
    static const int step[4] = { 0, 1, 2, 1 }; char p[P + 16], b[160]; slide_path(p, sizeof p); int dx = fx - us[n].x, dy = fy - us[n].y;
    int dir = abs(dx) >= abs(dy) ? (dx < 0 ? 6 : 4) : (dy < 0 ? 2 : 8);
    snprintf(b, sizeof b, "rig:%s_%s_%d %ld %ld %d %d\n", us[n].team ? "orange" : "blue", us[n].role, n, dx * 1000 * (T - t) / T, dy * 1000 * (T - t) / T, dir, step[(t / 130) % 4]); put_file(p, b);
}
static int lv_was[16], lv_n;   /* the levels before the action in progress (lv_n 0 = nothing to compare) */
static void lv_mark(void) { lv_n = have_ ? nu_ : 0; for (int i = 0; i < lv_n; i++) lv_was[i] = us[i].lv; }
static int lv_news(void) { return strstr(msg, " is now level ") != NULL; }
static void lv_say(void) { for (int i = 0; i < lv_n && i < nu_; i++) if (lv_was[i] > 0 && us[i].lv > lv_was[i]) snprintf(msg, sizeof msg, "%s is now level %d!%s", who(i, 1), us[i].lv, !over_ ? "" : winner_ == 0 ? " You win!" : " The buddy won."); lv_n = 0; }
static void after(void) {   /* refresh, auto-end a spent turn, project, redraw */
    static UU was[16]; int nw = have_ && nu_ <= 16 ? nu_ : 0, mv = -1, many = 0; memcpy(was, us, sizeof(UU) * (size_t)nw);
    load_state();
    for (int i = 0; i < nw && i < nu_; i++) if (us[i].x != was[i].x || us[i].y != was[i].y) { mv = i; many++; }
    if (have_ && !over_ && turn_ == 0 && act_ <= 0) { static char o[300]; eng1(o, sizeof o, "end", NULL, NULL, NULL); load_state(); snprintf(msg, sizeof msg, "Out of actions: the buddy plays"); }
    if (have_ && !over_ && (turn_ == 1 || auto_)) ai_t = now_ms() + (turn_ ? 700 : AUTO_STEP_MS);
    if (over_) snprintf(msg, sizeof msg, winner_ == 0 ? "You put the buddy's Tmojis to sleep. You win!" : "The buddy won this time. Try again!");
    lv_say();
    if (many == 1 && have_) {
        long T = 260L * (abs(us[mv].x - was[mv].x) + abs(us[mv].y - was[mv].y)), t0 = now_ms(), t; char p[P + 16]; slide_path(p, sizeof p);
        slide_write(mv, was[mv].x, was[mv].y, 0, T); project();
        while (!stop_ && (t = now_ms() - t0) < T) { slide_write(mv, was[mv].x, was[mv].y, t, T); nudge(); usleep(60000); }
        unlink(p); nudge();
    } else if (have_) project();
    dirty = 1;
}
/* The rules' reason in the player's words, naming the monster: a = who acts, t = who is booped (-1 = none). A reason about no monster is shown as it is. */
static void refusal(const char *out, int a, int t) {
    const char *r = strstr(out, "REFUSED | "); char why[120]; snprintf(why, sizeof why, "%s", r ? r + 10 : "not allowed"); why[strcspn(why, "\r\n")] = 0;
    int ha = a >= 0 && a < nu_, ht = t >= 0 && t < nu_;
    if (ha && !strcmp(why, "that Tmoji is napping")) snprintf(msg, sizeof msg, "%s is napping", who(a, 1));
    else if (ha && !strcmp(why, "already full of hearts")) snprintf(msg, sizeof msg, "%s is already full of hearts", who(a, 1));
    else if (ha && !strcmp(why, "too far to hop")) snprintf(msg, sizeof msg, "Too far for %s to hop", who(a, 0));
    else if (ht && !strcmp(why, "that Tmoji is already napping")) snprintf(msg, sizeof msg, "%s is already napping", who(t, 1));
    else if (ht && !strcmp(why, "that is a friend")) snprintf(msg, sizeof msg, "%s is a friend", who(t, 1));
    else if (ha && ht && !strcmp(why, "not next to each other")) snprintf(msg, sizeof msg, "%s is not next to %s", who(a, 1), who(t, 0));
    else snprintf(msg, sizeof msg, "%s", CAP(why));
}
/* the engine's SHOUT row (word | attacker | target); the words are data in rules.pdl */
static void shout_take(const char *o) { const char *p = strstr(o, "\nSHOUT | "); char w[16]; int a, t; if (p && sscanf(p + 1, "SHOUT | %15[A-Za-z!] | %d | %d", w, &a, &t) == 3 && a >= 0 && a < nu_ && t >= 0 && t < nu_) snprintf(shout_, sizeof shout_, "%s%s %s booped %s", w, strchr(w, '!') ? "" : "!", who(a, 1), who(t, 0)); }
static void run_verb(const char *v, const char *a1, const char *a2, const char *a3) { static char o[2048]; lv_mark(); int rc = eng1(o, sizeof o, v, a1, a2, a3); no_ = rc != 0; if (rc == 0) { shout_[0] = 0; shout_take(o); } if (rc == 3) refusal(o, a1 ? atoi(a1) : -1, !strcmp(v, "boop") && a2 ? atoi(a2) : -1); else if (rc != 0) snprintf(msg, sizeof msg, "Something went wrong (%d)", rc); else msg[0] = 0; after(); }
static void hop_dir(int dx, int dy) {
    if (active_ < 0) { snprintf(msg, sizeof msg, "Pick a Tmoji with Next Tmoji"); dirty = 1; return; } UU *u = &us[active_]; char id[16], xs[16], ys[16], o[512]; snprintf(id, sizeof id, "%d", active_);
    for (int d = 2; d >= 1; d--) { snprintf(xs, sizeof xs, "%d", u->x + dx * d); snprintf(ys, sizeof ys, "%d", u->y + dy * d); int rc = eng1(o, sizeof o, "hop", id, xs, ys); if (rc == 0) { msg[0] = 0; after(); return; } if (d == 1) { refusal(o, active_, -1); after(); } }
}
/* start (again) at the end of the heard file as it is now: what was said before is never obeyed */
static void voice_skip(void) {
    struct stat s; vpos = vsize = 0; vcut = 0; if (stat(HEARD, &s)) return; vpos = vsize = (long)s.st_size;
    FILE *f = vsize > 0 ? fopen(HEARD, "r") : NULL; if (f) { fseek(f, vsize - 1, SEEK_SET); vcut = fgetc(f) != '\n'; fclose(f); }
}
static void voice_set(int on) { if (on && !voice_) voice_skip(); voice_ = on; heard_[0] = 0; put_file(VOICE, on ? "1\n" : "0\n"); dirty = 1; }
static void handle(const char *c) {
    if (!strcmp(c, "tb_min")) { tb_small = !tb_small; dirty = 1; return; }   /* the turn box "_": leaves the clock, menus and a range pick alone */
    close_menus();   /* any command closes this driver's in-canvas menu */
    no_ = 0;
    if (!strcmp(c, "voice_on") || !strcmp(c, "voice_off")) { voice_set(!strcmp(c, "voice_on")); return; }   /* a preference, not a move: works at any time and leaves the clock alone */
    if (strcmp(c, "new") && strncmp(c, "auto_", 5)) wake();
    if (strncmp(c, "cmd_", 4)) mode_ = 0;   /* a real action ends a range pick; the cmd_* commands set it themselves */
    if (!strcmp(c, "new")) { char lg[P + 24], keep[P + 24]; snprintf(lg, sizeof lg, "%s/ledger.txt", GAME); snprintf(keep, sizeof keep, "%s/last_ledger.txt", GDIR); mkdir(GAME, 0755); int was_auto = auto_; rename(lg, keep); char sd[16]; snprintf(sd, sizeof sd, "%ld", (long)(time(NULL) % 100000)); active_ = -1; run_verb("new", sd, NULL, NULL); if (was_auto) run_verb("seat", "auto", NULL, NULL); wait_for_player(); snprintf(msg, sizeof msg, auto_ ? "New game! Your team plays itself" : "New game! Pick a Tmoji, then hop and boop"); dirty = 1; return; }
    if (!have_) { no_ = 1; snprintf(msg, sizeof msg, "Press New game first"); dirty = 1; return; }
    if (!running()) { no_ = 1; snprintf(msg, sizeof msg, "Stopped: press Player > Play"); dirty = 1; return; }
    if (over_) { no_ = 1; snprintf(msg, sizeof msg, "The game is over: New game?"); dirty = 1; return; }
    if (!strcmp(c, "auto_on") || !strcmp(c, "auto_off")) {   /* works on either turn */
        int on = c[5] == 111 && c[6] == 110; if (on != auto_) run_verb("seat", on ? "auto" : "you", NULL, NULL);
        hold_ = 0; ai_t = now_ms() + 700; waiting_ = 0; clock_sync(); snprintf(msg, sizeof msg, auto_ ? "Auto play: your team plays itself. Click to step in" : "You are playing again"); dirty = 1; return; }
    if (turn_ != 0) { no_ = 1; snprintf(msg, sizeof msg, "Wait for the buddy"); dirty = 1; return; }
    if (!strcmp(c, "next")) { int s = active_ < 0 ? 0 : active_ + 1; for (int k = 0; k < nu_; k++) { int i = (s + k) % nu_; if (us[i].team == 0 && !us[i].nap) { active_ = i; break; } } msg[0] = 0; project(); dirty = 1; }
    else if (!strcmp(c, "up")) hop_dir(0, -1); else if (!strcmp(c, "down")) hop_dir(0, 1); else if (!strcmp(c, "left")) hop_dir(-1, 0); else if (!strcmp(c, "right")) hop_dir(1, 0);
    else if (!strcmp(c, "boop")) { if (active_ < 0) { snprintf(msg, sizeof msg, "Pick a Tmoji first"); dirty = 1; return; } int best = -1; for (int i = 0; i < nu_; i++) if (us[i].team == 1 && !us[i].nap && abs(us[i].x - us[active_].x) + abs(us[i].y - us[active_].y) == 1 && (best < 0 || us[i].h < us[best].h)) best = i;
        if (best < 0) { snprintf(msg, sizeof msg, "Nobody is next to %s: hop closer", who(active_, 0)); dirty = 1; return; } char a[16], t[16]; snprintf(a, sizeof a, "%d", active_); snprintf(t, sizeof t, "%d", best); run_verb("boop", a, t, NULL); }
    else if (!strcmp(c, "snack")) { char a[16]; snprintf(a, sizeof a, "%d", active_); run_verb("snack", a, NULL, NULL); }
    else if (!strcmp(c, "end")) run_verb("end", NULL, NULL, NULL);
    else if (!strncmp(c, "take_", 5)) { int n = atoi(c + 5); if (n >= 0 && n < nu_ && us[n].team == 0 && !us[n].nap) { take_all(n); msg[0] = 0; project(); } else { no_ = 1; if (n >= 0 && n < nu_) snprintf(msg, sizeof msg, "%s is %s", who(n, 1), us[n].team ? "not yours" : "napping"); else snprintf(msg, sizeof msg, "There is no such Tmoji"); } dirty = 1; }
    else if (!strncmp(c, "snack_", 6)) { int n = atoi(c + 6); if (n >= 0 && n < nu_ && us[n].team == 0) { char a[16]; take_all(n); snprintf(a, sizeof a, "%d", n); run_verb("snack", a, NULL, NULL); } }
    else if (!strncmp(c, "boop_", 5)) { int n = atoi(c + 5); if (active_ < 0) { no_ = 1; snprintf(msg, sizeof msg, "Take a Tmoji first"); dirty = 1; } else { char a[16], t[16]; snprintf(a, sizeof a, "%d", active_); snprintf(t, sizeof t, "%d", n); run_verb("boop", a, t, NULL); } }
    else if (!strncmp(c, "hopto_", 6)) { int x = 0, y = 0; if (active_ < 0 || sscanf(c + 6, "%d_%d", &x, &y) != 2) { no_ = 1; snprintf(msg, sizeof msg, "Take a Tmoji first"); dirty = 1; } else { char a[16], xs[16], ys[16]; snprintf(a, sizeof a, "%d", active_); snprintf(xs, sizeof xs, "%d", x); snprintf(ys, sizeof ys, "%d", y); run_verb("hop", a, xs, ys); } }
    else if (!strcmp(c, "cmd_move")) { if (active_ < 0) { no_ = 1; snprintf(msg, sizeof msg, "Take a Tmoji first"); } else { mode_ = 1; sel_x = us[active_].x; sel_y = us[active_].y; snprintf(msg, sizeof msg, "Arrows move the green square, Enter hops"); project(); } dirty = 1; }
    else if (!strcmp(c, "cmd_cancel")) { mode_ = 0; msg[0] = 0; project(); dirty = 1; }
    else if (!strcmp(c, "cmd_boop")) { if (active_ < 0) snprintf(msg, sizeof msg, "Take a Tmoji first"); else { mode_ = 2; project(); if (hl_n == 0) { mode_ = 0; snprintf(msg, sizeof msg, "Nobody is next to %s: Move closer first", who(active_, 0)); project(); } else snprintf(msg, sizeof msg, "Skill Boop: click a red Tmoji (right-click cancels)"); } dirty = 1; }
    else if (!strcmp(c, "cmd_skills")) { no_ = active_ < 0; open_sub_menu(1); }
    else if (!strcmp(c, "cmd_items")) { no_ = active_ < 0; open_sub_menu(2); }
    else if (!strncmp(c, "cmd_look_", 9)) { int n = atoi(c + 9); if (n >= 0 && n < nu_) { look_ = n; mode_ = 3; msg[0] = 0; project(); } dirty = 1; }
    else if (!strcmp(c, "cmd_menu")) { if (cur_ui[0] && active_ >= 0) open_cmd_menu(cur_ui, active_); }
    else if (!strcmp(c, "cmd_snack")) { if (active_ < 0) { snprintf(msg, sizeof msg, "Take a Tmoji first"); dirty = 1; } else { char a[16]; snprintf(a, sizeof a, "%d", active_); run_verb("snack", a, NULL, NULL); } }
    else if (!strcmp(c, "cmd_wait")) run_verb("end", NULL, NULL, NULL);
    else { snprintf(msg, sizeof msg, "unknown command"); dirty = 1; }
}
/* KEYBOARD (2026-12-28, owner: "no controls yet? kbd or mouse?"): each window's engine writes the last key it received to <session>/pieces/display/last_key.txt (key=, count=; the same file the HUD key line shows). The driver reads ONLY that file, per window that shows this book (no possession, no shared relay, no cross-talk with another game). New count = one key: arrows hop, 1-4 pick a blue Tmoji, B boop, G snack, N next, Space end turn. A key is a request to handle(), which refuses what the rules refuse. */
#define Q 2400
static char kui[8][Q]; static int nkui; static long kui_t; static struct { char ses[P]; long cnt, kh; } kw[8]; static int nkw;
/* CPU (2026-12-28, owner: "check cpu usage for that window, seems abnormally high"; house pitfalls 24-26): the driver sat at 36% of a core (87% of it kernel time) with a fork storm no `top` snapshot shows. Cause: kui_refresh counted EVERY instance folder whose state says tmojio, closed windows included (167 folders piled up; three said tmojio and "possesses the helper" while the live base window said the leaf), and key_one compared each window to ONE global "who is possessed", so every 100 ms tick looked like a change, re-projected (a forked `tmojio desk`, four files rewritten, the renderer and projector woken). Fix: only a window whose process is ALIVE counts (the pid in <instance>/board/module_parent.pid), and the last possessed unit is remembered PER window. */
static int inst_alive(const char *idir, const char *name) { char p[Q + 80]; snprintf(p, sizeof p, "%s/%.200s/board/module_parent.pid", idir, name); FILE *f = fopen(p, "r"); if (!f) return 0; long pid = 0; if (fscanf(f, "%ld", &pid) != 1) pid = 0; fclose(f); return pid > 0 && !(kill((pid_t)pid, 0) != 0 && errno == ESRCH); }
static struct { char ui[Q]; int pu; } pul[8]; static int npul;
static int *pul_slot(const char *ui) { for (int i = 0; i < npul; i++) if (!strcmp(pul[i].ui, ui)) return &pul[i].pu; if (npul >= 8) return NULL; snprintf(pul[npul].ui, sizeof pul[npul].ui, "%.2300s", ui); pul[npul].pu = -2; return &pul[npul++].pu; }   /* -2 = not seen yet: the first sight remembers and acts on nothing */
static void kui_refresh(void) {
    nkui = 0; if (base_is_mine()) snprintf(kui[nkui++], Q, "%s", UIF);
    char idir[P + 16]; snprintf(idir, sizeof idir, "%s/instances", EDIT); DIR *dd = opendir(idir); if (!dd) return; struct dirent *de;
    while ((de = readdir(dd)) && nkui < 8) { char pp[Q], v[96] = ""; if (de->d_name[0] == 0x2e || !inst_alive(idir, de->d_name)) continue; snprintf(pp, sizeof pp, "%s/%.200s/pieces/world_01/state.txt", idir, de->d_name); if (!kv_get(pp, "map_id", v, sizeof v) || strcmp(v, "tmojio")) continue; snprintf(kui[nkui++], Q, "%s/%.200s/board/state/ui.txt", idir, de->d_name); }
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
static void take(const char *ui, int n) { if (n < 0 || n >= nu_ || us[n].team != 0) return; if (us[n].nap) { snprintf(msg, sizeof msg, "%s is napping", who(n, 1)); dirty = 1; return; } possess_write(ui, n); active_ = n; msg[0] = 0; project(); dirty = 1; }
/* ENTER does not travel with the arrows: the window writes 13 and 27 to <session>/pieces/keyboard/history.txt and every other key to the engine (found when the owner's Enter did nothing). Returns 1 when new Enter rows arrived since *cur. */
static int enter_pressed(const char *ses, long *cur) {
    char hp[P + 64], l[64]; struct stat s; int hit = 0; snprintf(hp, sizeof hp, "%s/pieces/keyboard/history.txt", ses); if (stat(hp, &s)) { *cur = 0; return 0; }
    if (*cur < 0) { *cur = (long)s.st_size; return 0; }
    if (s.st_size < *cur) *cur = 0;
    if (s.st_size == *cur) return 0;
    FILE *f = fopen(hp, "r"); if (!f) return 0; fseek(f, *cur, SEEK_SET); while (fgets(l, sizeof l, f)) if (!strncmp(l, "KEY_PRESSED: 13", 15)) hit = 1; *cur = ftell(f); fclose(f); return hit;
}
static void sel_enter(void) {
    if (mode_ != 1 || sel_x < 0 || !have_ || over_ || turn_ != 0 || !running()) return;
    int in = 0; for (int i = 0; i < hl_n; i++) if (hl_x[i] == sel_x && hl_y[i] == sel_y) in = 1;
    if (!in) { snprintf(msg, sizeof msg, "Move the green square onto a yellow one first"); dirty = 1; return; }
    char go[48]; snprintf(go, sizeof go, "hopto_%d_%d", sel_x, sel_y); handle(go);
}
static void key_one(const char *ui) {
    char ses[P] = "", kp[P + 64], k[16] = "", c[24] = ""; if (!kv_get(ui, "bv_session", ses, sizeof ses) || !ses[0]) return;
    if (have_) { int pu = poss_read(ui); int *ps = pul_slot(ui); if (ps && *ps == -2) *ps = pu; if (ps && pu != *ps) { *ps = pu; poss_unit_ = pu; if (pu >= 0) { if (us[pu].team == 0 && !us[pu].nap) { active_ = pu; msg[0] = 0; project(); } else if (us[pu].team) snprintf(msg, sizeof msg, "%s: press ] for a blue Tmoji", who(pu, 1)); else snprintf(msg, sizeof msg, "%s is napping", who(pu, 1)); } dirty = 1; } }
    if (esc_pressed(ses) && mode_ != 0) { range_log("Esc", ""); cancel_range(); }
    snprintf(kp, sizeof kp, "%s/pieces/display/last_key.txt", ses); if (!kv_get(kp, "count", c, sizeof c) || !kv_get(kp, "key", k, sizeof k)) return;
    long cnt = atol(c), key = atol(k); int i; for (i = 0; i < nkw; i++) if (!strcmp(kw[i].ses, ses)) break;
    if (i == nkw) { if (nkw >= 8) return; snprintf(kw[i].ses, sizeof kw[i].ses, "%s", ses); kw[i].cnt = cnt; kw[i].kh = -1; enter_pressed(ses, &kw[i].kh); nkw++; return; }   /* first sight of a window: remember its count, act on nothing */
    int ent = enter_pressed(ses, &kw[i].kh);
    if (cnt == kw[i].cnt) { if (ent) { wake(); sel_enter(); } return; }
    kw[i].cnt = cnt;
    if (key != 126) wake();   /* 126 is the redraw nudge, not the player */
    if (!have_ || over_ || turn_ != 0 || !running()) return;
    if (key >= '1' && key <= '4') { take(ui, (int)key - '1'); return; }
    if (key == 'n' || key == 'N' || key == 9) { int s = active_ < 0 ? 0 : active_ + 1; for (int j = 0; j < nu_; j++) { int u2 = (s + j) % nu_; if (us[u2].team == 0 && !us[u2].nap) { take(ui, u2); break; } } return; }
    if (key == 'm' || key == 'M') { snprintf(cur_ui, sizeof cur_ui, "%.2300s", ui); handle(mode_ == 1 ? "cmd_cancel" : "cmd_move"); return; }   /* M: the Move range (rmmc keeps m for craft; here it is Move) */
    if (key == 'k' || key == 'K') { snprintf(cur_ui, sizeof cur_ui, "%.2300s", ui); handle("cmd_skills"); return; }   /* K: Skills (rmmc panel key) */
    if (key == 'E') { snprintf(cur_ui, sizeof cur_ui, "%.2300s", ui); handle("cmd_items"); return; }   /* Shift+E: Items (rmmc inventory key) */
    poss_unit_ = poss_read(ui);   /* this window's own possession (the global follows the window that sent the key) */
    int arrow = key >= 1000 && key <= 1003;
    if (arrow && (poss_unit_ < 0 || us[poss_unit_].team != 0)) { snprintf(msg, sizeof msg, "Take a Tmoji first: ] or 1-4 (arrows move the cursor until then)"); dirty = 1; return; }
    if (arrow) {   /* arrows never move a Tmoji by themselves: they open its range and walk the selector */
        snprintf(cur_ui, sizeof cur_ui, "%.2300s", ui); if (mode_ != 1 || sel_x < 0) { active_ = poss_unit_; handle("cmd_move"); }
        if (mode_ == 1) sel_step(key == 1000 ? -1 : key == 1001 ? 1 : 0, key == 1002 ? -1 : key == 1003 ? 1 : 0);
        return;
    }
    if (key == 13) { sel_enter(); return; }
    const char *cmd = (key == 'b' || key == 'B') ? "boop" : (key == 'g' || key == 'G') ? "snack" : key == 32 ? "end" : NULL;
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
/* A right click on ANY Tmoji selects it (owner 2026-12-28: "when i right click a new entity it should auto highlight them"): one you can drive is taken (possessed, active, the white frame on it); a buddy or a sleeper gets the free-look frame moved onto its cell and nothing else changes (control stays where it was). The next project() puts the frame back on the Tmoji you drive. */
static void highlight(const char *ui, int n) {
    if (n < 0 || n >= nu_) return;
    if (us[n].team == 0 && !us[n].nap) { take(ui, n); return; }
    char xp[Q], c[16]; xel_path(ui, xp, sizeof xp); snprintf(c, sizeof c, "%d", us[n].x); kv_put(xp, "pos_x", c); snprintf(c, sizeof c, "%d", us[n].y); kv_put(xp, "pos_y", c); nudge();
}
static void open_menu(const char *ui, int bx, int by, const char *id) {
    static char m[4000]; char t[160], c[64], h[16], sd[Q], p[Q + 40], p2[Q + 48]; m[0] = 0; int n = unit_of(id);
    if (n >= 0) { highlight(ui, n); open_cmd_menu(ui, n); return; }   /* every Tmoji, blue or buddy, is highlighted and opens the SAME menu (owner 2026-12-28) */
    strncat(m, "<window class=\"entity-menu\"><page name=\"main\">\n", sizeof m - strlen(m) - 1);
    if (n >= 0) { hearts(h, sizeof h, &us[n]); snprintf(t, sizeof t, "  <text label=\" \"/>\n  <text class=\"ov-line\" label=\"%s %s %s\"/>\n", us[n].role, h, us[n].team ? "(buddy)" : "(blue)"); strncat(m, t, sizeof m - strlen(m) - 1);
        if (us[n].team == 0) { snprintf(c, sizeof c, "take_%d", n); menu_item(m, sizeof m, "Take it", c); snprintf(c, sizeof c, "snack_%d", n); menu_item(m, sizeof m, "Snack", c); }
        else { snprintf(c, sizeof c, "boop_%d", n); menu_item(m, sizeof m, "Boop it", c); } }
    else { snprintf(t, sizeof t, "  <text label=\" \"/>\n  <text class=\"ov-line\" label=\"square %d,%d\"/>\n", bx, by); strncat(m, t, sizeof m - strlen(m) - 1); snprintf(c, sizeof c, "hopto_%d_%d", bx, by); menu_item(m, sizeof m, "Hop here", c); }
    strncat(m, "</page></window>\n", sizeof m - strlen(m) - 1);
    state_of(ui, sd, sizeof sd); snprintf(p, sizeof p, "%s/ctx_menu.chtpm", sd); put_file(p, m); snprintf(p2, sizeof p2, "%s/ctx.txt", sd); put_file(p2, "ctx_visible=1\nctx_x=2000\nctx_y=8\ntmojio=1\n");
}
/* TACTICS (2026-12-28, owner: "real tactics controls, like move, skills, inventory"): select a Tmoji, get its command menu (Move, Skills, Items, Wait); Move and Skill Boop highlight the legal squares / foes, asked of the RULES (`tmojio reach` and `targets`, the same checks as the live hop and boop), and a click on a highlighted square acts. The highlight is a projection file (<desk>/hilite.txt, rows `x y r g b a`) the flat painter draws under the sprites. Skills lists only Boop and Items only Snack because those are the only rules that exist; role skills and a counted bag are new rule ops. */
/* MOVE uses the HOUSE move-range finder (owner 2026-12-28: "clicking Move should open the move range placer"): the files `pieces/display/move_range_matrix.txt` ('#' = in range, rows centred on the origin) and `move_range_entity.txt` (entity=<token>) are the one switch the 2D and 3D renderers and the engine's Esc / confirm all read (bv_move_range.c); the painter draws the range and the green placer. The squares come from the RULES (`tmojio reach`), the origin falls back to the window's xelector (kept on the Tmoji), and the CONFIRM is this driver's: two clicks on the same square hop, the rules decide. */
static void range_files(const char *ui, char *mp, char *ep, size_t cap) { char rt[Q]; root_of(ui, rt, sizeof rt); snprintf(mp, cap, "%s/pieces/display/move_range_matrix.txt", rt); snprintf(ep, cap, "%s/pieces/display/move_range_entity.txt", rt); }
static void range_close_all(void) { for (int i = 0; i < nkui; i++) { char mp[Q + 64], ep[Q + 64], l[96] = ""; range_files(kui[i], mp, ep, sizeof mp); if (kv_get(ep, "entity", l, sizeof l) && !strncmp(l, "rig:", 4)) { unlink(mp); unlink(ep); } } }
static void range_open_all(void) {
    if (active_ < 0 || active_ >= nu_) return; int ox = us[active_].x, oy = us[active_].y, R = 2; for (int i = 0; i < hl_n; i++) { int dx = abs(hl_x[i] - ox), dy = abs(hl_y[i] - oy); if (dx > R) R = dx; if (dy > R) R = dy; }
    if (R > 31) R = 31; static char m[70 * 70]; m[0] = 0; for (int y = -R; y <= R; y++) { char row[80]; int k = 0; for (int x = -R; x <= R; x++) { int on = 0; for (int i = 0; i < hl_n; i++) if (hl_x[i] == ox + x && hl_y[i] == oy + y) on = 1; row[k++] = on ? '#' : '.'; } row[k++] = '\n'; row[k] = 0; strncat(m, row, sizeof m - strlen(m) - 1); }
    char ent[96]; snprintf(ent, sizeof ent, "entity=rig:%s_%s_%d\n", us[active_].team ? "orange" : "blue", us[active_].role, active_);
    for (int i = 0; i < nkui; i++) { char mp[Q + 64], ep[Q + 64]; possess_write(kui[i], active_); range_files(kui[i], mp, ep, sizeof mp); put_file(mp, m); put_file(ep, ent);
        char ses[P] = "", pl[P + 64], c[16]; if (kv_get(kui[i], "bv_session", ses, sizeof ses) && ses[0]) { snprintf(pl, sizeof pl, "%s/pieces/display/placer.txt", ses); if (access(pl, F_OK) == 0) { snprintf(c, sizeof c, "%d", ox); kv_put(pl, "x", c); snprintf(c, sizeof c, "%d", oy); kv_put(pl, "y", c); } } }   /* the engine's own placer stays on the origin, where its Enter is refused: the hop is the RULES' business */   /* Move acts on the active Tmoji, so the window possesses it: the range origin is the xelector */
}
static void hilite_refresh(void) {
    char hp[P + 16], b[4096] = "", o[2048] = ""; snprintf(hp, sizeof hp, "%s", DESK); char *sl = strrchr(hp, '/'); if (!sl) return; snprintf(sl + 1, sizeof hp - (size_t)(sl + 1 - hp), "hilite.txt");
    hl_n = 0; if (!(have_ && !over_ && turn_ == 0 && active_ >= 0 && active_ < nu_)) mode_ = 0;
    if (mode_ == 1 || mode_ == 2) { char id[16]; snprintf(id, sizeof id, "%d", active_); const char *a[2] = { mode_ == 1 ? "reach" : "targets", id }; eng(o, sizeof o, 2, a);
        for (char *l = strtok(o, "\n"); l && hl_n < 64; l = strtok(NULL, "\n")) { int i1 = 0, x = 0, y = 0, t = 0;
            if (mode_ == 1 && sscanf(l, "REACH | %d | %d | %d", &i1, &x, &y) == 3) { hl_x[hl_n] = x; hl_y[hl_n] = y; hl_t[hl_n] = -1; hl_n++; }
            else if (mode_ == 2 && sscanf(l, "TARGET | %d | %d", &i1, &t) == 2 && t >= 0 && t < nu_) { hl_x[hl_n] = us[t].x; hl_y[hl_n] = us[t].y; hl_t[hl_n] = t; hl_n++; } } }
    if (mode_ == 3 && look_ >= 0 && look_ < nu_) { char id[16]; snprintf(id, sizeof id, "%d", look_); const char *a[3] = { "reach", id, "look" }; eng(o, sizeof o, 3, a);
        for (char *l = strtok(o, "\n"); l; l = strtok(NULL, "\n")) { int i1 = 0, x = 0, y = 0; if (sscanf(l, "REACH | %d | %d | %d", &i1, &x, &y) == 3) { char r[64]; snprintf(r, sizeof r, "%d %d 255 140 40 110\n", x, y); strncat(b, r, sizeof b - strlen(b) - 1); } } }
    if (mode_ == 1) range_open_all(); else { range_close_all(); }   /* Move is the HOUSE range finder; Skill Boop keeps the red highlight rows */
    for (int i = 0; i < hl_n && mode_ == 2; i++) { char r[64]; snprintf(r, sizeof r, "%d %d 255 70 70 110\n", hl_x[i], hl_y[i]); strncat(b, r, sizeof b - strlen(b) - 1); }
    if (mode_ == 1 && sel_x >= 0) { int in = 0; for (int i = 0; i < hl_n; i++) if (hl_x[i] == sel_x && hl_y[i] == sel_y) in = 1; char r[64]; snprintf(r, sizeof r, "%d %d %s 130\n", sel_x, sel_y, in ? "40 255 80" : "200 200 200"); strncat(b, r, sizeof b - strlen(b) - 1); }   /* green = Enter hops here, grey = not a legal square */
    put_file(hp, b); drawn_ = mode_;
}
/* RANGE CANCEL (2026-12-28, owner: "right-click is stuck in the range finder"): the one way out. No squares, no menu, no green selector left behind. */
static void cancel_range(void) { mode_ = 0; msg[0] = 0; close_menus(); project(); dirty = 1; }
/* what reached the driver while squares were shown: if they stay and no line appears here, the click or key never arrived */
static void range_log(const char *what, const char *arg) { char lg[P + 16]; snprintf(lg, sizeof lg, "%s/driver.log", GDIR); FILE *f = fopen(lg, "a"); if (!f) return; fprintf(f, "%ld range mode=%d %s %.*s\n", (long)time(NULL), mode_, what, (int)strcspn(arg, "\r\n"), arg); fclose(f); }
/* ESC (27) reaches only <session>/pieces/keyboard/history.txt, like Enter. The engine's own Esc closes the yellow Move range but knows nothing of the red Boop targets or the orange look squares. Its own cursor per window, so it works before the window's first other key. */
static struct { char ses[P]; long at; } esc_[8]; static int nesc;
static int esc_pressed(const char *ses) {
    int i; for (i = 0; i < nesc; i++) if (!strcmp(esc_[i].ses, ses)) break;
    char hp[P + 64], l[64]; struct stat s; snprintf(hp, sizeof hp, "%s/pieces/keyboard/history.txt", ses); long size = stat(hp, &s) ? 0 : (long)s.st_size;
    if (i == nesc) { if (nesc >= 8) return 0; snprintf(esc_[i].ses, sizeof esc_[i].ses, "%s", ses); esc_[i].at = size; nesc++; return 0; }   /* first sight: old keys are not obeyed */
    if (size < esc_[i].at) esc_[i].at = 0;
    if (size == esc_[i].at) return 0;
    FILE *f = fopen(hp, "r"); if (!f) return 0; int hit = 0; fseek(f, esc_[i].at, SEEK_SET); while (fgets(l, sizeof l, f)) if (!strncmp(l, "KEY_PRESSED: 27", 15) && !isdigit((unsigned char)l[15])) hit = 1; esc_[i].at = ftell(f); fclose(f); return hit;
}
/* RELAYED RIGHT CLICK: a right click sent through the window relay is a `MOUSE_EVENT: 3 x y 1` row in the window's own mailbox (#.desktop/entity_menu_history/<window pid>.txt). The shared window program reads that file but skips button 3, so no canvas_click or pick follows. A real right click writes no such row (it takes the canvas_click path), so it is never handled twice. One cursor per mailbox. */
static struct { char path[P + 80]; long at; } rc_[8]; static int nrc;
static int relay_rclick(const char *ui) {
    char sd[Q], pp[Q + 40], hp[P + 80], pb[24] = "", l[64]; state_of(ui, sd, sizeof sd); char *sl = strrchr(sd, '/'); if (!sl) return 0; *sl = 0; snprintf(pp, sizeof pp, "%s/module_parent.pid", sd);
    FILE *f = fopen(pp, "r"); if (!f) return 0; if (!fgets(pb, sizeof pb, f)) pb[0] = 0; fclose(f); long w = atol(pb); if (w <= 1) return 0;
    snprintf(hp, sizeof hp, "%s/#.desktop/entity_menu_history/%ld.txt", HOUSE, w); struct stat s; long size = stat(hp, &s) ? 0 : (long)s.st_size;
    int i; for (i = 0; i < nrc; i++) if (!strcmp(rc_[i].path, hp)) break;
    if (i == nrc) { if (nrc < 8) nrc++; else i = 0; snprintf(rc_[i].path, sizeof rc_[i].path, "%s", hp); rc_[i].at = size; return 0; }   /* first sight: old clicks are not obeyed */
    if (size < rc_[i].at) rc_[i].at = 0;
    if (size == rc_[i].at) return 0;
    f = fopen(hp, "r"); if (!f) return 0; int hit = 0; fseek(f, rc_[i].at, SEEK_SET);
    while (fgets(l, sizeof l, f)) { int b = 0, x = 0, y = 0, down = 0; if (sscanf(l, "MOUSE_EVENT: %d %d %d %d", &b, &x, &y, &down) == 4 && b == 3 && down && strchr(l, '\n')) hit = 1; if (!strncmp(l, "KEY_PRESSED: 27", 15) && !isdigit((unsigned char)l[15]) && strchr(l, '\n')) hit = 2;   /* a real Esc can land here and not in the session's keyboard history: 2 = Esc */ if (strchr(l, '\n')) rc_[i].at = ftell(f); }
    fclose(f); return hit;
}
/* one arrow step of the selector, kept inside the box around the legal squares and the Tmoji itself */
static void sel_step(int dx, int dy) {
    int x0 = us[active_].x, x1 = x0, y0 = us[active_].y, y1 = y0; for (int i = 0; i < hl_n; i++) { if (hl_x[i] < x0) x0 = hl_x[i]; if (hl_x[i] > x1) x1 = hl_x[i]; if (hl_y[i] < y0) y0 = hl_y[i]; if (hl_y[i] > y1) y1 = hl_y[i]; }
    int x = sel_x + dx, y = sel_y + dy; if (x < x0 || x > x1 || y < y0 || y > y1) return;
    sel_x = x; sel_y = y; hilite_refresh(); nudge(); dirty = 1;
}
static void write_menu(const char *ui, const char *m) { char sd[Q], p[Q + 40], p2[Q + 48]; state_of(ui, sd, sizeof sd); snprintf(p, sizeof p, "%s/ctx_menu.chtpm", sd); put_file(p, m); snprintf(p2, sizeof p2, "%s/ctx.txt", sd); put_file(p2, "ctx_visible=1\nctx_x=2000\nctx_y=8\ntmojio=1\n"); }
/* THE ONE TMOJI MENU (owner 2026-12-28: "all entities should have the same menu for now, show their sprite in the ctx + name like on lyfedesk"): every Tmoji, blue or buddy, opens this menu. Header = the house entity-menu shape (pc_entity_ctx.sh: an item `sprite-inline sprite-big` with the unit's own frame, label = its name), then its hearts, then Move / Skills / Items / Wait, which act on the Tmoji you are driving. The sprite is the 48x48 frame (index, facing down, middle step) cropped from the Monster sheet into @.apps/tmojio/sprites; the menu loader reads BGR byte order (the hotbar files are named *-bgr.png for the same reason: RGB files drew red and blue swapped, seen 2026-12-28), so these are BGR files flattened on the menu row colour (the crop itself matched the six chimochio crops pixel for pixel). */
static void open_cmd_menu(const char *ui, int n) {
    static char m[4000]; char t[700], h[16]; m[0] = 0; snprintf(cur_ui, sizeof cur_ui, "%.2300s", ui); hearts(h, sizeof h, &us[n]);
    strncat(m, "<window class=\"entity-menu\"><page name=\"main\">\n  <text label=\" \"/>\n", sizeof m - strlen(m) - 1);
    snprintf(t, sizeof t, "  <item class=\"tm-row sprite-inline sprite-big\" label=\" \" sprite=\"%s/@.apps/tmojio/sprites/%s_%d_2_1-bgr.png\" action=\"void\"/>\n", HOUSE, us[n].team ? SHEET_O : SHEET_B, us[n].idx); strncat(m, t, sizeof m - strlen(m) - 1);
    snprintf(t, sizeof t, "  <text class=\"ov-line\" label=\"%s%s  %s %s\"/>\n", CAP(us[n].role), lv_tag(&us[n]), us[n].team ? "buddy" : "blue", h); strncat(m, t, sizeof m - strlen(m) - 1);
    if (n == active_) snprintf(t, sizeof t, "  <text class=\"ov-line\" label=\"actions left %d\"/>\n", act_); else if (active_ >= 0 && active_ < nu_) snprintf(t, sizeof t, "  <text class=\"ov-line\" label=\"you drive %s\"/>\n", us[active_].role); else t[0] = 0;
    strncat(m, t, sizeof m - strlen(m) - 1);
    if (over_) { strncat(m, "  <text class=\"ov-line\" label=\"The game is over\"/>\n", sizeof m - strlen(m) - 1); menu_item(m, sizeof m, "New game", "new"); menu_item(m, sizeof m, voice_ ? "Voice off" : "Voice on", voice_ ? "voice_off" : "voice_on"); strncat(m, "</page></window>\n", sizeof m - strlen(m) - 1); write_menu(ui, m); return; }
    if (us[n].team) {   /* a buddy's Tmoji: same header, but its rows are about IT, never about the one you drive */
        char c[32]; snprintf(c, sizeof c, "cmd_look_%d", n); menu_item(m, sizeof m, "Where it can go", c);
        if (act_ > 0 && !us[n].nap) { snprintf(c, sizeof c, "boop_%d", n); menu_item(m, sizeof m, "Boop it", c); }
        menu_item(m, sizeof m, auto_ ? "Stop auto" : "Auto play", auto_ ? "auto_off" : "auto_on");
        menu_item(m, sizeof m, voice_ ? "Voice off" : "Voice on", voice_ ? "voice_off" : "voice_on");
        strncat(m, "</page></window>\n", sizeof m - strlen(m) - 1); write_menu(ui, m); return;
    }
    if (act_ > 0) { menu_item(m, sizeof m, "Move", "cmd_move"); menu_item(m, sizeof m, "Skills", "cmd_skills"); menu_item(m, sizeof m, "Items", "cmd_items"); }
    menu_item(m, sizeof m, "Wait", "cmd_wait"); menu_item(m, sizeof m, auto_ ? "Stop auto" : "Auto play", auto_ ? "auto_off" : "auto_on"); menu_item(m, sizeof m, voice_ ? "Voice off" : "Voice on", voice_ ? "voice_off" : "voice_on"); strncat(m, "</page></window>\n", sizeof m - strlen(m) - 1); write_menu(ui, m);
}
static void open_sub_menu(int which) {
    const char *ui = cur_ui[0] ? cur_ui : (nkui > 0 ? kui[0] : NULL); if (!ui || active_ < 0 || active_ >= nu_) return;
    static char m[4000]; char t[200]; m[0] = 0; strncat(m, "<window class=\"entity-menu\"><page name=\"main\">\n  <text label=\" \"/>\n", sizeof m - strlen(m) - 1);
    snprintf(t, sizeof t, "  <text class=\"ov-line\" label=\"%s %s\"/>\n", us[active_].role, which == 1 ? "skills" : "items"); strncat(m, t, sizeof m - strlen(m) - 1);
    if (which == 1) menu_item(m, sizeof m, "Boop  next to you", "cmd_boop"); else menu_item(m, sizeof m, "Snack  +1 heart", "cmd_snack");
    menu_item(m, sizeof m, "Back", "cmd_menu"); strncat(m, "</page></window>\n", sizeof m - strlen(m) - 1); write_menu(ui, m);
}
static struct { char ui[Q]; long click; char cc[64]; } pw[8]; static int npw;
/* A click on the board (owner 2026-12-28: "left click should hop or boop too"): LEFT on a blue Tmoji takes it (the engine's frame), LEFT on an enemy boops it with the active Tmoji, LEFT on a square hops the active Tmoji there; the rules refuse what is illegal and the strip says why. RIGHT opens the in-canvas menu. The driver also nudges the painter when the shared renderer publishes a new canvas click, so a click is answered without waiting for another redraw. */
static void pick_one(const char *ui) {
    char rt[Q], pp[Q + 40], c[32] = "", b[8] = "", id[96] = "", x[16] = "", y[16] = "", ses[P] = "", cp[P + 64], cc[64] = ""; root_of(ui, rt, sizeof rt); snprintf(pp, sizeof pp, "%s/pieces/display/pick.txt", rt);
    int i; for (i = 0; i < npw; i++) if (!strcmp(pw[i].ui, ui)) break;
    if (kv_get(ui, "bv_session", ses, sizeof ses) && ses[0]) { snprintf(cp, sizeof cp, "%s/pieces/display/canvas_click.txt", ses); FILE *f = fopen(cp, "r"); if (f) { if (!fgets(cc, sizeof cc, f)) cc[0] = 0; fclose(f); } }
    if (!kv_get(pp, "click", c, sizeof c)) c[0] = 0; long ck = atol(c);
    if (i == npw) { if (npw >= 8) return; snprintf(pw[i].ui, sizeof pw[i].ui, "%.2300s", ui); pw[i].click = ck; snprintf(pw[i].cc, sizeof pw[i].cc, "%s", cc); npw++; return; }   /* first sight: remember, act on nothing */
    if (cc[0] && strcmp(cc, pw[i].cc)) { snprintf(pw[i].cc, sizeof pw[i].cc, "%s", cc); if (mode_ != 0) range_log("canvas_click", cc); nudge_ui(ui); }
    if (ck == pw[i].click) return; pw[i].click = ck;
    if (c[0]) wake();
    kv_get(pp, "button", b, sizeof b); kv_get(pp, "id", id, sizeof id); kv_get(pp, "sel_x", x, sizeof x); kv_get(pp, "sel_y", y, sizeof y);
    if (!have_) return; int btn = atoi(b), bx = atoi(x), by = atoi(y), n = unit_of(id);
    snprintf(cur_ui, sizeof cur_ui, "%.2300s", ui);
    if (mode_ != 0) range_log("pick button", b);
    if (mode_ != 0 && btn == 3) { cancel_range(); return; }   /* a right click while any squares show only cancels them; the next one opens a menu */
    if (mode_ == 3) {   /* a click on an empty square while an enemy's reach is shown means "go there", and it cannot: say so, and never hop another Tmoji instead (owner play test) */
        mode_ = 0; project();
        if (btn != 3 && n < 0) { snprintf(msg, sizeof msg, "The %s is the buddy's: you can look, not move it. Yours are blue", look_ >= 0 && look_ < nu_ ? us[look_].role : "orange one"); close_menus(); dirty = 1; return; }
    }
    if (mode_ != 0 && btn != 3) { int ok = 0; for (int h = 0; h < hl_n; h++) if ((mode_ == 1 && hl_x[h] == bx && hl_y[h] == by) || (mode_ == 2 && n >= 0 && hl_t[h] == n)) ok = 1; if (mode_ == 1 && n >= 0) { mode_ = 0; project(); ok = 1; }   /* the range is on from the first click, so a click on a Tmoji still takes or boops it */ if (!ok) { mode_ = 0; msg[0] = 0; close_menus(); project(); dirty = 1; return; } }   /* a click outside the highlighted squares cancels the range */
    if (btn == 3) { open_menu(ui, bx, by, id); return; }
    close_menus(); if (over_) { open_cmd_menu(ui, n >= 0 ? n : 0); return; }   /* never a silent click: the menu says the game is over and offers a new one */
    if (turn_ != 0 || !running()) return;
    if (n >= 0 && us[n].team == 0) { take(ui, n); open_cmd_menu(ui, n); if (active_ == n && act_ > 0) { mode_ = 1; sel_x = us[n].x; sel_y = us[n].y; project(); dirty = 1; } return; }   /* its move range shows at once (owner 2026-12-28); tactics: select your Tmoji, then its command menu */
    char cmd[48]; if (n >= 0) snprintf(cmd, sizeof cmd, "boop_%d", n); else snprintf(cmd, sizeof cmd, "hopto_%d_%d", bx, by);
    handle(cmd);
}
static void take_all(int n) { for (int i = 0; i < nkui; i++) possess_write(kui[i], n); active_ = n; }
/* WATER tick (2026-12-28): the 2D painter picks the water frame from the clock (MV's 0,1,2,1 every 500 ms) but only repaints when asked, so while the page has a water.pdl the driver nudges every VISIBLE Tmojio window twice a second. A minimized window is skipped (house CPU pitfall 37: a per-page clock follows the window's visibility, read from its registry row), and a page with no water.pdl costs nothing. */
static int win_visible(const char *ui) { char sd[Q], pp[Q + 40], pb[24] = "", rg[P + 80], row[400]; state_of(ui, sd, sizeof sd); char *sl = strrchr(sd, '/'); if (!sl) return 0; *sl = 0; snprintf(pp, sizeof pp, "%s/module_parent.pid", sd); FILE *f = fopen(pp, "r"); if (!f) return 0; if (!fgets(pb, sizeof pb, f)) { fclose(f); return 0; } fclose(f); long w = atol(pb); if (w <= 1) return 0;
    snprintf(rg, sizeof rg, "%s/#.desktop/livedesk_hq_windows_%ld.txt", HOUSE, w); f = fopen(rg, "r"); if (!f) return 0; row[0] = 0; if (!fgets(row, sizeof row, f)) row[0] = 0; fclose(f); return strstr(row, "|minimized=0|") != NULL; }
/* only a window in the 2D view (bv_state.txt render_mode=0) can show the water; a nudge forces a frame, and in the 3D view that is a whole 3D render: two 3D windows cost about 17% of a core (measured 2026-12-28: engine 10.9% with the ticker, 0.5% without). A missing line is the package default, 3D (default_render_mode=1). */
static int win_is_2d(const char *ui) { char ses[P] = "", bs[P + 40], v[16] = ""; if (!kv_get(ui, "bv_session", ses, sizeof ses) || !ses[0]) return 0; snprintf(bs, sizeof bs, "%s/pieces/system/bv_state.txt", ses); return kv_get(bs, "render_mode", v, sizeof v) && v[0] == '0'; }
static void water_tick(void) { static long next, chk; static int on; long t = now_ms(); if (t < next) return; next = t + 500;
    if (t - chk > 5000 || !chk) { chk = t; char wp[P + 32]; snprintf(wp, sizeof wp, "%s", DESK); char *sl = strrchr(wp, '/'); on = 0; if (sl) { snprintf(sl + 1, sizeof wp - (size_t)(sl + 1 - wp), "water.pdl"); on = access(wp, R_OK) == 0; } }
    if (!on) return; if (t - kui_t > 2000) { kui_t = t; kui_refresh(); } for (int i = 0; i < nkui; i++) if (win_visible(kui[i]) && win_is_2d(kui[i])) nudge_ui(kui[i]); }
static void poll_keys(void) { long t = now_ms(); if (t - kui_t > 2000) { kui_t = t; kui_refresh(); } for (int i = 0; i < nkui; i++) { key_one(kui[i]); pick_one(kui[i]); int r = relay_rclick(kui[i]); if (r && mode_ != 0) { range_log(r == 2 ? "Esc (mailbox)" : "relay right click", ""); wake(); cancel_range(); } }
    if (mode_ == 1 && cur_ui[0]) { char mp[Q + 64], ep[Q + 64]; range_files(cur_ui, mp, ep, sizeof mp); if (access(ep, F_OK)) { mode_ = 0; msg[0] = 0; project(); dirty = 1; } }   /* Esc closed the house range: the Move is cancelled */
}
/* AUTO PLAY (2026-12-28, owner: monsters act on their own and the player steps in): the same `ai` step the buddy uses, for your side. It never moves while you are choosing: not for HOLD_MS after your last input, not while move squares or a Tmoji menu are up. */
static int menu_open(void) { for (int i = 0; i < nkui; i++) { char sd[Q], p[Q + 20], v[16] = "", w[16] = ""; state_of(kui[i], sd, sizeof sd); snprintf(p, sizeof p, "%s/ctx.txt", sd); if (kv_get(p, "tmojio", v, sizeof v) && kv_get(p, "ctx_visible", w, sizeof w) && w[0] == 49) return 1; } return 0; }
static int auto_due(void) { return auto_ && turn_ == 0 && !mode_ && now_ms() >= hold_ && now_ms() >= ai_t && !menu_open(); }
/* VOICE ORDERS: the heard file is append-only rows epoch|who|text. said-* rows are the helpers' own voices and are never obeyed. Speech is untrusted: it reaches the say op as ONE argv word (no shell) and the screen with markup characters blanked. Only an obeyed order goes through handle(), so other talk never wakes the clock. */
static int word_count(const char *s) {   /* the say op's split: apostrophes vanish, other punctuation separates */
    int n = 0, in = 0;
    for (const unsigned char *c = (const unsigned char *)s; *c; c++) {
        if (*c == '\'') continue;
        if (c[0] == 0xE2 && c[1] == 0x80 && (c[2] == 0x98 || c[2] == 0x99)) { c += 2; continue; }
        int w = isalnum(*c) || *c >= 128; if (w && !in) n++; in = w;
    }
    return n;
}
static int say(const char *text, char *out, size_t cap) {   /* returns the op's exit code, -1 = it failed or ran past 2 s */
    int fd[2]; out[0] = 0; if (pipe(fd)) return -1; pid_t pid = fork(); if (pid < 0) { close(fd[0]); close(fd[1]); return -1; }
    if (pid == 0) { alarm(2); close(fd[0]); dup2(fd[1], 1); close(fd[1]); char *av[5] = { SAY, WORDS, have_ ? DESK : (char *)"/dev/null", (char *)text, NULL }; execv(SAY, av); _exit(127); }
    close(fd[1]); size_t n = 0; ssize_t r; while (n + 1 < cap && (r = read(fd[0], out + n, cap - 1 - n)) > 0) n += (size_t)r; out[n] = 0;
    close(fd[0]); int st = 0; waitpid(pid, &st, 0); return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}
static void heard_msg(const char *text, const char *result) {
    char h[64]; snprintf(h, 51, "Heard: %s", text); size_t n = strlen(h);
    if (n == 50) { size_t k = n; while (k > 0 && ((unsigned char)h[k - 1] & 0xC0) == 0x80) k--; if (k > 0 && (unsigned char)h[k - 1] >= 0xC0) { unsigned char l = (unsigned char)h[k - 1]; size_t need = l >= 0xF0 ? 4 : l >= 0xE0 ? 3 : 2; if (n - (k - 1) < need) h[k - 1] = 0; } }   /* never half a UTF-8 letter */
    for (char *c = h; *c; c++) if ((unsigned char)*c < 32 || strchr("\"<>&$", *c)) *c = ' ';
    char r[96]; snprintf(r, sizeof r, "%s", result); snprintf(msg, sizeof msg, "%s - %s", h, r); snprintf(heard_, sizeof heard_, "%s", msg); dirty = 1;
}
static void voice_row(char *row) {
    char *who = strchr(row, '|'); if (!who) return; who++; char *text = strchr(who, '|'); if (!text) return; *text++ = 0;
    while (*who == ' ') who++; if (!strncmp(who, "said-", 5)) return;
    int live = have_ && !over_, words = word_count(text); if (!running() || (live && turn_ != 0) || words < 1 || words > 12) return;
    char out[256]; int rc = say(text, out, sizeof out); char *e = strpbrk(out, "\r\n"); if (e) *e = 0;
    if (rc == 4 && live && !strncmp(out, "ASK | ", 6)) { heard_msg(text, out + 6); snprintf(msg, sizeof msg, "%.150s", out + 6); return; }
    if (rc == 1 && live && !strncmp(out, "NONE | did not understand: ", 27)) { char no[80]; snprintf(no, sizeof no, "I do not know the word %.40s", out + 27); heard_msg(text, no); return; }   /* never silent about something that sounded like an order */
    if (rc != 0 || strncmp(out, "CMD | ", 6)) return;
    char *cmd = out + 6; int neu = !strcmp(cmd, "new");
    if (neu == live) return;   /* new only with no game or a finished one; everything else only in a live game */
    if (!strcmp(cmd, "end") && words < 2) return;   /* a lone "wait" said in the room must not end a turn */
    if (nkui > 0) { int i = 0; while (i < nkui && strcmp(cur_ui, kui[i])) i++; if (i == nkui) snprintf(cur_ui, sizeof cur_ui, "%.2300s", kui[0]); }   /* the menu and the Move range need a window */
    for (char *next; cmd; cmd = next) { next = strstr(cmd, " ; "); if (next) { *next = 0; next += 3; } handle(cmd); if (no_) break; }
    for (int i = 0; i < nkui; i++) if (active_ >= 0 && poss_read(kui[i]) == active_) { int *ps = pul_slot(kui[i]); if (ps) *ps = active_; poss_unit_ = active_; }   /* our own possession write, or the next key poll would take it for the player's and clear the message */
    char res[96]; snprintf(res, sizeof res, "%.95s", msg[0] ? msg : "done"); heard_msg(text, res);
}
static void voice_poll(void) {
    static long next; long t = now_ms(); if (!voice_ || t < next) return; next = t + 250;
    struct stat s; if (stat(HEARD, &s)) return; long size = (long)s.st_size;
    if (size < vsize || size < vpos) { voice_skip(); return; }
    if (size == vsize) return;
    vsize = size; FILE *f = fopen(HEARD, "r"); if (!f) return; fseek(f, vpos, SEEK_SET);
    char *ln = NULL; size_t cap = 0; ssize_t n;
    while (!stop_ && (n = getline(&ln, &cap, f)) > 0 && ln[n - 1] == '\n') {   /* complete rows only */
        vpos += (long)n; if (vcut) { vcut = 0; continue; }
        while (n > 0 && (ln[n - 1] == '\n' || ln[n - 1] == '\r')) ln[--n] = 0;
        if (n < 2000) voice_row(ln);
    }
    free(ln); fclose(f);
}
/* PAGES (2026-12-28, owner: forks of Tmojio with other play styles and sprites: tactics, rtb, rpg, mmo, rts): the game follows the page the BASE editor window shows (its world_01 desk_id, when its map is tmojio and the page folder has a map.txt). Each page has its OWN ledger: tactics keeps the original <games>/game, every other page <games>/game-<page>; the page's events.txt, rules overlay and sprite sheets come with it. One page is played at a time (one driver, one action queue): switching leaves the other page's ledger as it was. The portraits of the shared menu use the page's team sheets (sprites2d.txt rig_sheet_blue / rig_sheet_orange / rig_sheet). */
static int page_ok(const char *id) { if (!*id || strlen(id) > 40) return 0; for (const char *c = id; *c; c++) if (!((*c >= '0' && *c <= '9') || (*c >= 'a' && *c <= 'z') || *c == '_' || *c == '-')) return 0; char p[P + 80]; snprintf(p, sizeof p, "%s/tmojio-pchq/pieces/system/maps/tmojio/%s/map.txt", BOOK, id); return access(p, R_OK) == 0; }
static void page_paths(const char *id) {
    snprintf(PAGEID, sizeof PAGEID, "%s", id);
    if (!strcmp(id, "tactics")) snprintf(GAME, sizeof GAME, "%s/game", GDIR); else snprintf(GAME, sizeof GAME, "%s/game-%s", GDIR, id);
    mkdir(GAME, 0755);
    snprintf(DESK, sizeof DESK, "%s/tmojio-pchq/pieces/system/maps/tmojio/%s/events.txt", BOOK, id);
    char p[P + 80], b[40] = "", o[40] = "", d[40] = ""; snprintf(p, sizeof p, "%s/tmojio-pchq/pieces/system/maps/tmojio/%s/sprites2d.txt", BOOK, id);
    kv_get(p, "rig_sheet_blue", b, sizeof b); kv_get(p, "rig_sheet_orange", o, sizeof o); kv_get(p, "rig_sheet", d, sizeof d);
    snprintf(SHEET_B, sizeof SHEET_B, "%s", b[0] ? b : d[0] ? d : "Monster"); snprintf(SHEET_O, sizeof SHEET_O, "%s", o[0] ? o : d[0] ? d : "Monster");
}
static int base_page(char *out, size_t cap) { char wp[P + 64], m[96] = ""; snprintf(wp, sizeof wp, "%s/rpg-edit-hq-pchq/pieces/world_01/state.txt", EDIT); out[0] = 0; return kv_get(wp, "map_id", m, sizeof m) && !strcmp(m, "tmojio") && kv_get(wp, "desk_id", out, cap) && page_ok(out); }
static void page_follow(void) {
    static long next; long t = now_ms(); if (t < next) return; next = t + 1000;
    char d[96]; if (!base_page(d, sizeof d) || !strcmp(d, PAGEID)) return;
    page_paths(d); gz_done_ = 0; shout_[0] = 0; active_ = -1; mode_ = 0; hl_n = 0; close_menus(); load_state(); waiting_ = 0; ck_b = ck_o = -1; ck_md = ck_pd = 0;
    if (have_) { snprintf(msg, sizeof msg, "A game was in progress"); wait_for_player(); project(); } else snprintf(msg, sizeof msg, "Press New game to play the buddy");
    hilite_refresh(); dirty = 1;
}
static volatile int sig_ = 0;
static void on_term(int s) { sig_ = s; stop_ = 1; }
int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "usage: tmojio_driver <house_root> <book_dir> <editor_dir>\n"); return 2; }
    snprintf(HOUSE, sizeof HOUSE, "%s", argv[1]); snprintf(BOOK, sizeof BOOK, "%s", argv[2]); snprintf(EDIT, sizeof EDIT, "%s", argv[3]);
    snprintf(ENG, sizeof ENG, "%s/ops/+x/tmojio.+x", BOOK); snprintf(CTL, sizeof CTL, "%s/ops/+x/tmojio_ctl.+x", BOOK); snprintf(GDIR, sizeof GDIR, "%s/state/games/tmojio", EDIT); snprintf(GAME, sizeof GAME, "%s/game", GDIR);
    snprintf(FEED, sizeof FEED, "%s/state/game_ui.txt", EDIT); snprintf(ACT, sizeof ACT, "%s/action.txt", GDIR); snprintf(SW, sizeof SW, "%s/state/world/switches.txt", EDIT); snprintf(UIF, sizeof UIF, "%s/board/state/ui.txt", EDIT);
    char d[P]; snprintf(d, sizeof d, "%s/state/games", EDIT); mkdir(d, 0755); mkdir(GDIR, 0755); mkdir(GAME, 0755);
    { char first[96]; page_paths(base_page(first, sizeof first) ? first : "tactics"); }   /* start on the page the base window shows, else tactics */
    long owner = 0; { const char *ow = getenv("GAME_OWNER_PID"); owner = ow ? atol(ow) : 0; }
    char lk[P]; snprintf(lk, sizeof lk, "%s/driver.lock", GDIR); int lf = open(lk, O_RDWR | O_CREAT, 0644); if (lf < 0) { fprintf(stderr, "tmojio_driver: cannot open %s\n", lk); return 1; }
    if (flock(lf, LOCK_EX | LOCK_NB)) { fprintf(stderr, "tmojio_driver: already running\n"); return 0; }
    struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_handler = on_term; sigaction(SIGTERM, &sa, NULL); sigaction(SIGINT, &sa, NULL); sigaction(SIGHUP, &sa, NULL);
    if (access(ENG, X_OK) || access(CTL, X_OK)) { fprintf(stderr, "tmojio_driver: build the engine and the ctl first (%s)\n", ENG); return 1; }
    snprintf(SAY, sizeof SAY, "%s/ops/+x/tmojio_say_op.+x", BOOK); snprintf(WORDS, sizeof WORDS, "%s/words.pdl", BOOK); snprintf(VOICE, sizeof VOICE, "%s/voice_orders.txt", GDIR);
    { const char *h = getenv("TMOJIO_HEARD"), *home = getenv("HOME"); if (h) snprintf(HEARD, sizeof HEARD, "%s", h); else if (home) snprintf(HEARD, sizeof HEARD, "%s/.local/share/house-listener/heard.txt", home); }
    { FILE *f = fopen(VOICE, "r"); if (f) { voice_ = fgetc(f) == '1'; fclose(f); } if (voice_) voice_skip(); }
    struct stat s; long cursor = stat(ACT, &s) ? 0 : (long)s.st_size; load_state(); if (have_) clock_poll();   /* a clock that ran out while no driver was running counts as over */
    if (have_ && over_) { have_ = 0; handle("new"); }   /* only here, at start: a finished saved game is replaced (the old ledger is kept as last_ledger.txt) */
    else if (have_) { snprintf(msg, sizeof msg, "A game was in progress"); wait_for_player(); project(); } publish();
    kui_refresh(); range_close_all();   /* a range left open by a driver that was stopped would be drawn around whatever is clicked next */
    while (!stop_) {
        if (owner > 0 ? (kill((pid_t)owner, 0) != 0 && errno == ESRCH) : getppid() == 1) break;
        if (!stat(ACT, &s) && s.st_size > cursor) { FILE *f = fopen(ACT, "r"); if (f) { fseek(f, cursor, SEEK_SET); char ln[64]; while (fgets(ln, sizeof ln, f)) { char *e = strpbrk(ln, "\r\n"); if (e) *e = 0; if (ln[0]) handle(ln); } cursor = ftell(f); fclose(f); if (cursor > 65536 && truncate(ACT, 0) == 0) cursor = 0; } }
        else if (!stat(ACT, &s) && s.st_size < cursor) cursor = 0;
        static int was_run = -1; int run = running(); if (run != was_run) { was_run = run; dirty = 1; clock_sync(); }   /* the clock follows the game: stopped = paused, playing = resumed unless it still waits for the player */
        if (have_ && run && !over_ && now_ms() >= ck_next) { ck_next = now_ms() + 1000; clock_poll(); }
        if (have_ && run && !over_ && turn_ == 0 && !waiting_ && ck_md && menu_open() != ck_pd) clock_sync();   /* a menu opened, or was closed by the window itself: the engine is asked only when the clock and the menu disagree */
        voice_poll();   /* before the buddy's step: what was said during its turn is read, and dropped, while it is still its turn */
        if (have_ && run && !over_ && auto_due()) { static char o[2048]; lv_mark(); eng1(o, sizeof o, "ai", NULL, NULL, NULL); shout_take(o); ai_t = now_ms() + AUTO_STEP_MS; load_state(); if (!over_ && !lv_news()) snprintf(msg, sizeof msg, turn_ ? "The buddy is playing..." : "Your team is playing. Click to step in"); after(); }
        if (have_ && run && !over_ && turn_ == 1 && now_ms() >= ai_t) { static char o[2048]; lv_mark(); eng1(o, sizeof o, "ai", NULL, NULL, NULL); shout_take(o); ai_t = now_ms() + 700; load_state(); if (!over_ && turn_ == 0) wait_for_player(); if (!over_ && turn_ == 0 && !lv_news()) snprintf(msg, sizeof msg, auto_ ? "Your team is playing. Click to step in" : "Your turn: pick a Tmoji, hop and boop"); else if (!over_ && !lv_news()) snprintf(msg, sizeof msg, "The buddy is playing..."); after(); if (voice_ && turn_ == 0) voice_skip(); }
        if (have_ && running()) poll_keys();
#ifndef TM_NO_PAGE_FOLLOW   /* the negative-test build of case tmojio_driver_pages: the driver stays on its first page */
        page_follow();
#endif
        water_tick();
        /* a command that ends a pick and then returns without redrawing (a refused Boop, Stop, "Wait for the buddy") left the squares on screen with mode_ 0, where no right click could remove them */
        if (drawn_ && !run) mode_ = 0;
        if (drawn_ && !mode_) { project(); dirty = 1; }
        if (dirty) publish();
        usleep(run && have_ && !over_ ? 100000 : 250000);
    }
    { char lg[P + 16]; snprintf(lg, sizeof lg, "%s/driver.log", GDIR); FILE *lf2 = fopen(lg, "a"); if (lf2) { fprintf(lf2, "%ld exit pid=%ld signal=%d owner=%ld ppid=%ld\n", (long)time(NULL), (long)getpid(), (int)sig_, owner, (long)getppid()); fclose(lf2); } }   /* why the driver ended (found 2026-12-27: it was restarted every 30 s) */
    if (drawn_) { mode_ = 0; hilite_refresh(); }
    put_feed("gm_on=\n");
    (void)HOUSE; return 0;
}
