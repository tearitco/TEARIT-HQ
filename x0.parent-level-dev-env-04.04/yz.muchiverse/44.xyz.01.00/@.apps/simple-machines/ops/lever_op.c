/* lever_op.c — lever mechanical-advantage operator (pure C, libm only)
 *
 * An ideal rigid bar is a model; real levers flex (GAME CONVENTION: rigid).
 * Pivot friction is the efficiency rule.
 *
 * usage: lever_op <rules.pdl> solve <d_effort_mm> <d_load_mm> <effort_force_mN> [load_force_mN|-]
 *        lever_op <rules.pdl> measure
 *        lever_op <rules.pdl> spoke
 *
 * Rules file lines look like:  RULE | name | integer
 * Reads lever_eff_pct, lever_ref_de_mm, lever_ref_dl_mm,
 * lever_ref_force_n, lever_arm_max_mm (no numeric constants for these in C).
 *
 * solve: integer (long long) torque-balance math; efficiency applies to
 *   work, not static force. Prints exactly one line:
 *   ma_x1000= load_force_mN= load_disp_ratio_x1000= work_ratio_pct= balanced=
 * measure: reference scenario, |log2| effects for force/motion/energy,
 *   prints three "WEIGHT | name | value" lines (%.4f).
 * spoke: prints the spoke file text with the same weights as measure.
 *
 * Exit 0 ok; exit 2 usage; exit 3 arm <= 0 or > lever_arm_max_mm;
 * exit 9 with a stderr message if any rule is missing.
 */

#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RULE_COUNT 5

static const char *g_rule_names[RULE_COUNT] = {
    "lever_eff_pct",
    "lever_ref_de_mm",
    "lever_ref_dl_mm",
    "lever_ref_force_n",
    "lever_arm_max_mm",
};
static long long g_rule_vals[RULE_COUNT];
static int g_rule_found[RULE_COUNT];

static void skip_ws(char **pp) {
    while (**pp == ' ' || **pp == '\t') {
        (*pp)++;
    }
}

/* Parse one "RULE | name | integer" line. Returns 1 on success. */
static int parse_rule_line(char *line, char *name_out, size_t name_sz,
                           long long *val_out) {
    char *p = line;
    skip_ws(&p);
    if (strncmp(p, "RULE", 4) != 0) {
        return 0;
    }
    p += 4;
    skip_ws(&p);
    if (*p != '|') {
        return 0;
    }
    p++;
    skip_ws(&p);
    char *start = p;
    while (*p && *p != '|' && *p != '\n' && *p != '\r') {
        p++;
    }
    size_t nlen = (size_t)(p - start);
    while (nlen > 0 && (start[nlen - 1] == ' ' || start[nlen - 1] == '\t')) {
        nlen--;
    }
    if (nlen == 0 || nlen >= name_sz) {
        return 0;
    }
    memcpy(name_out, start, nlen);
    name_out[nlen] = '\0';
    if (*p == '|') {
        p++;
    }
    skip_ws(&p);
    char *ep = NULL;
    errno = 0;
    long long v = strtoll(p, &ep, 10);
    if (ep == p || errno == ERANGE) {
        return 0;
    }
    *val_out = v;
    return 1;
}

/* Load all required rules from the rules file. Returns 0 or exit code 9. */
static int load_rules(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) {
        fprintf(stderr, "lever_op: cannot read rules file '%s'\n", path);
        return 9;
    }
    char line[4096];
    while (fgets(line, sizeof line, f)) {
        char name[128];
        long long val;
        if (!parse_rule_line(line, name, sizeof name, &val)) {
            continue;
        }
        for (int i = 0; i < RULE_COUNT; i++) {
            if (!g_rule_found[i] && strcmp(name, g_rule_names[i]) == 0) {
                g_rule_vals[i] = val;
                g_rule_found[i] = 1;
            }
        }
    }
    fclose(f);
    for (int i = 0; i < RULE_COUNT; i++) {
        if (!g_rule_found[i]) {
            fprintf(stderr, "lever_op: missing rule '%s' in '%s'\n",
                    g_rule_names[i], path);
            return 9;
        }
    }
    return 0;
}

/* Parse a decimal integer; 1 on success, 0 on invalid/out-of-range input. */
static int parse_int(const char *s, long long *out) {
    char *ep = NULL;
    errno = 0;
    long long v = strtoll(s, &ep, 10);
    if (ep == s || *ep != '\0' || errno == ERANGE) {
        return 0;
    }
    *out = v;
    return 1;
}

