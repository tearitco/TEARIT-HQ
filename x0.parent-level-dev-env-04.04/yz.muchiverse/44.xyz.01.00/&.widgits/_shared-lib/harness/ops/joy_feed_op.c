/* joy_feed_op (2026-12-23): writes SYNTHETIC Linux joystick events (struct js_event) to a file, so a harness can drive khtpm_joystick_daemon without a pad:
 *   joy_feed_op <out file> <spec> [<spec> ...]      spec = b:<button>:<0|1> (a button press or release) or a:<axis>:<value> (an axis, -32767..32767)
 * The daemon reads the file as if it were /dev/input/js0 (its second argument is the device path); it replays the file after a 300 ms back-off, so a test runs it under `timeout 0.15`
 * to see exactly one pass. Layout (linux/joystick.h): u32 time, s16 value, u8 type (1 button, 2 axis), u8 number = 8 bytes. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct { unsigned int time; short value; unsigned char type; unsigned char number; } JsEvent;
int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: joy_feed_op <out file> b:<n>:<0|1> | a:<n>:<value> ...\n"); return 2; }
    FILE *f = fopen(argv[1], "wb"); if (!f) { perror("joy_feed_op"); return 3; }
    for (int i = 2; i < argc; i++) {
        char k = argv[i][0]; int n, v; JsEvent e; memset(&e, 0, sizeof e);
        if ((k != 'b' && k != 'a') || argv[i][1] != ':' || sscanf(argv[i] + 2, "%d:%d", &n, &v) != 2 || n < 0 || n > 255) { fprintf(stderr, "joy_feed_op: bad spec %s\n", argv[i]); fclose(f); return 2; }
        e.time = (unsigned int)i * 10u; e.value = (short)v; e.type = k == 'b' ? 1 : 2; e.number = (unsigned char)n;
        fwrite(&e, sizeof e, 1, f);
    }
    fclose(f); return 0;
}
