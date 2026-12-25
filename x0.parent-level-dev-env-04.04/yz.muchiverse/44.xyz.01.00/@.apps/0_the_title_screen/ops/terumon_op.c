#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>

static void trim_nl(char *s) {
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == '\n' || s[n - 1] == '\r')) {
        s[n - 1] = '\0';
        n--;
    }
}

static int read_line(FILE *f, char *buf, size_t sz, int *too_long) {
    if (!fgets(buf, (int)sz, f)) return 0;
    size_t n = strlen(buf);
    if (n > 0 && buf[n - 1] == '\n') {
        *too_long = 0;
        trim_nl(buf);
        return 1;
    }
    /* no newline: either EOF last line or too long */
    if (feof(f)) {
        *too_long = 0;
        trim_nl(buf);
        return 1;
    }
    /* too long: consume rest of line */
    *too_long = 1;
    int c;
    while ((c = fgetc(f)) != EOF) {
        if (c == '\n') break;
    }
    buf[0] = '\0';
    return 1;
}

static int parse_int_strict(const char *s, long *out) {
    char *end = NULL;
    errno = 0;
    if (s == NULL || *s == '\0') return 0;
    /* allow leading spaces */
    while (*s == ' ' || *s == '\t') s++;
    if (*s == '\0') return 0;
    /* reject leading +? but numbers may be +3 in deltas; for level allow -? no */
    long v = strtol(s, &end, 10);
    if (errno != 0) return 0;
    if (end == s) return 0;
    while (*end == ' ' || *end == '\t' || *end == '\r' || *end == '\n') end++;
    if (*end != '\0') return 0;
    *out = v;
    return 1;
}

static int split_fields(char *line, char *fields[], int maxf) {
    /* split by " | " */
    int n = 0;
    char *p = line;
    while (*p && n < maxf) {
        fields[n++] = p;
        char *sep = strstr(p, " | ");
        if (!sep) break;
        *sep = '\0';
        p = sep + 3;
    }
    return n;
}

static int stat_index(const char *name) {
    if (strcmp(name, "hp") == 0) return 0;
    if (strcmp(name, "atk") == 0) return 1;
    if (strcmp(name, "def") == 0) return 2;
    if (strcmp(name, "mat") == 0) return 3;
    if (strcmp(name, "mdf") == 0) return 4;
    if (strcmp(name, "agi") == 0) return 5;
    if (strcmp(name, "luk") == 0) return 6;
    return -1;
}

static void clamp_stats(long s[7]) {
    int i;
    for (i = 0; i < 7; i++) {
        if (s[i] < 1) s[i] = 1;
        if (s[i] > 99) s[i] = 99;
    }
}

static int do_stage(const char *species_file, const char *level_str) {
    long level;
    if (!parse_int_strict(level_str, &level)) return 2;
    if (level < 1) return 2;
    FILE *f = fopen(species_file, "r");
    if (!f) return 4;
    char buf[1026];
    int too_long = 0;
    int found = 0;
    long best_min = LONG_MIN;
    char best_label[1026];
    best_label[0] = '\0';
    while (read_line(f, buf, sizeof(buf), &too_long)) {
        if (too_long) continue;
        if (buf[0] == '#' || buf[0] == '\0') continue;
        char line[1026];
        strncpy(line, buf, sizeof(line) - 1);
        line[sizeof(line) - 1] = '\0';
        char *fields[16];
        int nf = split_fields(line, fields, 16);
        if (nf < 5) continue;
        if (strcmp(fields[0], "STAGE") != 0) continue;
        /* STAGE | id | min_level | something | label */
        long min_level;
        if (!parse_int_strict(fields[2], &min_level)) continue;
        if (min_level <= level) {
            if (!found || min_level > best_min) {
                found = 1;
                best_min = min_level;
                strncpy(best_label, fields[4], sizeof(best_label) - 1);
                best_label[sizeof(best_label) - 1] = '\0';
            }
        }
    }
    fclose(f);
    if (found) {
        printf("%s\n", best_label);
        return 0;
    }
    /* no stage matched: print nothing? but level >=1 was valid; probably nothing */
    return 0;
}

