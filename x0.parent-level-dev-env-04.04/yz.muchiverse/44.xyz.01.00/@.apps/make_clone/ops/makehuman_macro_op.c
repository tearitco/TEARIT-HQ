#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define PREFIX "data/targets/macrodetails/"
#define MAX_FACTORS 32
#define LINE_MAX_LEN 4096

typedef struct {
    const char *name;
    double value;
} Factor;

static double clamp01(double v)
{
    if (v < 0.0)
        return 0.0;
    if (v > 1.0)
        return 1.0;
    return v;
}

static double dmax(double a, double b)
{
    return a > b ? a : b;
}

static double dmin(double a, double b)
{
    return a < b ? a : b;
}

static int parse_number(const char *s, double *out)
{
    char *end = NULL;
    double v;

    if (s == NULL || *s == '\0')
        return 0;
    v = strtod(s, &end);
    if (end == s || *end != '\0')
        return 0;
    *out = v;
    return 1;
}

static void usage(void)
{
    fprintf(stderr,
            "usage: makehuman_macro_op rows <paths> <gender> <age> <weight> "
            "<muscle> <height> <caucasian> <asian> <african> <proportions>\n");
}

static Factor *find_factor(Factor *factors, int count, const char *name)
{
    int i;

    for (i = 0; i < count; i++) {
        if (strcmp(factors[i].name, name) == 0)
            return &factors[i];
    }
    return NULL;
}

static double target_weight(const char *path, Factor *factors, int count)
{
    const char *base;
    char name[LINE_MAX_LEN];
    char *dot;
    char *piece;
    char *save;
    double weight = 1.0;

    base = strrchr(path, '/');
    base = base ? base + 1 : path;

    strncpy(name, base, sizeof(name) - 1);
    name[sizeof(name) - 1] = '\0';

    dot = strstr(name, ".target");
    if (dot != NULL)
        *dot = '\0';

    piece = strtok_r(name, "-", &save);
    while (piece != NULL) {
        Factor *f = find_factor(factors, count, piece);
        if (f != NULL)
            weight *= f->value;
        else
            weight *= 1.0;
        piece = strtok_r(NULL, "-", &save);
    }
    return weight;
}

int main(int argc, char **argv)
{
    double gender, age, weight, muscle, height, caucasian, asian, african,
        proportions;
    double male, female;
    double old, baby, young, child;
    double maxweight, minweight, averageweight;
    double maxmuscle, minmuscle, averagemuscle;
    double maxheight, minheight, averageheight;
    double idealproportions, uncommonproportions;
    Factor factors[MAX_FACTORS];
    int count = 0;
    FILE *fp;
    char line[LINE_MAX_LEN];

    if (argc != 12 || strcmp(argv[1], "rows") != 0) {
        usage();
        return 2;
    }

    if (!parse_number(argv[3], &gender) || !parse_number(argv[4], &age) ||
        !parse_number(argv[5], &weight) || !parse_number(argv[6], &muscle) ||
        !parse_number(argv[7], &height) || !parse_number(argv[8], &caucasian) ||
        !parse_number(argv[9], &asian) || !parse_number(argv[10], &african) ||
        !parse_number(argv[11], &proportions)) {
        usage();
        return 2;
    }

    gender = clamp01(gender);
    age = clamp01(age);
    weight = clamp01(weight);
    muscle = clamp01(muscle);
    height = clamp01(height);
    proportions = clamp01(proportions);

    male = gender;
    female = 1.0 - gender;

    if (age < 0.5) {
        old = 0.0;
        baby = dmax(0.0, 1.0 - age * 5.333);
        young = dmax(0.0, (age - 0.1875) * 3.2);
        child = dmax(0.0, dmin(1.0, 5.333 * age) - young);
    } else {
        child = 0.0;
        baby = 0.0;
        old = dmax(0.0, age * 2.0 - 1.0);
        young = 1.0 - old;
    }

    maxweight = dmax(0.0, weight * 2.0 - 1.0);
    minweight = dmax(0.0, 1.0 - weight * 2.0);
    averageweight = 1.0 - (maxweight + minweight);

    maxmuscle = dmax(0.0, muscle * 2.0 - 1.0);
    minmuscle = dmax(0.0, 1.0 - muscle * 2.0);
    averagemuscle = 1.0 - (maxmuscle + minmuscle);

    maxheight = dmax(0.0, height * 2.0 - 1.0);
    minheight = dmax(0.0, 1.0 - height * 2.0);
    averageheight = (maxheight > minheight) ? 1.0 - maxheight : 1.0 - minheight;

    idealproportions = dmax(0.0, proportions * 2.0 - 1.0);
    uncommonproportions = dmax(0.0, 1.0 - proportions * 2.0);

    factors[count].name = "male";
    factors[count++].value = male;
    factors[count].name = "female";
    factors[count++].value = female;
    factors[count].name = "baby";
    factors[count++].value = baby;
    factors[count].name = "child";
    factors[count++].value = child;
    factors[count].name = "young";
    factors[count++].value = young;
    factors[count].name = "old";
    factors[count++].value = old;
    factors[count].name = "maxweight";
    factors[count++].value = maxweight;
    factors[count].name = "minweight";
    factors[count++].value = minweight;
    factors[count].name = "averageweight";
    factors[count++].value = averageweight;
    factors[count].name = "maxmuscle";
    factors[count++].value = maxmuscle;
    factors[count].name = "minmuscle";
    factors[count++].value = minmuscle;
    factors[count].name = "averagemuscle";
    factors[count++].value = averagemuscle;
    factors[count].name = "maxheight";
    factors[count++].value = maxheight;
    factors[count].name = "minheight";
    factors[count++].value = minheight;
    factors[count].name = "averageheight";
    factors[count++].value = averageheight;
    factors[count].name = "idealproportions";
    factors[count++].value = idealproportions;
    factors[count].name = "uncommonproportions";
    factors[count++].value = uncommonproportions;
    factors[count].name = "caucasian";
    factors[count++].value = caucasian;
    factors[count].name = "asian";
    factors[count++].value = asian;
    factors[count].name = "african";
    factors[count++].value = african;

    fp = fopen(argv[2], "r");
    if (fp == NULL) {
        fprintf(stderr, "cannot open %s\n", argv[2]);
        return 2;
    }

    while (fgets(line, sizeof(line), fp) != NULL) {
        size_t len;
        double w;

        len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r'))
            line[--len] = '\0';

        if (strncmp(line, PREFIX, strlen(PREFIX)) != 0)
            continue;

        w = target_weight(line, factors, count);
        if (w != 0.0)
            printf("%s %.6f\n", line, w);
    }

    fclose(fp);
    return 0;
}
