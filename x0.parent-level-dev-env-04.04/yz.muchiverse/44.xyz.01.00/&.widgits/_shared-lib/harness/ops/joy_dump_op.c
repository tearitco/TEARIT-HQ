/* joy_dump_op (2026-12-23): READ-ONLY raw dump of a Linux joystick device, to learn what a pad really sends (the legend of 2026-09-15 never exercised axes 2 to 5).
 *   joy_dump_op [device]            prints one line per struct js_event: `<ms> init|ev button|axis <number> <value>` until killed (use `timeout N`).
 * The INIT events the kernel sends at open list every axis and button with its resting value. Reading does not disturb khtpm_joystick_daemon (each reader gets its own copy of the stream). */
#include <stdio.h>
#include <string.h>
typedef struct { unsigned int time; short value; unsigned char type; unsigned char number; } JsEvent;
int main(int argc, char **argv) {
    FILE *f = fopen(argc > 1 ? argv[1] : "/dev/input/js0", "rb"); JsEvent e;
    if (!f) { perror("joy_dump_op"); return 3; }
    setvbuf(f, NULL, _IONBF, 0); setvbuf(stdout, NULL, _IOLBF, 0);
    while (fread(&e, sizeof e, 1, f) == 1) printf("%u %s %s %u %d\n", e.time, (e.type & 0x80) ? "init" : "ev", (e.type & 0x7f) == 1 ? "button" : "axis", e.number, e.value);
    return 0;
}