static int find_species(const char *species_file, const char *id, long stats[7]) {
    FILE *f = fopen(species_file, "r");
    if (!f) return 4;
    char buf[1026];
    int too_long = 0;
    int found = 0;
    while (read_line(f, buf, sizeof(buf), &too_long)) {
        if (too_long) continue;
        if (buf[0] == '#' || buf[0] == '\0') continue;
        char line[1026];
        strncpy(line, buf, sizeof(line) - 1);
        line[sizeof(line) - 1] = '\0';
        char *fields[32];
        int nf = split_fields(line, fields, 32);
        if (nf < 12) continue;
        if (strcmp(fields[0], "SPECIES") != 0) continue;
        if (strcmp(fields[1], id) != 0) continue;
        /* fields: 0 SPECIES 1 id 2 name 3 color 4 hp 5 atk 6 def 7 mat 8 mdf 9 agi 10 luk 11 color2 */
        long v;
        int ok = 1;
        int i;
        for (i = 0; i < 7; i++) {
            if (!parse_int_strict(fields[4 + i], &v)) { ok = 0; break; }
            stats[i] = v;
        }
        if (ok) { found = 1; break; }
    }
    fclose(f);
    if (found) return 0;
    return 3;
}

static int find_mushroom(const char *mush_file, const char *id, char *kind, size_t ksz,
                         char *sa, size_t sasz, long *da, char *sb, size_t sbsz, long *db) {
    FILE *f = fopen(mush_file, "r");
    if (!f) return 4;
    char buf[1026];
    int too_long = 0;
    int found = 0;
    while (read_line(f, buf, sizeof(buf), &too_long)) {
        if (too_long) continue;
        if (buf[0] == '#' || buf[0] == '\0') continue;
        char line[1026];
        strncpy(line, buf, sizeof(line) - 1);
        line[sizeof(line) - 1] = '\0';
        char *fields[16];
        int nf = split_fields(line, fields, 16);
        if (nf < 8) continue;
        if (strcmp(fields[0], "MUSHROOM") != 0) continue;
        if (strcmp(fields[1], id) != 0) continue;
        /* MUSHROOM | id | name | kind | stat_a | delta_a | stat_b | delta_b | text */
        long va, vb;
        if (!parse_int_strict(fields[5], &va)) continue;
        if (!parse_int_strict(fields[7], &vb)) continue;
        if (va < -99 || va > 99 || vb < -99 || vb > 99) continue; /* a stat caps at 99, so a bigger delta is a bad data row: refuse it (exit 3), never overflow */
        strncpy(kind, fields[3], ksz - 1); kind[ksz - 1] = '\0';
        strncpy(sa, fields[4], sasz - 1); sa[sasz - 1] = '\0';
        strncpy(sb, fields[6], sbsz - 1); sb[sbsz - 1] = '\0';
        *da = va;
        *db = vb;
        found = 1;
        break;
    }
    fclose(f);
    if (found) return 0;
    return 3;
}

static int do_feed(const char *species_file, const char *mush_file, const char *sid, const char *mid) {
    long stats[7];
    int r = find_species(species_file, sid, stats);
    if (r != 0) return r;
    char kind[64], sa[64], sb[64];
    long da = 0, db = 0;
    r = find_mushroom(mush_file, mid, kind, sizeof(kind), sa, sizeof(sa), &da, sb, sizeof(sb), &db);
    if (r != 0) return r;
    int ia = stat_index(sa);
    int ib = stat_index(sb);
    if (ia < 0 || ib < 0) return 3; /* unknown stat name in the data row: refuse, never print a silent no-op */
    if (strcmp(kind, "good") == 0 || strcmp(kind, "bad") == 0) {
        stats[ia] += da;
        stats[ib] += db;
    } else if (strcmp(kind, "weird") == 0) {
        long tmp = stats[ia];
        stats[ia] = stats[ib];
        stats[ib] = tmp;
    } else {
        return 3; /* unknown kind: refuse */
    }
    clamp_stats(stats);
    printf("hp=%ld atk=%ld def=%ld mat=%ld mdf=%ld agi=%ld luk=%ld\n",
           stats[0], stats[1], stats[2], stats[3], stats[4], stats[5], stats[6]);
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 2) return 2;
    /* USAGE: terumon_op <species_file> <mushroom_file> stage <level>
       or     terumon_op <species_file> <mushroom_file> feed <species_id> <mushroom_id> */
    if (argc == 5 && strcmp(argv[3], "stage") == 0) {
        return do_stage(argv[1], argv[4]);
    }
    if (argc == 6 && strcmp(argv[3], "feed") == 0) {
        /* need to check species file opens? find_species will do it */
        /* but also if mushroom file missing we should return 4; find_mushroom does */
        /* order: check species first? either is fine as long as missing file -> 4 */
        return do_feed(argv[1], argv[2], argv[4], argv[5]);
    }
    return 2;
}
