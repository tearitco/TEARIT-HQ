/*
 * doom4_say_op - turn a Doom-style action ledger into readable narration.
 *
 * Usage: doom4_say_op <ledger_file>
 *
 * Each ledger line has the form "EVENT | actor".  Known combinations are
 * printed as one human-readable sentence; anything else is skipped.
 * Exit status is 2 when the ledger file cannot be opened, 0 otherwise.
 */

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

/* Trim leading and trailing whitespace in place; returns the new start. */
static char *trim(char *text)
{
    char *end;

    while (*text != '\0' && isspace((unsigned char)*text))
        text++;
    if (*text == '\0')
        return text;
    end = text + strlen(text) - 1;
    while (end > text && isspace((unsigned char)*end))
        *end-- = '\0';
    return text;
}

/* Return the sentence for a known event/actor pair, or NULL to skip it. */
static const char *narrate(const char *event, const char *actor)
{
    if (strcmp(event, "JUMP") == 0 && strcmp(actor, "player") == 0)
        return "You jump.";
    if (strcmp(event, "CROUCH") == 0 && strcmp(actor, "player") == 0)
        return "You crouch.";
    if (strcmp(event, "VAULT") == 0 && strcmp(actor, "player") == 0)
        return "You vault.";
    if (strcmp(event, "ENEMY") == 0 && strcmp(actor, "crouch") == 0)
        return "The enemy crouches.";
    if (strcmp(event, "ENEMY") == 0 && strcmp(actor, "shoot") == 0)
        return "The enemy shoots.";
    if (strcmp(event, "ENEMY") == 0 && strcmp(actor, "wait") == 0)
        return "The enemy waits.";
    if (strcmp(event, "WIN") == 0 && strcmp(actor, "player") == 0)
        return "You win.";
    return NULL;
}

int main(int argc, char **argv)
{
    FILE *ledger;
    char *line = NULL;
    size_t capacity = 0;
    ssize_t length;

    if (argc < 2)
        return 2;

    ledger = fopen(argv[1], "r");
    if (ledger == NULL)
        return 2;

    while ((length = getline(&line, &capacity, ledger)) != -1) {
        char *separator;
        char *event;
        char *actor;
        const char *sentence;

        (void)length;
        separator = strchr(line, '|');
        if (separator == NULL)
            continue;
        *separator = '\0';
        event = trim(line);
        actor = trim(separator + 1);
        sentence = narrate(event, actor);
        if (sentence != NULL)
            printf("%s\n", sentence);
    }

    free(line);
    fclose(ledger);
    return 0;
}
