/* smelt_op - deterministic smelting table, checker, recipe generator and feedback writer.
 *
 * Usage: smelt_op <smelting.pdl> <elements.pdl> check
 *        smelt_op <smelting.pdl> <elements.pdl> table
 *        smelt_op <smelting.pdl> <elements.pdl> gen <out.pdl>
 *        smelt_op <smelting.pdl> <elements.pdl> iron_class <percent>
 *        smelt_op <smelting.pdl> <elements.pdl> feedback <out.txt>
 *        smelt_op <smelting.pdl> <elements.pdl> words <out.cand>
 *   Exit 0 ok, 1 when check finds a problem, 2 usage or unreadable file.
 *
 * Parsing: rows are fields separated by " | " (space pipe space), each field trimmed;
 *   lines starting with # and blank lines are ignored.
 *   elements.pdl rows: ELEMENT | Z | symbol | name | protons | neutrons | mass_number
 *   smelting.pdl rows:
 *     METAL | id | symbol | ore_item | ore_formula | melt_c | smelt_c | density | ingot_atoms | note
 *     FUEL | item | max_c | note
 *     REACTION | id | reactants | products | note
 *     REACTION_OF | metal id | reaction id
 *     ALLOY | id | metal:percent,metal:percent | melt_c | note
 *     STEEL | min | max
 *     COLOR | metal id | metal_hex | mineral_hex | metal colour name | mineral colour name | source
 *     WORDWEIGHT | kind | weight
 * Formulas: element symbols (one uppercase letter plus an optional lowercase letter) each
 *   followed by an optional integer count (default 1); no brackets. Reactants and products
 *   are sums like "2 Fe2O3 + 3 C": terms separated by " + ", each with an optional integer
 *   coefficient (default 1) then a formula.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o smelt_op smelt_op.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define L 8192
#define MAX_ELEMENTS 256
#define MAX_METALS 32
#define MAX_FUELS 16
#define MAX_REACTIONS 32
#define MAX_ALLOYS 16
#define MAX_REACTION_OF 128
#define MAX_COLORS 32
#define MAX_WORDWEIGHTS 8
#define MAX_PARTS 16
#define MAX_TERMS 64
#define MAX_ELEMS 64

typedef struct { char sym[4]; char name[32]; long mass; } Element;
typedef struct {
    char id[64]; char symbol[8]; char ore_item[64]; char ore_formula[65];
    double melt_c; double smelt_c; double density; long ingot_atoms;
} Metal;
typedef struct { char item[64]; double max_c; } Fuel;
typedef struct {
    char id[64]; char reactants[1024]; char products[1024];
    int unknown; int balanced;
} Reaction;
typedef struct { char metal_id[64]; char reaction_id[64]; } ReactionOf;
typedef struct {
    char metal_id[64]; char metal_hex[64]; char mineral_hex[64];
    char metal_name[128]; char mineral_name[128];
} ColorRow;
typedef struct { char kind[32]; char weight[32]; } WordWeight;
typedef struct { char id[64]; char parts[512]; double melt_c; } Alloy;
typedef struct { char metal[64]; double percent; } AlloyPart;
typedef struct { char sym[4]; long count; } ElemCount;
typedef struct { long coeff; char formula[256]; } Term;

static Element elements[MAX_ELEMENTS];
static int n_elements = 0;
static Metal metals[MAX_METALS];
static int n_metals = 0;
static Fuel fuels[MAX_FUELS];
static int n_fuels = 0;
static Reaction reactions[MAX_REACTIONS];
static int n_reactions = 0;
static ReactionOf reaction_of[MAX_REACTION_OF];
static int n_reaction_of = 0;
static Alloy alloys[MAX_ALLOYS];
static int n_alloys = 0;
static ColorRow colors[MAX_COLORS];
static int n_colors = 0;
static WordWeight wordweights[MAX_WORDWEIGHTS];
static int n_wordweights = 0;
static double steel_min = 0.0, steel_max = 0.0;
static int have_steel = 0;
static int limit_error = 0;

static void copy_str(char *dst, size_t sz, const char *src) {
    if (sz) snprintf(dst, sz, "%s", src);
}
static char *trim(char *s) {
    while (*s && isspace((unsigned char)*s)) s++;
    size_t n = strlen(s);
    while (n > 0 && isspace((unsigned char)s[n - 1])) s[--n] = '\0';
    return s;
}
static double dabs(double x) { return x < 0 ? -x : x; }
static int split_fields(char *line, char **fields, int max_fields) {
    int n = 0;
    char *p = line;
    while (n < max_fields) {
        fields[n++] = p;
        char *bar = strchr(p, '|');
        if (!bar) break;
        *bar = '\0';
        p = bar + 1;
    }
    for (int i = 0; i < n; i++) fields[i] = trim(fields[i]);
    return n;
}
static int find_element(const char *sym) {
    for (int i = 0; i < n_elements; i++) if (!strcmp(elements[i].sym, sym)) return i;
    return -1;
}
static int find_metal(const char *id) {
    for (int i = 0; i < n_metals; i++) if (!strcmp(metals[i].id, id)) return i;
    return -1;
}
static int find_reaction(const char *id) {
    for (int i = 0; i < n_reactions; i++) if (!strcmp(reactions[i].id, id)) return i;
    return -1;
}
static int find_color(const char *metal_id) {
    for (int i = 0; i < n_colors; i++) if (!strcmp(colors[i].metal_id, metal_id)) return i;
    return -1;
}
static const char *find_wordweight(const char *kind) {
    for (int i = 0; i < n_wordweights; i++) if (!strcmp(wordweights[i].kind, kind)) return wordweights[i].weight;
    return NULL;
}
static int valid_hex(const char *s) {
    if (strlen(s) != 7 || s[0] != '#') return 0;
    for (int i = 1; i < 7; i++) if (!isxdigit((unsigned char)s[i])) return 0;
    return 1;
}

static int load_elements(const char *path) {
    char line[L];
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    n_elements = 0;
    while (fgets(line, sizeof line, f)) {
        char *p = line;
        while (*p && isspace((unsigned char)*p)) p++;
        if (!*p || *p == '#') continue;
        char *fields[16];
        int nf = split_fields(line, fields, 16);
        if (nf < 1 || strcmp(fields[0], "ELEMENT")) continue;
        if (nf < 7) { fclose(f); return 0; }
        if (n_elements >= MAX_ELEMENTS) { fclose(f); return 0; }
        copy_str(elements[n_elements].sym, sizeof elements[n_elements].sym, fields[2]);
        copy_str(elements[n_elements].name, sizeof elements[n_elements].name, fields[3]);
        elements[n_elements].mass = strtol(fields[6], NULL, 10);
        n_elements++;
    }
    fclose(f);
    return n_elements > 0;
}

static int load_smelting(const char *path) {
    char line[L];
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    n_metals = n_fuels = n_reactions = n_reaction_of = n_alloys = n_colors = n_wordweights = 0;
    have_steel = 0;
    while (fgets(line, sizeof line, f)) {
        char *p = line;
        while (*p && isspace((unsigned char)*p)) p++;
        if (!*p || *p == '#') continue;
        char *fields[16];
        int nf = split_fields(line, fields, 16);
        if (nf < 1) continue;
        if (!strcmp(fields[0], "METAL")) {
            if (nf < 9) { fclose(f); return 0; }
            if (n_metals >= MAX_METALS) { fclose(f); return 0; }
            if (strlen(fields[4]) > 64) { fclose(f); return 0; }
            Metal *m = &metals[n_metals++];
            copy_str(m->id, sizeof m->id, fields[1]);
            copy_str(m->symbol, sizeof m->symbol, fields[2]);
            copy_str(m->ore_item, sizeof m->ore_item, fields[3]);
            copy_str(m->ore_formula, sizeof m->ore_formula, fields[4]);
            m->melt_c = strtod(fields[5], NULL);
            m->smelt_c = strtod(fields[6], NULL);
            m->density = strtod(fields[7], NULL);
            m->ingot_atoms = strtol(fields[8], NULL, 10);
        } else if (!strcmp(fields[0], "FUEL")) {
            if (nf < 3) { fclose(f); return 0; }
            if (n_fuels >= MAX_FUELS) { fclose(f); return 0; }
            Fuel *fu = &fuels[n_fuels++];
            copy_str(fu->item, sizeof fu->item, fields[1]);
            fu->max_c = strtod(fields[2], NULL);
        } else if (!strcmp(fields[0], "REACTION")) {
            if (nf < 4) { fclose(f); return 0; }
            if (n_reactions >= MAX_REACTIONS) { fclose(f); return 0; }
            if (strlen(fields[2]) >= sizeof reactions[0].reactants ||
                strlen(fields[3]) >= sizeof reactions[0].products) { fclose(f); return 0; }
            Reaction *r = &reactions[n_reactions++];
            copy_str(r->id, sizeof r->id, fields[1]);
            copy_str(r->reactants, sizeof r->reactants, fields[2]);
            copy_str(r->products, sizeof r->products, fields[3]);
            r->unknown = 0;
            r->balanced = 0;
        } else if (!strcmp(fields[0], "REACTION_OF")) {
            if (nf < 3) { fclose(f); return 0; }
            if (n_reaction_of >= MAX_REACTION_OF) { fclose(f); return 0; }
            copy_str(reaction_of[n_reaction_of].metal_id, sizeof reaction_of[n_reaction_of].metal_id, fields[1]);
            copy_str(reaction_of[n_reaction_of].reaction_id, sizeof reaction_of[n_reaction_of].reaction_id, fields[2]);
            n_reaction_of++;
        } else if (!strcmp(fields[0], "ALLOY")) {
            if (nf < 4) { fclose(f); return 0; }
            if (n_alloys >= MAX_ALLOYS) { fclose(f); return 0; }
            Alloy *a = &alloys[n_alloys++];
            copy_str(a->id, sizeof a->id, fields[1]);
            copy_str(a->parts, sizeof a->parts, fields[2]);
            a->melt_c = strtod(fields[3], NULL);
        } else if (!strcmp(fields[0], "STEEL")) {
            if (nf < 3) { fclose(f); return 0; }
            steel_min = strtod(fields[1], NULL);
            steel_max = strtod(fields[2], NULL);
            have_steel = 1;
        } else if (!strcmp(fields[0], "COLOR")) {
            if (nf < 6) { fclose(f); return 0; }
            if (n_colors >= MAX_COLORS) { fclose(f); return 0; }
            ColorRow *c = &colors[n_colors++];
            copy_str(c->metal_id, sizeof c->metal_id, fields[1]);
            copy_str(c->metal_hex, sizeof c->metal_hex, fields[2]);
            copy_str(c->mineral_hex, sizeof c->mineral_hex, fields[3]);
            copy_str(c->metal_name, sizeof c->metal_name, fields[4]);
            copy_str(c->mineral_name, sizeof c->mineral_name, fields[5]);
        } else if (!strcmp(fields[0], "WORDWEIGHT")) {
            if (nf < 3) { fclose(f); return 0; }
            if (n_wordweights >= MAX_WORDWEIGHTS) { fclose(f); return 0; }
            copy_str(wordweights[n_wordweights].kind, sizeof wordweights[n_wordweights].kind, fields[1]);
            copy_str(wordweights[n_wordweights].weight, sizeof wordweights[n_wordweights].weight, fields[2]);
            n_wordweights++;
        } else {
            continue;
        }
    }
    fclose(f);
    return 1;
}

static void add_count(ElemCount *arr, int *n, int maxarr, const char *sym, long add) {
    for (int i = 0; i < *n; i++) if (!strcmp(arr[i].sym, sym)) { arr[i].count += add; return; }
    if (*n >= maxarr) { limit_error = 1; return; }   /* never drop an element silently: a dropped element could make a reaction look balanced */
    {
        copy_str(arr[*n].sym, sizeof arr[*n].sym, sym);
        arr[*n].count = add;
        (*n)++;
    }
}

