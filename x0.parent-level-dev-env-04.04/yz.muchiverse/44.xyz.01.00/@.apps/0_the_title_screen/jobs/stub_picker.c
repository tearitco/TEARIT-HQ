/* stub_picker: stands in for khtpm_show_choices in a test: argv[1] package dir, argv[2] choices file; prints the token of the Nth OBJECT row where N is env PICK (1-based), as the real picker prints the chosen token. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int argc, char **argv) { if (argc < 3) return 1; int want = getenv("PICK") ? atoi(getenv("PICK")) : 1, n = 0; FILE *f = fopen(argv[2], "r"); if (!f) return 1; char ln[1000];
    while (fgets(ln, sizeof ln, f)) { if (strncmp(ln, "OBJECT", 6)) continue; if (++n == want) { char *a = strstr(ln, "action="); if (!a) return 1; a += 7; a[strcspn(a, "\r\n")] = 0; printf("%s", a); return 0; } } return 2; }
