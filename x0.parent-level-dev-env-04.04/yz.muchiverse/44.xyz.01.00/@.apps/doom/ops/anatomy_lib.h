/* anatomy_lib.h (2026-12-23, D280): the pure LAYER table reader shared by anatomy_op (the depth and bleed rule) and anatomy_skin_op (the body fill and the wound cut). Text-included, no state: house rule for pure code with 2+ consumers. Row: LAYER | species | part | name | from | to | r | g | b | bleed (see @.apps/doom/anatomy.pdl). */
#ifndef ANATOMY_LIB_H
#define ANATOMY_LIB_H
#define MAXL 128
typedef struct { char sp[24], part[24], name[24]; double from, to, bleed; int rgb[3]; } Layer;
static Layer L[MAXL];
static int nl;
static int num(const char *s, double *o) { char *e; double v = strtod(s, &e); if (e == s || *e) return 0; *o = v; return 1; }
static char *trim(char *s) { while (*s == ' ' || *s == '\t') s++; char *e = s + strlen(s); while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\n' || e[-1] == '\r')) *--e = 0; return s; }
static int load(const char *path) {
    FILE *f = fopen(path, "r");
    char ln[400];
    if (!f) return 3;
    while (fgets(ln, sizeof ln, f)) {
        char *t = trim(ln), *p[12];
        int k = 0;
        if (!*t || *t == '#') continue;
        for (char *c = t;;) { char *b = strchr(c, '|'); if (b) *b = 0; if (k < 12) p[k] = trim(c); k++; if (!b) break; c = b + 1; }
        if (k != 10 || strcmp(p[0], "LAYER") || nl >= MAXL) continue;
        Layer *l = &L[nl];
        if (!num(p[4], &l->from) || !num(p[5], &l->to) || !num(p[9], &l->bleed)) continue;
        l->rgb[0] = atoi(p[6]); l->rgb[1] = atoi(p[7]); l->rgb[2] = atoi(p[8]);
        snprintf(l->sp, sizeof l->sp, "%s", p[1]); snprintf(l->part, sizeof l->part, "%s", p[2]); snprintf(l->name, sizeof l->name, "%s", p[3]);
        nl++;
    }
    fclose(f);
    return 0;
}
static int has_species(const char *sp) { for (int i = 0; i < nl; i++) if (!strcmp(L[i].sp, sp)) return 1; return 0; }
/* the layers that apply to (species, part): specific rows first, an `any` row only when no specific row has its name */
static int applicable(const char *sp, const char *part, int *idx) {
    int n = 0;
    for (int i = 0; i < nl; i++) {
        if (strcmp(L[i].sp, sp)) continue;
        if (!strcmp(L[i].part, part)) { idx[n++] = i; continue; }
        if (strcmp(L[i].part, "any")) continue;
        int shadow = 0;
        for (int j = 0; j < nl; j++) if (!strcmp(L[j].sp, sp) && !strcmp(L[j].part, part) && !strcmp(L[j].name, L[i].name)) shadow = 1;
        if (!shadow) idx[n++] = i;
    }
    return n;
}
#endif