static void parse_formula(const char *formula, long coeff, ElemCount *arr, int *narr, int maxarr, int *unknown, int *lim) {
    size_t len = strlen(formula);
    if (len > 64) *lim = 1;
    if (len == 0) { *unknown = 1; return; }
    size_t i = 0;
    while (i < len) {
        if (!isupper((unsigned char)formula[i])) { *unknown = 1; return; }
        char sym[4];
        sym[0] = formula[i];
        size_t sl = 1;
        if (i + 1 < len && islower((unsigned char)formula[i + 1])) {
            sym[1] = formula[i + 1];
            sym[2] = '\0';
            sl = 2;
        } else {
            sym[1] = '\0';
        }
        i += sl;
        long cnt = 1;
        if (i < len && isdigit((unsigned char)formula[i])) {
            cnt = 0;
            while (i < len && isdigit((unsigned char)formula[i])) {
                cnt = cnt * 10 + (formula[i] - '0');
                i++;
            }
            if (cnt == 0) { *unknown = 1; return; }
        }
        if (find_element(sym) < 0) *unknown = 1;
        add_count(arr, narr, maxarr, sym, coeff * cnt);
    }
}

static void formula_no_spaces(const char *q, char *formula, size_t sz, size_t *flen_out) {
    size_t o = 0, flen = 0;
    for (const char *r = q; *r; r++) {
        if (!isspace((unsigned char)*r)) {
            flen++;
            if (o + 1 < sz) formula[o++] = *r;
        }
    }
    formula[o] = '\0';
    *flen_out = flen;
}

