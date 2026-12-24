/*
 * khtpm_joystick_daemon.c - house-wide joystick arrow input, v1.
 *
 * REAL, NEW 2026-09-15, direct live request ("we want to make sure
 * entire x11-hq house has ability to use joystick arrows for input...
 * up down left right should be mapped like arrow behavior in 1.tmpos.
 * the rest can be done later") - v1 scope is arrows only (axis 0/1);
 * buttons/.pdl remap are real, deliberate follow-up work, not stubbed
 * silently - see 08-roadmap/design-docs/JOYSTICK-INPUT-HOUSE-WIDE-
 * DESIGN.md for the full plan this is step 1 of.
 *
 * Reads the raw Linux joystick API (struct js_event off /dev/input/
 * jsN - NOT SDL/evdev/XInput2), same API the sibling prototype tree
 * 1.TPMOS_c_+rmmp.0103.0001's own pieces/joystick/plugins/
 * joystick_input.c uses (confirmed via direct code read - this is a
 * fresh implementation for this house, not a copy of that file, but
 * the axis-threshold/hysteresis numbers below match its real,
 * confirmed-working values). Live-verified against real hardware this
 * session (a USB Gamepad at /dev/input/js0, 6 axes/12 buttons per
 * JSIOCGAXES/JSIOCGBUTTONS - its D-pad reports on axis 0 (left/right,
 * negative=LEFT/positive=RIGHT) and axis 1 (up/down, negative=UP/
 * positive=DOWN), full ±32767/0 swing, no intermediate values - a
 * live capture confirmed this sign convention directly, not assumed).
 *
 * REAL FIX 2026-09-15, direct live report ("the joy keys should be
 * consumed and interpreted from same file as arrow keys, just like in
 * tpmos. is that std?") - yes. First version of this daemon wrote to
 * a new shared house-wide file with each window self-gating on its
 * own focus flag; scrapped in favor of this, which writes directly
 * into the SAME per-pid relay file real arrow-key relay/agent testing
 * already uses and already proved reliable:
 *   #.desktop/entity_menu_history/<pid>.txt
 * using the same reserved codes every khtpm_core_render.c window's
 * poll_agent_history() already understands (200/201/202/203 =
 * Up/Down/Left/Right) - so a focused window needs ZERO new
 * consumption code; it already polls its own file every tick.
 * The daemon resolves WHICH pid to target by reading a tiny, universal
 * marker file every window's own redraw() now writes while it
 * genuinely holds real X focus (the same focus_win==win check the
 * "^"/"." title indicator already uses):
 *   #.desktop/joystick_focused_pid.txt
 *
 * Threshold/hysteresis matches the TPMOS reference's own real,
 * confirmed values (THRESHOLD 16384, deadzone THRESHOLD/2) - avoids
 * repeat-spam on a held axis without needing a timer.
 */
#define _GNU_SOURCE /* strtok_r, fileno, usleep need POSIX names; the build uses -std=c11 (strict), which hides them */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <sys/stat.h>
#include <poll.h>
#include <sys/inotify.h>
#include <errno.h>

typedef struct {
    unsigned int time;
    short value;
    unsigned char type;
    unsigned char number;
} JsEvent;

#define JS_EVENT_BUTTON 0x01
#define JS_EVENT_AXIS   0x02
#define JS_EVENT_INIT   0x80

#define THRESHOLD      16384
#define DEADZONE       (THRESHOLD / 2)

#define KEY_UP    200
#define KEY_DOWN  201
#define KEY_LEFT  202
#define KEY_RIGHT 203

/* Reads the tiny "who last painted itself as focused" marker - see
 * this file's own header comment. Returns 0 if no window has ever
 * claimed focus yet (nothing to target - a real, harmless startup
 * state, not an error). */
static int read_focused_pid(const char *house_root) {
    char path[4096];
    snprintf(path, sizeof(path), "%s/#.desktop/joystick_focused_pid.txt", house_root);
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    int pid = 0;
    if (fscanf(f, "%d", &pid) != 1) pid = 0;
    fclose(f);
    return pid;
}

