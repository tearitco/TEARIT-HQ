/*
 * text_edit_manager.c
 *
 * Manager process for text-edit-hq plain-text editor app.
 * Owns file_path, content_buffer, and status; publishes to text_edit_ui.txt.
 * Polls text_edit_action.txt for commands (NEW, SAVE, SAVEAS) and
 * file-explorer widget for file picks (LOAD via result_action).
 * No GUI; runs as a background state manager.
 */

#define _DEFAULT_SOURCE
#define _POSIX_C_SOURCE 200809L

#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#define PATH_MAX_LOCAL 4096
#define CONTENT_BUFFER_SIZE (256 * 1024)
#define ACTION_BUFFER_SIZE 2048
#define STATUS_SIZE 256

static char house_root[PATH_MAX_LOCAL];
static char package_dir[PATH_MAX_LOCAL];
static char file_path[PATH_MAX_LOCAL];
static char content_buffer[CONTENT_BUFFER_SIZE];
static int content_size = 0;
static char status[STATUS_SIZE];
static char last_fe_result[PATH_MAX_LOCAL];
/* REAL, NEW 2026-09-05 - Save As no longer uses a typed <cli_io> path
 * (removed from the sidebar, direct live request). SAVEAS_ARM sets
 * this; the next File Explorer pick is then treated as a save TARGET
 * (write the buffer to it) rather than a file to load. */
static int save_as_armed = 0;

/* Find and Find & Replace (2026-12-31). The pure text logic is ops/text_find_op.c, run by fork+exec with
 * a 5 s alarm (never popen). The window's fields and buttons reach this process through
 * text_find_action.txt (written by ops/text_edit_req.c with its OWN seq=, so the renderer's
 * text_edit_action.txt counter is never touched). The live buffer is <pkg>/text_area_editor.txt, which the
 * renderer keeps in step with the text box. One level of undo: text_edit_undo.txt. Replace never writes the
 * document on disk; only Save does. */
#define FIND_NEEDLE_MAX 1000
static char find_needle[FIND_NEEDLE_MAX + 1];
static char repl_text[FIND_NEEDLE_MAX + 1];
static int find_cur = 0;
static int find_count = 0;
static char findinfo[256];
static char act_find[512], act_repl[512], act_next[512], act_prev[512];
static char act_replace[512], act_replall[512], act_undo[512];
static char find_action_path[PATH_MAX_LOCAL], box_path[PATH_MAX_LOCAL];
static char undo_path[PATH_MAX_LOCAL], new_path[PATH_MAX_LOCAL];
static int last_find_seq = 0;
/* the first logical line the editor box shows (top_line= in text_edit_ui.txt); a match puts its line here, a new
 * or opened file puts it back to the top (seed_editor). The renderer's text_area draws from it (khtpm top_line). */
static int view_top = 0;

/*
 * write_escaped_content: Write buffer to file with escaping.
 * Replaces \n with \n (two chars), \\ with \\\\ (two chars), others as-is.
 */
static void write_escaped_content(FILE *f, const char *buf, int size) {
	for (int i = 0; i < size; i++) {
		switch (buf[i]) {
			case '\n':
				fputc('\\', f);
				fputc('n', f);
				break;
			case '\\':
				fputc('\\', f);
				fputc('\\', f);
				break;
			default:
				fputc(buf[i], f);
				break;
		}
	}
}

/*
 * write_ui_file: Write current state to text_edit_ui.txt.
 * Format: file_path=<path>\nstatus=<status>\ncontent=<escaped>\n
 */
/* The window's text box holds up to KH_TA_MAX-1 bytes (khtpm_render_core.c). A longer file is only shown in part, so writing the
 * box over it would cut it: never save over such a file. */
#define EDIT_BOX_MAX (CONTENT_BUFFER_SIZE - 1)
static int too_long_to_save(const char *path) {
	struct stat st;
	if (stat(path, &st) || st.st_size <= EDIT_BOX_MAX) return 0;
	snprintf(status, sizeof(status), "NOT SAVED: file is longer than this editor can hold (%ld bytes, limit %d)", (long)st.st_size, EDIT_BOX_MAX);
	return 1;
}

/* The window keeps its text box in <pkg>/text_area_editor.txt and puts it back over content= on every reparse, so a newly opened
 * (or new) file must be written there too, or the old text stays under the new name and Save would write it into that file.
 * What was in the box is appended to text_area_editor.previous.txt first (never dropped). */