static void parse_side(const char *side, ElemCount *arr, int *narr, int maxarr, int *unknown, int *lim) {
    char buf[2048];
    copy_str(buf, sizeof buf, side);
    char *p = buf;
    for (;;) {
        char *plus = strchr(p, '+');
        if (plus) *plus = '\0';
        char *term = trim(p);
        if (!*term) {
            *unknown = 1;
        } else {
            char *q = term;
            long coeff = 1;
            if (isdigit((unsigned char)*q)) {
                char *end = NULL;
                coeff = strtol(q, &end, 10);
                q = end;
                while (*q && isspace((unsigned char)*q)) q++;
            }
            char formula[256];
            size_t flen = 0;
            formula_no_spaces(q, formula, sizeof formula, &flen);
            if (flen > 64) *lim = 1;
            if (flen == 0) *unknown = 1;
            else parse_formula(formula, coeff, arr, narr, maxarr, unknown, lim);
        }
        if (!plus) break;
        p = plus + 1;
    }
}

static void parse_terms(const char *side, Term *terms, int *nterms, int maxterms) {
    char buf[2048];
    copy_str(buf, sizeof buf, side);
    *nterms = 0;
    char *p = buf;
    for (;;) {
        char *plus = strchr(p, '+');
        if (plus) *plus = '\0';
        char *term = trim(p);
        if (*term && *nterms < maxterms) {
            char *q = term;
            long coeff = 1;
            if (isdigit((unsigned char)*q)) {
                char *end = NULL;
                coeff = strtol(q, &end, 10);
                q = end;
                while (*q && isspace((unsigned char)*q)) q++;
            }
            char formula[256];
            size_t flen = 0;
            formula_no_spaces(q, formula, sizeof formula, &flen);
            terms[*nterms].coeff = coeff;
            copy_str(terms[*nterms].formula, sizeof terms[*nterms].formula, formula);
            (*nterms)++;
        }
        if (!plus) break;
        p = plus + 1;
    }
}

