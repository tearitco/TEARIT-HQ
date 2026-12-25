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
#include <errno.h>
#ifndef _WIN32
#include <poll.h>
#include <sys/inotify.h>
#else
#include <windows.h>
#include <mmsystem.h>
#include <xinput.h>
#define rename(a, b) (MoveFileExA((a), (b), MOVEFILE_REPLACE_EXISTING) ? 0 : -1)      /* Linux rename replaces */
#endif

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

/* The button map read from #.desktop. An Xbox pad has other button and axis numbers than the pad joystick_map.pdl was measured with, so it has its own file. */
static const char *g_map = "joystick_map.pdl", *g_map_forced;      /* forced: third argument (tests) */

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
    char path[4096], l[256]; snprintf(path, sizeof(path), "%s/#.desktop/%s", house_root, g_map); FILE *f = fopen(path, "r"); if (!f) return 0; int code = 0;
    while (fgets(l, sizeof l, f)) { char *a = strtok(l, "|"), *b = strtok(NULL, "|"), *c = strtok(NULL, "|"); if (!a || !b || !c) continue; while (*a == ' ') a++; if (strncmp(a, "BUTTON", 6)) continue; if (atoi(b) == n && (b[strspn(b, " ")] >= '0' && b[strspn(b, " ")] <= '9')) { code = atoi(c); break; } }
    fclose(f); return code; }
/* v3 (owner 2026-11-26: "hold arrows to move continuously doesn't work" on the PAD): a pad reports a CHANGE, never a repeat, so a held direction was one step. While a direction stays held the daemon now resends it: first after `first` ms, then every `rate` ms; both are DATA in joystick_map.pdl:  REPEAT | <rate ms> | <first ms>  (no row = 120 / 250, rate 0 = no repeat). Read when a direction is pressed, so an edit applies on the next press. Idle cost unchanged: the wait is timed ONLY while a direction is held, otherwise it blocks in poll with no timeout. */
/* v5 (owner 2026-12-23, MGSV-style pad: "left stick looks, right stick moves, L2 aims, R2 fires or does CQC"): the map is DATA with four row kinds, all re-read on every event so an edit needs no restart.
 *   BUTTON  | n | down_code | up_code      a button press sends down_code; its RELEASE sends up_code (optional; 0 or absent = nothing). Held state is what L2 needs: raise on press, lower on release.
 *   CHORD   | n | held_button | code_if_held | code_if_alone      a button whose meaning depends on another being held (R2 fires while L2 is held, otherwise it is a CQC strike; 0 = nothing yet).
 *   AXISKEY | axis | neg_code | pos_code    any of 8 axes becomes two keys (a stick). Without a row, axes 0 and 1 are the arrows (the D-pad), as before.
 *   REPEAT  | rate_ms | first_ms             a held direction repeats (v3). Every axis that crosses the threshold is also logged in joystick_axes_seen.txt (last 16) so the physical number of a stick can be read, not guessed. */
static int map_find(const char *house_root, const char *kind, int key, int v[3]) {
    char path[4096], l[256]; snprintf(path, sizeof path, "%s/#.desktop/%s", house_root, g_map);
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
    char path[4096], l[256]; *rate = 120; *first = 250; snprintf(path, sizeof(path), "%s/#.desktop/%s", house_root, g_map); FILE *f = fopen(path, "r"); if (!f) return;
    while (fgets(l, sizeof l, f)) { char *a = strtok(l, "|"), *b = strtok(NULL, "|"), *c = strtok(NULL, "|"); if (!a || !b) continue; while (*a == ' ') a++; if (strncmp(a, "REPEAT", 6)) continue; *rate = atoi(b); if (c) *first = atoi(c); break; }
    fclose(f); }
/* The device, behind three calls, so the mapping below is one code path on both systems.
 *   js_open(device)            1 = a pad (or a recorded event file) is there; 0 = not now
 *   js_next(&ev, timeout_ms)   1 = one event, 0 = timeout (-1 = wait for ever), -1 = the pad went away
 *   js_wait_device(device)     sleep until it is worth calling js_open again; 0 = cannot wait, exit */