static void append_key(const char *house_root, int code) {
    int pid = read_focused_pid(house_root);
    if (pid <= 0) return; /* nothing focused - drop it, same as a keypress with no window to receive it */
    char path[4096];
    snprintf(path, sizeof(path), "%s/#.desktop/entity_menu_history/%d.txt", house_root, pid);
    FILE *f = fopen(path, "a");
    if (!f) return;
    fprintf(f, "KEY_PRESSED: %d\n", code);
    fclose(f);
}

/* v2 (owner 2026-11-26: "nothing is mapped to enter yet"): BUTTONS. Every button press is (1) remembered as one line in #.desktop/joystick_buttons_seen.txt, the LAST 16 only (a cap by construction, rewritten whole), so the owner can press a button at any time and an agent reads which number it was, and (2) turned into a key if #.desktop/joystick_map.pdl has a row `BUTTON | <number> | <key code>` (the file is read on every press, so a remap needs no restart; no row = no key, nothing is invented). Design: 08-roadmap/design-docs/JOYSTICK-INPUT-HOUSE-WIDE-DESIGN.md section 3. */
static void note_button(const char *house_root, int n) {
    char path[4096], tmp[4200], keep[16][32]; int cnt = 0;
    snprintf(path, sizeof(path), "%s/#.desktop/joystick_buttons_seen.txt", house_root); snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    FILE *f = fopen(path, "r"); if (f) { char l[64]; while (fgets(l, sizeof l, f)) { l[strcspn(l, "\r\n")] = 0; if (cnt == 15) { memmove(keep[0], keep[1], 15 * 32); cnt = 14; } snprintf(keep[cnt++], 32, "%.31s", l); } fclose(f); }
    f = fopen(tmp, "w"); if (!f) return; for (int i = 0; i < cnt; i++) fprintf(f, "%s\n", keep[i]); fprintf(f, "button %d\n", n); fclose(f); rename(tmp, path); }
static int __attribute__((unused)) mapped_code(const char *house_root, int n) {
    char path[4096], l[256]; snprintf(path, sizeof(path), "%s/#.desktop/joystick_map.pdl", house_root); FILE *f = fopen(path, "r"); if (!f) return 0; int code = 0;
    while (fgets(l, sizeof l, f)) { char *a = strtok(l, "|"), *b = strtok(NULL, "|"), *c = strtok(NULL, "|"); if (!a || !b || !c) continue; while (*a == ' ') a++; if (strncmp(a, "BUTTON", 6)) continue; if (atoi(b) == n && (b[strspn(b, " ")] >= '0' && b[strspn(b, " ")] <= '9')) { code = atoi(c); break; } }
    fclose(f); return code; }
/* v3 (owner 2026-11-26: "hold arrows to move continuously doesn't work" on the PAD): a pad reports a CHANGE, never a repeat, so a held direction was one step. While a direction stays held the daemon now resends it: first after `first` ms, then every `rate` ms; both are DATA in joystick_map.pdl:  REPEAT | <rate ms> | <first ms>  (no row = 120 / 250, rate 0 = no repeat). Read when a direction is pressed, so an edit applies on the next press. Idle cost unchanged: the wait is timed ONLY while a direction is held, otherwise it blocks in poll with no timeout. */
/* v5 (owner 2026-12-23, MGSV-style pad: "left stick looks, right stick moves, L2 aims, R2 fires or does CQC"): the map is DATA with four row kinds, all re-read on every event so an edit needs no restart.
 *   BUTTON  | n | down_code | up_code      a button press sends down_code; its RELEASE sends up_code (optional; 0 or absent = nothing). Held state is what L2 needs: raise on press, lower on release.
 *   CHORD   | n | held_button | code_if_held | code_if_alone      a button whose meaning depends on another being held (R2 fires while L2 is held, otherwise it is a CQC strike; 0 = nothing yet).
 *   AXISKEY | axis | neg_code | pos_code    any of 8 axes becomes two keys (a stick). Without a row, axes 0 and 1 are the arrows (the D-pad), as before.
 *   REPEAT  | rate_ms | first_ms             a held direction repeats (v3). Every axis that crosses the threshold is also logged in joystick_axes_seen.txt (last 16) so the physical number of a stick can be read, not guessed. */