static void eval_reactions(void) {
    for (int i = 0; i < n_reactions; i++) {
        Reaction *r = &reactions[i];
        ElemCount left[MAX_ELEMS], right[MAX_ELEMS];
        int nl = 0, nr = 0, unk = 0, lim = 0;
        parse_side(r->reactants, left, &nl, MAX_ELEMS, &unk, &lim);
        parse_side(r->products, right, &nr, MAX_ELEMS, &unk, &lim);
        if (lim) limit_error = 1;
        r->unknown = unk;
        int bal = 1;
        for (int a = 0; a < nl; a++) {
            int found = -1;
            for (int b = 0; b < nr; b++) if (!strcmp(left[a].sym, right[b].sym)) { found = b; break; }
            if (found < 0 || right[found].count != left[a].count) bal = 0;
        }
        for (int b = 0; b < nr; b++) {
            int found = -1;
            for (int a = 0; a < nl; a++) if (!strcmp(right[b].sym, left[a].sym)) { found = a; break; }
            if (found < 0 || left[found].count != right[b].count) bal = 0;
        }
        r->balanced = (bal && !unk) ? 1 : 0;
#ifdef SMELT_MUT_NO_BALANCE
        r->balanced = 1;
#endif
    }
}

static int parse_alloy_parts(const Alloy *a, AlloyPart *parts, int maxparts, double *sum_out) {
    char buf[512];
    copy_str(buf, sizeof buf, a->parts);
    int n = 0;
    double sum = 0.0;
    char *p = buf;
    for (;;) {
        char *comma = strchr(p, ',');
        if (comma) *comma = '\0';
        char *tok = trim(p);
        if (*tok) {
            char *colon = strchr(tok, ':');
            if (colon) {
                *colon = '\0';
                char *metal = trim(tok);
                char *perc = trim(colon + 1);
                double v = strtod(perc, NULL);
                sum += v;
                if (n < maxparts) {
                    copy_str(parts[n].metal, sizeof parts[n].metal, metal);
                    parts[n].percent = v;
                    n++;
                }
            } else if (n < maxparts) {
                copy_str(parts[n].metal, sizeof parts[n].metal, tok);
                parts[n].percent = 0.0;
                n++;
            }
        }
        if (!comma) break;
        p = comma + 1;
    }
    if (sum_out) *sum_out = sum;
    return n;
}

