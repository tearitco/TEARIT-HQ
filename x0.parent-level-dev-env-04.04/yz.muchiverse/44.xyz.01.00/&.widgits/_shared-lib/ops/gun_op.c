/* gun_op - the pure GUN RULES op (2026-12-22, D266). Drafted by a free worker (opencode subq-savant; three parallel drafts all passed gun_judge), read line by line and installed by claude.
 * Holds no state: every verb takes the current numbers and prints the result; all numbers are RULE rows (@.apps/doom/hangar/gun_rules.pdl).
 * Usage: gun_op <rules.pdl> fire <mag> <ammo> <dist> [aim] | reload <mag> <ammo> | kick <age_ms> | lint      (ammo = magazine + reserve)
 *   fire   -> `FIRE mag= ammo= dmg= spread=` (damage falls off linearly from range_full to 0 at range_max; aiming adds aim_range_bonus) or `EMPTY` (exit 1)
 *   reload -> `RELOAD mag= ammo= took= ms=` or `NORELOAD ... why=full|dry` (exit 1)
 *   kick   -> `KICK back_milli= pitch_decideg=` (rise then fall, truncating integer division: the engine view model uses the same formula, bv_render_3d.c bv_draw_hand)
 * Exit 0 ok, 1 a refused action or lint failure, 2 usage / bad argument / bad rules file. Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/gun_op.+x ops/gun_op.c */
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_RULES 256
#define NAME_LEN 128

typedef struct {
    char name[NAME_LEN];
    unsigned long long val;
} Rule;

typedef struct {
    Rule items[MAX_RULES];
    int count;
} RuleSet;

static const char *const REQUIRED[12] = {
    "mag_size", "damage_base", "range_full", "range_max",
    "aim_range_bonus", "spread_hip", "spread_aim", "reload_ms",
    "kick_back_milli", "kick_pitch_decideg", "kick_rise_ms", "kick_fall_ms"
};

enum { LOAD_OK = 0, LOAD_IO = 1, LOAD_BAD = 2 };

static char *trim(char *s)
{
    while (*s != '\0' && isspace((unsigned char)*s))
        s++;
    char *end = s + strlen(s);
    while (end > s && isspace((unsigned char)end[-1]))
        end--;
    *end = '\0';
    return s;
}

static int parse_uint(const char *s, unsigned long long *out)
{
    if (s == NULL || *s == '\0')
        return 0;
    for (const char *p = s; *p != '\0'; p++) {
        if (!isdigit((unsigned char)*p))
            return 0;
    }
    errno = 0;
    char *end = NULL;
    unsigned long long v = strtoull(s, &end, 10);
    if (errno == ERANGE || end == s || *end != '\0')
        return 0;
    *out = v;
    return 1;
}

static int parse_row(char *row, Rule *out)
{
    char *bar1 = strchr(row, '|');
    if (bar1 == NULL)
        return 0;
    *bar1 = '\0';
    char *bar2 = strchr(bar1 + 1, '|');
    if (bar2 == NULL)
        return 0;
    *bar2 = '\0';
    char *field3 = bar2 + 1;
    if (strchr(field3, '|') != NULL)
        return 0;

    char *tag = trim(row);
    char *name = trim(bar1 + 1);
    char *value = trim(field3);

    if (strcmp(tag, "RULE") != 0 || *name == '\0')
        return 0;
    if (strlen(name) + 1 > sizeof out->name)
        return 0;

    unsigned long long v;
    if (!parse_uint(value, &v))
        return 0;

    strcpy(out->name, name);
    out->val = v;
    return 1;
}