#ifndef _WIN32
static FILE *g_jf; static int g_ifd = -1;
static int js_open(const char *device) { g_jf = fopen(device, "rb"); if (!g_jf) return 0; setvbuf(g_jf, NULL, _IONBF, 0); return 1; }
static int js_next(JsEvent *ev, int timeout_ms) {
    for (;;) {
        struct pollfd pf = { fileno(g_jf), POLLIN, 0 };
        int pr = poll(&pf, 1, timeout_ms);
        if (pr < 0) { if (errno == EINTR) continue; return -1; }
        if (pr == 0) return 0;
        if (pf.revents & (POLLERR | POLLHUP | POLLNVAL)) return -1;
        return fread(ev, sizeof *ev, 1, g_jf) == 1 ? 1 : -1;
    }
}
static void js_close(void) { fclose(g_jf); g_jf = NULL; }
static int js_wait_device(const char *device) {
    if (g_ifd < 0) {
        g_ifd = inotify_init1(IN_CLOEXEC);
        if (g_ifd >= 0) { char dir[4096]; snprintf(dir, sizeof dir, "%s", device); char *sl = strrchr(dir, '/'); if (sl == dir) sl[1] = 0; else if (sl) *sl = 0; else snprintf(dir, sizeof dir, "."); inotify_add_watch(g_ifd, dir, IN_CREATE | IN_ATTRIB | IN_MOVED_TO); return 1; }      /* return once without sleeping: the pad may have appeared before the watch */
        fprintf(stderr, "khtpm_joystick_daemon: no device at %s and no inotify, exiting\n", device); return 0;
    }
    char nb[4096]; if (read(g_ifd, nb, sizeof nb) < 0 && errno != EINTR) return 0;      /* no pad: sleep in the kernel until something happens in the folder, then try again */
    return 1;
}
#else
/* Windows: winmm's joystick calls, turned into the same events as /dev/input/jsN (axes X Y Z R U V = 0..5, the POV hat drives axes 0 and 1 like the D-pad). `device` "joyN" picks pad N (default 0).
 * A device that is a FILE is read as recorded events and then followed, so the mapping can be tested with no pad. Windows has no arrival notice without a window: with no pad it looks again every 2 s. */
static FILE *g_jf; static UINT g_joy; static JsEvent g_q[64]; static int g_qn, g_qi, g_ax[8]; static DWORD g_btn;
static int js_read_pad(int *ax, DWORD *btn) {
    JOYINFOEX i; memset(&i, 0, sizeof i); i.dwSize = sizeof i; i.dwFlags = JOY_RETURNALL;
    if (joyGetPosEx(g_joy, &i) != JOYERR_NOERROR) return 0;
    JOYCAPSA c; if (joyGetDevCapsA(g_joy, &c, sizeof c) != JOYERR_NOERROR) return 0;
    DWORD raw[6] = { i.dwXpos, i.dwYpos, i.dwZpos, i.dwRpos, i.dwUpos, i.dwVpos };
    int has[6] = { 1, 1, !!(c.wCaps & JOYCAPS_HASZ), !!(c.wCaps & JOYCAPS_HASR), !!(c.wCaps & JOYCAPS_HASU), !!(c.wCaps & JOYCAPS_HASV) };
    for (int a = 0; a < 6; a++) { int v = has[a] ? (int)raw[a] - 32768 : 0; ax[a] = v < -32767 ? -32767 : v > 32767 ? 32767 : v; }
    if ((c.wCaps & JOYCAPS_HASPOV) && i.dwPOV != JOY_POVCENTERED && i.dwPOV < 36000) {
        int d = (int)i.dwPOV / 100;
        if (d > 22 && d < 158) ax[0] = 32767; else if (d > 202 && d < 338) ax[0] = -32767;
        if (d < 68 || d > 292) ax[1] = -32767; else if (d > 112 && d < 248) ax[1] = 32767;
    }
    *btn = i.dwButtons; return 1;
}
/* Xbox pads are read through XInput and numbered as Linux's xpad driver numbers them, so one Xbox map serves both: buttons A0 B1 X2 Y3 LB4 RB5 BACK6 START7, L3 9, R3 10; axes left stick 0 1,
 * right stick 3 4 (up is negative), D-pad 6 7. The triggers are sent as buttons 11 (LT) and 12 (RT) with a press and a release, which the map's BUTTON and CHORD rows need. */