static long ore_n_for_metal(const Metal *m) {
    const char *rid = NULL;
    for (int i = 0; i < n_reaction_of; i++) {
        if (!strcmp(reaction_of[i].metal_id, m->id)) { rid = reaction_of[i].reaction_id; break; }
    }
    if (!rid) return 0;
    int ri = find_reaction(rid);
    if (ri < 0) return 0;
    Reaction *r = &reactions[ri];
    Term reactants[MAX_TERMS], products[MAX_TERMS];
    int nreact = 0, nprod = 0;
    parse_terms(r->reactants, reactants, &nreact, MAX_TERMS);
    parse_terms(r->products, products, &nprod, MAX_TERMS);
    long react_coeff = 0, prod_coeff = 0;
    for (int i = 0; i < nreact; i++) if (!strcmp(reactants[i].formula, m->ore_formula)) react_coeff += reactants[i].coeff;
    for (int i = 0; i < nprod; i++) if (!strcmp(products[i].formula, m->symbol)) prod_coeff += products[i].coeff;
    if (react_coeff <= 0 || prod_coeff <= 0) return 0;
    long num = m->ingot_atoms * react_coeff;
    if (num <= 0) return 0;
    return (num + prod_coeff - 1) / prod_coeff;
}

static int do_check(void) {
    int bad = 0;
    int balanced = 0;
    for (int i = 0; i < n_metals; i++) {
        Metal *m = &metals[i];
        if (find_element(m->symbol) < 0) {
            printf("BAD metal %s symbol %s is not an element\n", m->id, m->symbol);
            bad++;
        }
        ElemCount tmp[MAX_ELEMS];
        int ntmp = 0, unk = 0, lim = 0;
        parse_formula(m->ore_formula, 1, tmp, &ntmp, MAX_ELEMS, &unk, &lim);
        if (unk) {
            printf("BAD metal %s ore_formula has an unknown element\n", m->id);
            bad++;
        }
    }
    for (int i = 0; i < n_reactions; i++) {
        Reaction *r = &reactions[i];
        if (r->unknown) {
            printf("BAD reaction %s has an unknown element\n", r->id);
            bad++;
        } else if (!r->balanced) {
            printf("BAD reaction %s does not balance\n", r->id);
            bad++;
        }
        if (r->balanced) balanced++;
    }
    for (int i = 0; i < n_alloys; i++) {
        AlloyPart parts[MAX_PARTS];
        double sum = 0.0;
        parse_alloy_parts(&alloys[i], parts, MAX_PARTS, &sum);
        if (dabs(sum - 100.0) > 1e-9) {
            printf("BAD alloy %s parts sum to %g\n", alloys[i].id, sum);
            bad++;
        }
    }
    for (int i = 0; i < n_colors; i++) {
        if (!valid_hex(colors[i].metal_hex)) {
            printf("BAD colour %s metal_hex %s is not #RRGGBB\n", colors[i].metal_id, colors[i].metal_hex);
            bad++;
        }
        if (!valid_hex(colors[i].mineral_hex)) {
            printf("BAD colour %s mineral_hex %s is not #RRGGBB\n", colors[i].metal_id, colors[i].mineral_hex);
            bad++;
        }
    }
    for (int i = 0; i < n_metals; i++) {
        if (find_color(metals[i].id) < 0) {
            printf("BAD metal %s has no colour\n", metals[i].id);
            bad++;
        }
    }
    for (int i = 0; i < n_metals; i++) {
        Metal *m = &metals[i];
        int ok = 0;
        for (int j = 0; j < n_reaction_of; j++) {
            if (!strcmp(reaction_of[j].metal_id, m->id) && find_reaction(reaction_of[j].reaction_id) >= 0) { ok = 1; break; }
        }
        if (!ok) {
            printf("BAD metal %s has no reaction\n", m->id);
            bad++;
        }
    }
    if (bad == 0) {
        printf("metals=%d reactions=%d balanced=%d alloys=%d fuels=%d ok\n",
               n_metals, n_reactions, balanced, n_alloys, n_fuels);
        return 0;
    }
    printf("metals=%d reactions=%d balanced=%d alloys=%d fuels=%d FAILED bad=%d\n",
           n_metals, n_reactions, balanced, n_alloys, n_fuels, bad);
    return 1;
}

