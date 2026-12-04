/*
 * lexer.c - reads a line from stdin and splits it into whitespace-separated
 * tokens (adapted from the provided starter code).
 */

#include "lexer.h"

#include <stdio.h>
#include <string.h>

#define CHUNK_LEN 5
#define TOKEN_DELIMITERS " \t\r"

/* Reads one line of any length. Returns NULL at end of input. */
char *get_input(void)
{
    char *buffer = NULL;
    size_t bufsize = 0;
    char line[CHUNK_LEN];
    bool got_any = false;

    while (fgets(line, CHUNK_LEN, stdin) != NULL) {
        char *newline = strchr(line, '\n');
        size_t addby = newline ? (size_t)(newline - line) : strlen(line);
        char *grown = realloc(buffer, bufsize + addby + 1);

        got_any = true;
        if (grown == NULL)
            break;
        buffer = grown;
        memcpy(&buffer[bufsize], line, addby);
        bufsize += addby;
        if (newline != NULL)
            break;
    }

    if (!got_any) {
        free(buffer);
        return NULL;
    }
    if (buffer == NULL)
        buffer = malloc(1);
    if (buffer != NULL)
        buffer[bufsize] = '\0';
    return buffer;
}

tokenlist *new_tokenlist(void)
{
    tokenlist *tokens = malloc(sizeof(tokenlist));

    tokens->size = 0;
    tokens->items = malloc(sizeof(char *));
    tokens->items[0] = NULL; /* keep the list NULL terminated */
    return tokens;
}

void add_token(tokenlist *tokens, char *item)
{
    size_t i = tokens->size;

    tokens->items = realloc(tokens->items, (i + 2) * sizeof(char *));
    tokens->items[i] = malloc(strlen(item) + 1);
    tokens->items[i + 1] = NULL;
    strcpy(tokens->items[i], item);
    tokens->size += 1;
}

tokenlist *get_tokens(char *input)
{
    char *buf = malloc(strlen(input) + 1);
    tokenlist *tokens = new_tokenlist();
    char *tok;

    strcpy(buf, input);
    tok = strtok(buf, TOKEN_DELIMITERS);
    while (tok != NULL) {
        add_token(tokens, tok);
        tok = strtok(NULL, TOKEN_DELIMITERS);
    }
    free(buf);
    return tokens;
}

void free_tokens(tokenlist *tokens)
{
    for (size_t i = 0; i < tokens->size; i++)
        free(tokens->items[i]);
    free(tokens->items);
    free(tokens);
}