static void seed_editor(void) {
	char box[4200], old[4200], buf[4096]; size_t n;
	view_top = 0; /* a new or opened file starts at its top */
	snprintf(box, sizeof box, "%s/text_area_editor.txt", package_dir);
	snprintf(old, sizeof old, "%s/text_area_editor.previous.txt", package_dir);
	/* cap: one box is about 4 KB; past 1 MB the file rotates to .1 (2 MB on disk at most) */
	{ struct stat st; char older[4300]; if (!stat(old, &st) && st.st_size > 1048576) { snprintf(older, sizeof older, "%s.1", old); rename(old, older); } }
	FILE *in = fopen(box, "rb");
	if (in) { FILE *out = NULL; while ((n = fread(buf, 1, sizeof buf, in)) > 0) { if (!out) out = fopen(old, "ab"); if (out) fwrite(buf, 1, n, out); }
		if (out) { fputc('\n', out); fclose(out); } fclose(in); }
	FILE *f = fopen(box, "wb");
	if (f) { fwrite(content_buffer, 1, strlen(content_buffer), f); fclose(f); }
}

static void write_ui_file(void) {
	char ui_path[PATH_MAX_LOCAL];
	snprintf(ui_path, sizeof(ui_path), "%s/text_edit_ui.txt", package_dir);

	FILE *f = fopen(ui_path, "w");
	if (!f) return;

	fprintf(f, "file_path=%s\n", file_path);
	fprintf(f, "status=%s\n", status);
	/* Find bar: the match text and the button actions (baked here, like blueprintz's ui.txt) */
	fprintf(f, "findinfo=%s\n", findinfo);
	fprintf(f, "text_top=%d\n", view_top);
	fprintf(f, "act_find=%s\n", act_find);
	fprintf(f, "act_repl=%s\n", act_repl);
	fprintf(f, "act_next=%s\n", act_next);
	fprintf(f, "act_prev=%s\n", act_prev);
	fprintf(f, "act_replace=%s\n", act_replace);
	fprintf(f, "act_replall=%s\n", act_replall);
	fprintf(f, "act_undo=%s\n", act_undo);
	fprintf(f, "content=");
	write_escaped_content(f, content_buffer, content_size);
	fprintf(f, "\n");

	fclose(f);
}

/*
 * read_kv_line: Read a key=value line from a file.
 * key includes the trailing "=". Returns empty string if not found or file missing.
 * Strips trailing \r\n from the value.
 */
static void read_kv_line(const char *path, const char *key, char *out, size_t outsz) {
	out[0] = '\0';

	FILE *f = fopen(path, "r");
	if (!f) return;

	size_t keylen = strlen(key);
	char line[2048];

	while (fgets(line, sizeof(line), f)) {
		if (strncmp(line, key, keylen) == 0) {
			const char *val = line + keylen;
			size_t vlen = strlen(val);

			/* Strip trailing \r and \n */
			if (vlen > 0 && val[vlen - 1] == '\n') vlen--;
			if (vlen > 0 && val[vlen - 1] == '\r') vlen--;

			if (vlen >= outsz) vlen = outsz - 1;
			strncpy(out, val, vlen);
			out[vlen] = '\0';

			fclose(f);
			return;
		}
	}

	fclose(f);
}

/* Copy one whole file (the undo backup and the one-level swap). Returns 0 on success. */
static int copy_file(const char *src, const char *dst) {
	FILE *in = fopen(src, "rb");
	if (!in) return -1;
	FILE *out = fopen(dst, "wb");
	if (!out) { fclose(in); return -1; }
	char buf[4096]; size_t n; int ok = 1;
	while ((n = fread(buf, 1, sizeof buf, in)) > 0) if (fwrite(buf, 1, n, out) != n) ok = 0;
	fclose(in);
	if (fclose(out) != 0) ok = 0;
	return ok ? 0 : -1;
}

/* Run text_find_op with the given arguments (after its own path). Its stdout goes to text_find_out.txt, which
 * is read into out. Returns the exit code, or -1 if the child could not be started or died on a signal. */