static int do_table(void) {
    for (int i = 0; i < n_metals; i++) {
        long on = ore_n_for_metal(&metals[i]);
        for (int j = 0; j < n_fuels; j++) {
            const char *st = fuels[j].max_c >= metals[i].smelt_c ? "ok" : "too_cool";
            printf("%s %s %s ore_n=%ld\n", metals[i].id, fuels[j].item, st, on);
        }
    }
    return 0;
}

static long mass_for_metal_id(const char *metal_id) {
    int mi = find_metal(metal_id);
    if (mi < 0) return 0;
    int ei = find_element(metals[mi].symbol);
    if (ei < 0) return 0;
    return elements[ei].mass;
}

static int do_gen(const char *outpath) {
    FILE *out = fopen(outpath, "w");
    if (!out) return 2;
    fprintf(out, "# smelting.gen.pdl: PROJECTION of smelting.pdl by smelt_op gen; safe to delete, regenerated byte for byte\n");
    for (int i = 0; i < n_metals; i++) {
        long on = ore_n_for_metal(&metals[i]);
        for (int j = 0; j < n_fuels; j++) {
            if (fuels[j].max_c >= metals[i].smelt_c) {
                fprintf(out, "RECIPE | smelt_%s_%s | %s_ingot | 1 | %s | %ld | %s | 1 | furnace\n",
                        metals[i].id, fuels[j].item, metals[i].id, metals[i].ore_item, on, fuels[j].item);
            }
        }
    }
    for (int i = 0; i < n_alloys; i++) {
        AlloyPart parts[MAX_PARTS];
        double sum = 0.0;
        int np = parse_alloy_parts(&alloys[i], parts, MAX_PARTS, &sum);
        (void)sum;
        if (np != 2) continue;
        long m1 = mass_for_metal_id(parts[0].metal);
        long m2 = mass_for_metal_id(parts[1].metal);
        if (m1 <= 0 || m2 <= 0) continue;
        double target = parts[1].percent;
        int best_n1 = 1, best_n2 = 1;
        double best_diff = 0.0;
        int have_best = 0;
        for (int total = 2; total <= 16; total++) {
            for (int n1 = 1; n1 < total; n1++) {
                int n2 = total - n1;
                if (n2 < 1) continue;
                double denom = (double)n1 * (double)m1 + (double)n2 * (double)m2;
                double pct = 0.0;
                if (denom > 0) pct = (double)n2 * (double)m2 / denom * 100.0;
                double diff = dabs(pct - target);
                if (!have_best || diff < best_diff - 1e-12) {
                    best_diff = diff;
                    best_n1 = n1;
                    best_n2 = n2;
                    have_best = 1;
                }
            }
        }
        fprintf(out, "RECIPE | %s | %s_ingot | %d | %s_ingot | %d | %s_ingot | %d | furnace\n",
                alloys[i].id, alloys[i].id, best_n1 + best_n2,
                parts[0].metal, best_n1, parts[1].metal, best_n2);
    }
    fclose(out);
    return 0;
}

