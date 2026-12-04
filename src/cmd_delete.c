/*
 * cmd_delete.c - Part 6: rm and rmdir.
 */

#include "commands.h"
#include "open_files.h"

#include <stdio.h>

/* rm FILENAME: frees the file's clusters, then deletes its entry. */
void cmd_rm(tokenlist *tokens, const char *line)
{
    uint8_t raw[DIR_NAME_LEN];
    const char *name;
    DirEntry entry;
    long offset;

    (void)line;
    if (!check_args(tokens, 2, "rm [FILENAME]"))
        return;
    name = tokens->items[1];
    if (!parse_name_arg(name, raw))
        return;
    if (!dir_find(cwd_cluster, raw, &entry, &offset)) {
        printf("Error: file '%s' does not exist.\n", name);
        return;
    }
    if (entry_is_dir(&entry)) {
        printf("Error: '%s' is a directory (use rmdir).\n", name);
        return;
    }
    if (of_find(cwd_cluster, raw) >= 0) {
        printf("Error: file '%s' is open; close it first.\n", name);
        return;
    }

    free_chain(entry_cluster(&entry));
    dir_remove(cwd_cluster, offset);
}

/* rmdir DIRNAME: removes an empty directory and frees its clusters. */
void cmd_rmdir(tokenlist *tokens, const char *line)
{
    uint8_t raw[DIR_NAME_LEN];
    const char *name;
    DirEntry entry;
    long offset;
    uint32_t cluster;

    (void)line;
    if (!check_args(tokens, 2, "rmdir [DIRNAME]"))
        return;
    name = tokens->items[1];
    if (!parse_name_arg(name, raw))
        return;
    if (name_is_dot(raw)) {
        printf("Error: cannot remove '%s'.\n", name);
        return;
    }
    if (!dir_find(cwd_cluster, raw, &entry, &offset)) {
        printf("Error: directory '%s' does not exist.\n", name);
        return;
    }
    if (!entry_is_dir(&entry)) {
        printf("Error: '%s' is not a directory.\n", name);
        return;
    }

    cluster = entry_cluster(&entry);
    if (of_any_in_dir(cluster)) {
        printf("Error: a file is open in directory '%s'.\n", name);
        return;
    }
    if (!dir_is_empty(cluster)) {
        printf("Error: directory '%s' is not empty.\n", name);
        return;
    }

    free_chain(cluster);
    dir_remove(cwd_cluster, offset);
}
