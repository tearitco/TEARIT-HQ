/*
 * text_edit_req.c - writes one Find / Replace command for text-edit-hq's manager.
 *
 * Called by the window's own controls (the renderer runs the action string and appends its
 * arguments). Usage, as the manager bakes it into text_edit_ui.txt:
 *   text_edit_req.+x FIND  <house> <pkg> <typed text>   find field (cli_io: the typed value is LAST)
 *   text_edit_req.+x REPL  <house> <pkg> <typed text>   replace field (cli_io)
 *   text_edit_req.+x FINDNEXT | FINDPREV | REPLACE | REPLACEALL | UNDO  <house> <pkg>   buttons
 * Verbs with a typed value take it from the LAST argument. Anything else is refused (exit 2).
 *
 * It appends one line-pair to <pkg>/text_find_action.txt (seq=N, cmd=...) through a temp file and a
 * rename, so the manager never reads half a file. The pkg folder is taken from this binary's own path
 * (<pkg>/ops/+x/text_edit_req.+x), not from argv.
 */

#define _DEFAULT_SOURCE
#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define PATH_LEN 4096
#define VALUE_MAX 1000

/* pkg = the folder two levels above ops/+x: strip the file name, then "+x", then "ops". */
static int own_package_dir(char *out, size_t outsz) {
	char exe[PATH_LEN];
	ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1);
	if (n <= 0) return -1;
	exe[n] = '\0';
	for (int level = 0; level < 3; level++) {
		char *slash = strrchr(exe, '/');
		if (!slash) return -1;
		*slash = '\0';
	}
	if (strlen(exe) + 1 > outsz) return -1;
	strcpy(out, exe);
	return 0;
}

/* Keep one line: newlines and carriage returns become spaces, the value is cut at VALUE_MAX bytes. */
static void clean_value(char *dst, size_t dstsz, const char *src) {
	size_t o = 0;
	for (size_t i = 0; src[i] && o + 1 < dstsz && o < VALUE_MAX; i++) {
		char c = src[i];
		dst[o++] = (c == '\n' || c == '\r') ? ' ' : c;
	}
	dst[o] = '\0';
}

int main(int argc, char *argv[]) {
	if (argc < 2) { fprintf(stderr, "usage: text_edit_req VERB [house pkg] [typed]\n"); return 2; }
	const char *verb = argv[1];
	char cmd[VALUE_MAX + 16];
	char value[VALUE_MAX + 1];
	value[0] = '\0';

	if (strcmp(verb, "FIND") == 0 || strcmp(verb, "REPL") == 0) {
		if (argc < 5) { fprintf(stderr, "text_edit_req: %s needs the typed value last\n", verb); return 2; }
		clean_value(value, sizeof value, argv[argc - 1]);
		snprintf(cmd, sizeof cmd, "%s%s", strcmp(verb, "FIND") == 0 ? "FIND:" : "REPSET:", value);
	} else if (strcmp(verb, "FINDNEXT") == 0 || strcmp(verb, "FINDPREV") == 0 || strcmp(verb, "REPLACE") == 0 ||
	           strcmp(verb, "REPLACEALL") == 0 || strcmp(verb, "UNDO") == 0) {
		snprintf(cmd, sizeof cmd, "%s", verb);
	} else {
		fprintf(stderr, "text_edit_req: unknown verb %s\n", verb);
		return 2;
	}

	char pkg[PATH_LEN];
	if (own_package_dir(pkg, sizeof pkg) != 0) { fprintf(stderr, "text_edit_req: cannot find my folder\n"); return 1; }

	char path[PATH_LEN + 32], tmp[PATH_LEN + 48];
	snprintf(path, sizeof path, "%s/text_find_action.txt", pkg);
	snprintf(tmp, sizeof tmp, "%s.tmp", path);

	/* the seq is read from the file the manager owns, +1, so the manager's poll sees every request in order */
	int seq = 0;
	FILE *old = fopen(path, "r");
	if (old) {
		char line[256];
		while (fgets(line, sizeof line, old)) {
			if (strncmp(line, "seq=", 4) == 0) { seq = atoi(line + 4); break; }
		}
		fclose(old);
	}

	FILE *f = fopen(tmp, "w");
	if (!f) { fprintf(stderr, "text_edit_req: cannot write %s\n", tmp); return 1; }
	fprintf(f, "seq=%d\ncmd=%s\n", seq + 1, cmd);
	if (fclose(f) != 0) return 1;
	if (rename(tmp, path) != 0) { fprintf(stderr, "text_edit_req: rename failed\n"); return 1; }
	return 0;
}
