/* repair_op (2026-12-14): quote car repair cost in tears (a game currency, never cash), from the HEALTH/STATUS lines damage_op prints so pricing stays separate from damage. DRAFTED by a free worker on the MAC (opencode iceman-free after the first model wrote nothing), read line by line; ONE change by claude: HEALTH lines of two different vehicles in one file are a bad row (the draft would have added their damage together and priced one car for both). Judged by case repair_op.
 * Reads HEALTH/STATUS lines produced by damage_op so pricing stays separate from damage.
 *   repair_op quote <rules.pdl> <health.txt>
 * Exit: 0 ok, 2 bad usage, 3 unreadable file or a bad row.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/repair_op.+x ops/repair_op.c -lm
 */
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LBUF 1024

static void strip_nl(char *s) { s[strcspn(s, "\r\n")] = 0; }

/* skip leading spaces so number checks don't reject harmless padding */
static char *lskip(char *s) { while (*s == ' ' || *s == '\t') s++; return s; }

/* parse a decimal number; reject empty/garbage so bad rows don't become silent zeros */
static int parse_num(const char *s, double *v) {
	char *e; char *p = lskip((char *)s);
	if (*p == '\0') return 0;
	*v = strtod(p, &e);
	while (*e == ' ' || *e == '\t') e++;
	return e != p && *e == '\0';
}

/* split "A | B | C" into fields in place; returns field count, at most max */
static int split_fields(char *s, char *f[], int max) {
	int n = 0;
	f[n++] = s;
	while (*s && n < max) {
		char *p = strstr(s, " | ");
		if (!p) break;
		*p = '\0';
		f[n++] = p + 3;
		s = p + 3;
	}
	return n;
}

static int read_rules(const char *path, double *hp_per_tear, double *wreck_mult) {
	FILE *fp = fopen(path, "r");
	char ln[LBUF];
	if (!fp) return -1;
	/* defaults keep the op usable when a rule is missing */
	*hp_per_tear = 20.0;
	*wreck_mult = 2.0;
	while (fgets(ln, sizeof ln, fp)) {
		char *f[4]; int nf; double v;
		strip_nl(ln);
		if (ln[0] == '\0' || ln[0] == '#') continue;
		nf = split_fields(ln, f, 4);
		if (nf == 3 && strcmp(lskip(f[0]), "RULE") == 0 && parse_num(f[2], &v)) {
			if (strcmp(lskip(f[1]), "hp_per_tear") == 0) *hp_per_tear = v;
			else if (strcmp(lskip(f[1]), "wreck_multiplier") == 0) *wreck_mult = v;
		}
	}
	fclose(fp);
	/* bad rules would make cost meaningless or blow up */
	return (*hp_per_tear > 0 && *wreck_mult >= 0) ? 0 : -1;
}

static int quote_health(const char *path, double hp_per_tear, double wreck_mult) {
	FILE *fp = fopen(path, "r");
	char ln[LBUF];
	char vehicle[256] = "";
	double lost = 0.0;
	int have_health = 0, wreck = 0;
	if (!fp) return -1;
	while (fgets(ln, sizeof ln, fp)) {
		char *f[6]; int nf;
		strip_nl(ln);
		if (ln[0] == '\0' || ln[0] == '#') continue;
		nf = split_fields(ln, f, 6);
		if (strcmp(lskip(f[0]), "HEALTH") == 0) {
			double hp, mx;
			/* fewer than 5 fields or bad numbers means we cannot price this row honestly */
			if (nf < 5 || !parse_num(f[3], &hp) || !parse_num(f[4], &mx)) { fclose(fp); return -1; }
			if (hp < 0 || mx < 0 || hp > mx) { fclose(fp); return -1; }
				/* two vehicles in one file: refuse, never add their damage together (claude, 2026-12-14) */
				if (have_health && strcmp(vehicle, lskip(f[1])) != 0) { fclose(fp); return -1; }
			if (!have_health) {
				strncpy(vehicle, lskip(f[1]), sizeof vehicle - 1);
				vehicle[sizeof vehicle - 1] = '\0';
			}
			lost += (mx - hp);
			have_health = 1;
		} else if (strcmp(lskip(f[0]), "STATUS") == 0) {
			if (nf >= 3 && strcmp(lskip(f[2]), "WRECK") == 0) wreck = 1;
		}
	}
	fclose(fp);
	if (!have_health) return -1;
	{
		/* round up so any damage costs at least one tear; zero damage stays free */
		long cost = (lost <= 0.0) ? 0 : (long)ceil(lost / hp_per_tear - 1e-12);
		if (wreck) cost = (long)ceil(cost * wreck_mult - 1e-12);
		printf("QUOTE | %s | lost %.15g | cost %ld | wreck %d\n", vehicle, lost, cost, wreck);
	}
	return 0;
}

int main(int argc, char **argv) {
	double hp_per_tear, wreck_mult;
	if (argc != 4 || strcmp(argv[1], "quote") != 0) {
		fprintf(stderr, "usage: repair_op quote <rules.pdl> <health.txt>\n");
		return 2;
	}
	if (read_rules(argv[2], &hp_per_tear, &wreck_mult) != 0) {
		fprintf(stderr, "repair_op: cannot read rules: %s\n", argv[2]);
		return 3;
	}
	if (quote_health(argv[3], hp_per_tear, wreck_mult) != 0) {
		fprintf(stderr, "repair_op: cannot read health: %s\n", argv[3]);
		return 3;
	}
	return 0;
}