static int do_feedback(const char *outpath) {
    FILE *out = fopen(outpath, "w");
    if (!out) return 2;
    for (int i = 0; i < n_reactions; i++) {
        int good = !reactions[i].unknown && reactions[i].balanced;
        fprintf(out, "[smelt] FEEDBACK | id=%s#balance | target=smelt-bank | valence=%s | concept=smelt_balance | intensity=1 | layer=curriculum | row=%s\n",
                reactions[i].id, good ? "+1" : "-1", reactions[i].id);
    }
    for (int i = 0; i < n_alloys; i++) {
        AlloyPart parts[MAX_PARTS];
        double sum = 0.0;
        parse_alloy_parts(&alloys[i], parts, MAX_PARTS, &sum);
        int good = dabs(sum - 100.0) <= 1e-9;
        fprintf(out, "[smelt] FEEDBACK | id=%s#sum | target=smelt-bank | valence=%s | concept=smelt_alloy_sum | intensity=1 | layer=curriculum | row=%s\n",
                alloys[i].id, good ? "+1" : "-1", alloys[i].id);
    }
    fclose(out);
    return 0;
}

static int do_words(const char *outpath) {
    const char *w_subject = find_wordweight("subject");
    const char *w_material = find_wordweight("material");
    const char *w_colour = find_wordweight("colour");
    int needed = 0;
    for (int i = 0; i < n_metals; i++) {
        if (find_color(metals[i].id) >= 0) { needed = 1; break; }
    }
    if (needed) {
        if (!w_subject) { fprintf(stderr, "smelt_op: no WORDWEIGHT row for kind subject\n"); return 2; }
        if (!w_material) { fprintf(stderr, "smelt_op: no WORDWEIGHT row for kind material\n"); return 2; }
        if (!w_colour) { fprintf(stderr, "smelt_op: no WORDWEIGHT row for kind colour\n"); return 2; }
    }
    size_t tmpsz = strlen(outpath) + 5;
    char *tmp = malloc(tmpsz);
    if (!tmp) return 2;
    snprintf(tmp, tmpsz, "%s.tmp", outpath);
    FILE *out = fopen(tmp, "w");
    if (!out) { free(tmp); return 2; }
    int count = 0;
    for (int i = 0; i < n_metals; i++) {
        int ci = find_color(metals[i].id);
        if (ci < 0) continue;
        const char *name = metals[i].id;
        const ColorRow *c = &colors[ci];
        fprintf(out, "EDIT | id=smelt_w_%s_ingot | type=img_word_add | target=w_%s_ingot | kind=subject | text=\"a %s ingot, a small bar of %s metal\" | weight=%s | reason=\"synthesized by smelt_op words from smelting.pdl: metal colour %s\" | proposer=smelt_op | status=candidate\n",
                name, name, name, c->metal_name, w_subject, c->metal_hex);
        count++;
        fprintf(out, "EDIT | id=smelt_w_%s_ore | type=img_word_add | target=w_%s_ore | kind=subject | text=\"a stone block with flecks of %s %s ore\" | weight=%s | reason=\"synthesized by smelt_op words from smelting.pdl: mineral colour %s\" | proposer=smelt_op | status=candidate\n",
                name, name, c->mineral_name, name, w_subject, c->mineral_hex);
        count++;
        fprintf(out, "EDIT | id=smelt_w_%s_metal | type=img_word_add | target=w_%s_metal | kind=material | text=\"%s metal\" | weight=%s | reason=\"synthesized by smelt_op words from smelting.pdl: metal colour %s\" | proposer=smelt_op | status=candidate\n",
                name, name, name, w_material, c->metal_hex);
        count++;
        fprintf(out, "EDIT | id=smelt_w_%s_colour | type=img_word_add | target=w_%s_colour | kind=colour | text=\"%s\" | weight=%s | reason=\"synthesized by smelt_op words from smelting.pdl: metal colour %s\" | proposer=smelt_op | status=candidate\n",
                name, name, c->metal_name, w_colour, c->metal_hex);
        count++;
    }
    if (fclose(out) != 0) { remove(tmp); free(tmp); return 2; }
    if (rename(tmp, outpath) != 0) { remove(tmp); free(tmp); return 2; }
    free(tmp);
    printf("words=%d\n", count);
    return 0;
}