static int usage(const char *prog) {
    fprintf(stderr, "usage: %s <rules.pdl> solve <d_effort_mm> <d_load_mm> "
                    "<effort_force_mN> [load_force_mN|-]\n",
            prog);
    fprintf(stderr, "       %s <rules.pdl> measure\n", prog);
    fprintf(stderr, "       %s <rules.pdl> spoke\n", prog);
    return 2;
}
/* Reference-scenario weights shared by measure and spoke. */
static void compute_weights(double *w_force, double *w_motion,
                            double *w_energy) {
    double de = (double)g_rule_vals[1]; /* lever_ref_de_mm */
    double dl = (double)g_rule_vals[2]; /* lever_ref_dl_mm */
    double eff_pct = (double)g_rule_vals[0]; /* lever_eff_pct */
    double ma = de / dl;
    double effect_force = fabs(log2(ma));
    double effect_motion = fabs(log2(dl / de));
    double effect_energy = fabs(log2(eff_pct / 100.0));
    double mx = effect_force;
    if (effect_motion > mx) {
        mx = effect_motion;
    }
    if (effect_energy > mx) {
        mx = effect_energy;
    }
    if (mx == 0.0) {
        *w_force = 0.0;
        *w_motion = 0.0;
        *w_energy = 0.0;
    } else {
        *w_force = effect_force / mx;
        *w_motion = effect_motion / mx;
        *w_energy = effect_energy / mx;
    }
}

int main(int argc, char **argv) {
    if (argc < 3) {
        return usage(argv[0]);
    }

    int rc = load_rules(argv[1]);
    if (rc != 0) {
        return rc;
    }

    if (strcmp(argv[2], "solve") == 0) {
        if (argc < 6 || argc > 7) {
            return usage(argv[0]);
        }
        long long de, dl, force;
        if (!parse_int(argv[3], &de) || !parse_int(argv[4], &dl) ||
            !parse_int(argv[5], &force)) {
            return usage(argv[0]);
        }
        long long arm_max = g_rule_vals[4]; /* lever_arm_max_mm */
        if (de <= 0 || de > arm_max || dl <= 0 || dl > arm_max) {
            return 3;
        }
        long long ma_x1000 = de * 1000 / dl;
        long long load_force_mN = force * de / dl;
        long long load_disp_ratio_x1000 = dl * 1000 / de;
        long long work_ratio_pct = g_rule_vals[0]; /* lever_eff_pct */
        const char *balanced = "yes";
        if (argc == 7 && strcmp(argv[6], "-") != 0) {
            long long L;
            if (!parse_int(argv[6], &L)) {
                return usage(argv[0]);
            }
            long long effort_torque = force * de;
            long long load_torque = L * dl;
            long long diff = effort_torque - load_torque;
            if (diff < 0) {
                diff = -diff;
            }
            if (diff < dl) {
                balanced = "yes";
            } else if (effort_torque < load_torque) {
                balanced = "tips_load";
            } else {
                balanced = "tips_effort";
            }
        }
        printf("ma_x1000=%lld load_force_mN=%lld load_disp_ratio_x1000=%lld "
               "work_ratio_pct=%lld balanced=%s\n",
               ma_x1000, load_force_mN, load_disp_ratio_x1000,
               work_ratio_pct, balanced);
        return 0;
    }

    /* check <rules> <spokefile> (D221): exit 0 only when the file equals the spoke this op derives from the rules,
     * 1 when it differs, 2 on usage or an unreadable file. The committed weights can therefore never drift: a case runs this. */
    if (strcmp(argv[2], "check") == 0) {
        if (argc != 4) {
            return usage(argv[0]);
        }
        double wf, wm, we;
        compute_weights(&wf, &wm, &we);
        char want[512];
        snprintf(want, sizeof want,
                 "NODE | lever\nKIND | spoke\nN_SLOTS | 8\n"
                 "SLOT | 0 | POINTS_TO=force | WEIGHT=%.4f\n"
                 "SLOT | 1 | POINTS_TO=motion | WEIGHT=%.4f\n"
                 "SLOT | 2 | POINTS_TO=energy | WEIGHT=%.4f\n"
                 "GRADE | 1\n"
                 "# derived by lever_op measure from rules.pdl; a case fails if this file differs\n",
                 wf, wm, we);
        char have[512];
        FILE *f = fopen(argv[3], "r");
        if (!f) {
            fprintf(stderr, "check: cannot read %s\n", argv[3]);
            return 2;
        }
        size_t n = fread(have, 1, sizeof have - 1, f);
        have[n] = 0;
        fclose(f);
        if (strcmp(have, want) != 0) {
            printf("DIFFERS\n");
            return 1;
        }
        printf("same\n");
        return 0;
    }

    if (strcmp(argv[2], "measure") == 0 || strcmp(argv[2], "spoke") == 0) {
        if (argc != 3) {
            return usage(argv[0]);
        }
        double w_force, w_motion, w_energy;
        compute_weights(&w_force, &w_motion, &w_energy);
        if (strcmp(argv[2], "measure") == 0) {
            printf("WEIGHT | force | %.4f\n", w_force);
            printf("WEIGHT | motion | %.4f\n", w_motion);
            printf("WEIGHT | energy | %.4f\n", w_energy);
        } else {
            printf("NODE | lever\n");
            printf("KIND | spoke\n");
            printf("N_SLOTS | 8\n");
            printf("SLOT | 0 | POINTS_TO=force | WEIGHT=%.4f\n", w_force);
            printf("SLOT | 1 | POINTS_TO=motion | WEIGHT=%.4f\n", w_motion);
            printf("SLOT | 2 | POINTS_TO=energy | WEIGHT=%.4f\n", w_energy);
            printf("GRADE | 1\n");
            printf("# derived by lever_op measure from rules.pdl; "
                   "a case fails if this file differs\n");
        }
        return 0;
    }

    return usage(argv[0]);
}