static int run_find_op(const char **args, int nargs, char *out, size_t outsz) {
	char op[PATH_MAX_LOCAL], outfile[PATH_MAX_LOCAL];
	snprintf(op, sizeof op, "%s/ops/+x/text_find_op.+x", package_dir);
	snprintf(outfile, sizeof outfile, "%s/text_find_out.txt", package_dir);
	const char *av[12];
	if (nargs > 10) return -1;
	av[0] = op;
	for (int i = 0; i < nargs; i++) av[i + 1] = args[i];
	av[nargs + 1] = NULL;
	out[0] = '\0';
	pid_t pid = fork();
	if (pid < 0) return -1;
	if (pid == 0) {
		int fd = open(outfile, O_WRONLY | O_CREAT | O_TRUNC, 0644);
		if (fd < 0) _exit(127);
		dup2(fd, 1);
		close(fd);
		alarm(5);
		execv(op, (char *const *)av);
		_exit(127);
	}
	int st = 0;
	if (waitpid(pid, &st, 0) < 0) return -1;
	FILE *f = fopen(outfile, "rb");
	if (f) { size_t n = fread(out, 1, outsz - 1, f); out[n] = '\0'; fclose(f); }
	return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

/* Put a file's bytes into the live buffer, the text box file and the window (refuses a result the box cannot hold). */
static int apply_buffer_file(const char *path) {
	struct stat st;
	if (stat(path, &st)) return -1;
	if (st.st_size > EDIT_BOX_MAX) {
		snprintf(findinfo, sizeof findinfo, "Not applied: the result is longer than this editor holds");
		return -1;
	}
	FILE *in = fopen(path, "rb");
	if (!in) return -1;
	content_size = (int)fread(content_buffer, 1, sizeof(content_buffer) - 1, in);
	fclose(in);
	content_buffer[content_size] = '\0';
	FILE *box = fopen(box_path, "wb");
	if (box) { fwrite(content_buffer, 1, content_size, box); fclose(box); }
	write_ui_file();
	return 0;
}

/* Recount the matches in the live buffer and move the current match by delta (0 keeps it, +1 next, -1 previous,
 * wrapping). Sets findinfo to "N of M (line L)" or a plain message. */
static void find_update(int delta) {
	char out[256];
	if (find_needle[0] == '\0') { find_count = 0; find_cur = 0; snprintf(findinfo, sizeof findinfo, "Type text to find."); return; }
	const char *ca[] = { "count", box_path, find_needle };
	if (run_find_op(ca, 3, out, sizeof out) != 0 || sscanf(out, "count=%d", &find_count) != 1) {
		find_count = 0; find_cur = 0;
		snprintf(findinfo, sizeof findinfo, "Find failed (is the text too long?)");
		return;
	}
	if (find_count == 0) { find_cur = 0; snprintf(findinfo, sizeof findinfo, "No match"); return; }
	if (find_cur < 1 || find_cur > find_count) find_cur = (delta < 0) ? find_count : 1;
	else if (delta > 0) find_cur = find_cur % find_count + 1;
	else if (delta < 0) find_cur = (find_cur - 2 + find_count) % find_count + 1;
	char n[32];
	snprintf(n, sizeof n, "%d", find_cur);
	const char *na[] = { "nth", box_path, find_needle, n };
	int line = 0, col = 0, cnt = 0;
	if (run_find_op(na, 4, out, sizeof out) == 0 && sscanf(out, "line=%d col=%d count=%d", &line, &col, &cnt) >= 1) {
		snprintf(findinfo, sizeof findinfo, "%d of %d (line %d)", find_cur, find_count, line);
		view_top = line; /* the box scrolls so the match's line is its top row */
	}
	else
		snprintf(findinfo, sizeof findinfo, "%d of %d", find_cur, find_count);
}

/* One Find or Replace command from the window (see text_edit_req.c for the verbs). */
static void handle_find_cmd(const char *cmd) {
	char out[256], n[32], tmp[256];
	if (strncmp(cmd, "FIND:", 5) == 0) {
		strncpy(find_needle, cmd + 5, FIND_NEEDLE_MAX); find_needle[FIND_NEEDLE_MAX] = '\0';
		find_cur = 0;
		find_update(0);
	}
	else if (strcmp(cmd, "FINDNEXT") == 0) find_update(1);
	else if (strcmp(cmd, "FINDPREV") == 0) find_update(-1);
	else if (strncmp(cmd, "REPSET:", 7) == 0) {
		strncpy(repl_text, cmd + 7, FIND_NEEDLE_MAX); repl_text[FIND_NEEDLE_MAX] = '\0';
		snprintf(findinfo, sizeof findinfo, "Replace text set");
	}
	else if (strcmp(cmd, "REPLACE") == 0) {
		find_update(0);
		if (find_count > 0) {
			snprintf(n, sizeof n, "%d", find_cur);
			const char *a[] = { "replace_one", box_path, find_needle, repl_text, n, new_path };
			if (run_find_op(a, 6, out, sizeof out) == 0 && copy_file(box_path, undo_path) == 0 && apply_buffer_file(new_path) == 0) {
				find_update(0);
				snprintf(tmp, sizeof tmp, "Replaced 1. %s", findinfo);
				snprintf(findinfo, sizeof findinfo, "%s", tmp);
			} else if (findinfo[0] == '\0' || strncmp(findinfo, "Not applied", 11) != 0) {
				snprintf(findinfo, sizeof findinfo, "Replace failed");
			}
		}
	}
	else if (strcmp(cmd, "REPLACEALL") == 0) {
		find_update(0);
		if (find_count > 0) {
			const char *a[] = { "replace_all", box_path, find_needle, repl_text, new_path };
			int rc = run_find_op(a, 5, out, sizeof out);
			int k = 0;
			if (rc == 0 && sscanf(out, "replaced=%d", &k) == 1 && k > 0 && copy_file(box_path, undo_path) == 0 && apply_buffer_file(new_path) == 0) {
				find_update(0);
				snprintf(tmp, sizeof tmp, "Replaced %d. %s", k, findinfo);
				snprintf(findinfo, sizeof findinfo, "%s", tmp);
			} else if (strncmp(findinfo, "Not applied", 11) != 0) {
				snprintf(findinfo, sizeof findinfo, "Replace all failed");
			}
		}
	}
	else if (strcmp(cmd, "UNDO") == 0) {
		struct stat st;
		if (stat(undo_path, &st) != 0) snprintf(findinfo, sizeof findinfo, "Nothing to undo");
		else if (copy_file(box_path, new_path) == 0 && copy_file(undo_path, box_path) == 0 && copy_file(new_path, undo_path) == 0) {
			FILE *in = fopen(box_path, "rb");
			if (in) {
				content_size = (int)fread(content_buffer, 1, sizeof(content_buffer) - 1, in);
				fclose(in);
				content_buffer[content_size] = '\0';
			}
			find_update(0);
			snprintf(tmp, sizeof tmp, "Undone. %s", findinfo);
			snprintf(findinfo, sizeof findinfo, "%s", tmp);
		} else snprintf(findinfo, sizeof findinfo, "Undo failed");
	}
	write_ui_file();
}

/*
 * handle_action: Dispatch on command from action file.
 * Commands: NEW, SAVE, SAVEAS:<path>
 */
static void handle_action(const char *cmd) {
	if (strcmp(cmd, "NEW") == 0) {
		content_buffer[0] = '\0';
		content_size = 0;
		file_path[0] = '\0';
		strncpy(status, "New file.", sizeof(status) - 1);
		status[sizeof(status) - 1] = '\0';
		seed_editor();
		write_ui_file();
	}
	else if (strcmp(cmd, "SAVE") == 0) {
		if (file_path[0] == '\0') {
			strncpy(status, "No file yet — use Save As (or Open) first.", sizeof(status) - 1);
			status[sizeof(status) - 1] = '\0';
		} else {
			char save_buffer_path[PATH_MAX_LOCAL];
			snprintf(save_buffer_path, sizeof(save_buffer_path), "%s/text_edit_save_buffer.txt", package_dir);

			/* Read from save_buffer (raw bytes, no unescaping) */
			FILE *src = fopen(save_buffer_path, "rb");
			if (!src) {
				snprintf(status, sizeof(status), "Save failed: %s", file_path);
				write_ui_file();
				return;
			}

			int bytes_read = fread(content_buffer, 1, sizeof(content_buffer) - 1, src);
			fclose(src);
			content_buffer[bytes_read] = '\0';
			content_size = bytes_read;

			/* Write to file_path */
			FILE *dst = too_long_to_save(file_path) ? NULL : fopen(file_path, "wb");
			if (!dst) {
				snprintf(status, sizeof(status), "Save failed: %s", file_path);
				write_ui_file();
				return;
			}

			fwrite(content_buffer, 1, content_size, dst);
			fclose(dst);

			snprintf(status, sizeof(status), "Saved: %s", file_path);
		}
		write_ui_file();
	}
	else if (strcmp(cmd, "SAVEAS_ARM") == 0) {
		save_as_armed = 1;
		strncpy(status, "Save As: pick a location in the File Explorer window.", sizeof(status) - 1);
		status[sizeof(status) - 1] = '\0';
		write_ui_file();
	}
	else if (strncmp(cmd, "SAVEAS:", 7) == 0) {
		const char *path = cmd + 7;

		if (path[0] == '\0') {
			strncpy(status, "Save As needs a path — type one first.", sizeof(status) - 1);
			status[sizeof(status) - 1] = '\0';
		} else {
			char save_buffer_path[PATH_MAX_LOCAL];
			snprintf(save_buffer_path, sizeof(save_buffer_path), "%s/text_edit_save_buffer.txt", package_dir);

			/* Read from save_buffer (raw bytes, no unescaping) */
			FILE *src = fopen(save_buffer_path, "rb");
			if (!src) {
				snprintf(status, sizeof(status), "Save failed: %s", path);
				write_ui_file();
				return;
			}

			int bytes_read = fread(content_buffer, 1, sizeof(content_buffer) - 1, src);
			fclose(src);
			content_buffer[bytes_read] = '\0';
			content_size = bytes_read;

			/* Write to path */
			FILE *dst = too_long_to_save(path) ? NULL : fopen(path, "wb");
			if (!dst) {
				snprintf(status, sizeof(status), "Save failed: %s", path);
				write_ui_file();
				return;
			}

			fwrite(content_buffer, 1, content_size, dst);
			fclose(dst);

			/* Update file_path for subsequent plain Save commands */
			strncpy(file_path, path, sizeof(file_path) - 1);
			file_path[sizeof(file_path) - 1] = '\0';

			snprintf(status, sizeof(status), "Saved as: %s", path);
		}
		write_ui_file();
	}
	/* Unknown command: ignore */
}

int main(int argc, char *argv[]) {
	if (argc != 4) {
		fprintf(stderr, "Usage: %s <house_root> <package_dir> <unused>\n", argv[0]);
		return 1;
	}

	/* Store argv */
	strncpy(house_root, argv[1], sizeof(house_root) - 1);
	house_root[sizeof(house_root) - 1] = '\0';

	strncpy(package_dir, argv[2], sizeof(package_dir) - 1);
	package_dir[sizeof(package_dir) - 1] = '\0';

	/* Initialize state */
	content_buffer[0] = '\0';
	content_size = 0;
	file_path[0] = '\0';
	last_fe_result[0] = '\0';
	strncpy(status, "Ready.", sizeof(status) - 1);
	status[sizeof(status) - 1] = '\0';

	/* Create/clear action file */
	char action_path[PATH_MAX_LOCAL];
	snprintf(action_path, sizeof(action_path), "%s/text_edit_action.txt", package_dir);

	FILE *f = fopen(action_path, "w");
	if (f) {
		fprintf(f, "seq=0\ncmd=\n");
		fclose(f);
	}

	/* a file handed over by the desktop's "Open With" (2026-12-30) */
	const char *ho = getenv("HOUSE_OPEN");
	if (ho && ho[0]) {
		FILE *hf = fopen(ho, "rb");
		if (hf) {
			content_size = (int)fread(content_buffer, 1, sizeof(content_buffer) - 1, hf);
			int whole = fgetc(hf) == EOF;
			fclose(hf);
			content_buffer[content_size] = '\0';
			if (whole) { snprintf(file_path, sizeof(file_path), "%s", ho); snprintf(status, sizeof(status), "Opened: %s", ho); }
			else snprintf(status, sizeof(status), "Too big to edit, shown in part (Save As keeps the original): %s", ho);
		}
		if (hf) seed_editor();
		unsetenv("HOUSE_OPEN");
	}

	/* Find bar: paths, the button actions (each a text_edit_req.+x verb, baked into text_edit_ui.txt) and a fresh find file */
	snprintf(find_action_path, sizeof find_action_path, "%s/text_find_action.txt", package_dir);
	snprintf(box_path, sizeof box_path, "%s/text_area_editor.txt", package_dir);
	snprintf(undo_path, sizeof undo_path, "%s/text_edit_undo.txt", package_dir);
	snprintf(new_path, sizeof new_path, "%s/text_find_new.txt", package_dir);
	snprintf(act_find, sizeof act_find, "'%s/ops/+x/text_edit_req.+x' 'FIND'", package_dir);
	snprintf(act_repl, sizeof act_repl, "'%s/ops/+x/text_edit_req.+x' 'REPL'", package_dir);
	snprintf(act_next, sizeof act_next, "'%s/ops/+x/text_edit_req.+x' 'FINDNEXT'", package_dir);
	snprintf(act_prev, sizeof act_prev, "'%s/ops/+x/text_edit_req.+x' 'FINDPREV'", package_dir);
	snprintf(act_replace, sizeof act_replace, "'%s/ops/+x/text_edit_req.+x' 'REPLACE'", package_dir);
	snprintf(act_replall, sizeof act_replall, "'%s/ops/+x/text_edit_req.+x' 'REPLACEALL'", package_dir);
	snprintf(act_undo, sizeof act_undo, "'%s/ops/+x/text_edit_req.+x' 'UNDO'", package_dir);
	findinfo[0] = '\0';
	FILE *ff = fopen(find_action_path, "w");
	if (ff) { fprintf(ff, "seq=0\ncmd=\n"); fclose(ff); }

	/* Write initial UI file */
	write_ui_file();

	/* Main loop */
	static int last_seq = 0;

	while (1) {
		usleep(50000); /* 50ms */

		/* Poll action file */
		char action_buffer[ACTION_BUFFER_SIZE];
		read_kv_line(action_path, "seq=", action_buffer, sizeof(action_buffer));
		int seq = atoi(action_buffer);

		if (seq > last_seq) {
			last_seq = seq;

			read_kv_line(action_path, "cmd=", action_buffer, sizeof(action_buffer));
			handle_action(action_buffer);
		}

		/* Poll the Find bar (its own seq, see text_edit_req.c) */
		char fa_buffer[ACTION_BUFFER_SIZE];
		read_kv_line(find_action_path, "seq=", fa_buffer, sizeof(fa_buffer));
		int fseq = atoi(fa_buffer);
		if (fseq > last_find_seq) {
			last_find_seq = fseq;
			read_kv_line(find_action_path, "cmd=", fa_buffer, sizeof(fa_buffer));
			handle_find_cmd(fa_buffer);
		}

		/* Poll File Explorer widget */
		char fe_ui_path[PATH_MAX_LOCAL];
		snprintf(fe_ui_path, sizeof(fe_ui_path), "%s/&.widgits/file-explorer/file_explorer_ui.txt", house_root);

		char result_action[256];
		read_kv_line(fe_ui_path, "result_action=", result_action, sizeof(result_action));

		if (strcmp(result_action, "LOAD") == 0) {
			char result[PATH_MAX_LOCAL];
			read_kv_line(fe_ui_path, "result=", result, sizeof(result));

			if (result[0] != '\0' && strcmp(result, last_fe_result) != 0) {
				/* New file pick from File Explorer */
				strncpy(last_fe_result, result, sizeof(last_fe_result) - 1);
				last_fe_result[sizeof(last_fe_result) - 1] = '\0';

				if (save_as_armed) {
					/* Save As: the pick is a save TARGET, not a file to
					 * load. Write the current buffer (dumped to
					 * text_edit_save_buffer.txt by TXT_SAVEAS) to it. */
					save_as_armed = 0;
					char save_buffer_path[PATH_MAX_LOCAL];
					snprintf(save_buffer_path, sizeof(save_buffer_path), "%s/text_edit_save_buffer.txt", package_dir);
					FILE *src = fopen(save_buffer_path, "rb");
					if (src) {
						int n = fread(content_buffer, 1, sizeof(content_buffer) - 1, src);
						fclose(src);
						content_buffer[n] = '\0';
						content_size = n;
					}
					FILE *dst = too_long_to_save(result) ? NULL : fopen(result, "wb");
					if (dst) {
						fwrite(content_buffer, 1, content_size, dst);
						fclose(dst);
						strncpy(file_path, result, sizeof(file_path) - 1);
						file_path[sizeof(file_path) - 1] = '\0';
						snprintf(status, sizeof(status), "Saved as: %s", result);
					} else {
						snprintf(status, sizeof(status), "Save As failed: %s", result);
					}
					write_ui_file();
				} else {
					FILE *file = fopen(result, "rb");
					if (file) {
						int bytes_read = fread(content_buffer, 1, sizeof(content_buffer) - 1, file);
						fclose(file);
						content_buffer[bytes_read] = '\0';
						content_size = bytes_read;

						strncpy(file_path, result, sizeof(file_path) - 1);
						file_path[sizeof(file_path) - 1] = '\0';

						seed_editor();
						snprintf(status, sizeof(status), "Opened: %s", result);
					} else {
						snprintf(status, sizeof(status), "Failed to open: %s", result);
					}

					write_ui_file();
				}
			}
		}
	}

	return 0;
}
