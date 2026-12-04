/*
 * cmd_navigation.c - Part 2: cd and ls.
 */

#include "commands.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Drops the last component of cwd_path ("/A/B" -> "/A", "/A" -> ""). */
static void path_pop(void)
{
    char *slash = strrchr(cwd_path, '/');

    if (slash != NULL)
        *slash = '\0';
}

/* Appends "/name" to cwd_path; false if the path would be too long. */
static bool path_push(const char *name)
{
    size_t len = strlen(cwd_path);

    if (len + 1 + strlen(name) >= MAX_PATH_LEN)
        return false;
    snprintf(cwd_path + len, MAX_PATH_LEN - len, "/%s", name);
    return true;
}

/* cd DIRNAME: moves the current working directory one level. */
void cmd_cd(tokenlist *tokens, const char *line)
{
    uint8_t raw[DIR_NAME_LEN];
    char display[DISPLAY_NAME_LEN];
    const char *name;
    DirEntry entry;

    (void)line;
    if (!check_args(tokens, 2, "cd [DIRNAME]"))
        return;
    name = tokens->items[1];
    if (!parse_name_arg(name, raw))
        return;
    if (strcmp(name, ".") == 0)
        return;

    if (!dir_find(cwd_cluster, raw, &entry, NULL)) {
        printf("Error: directory '%s' does not exist.\n", name);
        return;
    }
    if (!entry_is_dir(&entry)) {
        printf("Error: '%s' is not a directory.\n", name);
        return;
    }

    if (strcmp(name, "..") == 0) {
        path_pop();
    } else {
        fat_to_name(entry.DIR_Name, display);
        if (!path_push(display)) {
            printf("Error: path is too long.\n");
            return;
        }
    }
    cwd_cluster = normalize_dir_cluster(entry_cluster(&entry));
}

/* ls: prints every name in the current directory, one per line. */
void cmd_ls(tokenlist *tokens, const char *line)
{
    size_t count;
    long *slots;

    (void)line;
    if (!check_args(tokens, 1, "ls"))
        return;

    slots = dir_slot_offsets(cwd_cluster, &count);
    for (size_t i = 0; slots != NULL && i < count; i++) {
        DirEntry e;
        char display[DISPLAY_NAME_LEN];

        if (!entry_read(slots[i], &e) || entry_is_end(&e))
            break;
        if (!entry_is_visible(&e))
            continue;
        fat_to_name(e.DIR_Name, display);
        printf("%s\n", display);
    }
    free(slots);
}