static int map_find(const char *house_root, const char *kind, int key, int v[3]) {
    char path[4096], l[256]; snprintf(path, sizeof path, "%s/#.desktop/joystick_map.pdl", house_root);
    FILE *f = fopen(path, "r"); if (!f) return 0;
    int found = 0; v[0] = v[1] = v[2] = -1;
    while (!found && fgets(l, sizeof l, f)) {
        char *save = NULL, *t[5]; int nt = 0; size_t kl = strlen(kind);
        if (l[0] == '#') continue;
        for (char *p = strtok_r(l, "|\r\n", &save); p && nt < 5; p = strtok_r(NULL, "|\r\n", &save)) { while (*p == ' ') p++; t[nt++] = p; }
        if (nt < 2 || strncmp(t[0], kind, kl) || (t[0][kl] != ' ' && t[0][kl] != 0) || t[1][0] < '0' || t[1][0] > '9' || atoi(t[1]) != key) continue;
        for (int i = 0; i < 3; i++) v[i] = (nt > 2 + i && t[2 + i][0] >= '0' && t[2 + i][0] <= '9') ? atoi(t[2 + i]) : -1;
        found = 1;
    }
    fclose(f); return found;
}
static void note_axis(const char *house_root, int axis, int zone) {
    char path[4096], tmp[4200], keep[16][32]; int cnt = 0; snprintf(path, sizeof path, "%s/#.desktop/joystick_axes_seen.txt", house_root); snprintf(tmp, sizeof tmp, "%s.tmp", path);
    FILE *f = fopen(path, "r"); if (f) { char l[64]; while (fgets(l, sizeof l, f)) { l[strcspn(l, "\r\n")] = 0; if (cnt == 15) { memmove(keep[0], keep[1], 15 * 32); cnt = 14; } snprintf(keep[cnt++], 32, "%s", l); } fclose(f); }
    f = fopen(tmp, "w"); if (!f) return; for (int i = 0; i < cnt; i++) fprintf(f, "%s\n", keep[i]); fprintf(f, "axis %d %s\n", axis, zone < 0 ? "neg" : "pos"); fclose(f); rename(tmp, path); }
static void load_repeat(const char *house_root, int *rate, int *first) {
    char path[4096], l[256]; *rate = 120; *first = 250; snprintf(path, sizeof(path), "%s/#.desktop/joystick_map.pdl", house_root); FILE *f = fopen(path, "r"); if (!f) return;
    while (fgets(l, sizeof l, f)) { char *a = strtok(l, "|"), *b = strtok(NULL, "|"), *c = strtok(NULL, "|"); if (!a || !b) continue; while (*a == ' ') a++; if (strncmp(a, "REPEAT", 6)) continue; *rate = atoi(b); if (c) *first = atoi(c); break; }
    fclose(f); }
