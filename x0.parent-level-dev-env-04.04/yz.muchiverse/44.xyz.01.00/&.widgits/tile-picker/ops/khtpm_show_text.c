/* khtpm_show_text - real, generic "Show Text" event command, 2026-08-05.
 * Real RPG Maker command (confirmed, #.ref/menu/event.commands.1.txt).
 * Direct instruction: "we should use this as a chance to copy 'show
 * text' rpg maker command, and do this entirely with khtpm."
 *
 * Fire-and-forget: writes a real SHOW_TEXT_FILE relay command into the
 * entity's own already-running tp_desktop_window.c process. Real RPG
 * Maker semantics block event processing until the player dismisses the
 * text - not implemented here (this op returns immediately after
 * queuing the display) since every real caller this pass uses Show Text
 * as the LAST command in its own branch, where blocking wouldn't change
 * anything observable. A real "wait for dismiss" version would need its
 * own result-file convention, same shape as khtpm_show_choices.c's -
 * add if a future real script needs commands AFTER a Show Text.
 *
 * Usage: khtpm_show_text.+x <entity_package_dir> <text_file> [next_op [next_arg...]]
 *   text_file: a real, already-line-wrapped plain text file (the
 *   caller is responsible for real line wrapping - this op does not
 *   reflow text, it displays each real line as its own popup row).
 *   next_op + next_arg...: OPTIONAL (2026-12-13, book-stack verse, design
 *   16.game/BOOK-STACK-VERSE-RIGHT-ARROW-DESIGN-2026-12-13.md). The command the popup
 *   runs when the player presses Right while it has focus. It is written, one
 *   argument per line, to <entity_package_dir>/show_text_next.txt; the entity
 *   reads that file on Right and runs it with the output file and the file on
 *   screen appended. Without next arguments the file is removed, so a popup
 *   without a next command never inherits one from an earlier popup.
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define PATH_BUF 4352

int main(int argc, char **argv) {
    if (argc < 3) {
        fprintf(stderr, "Usage: khtpm_show_text.+x <entity_package_dir> <text_file> [next_op [next_arg...]]\n");
        return 1;
    }
    const char *package_dir = argv[1];
    const char *text_file = argv[2];

    /* the next command FIRST: the entity reads it when the popup line below arrives */
    char next_path[PATH_BUF];
    snprintf(next_path, sizeof(next_path), "%s/show_text_next.txt", package_dir);
    if (argc > 3) {
        FILE *nf = fopen(next_path, "w");
        if (!nf) {
            fprintf(stderr, "khtpm_show_text: cannot open %s\n", next_path);
            return 1;
        }
        for (int i = 3; i < argc; i++) fprintf(nf, "%s\n", argv[i]);
        fclose(nf);
    } else {
        unlink(next_path);
    }

    char relay_path[PATH_BUF];
    snprintf(relay_path, sizeof(relay_path), "%s/interact_relay.txt", package_dir);
    FILE *rf = fopen(relay_path, "w");
    if (!rf) {
        fprintf(stderr, "khtpm_show_text: cannot open %s\n", relay_path);
        return 1;
    }
    fprintf(rf, "SHOW_TEXT_FILE:%s\n", text_file);
    fclose(rf);
    return 0;
}