static int g_xi = -1;      /* XInput user index while an Xbox pad is the source, else -1 */
static int xi_read(int *ax, DWORD *btn) {
    XINPUT_STATE s; if (XInputGetState((DWORD)g_xi, &s) != ERROR_SUCCESS) return 0;
    const XINPUT_GAMEPAD *p = &s.Gamepad; WORD w = p->wButtons; DWORD b = 0;
    static const WORD bit[11] = { XINPUT_GAMEPAD_A, XINPUT_GAMEPAD_B, XINPUT_GAMEPAD_X, XINPUT_GAMEPAD_Y, XINPUT_GAMEPAD_LEFT_SHOULDER, XINPUT_GAMEPAD_RIGHT_SHOULDER, XINPUT_GAMEPAD_BACK, XINPUT_GAMEPAD_START, 0, XINPUT_GAMEPAD_LEFT_THUMB, XINPUT_GAMEPAD_RIGHT_THUMB };
    for (int i = 0; i < 11; i++) if (w & bit[i]) b |= 1u << i;
    if (p->bLeftTrigger > 127) b |= 1u << 11;
    if (p->bRightTrigger > 127) b |= 1u << 12;
    int v[8] = { p->sThumbLX, -p->sThumbLY, 0, p->sThumbRX, -p->sThumbRY, 0,
                 (w & XINPUT_GAMEPAD_DPAD_LEFT) ? -32767 : (w & XINPUT_GAMEPAD_DPAD_RIGHT) ? 32767 : 0, (w & XINPUT_GAMEPAD_DPAD_UP) ? -32767 : (w & XINPUT_GAMEPAD_DPAD_DOWN) ? 32767 : 0 };
    for (int a = 0; a < 8; a++) ax[a] = v[a] < -32767 ? -32767 : v[a] > 32767 ? 32767 : v[a];
    *btn = b; return 1;
}
static int js_read(int *ax, DWORD *btn) { if (g_xi >= 0) return xi_read(ax, btn); ax[6] = ax[7] = 0; return js_read_pad(ax, btn); }
static int js_open(const char *device) {
    g_qn = g_qi = 0;
    g_xi = -1; g_map = g_map_forced ? g_map_forced : "joystick_map.pdl";
    if (GetFileAttributesA(device) != INVALID_FILE_ATTRIBUTES) { g_jf = fopen(device, "rb"); return g_jf != NULL; }
    for (int i = 0; i < 4; i++) { g_xi = i; if (xi_read(g_ax, &g_btn)) { if (!g_map_forced) g_map = "joystick_map_xbox.pdl"; return 1; } }      /* an Xbox pad first, whichever slot it has */
    g_xi = -1; g_joy = strncmp(device, "joy", 3) ? 0 : (UINT)atoi(device + 3); g_ax[6] = g_ax[7] = 0;
    return js_read_pad(g_ax, &g_btn);      /* the state at connect is "at rest", not a press */
}
static void js_push(int type, int number, int value) { if (g_qn < 64) { g_q[g_qn].time = GetTickCount(); g_q[g_qn].value = (short)value; g_q[g_qn].type = (unsigned char)type; g_q[g_qn].number = (unsigned char)number; g_qn++; } }
static int js_next(JsEvent *ev, int timeout_ms) {
    DWORD start = GetTickCount();
    for (;;) {
        if (g_jf) { long at = ftell(g_jf); if (fread(ev, sizeof *ev, 1, g_jf) == 1) return 1; clearerr(g_jf); fseek(g_jf, at, SEEK_SET); }
        else {
            if (g_qi < g_qn) { *ev = g_q[g_qi++]; return 1; }
            g_qn = g_qi = 0;
            int ax[8]; DWORD btn; if (!js_read(ax, &btn)) return -1;
            for (int b = 0; b < 32; b++) if (((btn ^ g_btn) >> b) & 1) js_push(JS_EVENT_BUTTON, b, (btn >> b) & 1);
            for (int a = 0; a < 8; a++) if (ax[a] != g_ax[a]) { js_push(JS_EVENT_AXIS, a, ax[a]); g_ax[a] = ax[a]; }
            g_btn = btn;
            if (g_qn) continue;
        }
        if (timeout_ms >= 0 && (int)(GetTickCount() - start) >= timeout_ms) return 0;
        Sleep(g_jf ? 50 : 16);
    }
}
static void js_close(void) { if (g_jf) fclose(g_jf); g_jf = NULL; }
static int js_wait_device(const char *device) { (void)device; Sleep(2000); return 1; }
#endif

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s <house_root> [device]\n", argv[0]);
        return 1;
    }
    const char *house_root = argv[1];
    const char *device = argc > 2 ? argv[2] : "/dev/input/js0";
    if (argc > 3) g_map = g_map_forced = argv[3];

    /* v4 (owner 2026-11-26: "daemon has to restart on plugin or always run, right?"; the pad was unplugged and re-plugged twice that day and the daemon, which used to exit when the device went away, stayed dead both times): the daemon NEVER exits because the pad is missing or went away. One pass of the outer loop = one device session: open, read until the read fails (unplug), wait, open again. While the device is absent it BLOCKS in read() on an inotify watch of the device's folder (no timer, no wakeups, zero cpu); the watch is made BEFORE the first open, so a device that appears between a failed open and the wait is never missed. IN_ATTRIB is watched too: udev sets the permissions (the ACL) just after the node appears, and an open before that fails with EACCES. A FIFO as the device (the harness) works the same way: open blocks until a writer comes. */
    for (;;) {
    if (!js_open(device)) { if (!js_wait_device(device)) return 0; continue; }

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
        int pr = js_next(&ev, held ? (fired ? rep_rate : rep_first) : -1);      /* held: wake for the next repeat; else block with no timer */
        if (pr < 0) break;
        if (pr == 0) {      /* a direction is still held: send it again */
            for (int a = 0; a < 8; a++) if (zone[a] && hcode[a] > 0) append_key(house_root, hcode[a]);
            fired = 1; continue; }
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
    js_close();
    usleep(300000);      /* the session ended (unplug or read error): a short back-off so a half-dead node can never spin, then the outer loop waits for the pad again */
    }
}
