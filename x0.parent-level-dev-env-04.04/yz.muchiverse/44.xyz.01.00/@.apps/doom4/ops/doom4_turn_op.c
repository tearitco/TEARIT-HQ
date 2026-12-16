#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * doom4_turn_op <ledger_file> <jump|crouch|vault>
 *
 * Appends the player's action and the enemy's reply to the ledger, and
 * awards a win once the ledger holds at least three vaults.
 */

static int line_equals(const char *line, size_t len, const char *target)
{
    while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r'))
        len--;

    size_t tlen = strlen(target);
    return len == tlen && memcmp(line, target, len) == 0;
}

int main(int argc, char **argv)
{
    if (argc != 3)
        return 2;

    const char *path = argv[1];
    const char *cmd = argv[2];

    const char *action_line;
    const char *enemy_line;
    int is_vault = 0;

    if (strcmp(cmd, "jump") == 0) {
        action_line = "JUMP | player\n";
        enemy_line = "ENEMY | crouch\n";
    } else if (strcmp(cmd, "crouch") == 0) {
        action_line = "CROUCH | player\n";
        enemy_line = "ENEMY | wait\n";
    } else if (strcmp(cmd, "vault") == 0) {
        action_line = "VAULT | player\n";
        enemy_line = "ENEMY | shoot\n";
        is_vault = 1;
    } else {
        return 2;
    }

    FILE *f = fopen(path, "r+");
    if (f == NULL)
        return 2;

    /* Read the current ledger into memory. */
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return 2;
    }
    long size = ftell(f);
    if (size < 0) {
        fclose(f);
        return 2;
    }
    if (fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return 2;
    }

    char *buf = NULL;
    size_t len = 0;
    if (size > 0) {
        buf = malloc((size_t)size + 1);
        if (buf == NULL) {
            fclose(f);
            return 2;
        }
        len = fread(buf, 1, (size_t)size, f);
        buf[len] = '\0';
    }

    /* Count existing vault lines and check for an existing win. */
    size_t vault_count = 0;
    int has_win = 0;
    size_t start = 0;
    for (size_t i = 0; i <= len; i++) {
        if (i == len || buf[i] == '\n') {
            if (i > start) {
                if (line_equals(buf + start, i - start, "VAULT | player"))
                    vault_count++;
                else if (line_equals(buf + start, i - start, "WIN | player"))
                    has_win = 1;
            }
            start = i + 1;
        }
    }

    if (is_vault)
        vault_count++;

    /* Append the new lines without touching what is already there. */
    if (fseek(f, 0, SEEK_END) != 0) {
        free(buf);
        fclose(f);
        return 2;
    }

    if (len > 0 && buf[len - 1] != '\n')
        fputc('\n', f);

    fputs(action_line, f);
    fputs(enemy_line, f);
    if (vault_count >= 3 && !has_win)
        fputs("WIN | player\n", f);

    free(buf);

    if (fclose(f) != 0)
        return 2;

    return 0;
}