static int load_rules(const char *path, RuleSet *rs, char *why, size_t why_len)
{
    FILE *fp = fopen(path, "r");
    if (fp == NULL) {
        snprintf(why, why_len, "cannot open rules file");
        return LOAD_IO;
    }

    rs->count = 0;
    char line[1024];
    int lineno = 0;

    while (fgets(line, sizeof line, fp) != NULL) {
        lineno++;
        char *row = trim(line);
        if (*row == '\0' || *row == '#')
            continue;

        Rule tmp;
        if (!parse_row(row, &tmp)) {
            snprintf(why, why_len, "malformed row at line %d", lineno);
            fclose(fp);
            return LOAD_BAD;
        }
        if (rs->count >= MAX_RULES) {
            snprintf(why, why_len, "too many rules at line %d", lineno);
            fclose(fp);
            return LOAD_BAD;
        }
        rs->items[rs->count++] = tmp;
    }

    fclose(fp);
    return LOAD_OK;
}

static const Rule *find_rule(const RuleSet *rs, const char *name)
{
    for (int i = 0; i < rs->count; i++) {
        if (strcmp(rs->items[i].name, name) == 0)
            return &rs->items[i];
    }
    return NULL;
}

static int need_rules(const char *path, RuleSet *rs)
{
    char why[256];
    int st = load_rules(path, rs, why, sizeof why);
    if (st != LOAD_OK) {
        fprintf(stderr, "ERR %s\n", why);
        return 0;
    }
    for (int i = 0; i < 12; i++) {
        if (find_rule(rs, REQUIRED[i]) == NULL) {
            fprintf(stderr, "ERR missing rule %s\n", REQUIRED[i]);
            return 0;
        }
    }
    return 1;
}

static unsigned long long kick_curve(unsigned long long n,
                                     unsigned long long age,
                                     unsigned long long rise,
                                     unsigned long long fall)
{
    if (age <= rise) {
        if (rise == 0)
            return 0;
        return n * age / rise;
    }
    if (age < rise + fall) {
        if (fall == 0)
            return 0;
        return n * (rise + fall - age) / fall;
    }
    return 0;
}

static int lint_rules(const RuleSet *rs)
{
    for (int i = 0; i < rs->count; i++) {
        for (int j = i + 1; j < rs->count; j++) {
            if (strcmp(rs->items[i].name, rs->items[j].name) == 0) {
                printf("LINT FAIL duplicate rule %s\n", rs->items[i].name);
                return 1;
            }
        }
    }

    for (int i = 0; i < 12; i++) {
        if (find_rule(rs, REQUIRED[i]) == NULL) {
            printf("LINT FAIL missing rule %s\n", REQUIRED[i]);
            return 1;
        }
    }

    unsigned long long mag_size = find_rule(rs, "mag_size")->val;
    unsigned long long range_full = find_rule(rs, "range_full")->val;
    unsigned long long range_max = find_rule(rs, "range_max")->val;
    unsigned long long rise = find_rule(rs, "kick_rise_ms")->val;
    unsigned long long fall = find_rule(rs, "kick_fall_ms")->val;

    if (mag_size == 0) {
        printf("LINT FAIL mag_size must be positive\n");
        return 1;
    }
    if (range_max <= range_full) {
        printf("LINT FAIL range_max must exceed range_full\n");
        return 1;
    }
    if (rise == 0) {
        printf("LINT FAIL kick_rise_ms must be positive\n");
        return 1;
    }
    if (fall == 0) {
        printf("LINT FAIL kick_fall_ms must be positive\n");
        return 1;
    }

    printf("LINT OK rules=%d\n", rs->count);
    return 0;
}

static int usage(void)
{
    fprintf(stderr, "ERR usage\n");
    return 2;
}