int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s <house_root> [device]\n", argv[0]);
        return 1;
    }
    const char *house_root = argv[1];
    const char *device = argc > 2 ? argv[2] : "/dev/input/js0";

    /* v4 (owner 2026-11-26: "daemon has to restart on plugin or always run, right?"; the pad was unplugged and re-plugged twice that day and the daemon, which used to exit when the device went away, stayed dead both times): the daemon NEVER exits because the pad is missing or went away. One pass of the outer loop = one device session: open, read until the read fails (unplug), wait, open again. While the device is absent it BLOCKS in read() on an inotify watch of the device's folder (no timer, no wakeups, zero cpu); the watch is made BEFORE the first open, so a device that appears between a failed open and the wait is never missed. IN_ATTRIB is watched too: udev sets the permissions (the ACL) just after the node appears, and an open before that fails with EACCES. A FIFO as the device (the harness) works the same way: open blocks until a writer comes. */
    int ifd = inotify_init1(IN_CLOEXEC);
    if (ifd >= 0) { char dir[4096]; snprintf(dir, sizeof dir, "%s", device); char *sl = strrchr(dir, '/'); if (sl == dir) sl[1] = 0; else if (sl) *sl = 0; else snprintf(dir, sizeof dir, "."); inotify_add_watch(ifd, dir, IN_CREATE | IN_ATTRIB | IN_MOVED_TO | IN_DELETE); }
    for (;;) {
    FILE *jf = fopen(device, "rb");
    if (!jf) {
        if (ifd < 0) { fprintf(stderr, "khtpm_joystick_daemon: no device at %s and no inotify, exiting\n", device); return 0; }
        char nb[4096]; if (read(ifd, nb, sizeof nb) < 0 && errno != EINTR) return 0;      /* no pad: sleep in the kernel until something happens in the folder, then try again */
        continue;
    }
    setvbuf(jf, NULL, _IONBF, 0);

    /* Real, small state machine per axis: last "zone" (neg/zero/pos)
     * with hysteresis, so a held axis emits ONE KEY_PRESSED on the
     * crossing, not a flood every event - same real problem/fix the
     * TPMOS reference's own THRESHOLD/DEADZONE pair solves. A new session
     * starts at rest (a pad re-plugged with a direction held is not "held"). */
    int zone[8] = { 0 }, hcode[8] = { 0 }, held_btn[32] = { 0 };   /* v5: per-axis zone (-1, 0, +1) and the key it sent, per-button held state */

    JsEvent ev;
    int rep_rate = 0, rep_first = 0, fired = 0;      /* the repeat of a held direction (v3) */
    for (;;) {
        int held = 0;
        for (int a = 0; a < 8; a++) if (zone[a] && hcode[a] > 0) held = 1;
        held = held && rep_rate > 0;
        struct pollfd pf = { fileno(jf), POLLIN, 0 };
        int pr = poll(&pf, 1, held ? (fired ? rep_rate : rep_first) : -1);      /* held: wake for the next repeat; else block with no timer */
        if (pr < 0) { if (errno == EINTR) continue; break; }
        if (pr == 0) {      /* a direction is still held: send it again */
            for (int a = 0; a < 8; a++) if (zone[a] && hcode[a] > 0) append_key(house_root, hcode[a]);
            fired = 1; continue; }
        if (pf.revents & (POLLERR | POLLHUP | POLLNVAL)) break;
        if (fread(&ev, sizeof(ev), 1, jf) != 1) break;
        if (ev.type & JS_EVENT_INIT) continue;
        unsigned char type = ev.type & ~JS_EVENT_INIT;
        if (type == JS_EVENT_BUTTON) {
            int n = ev.number, v[3];
            if (n >= 32) continue;
            if (ev.value == 1) {
                note_button(house_root, n); held_btn[n] = 1;
                if (map_find(house_root, "CHORD", n, v)) { int code = (v[0] >= 0 && v[0] < 32 && held_btn[v[0]]) ? v[1] : v[2]; if (code > 0) append_key(house_root, code); }
                else if (map_find(house_root, "BUTTON", n, v) && v[0] > 0) append_key(house_root, v[0]);
            } else { held_btn[n] = 0; if (map_find(house_root, "BUTTON", n, v) && v[1] > 0) append_key(house_root, v[1]); }
            continue;
        }
        if (type != JS_EVENT_AXIS || ev.number >= 8) continue;
        int a = ev.number, nz = zone[a];
        if (ev.value < -THRESHOLD) nz = -1;
        else if (ev.value > THRESHOLD) nz = 1;
        else if (ev.value > -DEADZONE && ev.value < DEADZONE) nz = 0;
        if (nz == zone[a]) continue;
        zone[a] = nz; fired = 0; hcode[a] = 0;
        if (!nz) continue;
        load_repeat(house_root, &rep_rate, &rep_first);
        note_axis(house_root, a, nz);
        { int v[3], neg = a == 0 ? KEY_LEFT : a == 1 ? KEY_UP : 0, pos = a == 0 ? KEY_RIGHT : a == 1 ? KEY_DOWN : 0;
          if (map_find(house_root, "AXISKEY", a, v)) { neg = v[0] > 0 ? v[0] : 0; pos = v[1] > 0 ? v[1] : 0; }
          hcode[a] = nz < 0 ? neg : pos; }
        if (hcode[a] > 0) append_key(house_root, hcode[a]);
    }
    fclose(jf);
    usleep(300000);      /* the session ended (unplug or read error): a short back-off so a half-dead node can never spin, then the outer loop waits for the pad again */
    }
}
