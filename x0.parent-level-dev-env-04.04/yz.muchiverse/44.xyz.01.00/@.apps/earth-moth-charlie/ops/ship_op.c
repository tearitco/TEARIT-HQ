/* ship_op: one helm for the earth, moon and mars desks.
 * A SHIP row in the ledger is the only pose. The rules file holds the
 * numbers and the home pads. Thrust adds speed along the nose. Stop
 * sets speed to 0 (GAME CONVENTION: no coast; real vacuum would coast).
 * go <body> is one burn: speed must already be at least RULE burn, then
 * the ship is on that body at its pad with speed back at land_speed.
 * exit is refused while speed is above 0.
 *
 *   ship_op <ledger> <rules> seed
 *   ship_op <ledger> <rules> enter|exit|thrust|stop <id>
 *   ship_op <ledger> <rules> yaw|pitch <id> <+/->
 *   ship_op <ledger> <rules> go|land <id> [body]
 *   ship_op <ledger> <rules> mark <deskdir> <body>
 * exit 0 and one status line, or 2 and "REFUSE <why>" on stderr.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NSHIP 8
typedef struct { char id[32], body[32]; int x, y, yaw, pitch, speed, aboard; } Ship;

static int rule_int(const char *path, const char *key, int fallback) {
    FILE *f = fopen(path, "r"); char line[256]; int v = fallback;
    if (!f) return fallback;
    while (fgets(line, sizeof line, f)) {
        char k[64]; int n;
        if (sscanf(line, "RULE | %63s | %d", k, &n) == 2 && strcmp(k, key) == 0) v = n;
    }
    fclose(f); return v;
}

static int load_ships(const char *led, Ship *s, int cap) {
    FILE *f = fopen(led, "r"); char line[256]; int n = 0;
    if (!f) return 0;
    while (fgets(line, sizeof line, f)) {
        Ship t; int x, y, yaw, pitch, speed, aboard;
        if (sscanf(line, "SHIP | %31s | %31s | %d | %d | %d | %d | %d | %d",
                   t.id, t.body, &x, &y, &yaw, &pitch, &speed, &aboard) != 8) continue;
        t.x = x; t.y = y; t.yaw = yaw; t.pitch = pitch; t.speed = speed; t.aboard = aboard;
        int i; for (i = 0; i < n; i++) if (strcmp(s[i].id, t.id) == 0) { s[i] = t; break; }
        if (i == n && n < cap) s[n++] = t;
    }
    fclose(f); return n;
}

static int find_id(Ship *s, int n, const char *id) {
    for (int i = 0; i < n; i++) if (strcmp(s[i].id, id) == 0) return i;
    return -1;
}

static void append_ship(const char *led, const Ship *t) {
    FILE *f = fopen(led, "a");
    if (!f) return;
    fprintf(f, "SHIP | %s | %s | %d | %d | %d | %d | %d | %d\n",
            t->id, t->body, t->x, t->y, t->yaw, t->pitch, t->speed, t->aboard);
    fclose(f);
}

static void say(const Ship *t) {
    printf("%s %s %d %d yaw %d pitch %d speed %d aboard %d\n",
           t->id, t->body, t->x, t->y, t->yaw, t->pitch, t->speed, t->aboard);
}

static int pad_of(const char *rules, const char *body, int *x, int *y) {
    FILE *f = fopen(rules, "r"); char line[256];
    if (!f) return 0;
    while (fgets(line, sizeof line, f)) {
        char b[32]; int px, py;
        if (sscanf(line, "PAD | %31s | %d | %d", b, &px, &py) == 3 && strcmp(b, body) == 0) {
            *x = px; *y = py; fclose(f); return 1;
        }
    }
    fclose(f); return 0;
}

static int seed(const char *led, const char *rules) {
    Ship have[NSHIP]; int n = load_ships(led, have, NSHIP);
    FILE *f = fopen(rules, "r"); char line[256]; int added = 0;
    if (!f) { fprintf(stderr, "REFUSE no-rules\n"); return 2; }
    while (fgets(line, sizeof line, f)) {
        Ship t; memset(&t, 0, sizeof t);
        if (sscanf(line, "SHIP | %31s | %31s | %d | %d", t.id, t.body, &t.x, &t.y) != 4) continue;
        if (find_id(have, n, t.id) >= 0) continue;
        append_ship(led, &t); say(&t); added++;
        if (n < NSHIP) have[n++] = t;
    }
    fclose(f);
    if (!added) printf("seeded 0\n");
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 4) {
        fprintf(stderr, "usage: ship_op <ledger> <rules> seed|enter|exit|yaw|pitch|thrust|stop|go|land|mark ...\n");
        return 2;
    }
    const char *led = argv[1], *rules = argv[2], *cmd = argv[3];
    if (strcmp(cmd, "orbit") == 0) {
        /* Snapshot of LEO. alt is cells above sea radius 92.
         * ISS alt 6 is 420 km (6371 km earth). Hubble alt 8 is about 535 km.
         * webb is Sun-Earth L2, not this orbit, so it is not written.
         * GAME CONVENTION: one frozen angle, not a live clock. */
        if (argc < 5) { fprintf(stderr, "REFUSE orbit-out\n"); return 2; }
        FILE *o = fopen(argv[4], "w"); if (!o) { fprintf(stderr, "REFUSE orbit-open\n"); return 2; }
        const double R = 92.0;
        struct { const char *id; double alt, inc, raan, phase; } named[] = {
            { "iss", 6, 51.6, 0, 20 }, { "hubble", 8, 28.5, 40, 80 }
        };
        for (int n = 0; n < 2; n++) {
            double r = R + named[n].alt, th = named[n].phase * M_PI / 180.0;
            double ic = named[n].inc * M_PI / 180.0, ra = named[n].raan * M_PI / 180.0;
            double x = r * (cos(ra) * cos(th) - sin(ra) * sin(th) * cos(ic));
            double z = r * (sin(ra) * cos(th) + cos(ra) * sin(th) * cos(ic));
            double y = r * (sin(th) * sin(ic));
            fprintf(o, "%s %.2f %.2f %.2f\n", named[n].id, x, y, z);
        }
        for (int i = 0; i < 48; i++) {
            double alt = 5 + (i % 10), inc = (i * 7) % 99, raan = (i * 15) % 360, phase = (i * 11) % 360;
            double r = R + alt, th = phase * M_PI / 180.0, ic = inc * M_PI / 180.0, ra = raan * M_PI / 180.0;
            double x = r * (cos(ra) * cos(th) - sin(ra) * sin(th) * cos(ic));
            double z = r * (sin(ra) * cos(th) + cos(ra) * sin(th) * cos(ic));
            double y = r * (sin(th) * sin(ic));
            fprintf(o, "sat_%02d %.2f %.2f %.2f\n", i + 1, x, y, z);
        }
        fclose(o); printf("orbit 50\n"); return 0;
    }
    if (strcmp(cmd, "seed") == 0) return seed(led, rules);
    if (strcmp(cmd, "mark") == 0) {
        if (argc < 6) { fprintf(stderr, "REFUSE mark-args\n"); return 2; }
        Ship s[NSHIP]; int n = load_ships(led, s, NSHIP); char path[512];
        snprintf(path, sizeof path, "%s/ship.txt", argv[4]);
        FILE *o = fopen(path, "w"); if (!o) { fprintf(stderr, "REFUSE mark-open\n"); return 2; }
        for (int i = 0; i < n; i++) if (strcmp(s[i].body, argv[5]) == 0) fprintf(o, "%d %d\n", s[i].x, s[i].y);
        fclose(o); printf("marked %s\n", argv[5]); return 0;
    }
    if (argc < 5) { fprintf(stderr, "REFUSE need-id\n"); return 2; }
    Ship s[NSHIP]; int n = load_ships(led, s, NSHIP); int i = find_id(s, n, argv[4]);
    if (i < 0) { fprintf(stderr, "REFUSE no-ship\n"); return 2; }
    Ship t = s[i];
    int yaw_step = rule_int(rules, "yaw_step", 15);
    int pitch_step = rule_int(rules, "pitch_step", 10);
    int accel = rule_int(rules, "accel", 1);
    int max_speed = rule_int(rules, "max_speed", 8);
    int land_speed = rule_int(rules, "land_speed", 1);
    int burn = rule_int(rules, "burn", 3);
    if (strcmp(cmd, "enter") == 0) {
        if (t.speed != 0) { fprintf(stderr, "REFUSE moving\n"); return 2; }
        t.aboard = 1;
    } else if (strcmp(cmd, "exit") == 0) {
        if (t.speed > 0) { fprintf(stderr, "REFUSE moving\n"); return 2; }
        t.aboard = 0;
    } else if (strcmp(cmd, "yaw") == 0 || strcmp(cmd, "pitch") == 0 || strcmp(cmd, "thrust") == 0 || strcmp(cmd, "go") == 0) {
        if (!t.aboard) { fprintf(stderr, "REFUSE not-aboard\n"); return 2; }
        if (strcmp(cmd, "yaw") == 0) {
            if (argc < 6) { fprintf(stderr, "REFUSE yaw-sign\n"); return 2; }
            t.yaw += (argv[5][0] == '-') ? -yaw_step : yaw_step;
            if (t.yaw >= 360) t.yaw -= 360;
            if (t.yaw < 0) t.yaw += 360;
        } else if (strcmp(cmd, "pitch") == 0) {
            if (argc < 6) { fprintf(stderr, "REFUSE pitch-sign\n"); return 2; }
            t.pitch += (argv[5][0] == '-') ? -pitch_step : pitch_step;
            if (t.pitch > 60) t.pitch = 60;
            if (t.pitch < -60) t.pitch = -60;
        } else if (strcmp(cmd, "thrust") == 0) {
            t.speed += accel; if (t.speed > max_speed) t.speed = max_speed;
        } else {
            if (argc < 6) { fprintf(stderr, "REFUSE go-body\n"); return 2; }
            if (t.speed < burn) { fprintf(stderr, "REFUSE need-burn\n"); return 2; }
            int px, py; if (!pad_of(rules, argv[5], &px, &py)) { fprintf(stderr, "REFUSE no-body\n"); return 2; }
            snprintf(t.body, sizeof t.body, "%s", argv[5]); t.x = px; t.y = py; t.speed = land_speed;
        }
    } else if (strcmp(cmd, "stop") == 0) {
        if (!t.aboard) { fprintf(stderr, "REFUSE not-aboard\n"); return 2; }
        t.speed = 0;
    } else if (strcmp(cmd, "land") == 0) {
        if (!t.aboard) { fprintf(stderr, "REFUSE not-aboard\n"); return 2; }
        if (t.speed > land_speed) { fprintf(stderr, "REFUSE too-fast\n"); return 2; }
        t.speed = 0;
    } else { fprintf(stderr, "REFUSE bad-verb\n"); return 2; }
    append_ship(led, &t); say(&t); return 0;
}