static void usage(void) {
    fprintf(stderr, "usage: smelt_op <smelting.pdl> <elements.pdl> check | table | gen <out.pdl> | iron_class <percent> | feedback <out.txt> | words <out.cand>\n");
}

int main(int argc, char **argv) {
    if (argc < 4) { usage(); return 2; }
    const char *smelting_path = argv[1];
    const char *elements_path = argv[2];
    const char *cmd = argv[3];
    int is_check = !strcmp(cmd, "check");
    int is_table = !strcmp(cmd, "table");
    int is_gen = !strcmp(cmd, "gen");
    int is_iron = !strcmp(cmd, "iron_class");
    int is_feedback = !strcmp(cmd, "feedback");
    int is_words = !strcmp(cmd, "words");
    if (!is_check && !is_table && !is_gen && !is_iron && !is_feedback && !is_words) { usage(); return 2; }
    if ((is_check || is_table) && argc != 4) { usage(); return 2; }
    if ((is_gen || is_iron || is_feedback || is_words) && argc != 5) { usage(); return 2; }
    if (!load_elements(elements_path)) { fprintf(stderr, "smelt_op: cannot read the element table (or it has no ELEMENT rows): %s\n", elements_path); return 2; }
    if (!load_smelting(smelting_path)) { fprintf(stderr, "smelt_op: cannot read %s\n", smelting_path); return 2; }
    if (n_metals == 0 && n_reactions == 0) { fprintf(stderr, "smelt_op: no METAL or REACTION rows in %s (an empty file must not read as ok)\n", smelting_path); return 2; }
    eval_reactions();
    if (limit_error) { fprintf(stderr, "smelt_op: input over a built-in limit (32 metals, 16 fuels, 32 reactions, 16 alloys, 64 character formulas)\n"); return 2; }
    if (is_check) return do_check();
    if (is_table) return do_table();
    if (is_gen) return do_gen(argv[4]);
    if (is_feedback) return do_feedback(argv[4]);
    if (is_words) return do_words(argv[4]);
    if (is_iron) {
        if (!have_steel) return 2;
        char *end = NULL;
        double pct = strtod(argv[4], &end);
        if (!end || end == argv[4] || *end != '\0') return 2;
        const char *cls;
        if (pct < steel_min) cls = "wrought_iron";
        else if (pct <= steel_max) cls = "steel";
        else cls = "cast_iron";
        printf("%s %s\n", argv[4], cls);
        return 0;
    }
    return 2;
}
