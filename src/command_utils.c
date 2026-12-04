/*
 * command_utils.c - argument checking shared by all commands.
 */

#include "commands.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

/* Prints a usage error unless the command has exactly expected tokens. */
bool check_args(tokenlist *tokens, size_t expected, const char *usage)
{
    if (tokens->size == expected)
        return true;
    printf("Error: wrong number of arguments. Usage: %s\n", usage);
    return false;
}

/* Converts a FILENAME/DIRNAME argument to short-name form, or prints an error. */
bool parse_name_arg(const char *input, uint8_t raw[DIR_NAME_LEN])
{
    if (name_to_fat(input, raw))
        return true;
    printf("Error: '%s' is not a valid name (max 8 characters, optional "
           ".EXT of up to 3, no special characters).\n", input);
    return false;
}

/* Parses a non-negative decimal number that fits in 32 bits. */
bool parse_uint32(const char *text, uint32_t *value)
{
    unsigned long long parsed;
    char *end;

    if (text[0] == '\0')
        return false;
    for (const char *p = text; *p != '\0'; p++) {
        if (!isdigit((unsigned char)*p))
            return false;
    }
    errno = 0;
    parsed = strtoull(text, &end, 10);
    if (errno != 0 || *end != '\0' || parsed > 0xFFFFFFFFULL)
        return false;
    *value = (uint32_t)parsed;
    return true;
}