int main(int argc, char **argv)
{
    if (argc < 3)
        return usage();

    const char *path = argv[1];
    const char *verb = argv[2];

    if (strcmp(verb, "lint") == 0) {
        if (argc != 3)
            return usage();

        RuleSet rs;
        char why[256];
        int st = load_rules(path, &rs, why, sizeof why);
        if (st == LOAD_IO) {
            fprintf(stderr, "ERR %s\n", why);
            return 2;
        }
        if (st == LOAD_BAD) {
            printf("LINT FAIL %s\n", why);
            return 1;
        }
        return lint_rules(&rs);
    }

    if (strcmp(verb, "fire") == 0) {
        if (argc != 6 && argc != 7)
            return usage();

        int aim = 0;
        if (argc == 7) {
            if (strcmp(argv[6], "aim") != 0) {
                fprintf(stderr, "ERR expected aim\n");
                return 2;
            }
            aim = 1;
        }

        unsigned long long mag, ammo, dist;
        if (!parse_uint(argv[3], &mag) ||
            !parse_uint(argv[4], &ammo) ||
            !parse_uint(argv[5], &dist)) {
            fprintf(stderr, "ERR bad argument\n");
            return 2;
        }
        if (mag > ammo) {
            fprintf(stderr, "ERR mag exceeds ammo\n");
            return 2;
        }

        RuleSet rs;
        if (!need_rules(path, &rs))
            return 2;

        if (mag == 0) {
            printf("EMPTY mag=0 ammo=%llu\n", ammo);
            return 1;
        }

        unsigned long long base = find_rule(&rs, "damage_base")->val;
        unsigned long long range_full = find_rule(&rs, "range_full")->val;
        unsigned long long range_max = find_rule(&rs, "range_max")->val;
        unsigned long long aim_bonus = find_rule(&rs, "aim_range_bonus")->val;

        unsigned long long rf = range_full + (aim ? aim_bonus : 0);
        unsigned long long dmg;
        if (dist >= range_max)
            dmg = 0;
        else if (dist <= rf)
            dmg = base;
        else
            dmg = base * (range_max - dist) / (range_max - rf);

        unsigned long long spread =
            (aim ? find_rule(&rs, "spread_aim") : find_rule(&rs, "spread_hip"))->val;

        printf("FIRE mag=%llu ammo=%llu dmg=%llu spread=%llu\n",
               mag - 1, ammo - 1, dmg, spread);
        return 0;
    }

    if (strcmp(verb, "reload") == 0) {
        if (argc != 5)
            return usage();

        unsigned long long mag, ammo;
        if (!parse_uint(argv[3], &mag) || !parse_uint(argv[4], &ammo)) {
            fprintf(stderr, "ERR bad argument\n");
            return 2;
        }
        if (mag > ammo) {
            fprintf(stderr, "ERR mag exceeds ammo\n");
            return 2;
        }

        RuleSet rs;
        if (!need_rules(path, &rs))
            return 2;

        unsigned long long mag_size = find_rule(&rs, "mag_size")->val;
        unsigned long long reload_ms = find_rule(&rs, "reload_ms")->val;
        unsigned long long reserve = ammo - mag;

        if (mag >= mag_size) {
            printf("NORELOAD mag=%llu ammo=%llu why=full\n", mag, ammo);
            return 1;
        }
        if (reserve == 0) {
            printf("NORELOAD mag=%llu ammo=%llu why=dry\n", mag, ammo);
            return 1;
        }

        unsigned long long take = mag_size - mag;
        if (take > reserve)
            take = reserve;
        printf("RELOAD mag=%llu ammo=%llu took=%llu ms=%llu\n",
               mag + take, ammo, take, reload_ms);
        return 0;
    }

    if (strcmp(verb, "kick") == 0) {
        if (argc != 4)
            return usage();

        unsigned long long age;
        if (!parse_uint(argv[3], &age)) {
            fprintf(stderr, "ERR bad argument\n");
            return 2;
        }

        RuleSet rs;
        if (!need_rules(path, &rs))
            return 2;

        unsigned long long back = find_rule(&rs, "kick_back_milli")->val;
        unsigned long long pitch = find_rule(&rs, "kick_pitch_decideg")->val;
        unsigned long long rise = find_rule(&rs, "kick_rise_ms")->val;
        unsigned long long fall = find_rule(&rs, "kick_fall_ms")->val;

        printf("KICK back_milli=%llu pitch_decideg=%llu\n",
               kick_curve(back, age, rise, fall),
               kick_curve(pitch, age, rise, fall));
        return 0;
    }

    fprintf(stderr, "ERR unknown verb\n");
    return 2;
}
