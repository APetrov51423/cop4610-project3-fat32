/*
 * cmd_create.c - Part 3: mkdir and creat.
 */

#include "commands.h"

#include <stdio.h>

/*
 * Validates a name for a new entry in the current directory: it must be a
 * legal short name, not "." or "..", and not already in use.
 */
static bool check_new_name(const char *name, uint8_t raw[DIR_NAME_LEN])
{
    if (!parse_name_arg(name, raw))
        return false;
    if (name_is_dot(raw) || dir_find(cwd_cluster, raw, NULL, NULL)) {
        printf("Error: a file or directory named '%s' already exists.\n", name);
        return false;
    }
    return true;
}

/* mkdir DIRNAME: allocates a cluster holding "." and ".." and links it in. */
void cmd_mkdir(tokenlist *tokens, const char *line)
{
    uint8_t raw[DIR_NAME_LEN];
    uint8_t dot_name[DIR_NAME_LEN];
    uint8_t dotdot_name[DIR_NAME_LEN];
    DirEntry entry, dot, dotdot;
    uint32_t cluster;
    uint32_t parent;

    (void)line;
    if (!check_args(tokens, 2, "mkdir [DIRNAME]") || !check_new_name(tokens->items[1], raw))
        return;

    cluster = alloc_cluster(0);
    if (cluster == 0) {
        printf("Error: no free clusters left on the image.\n");
        return;
    }

    /* ".." points at the parent, which is stored as 0 for the root. */
    parent = cwd_cluster == root_cluster() ? 0 : cwd_cluster;
    name_to_fat(".", dot_name);
    name_to_fat("..", dotdot_name);
    entry_init(&dot, dot_name, ATTR_DIRECTORY, cluster);
    entry_init(&dotdot, dotdot_name, ATTR_DIRECTORY, parent);
    entry_write(cluster_to_offset(cluster), &dot);
    entry_write(cluster_to_offset(cluster) + DIR_ENTRY_SIZE, &dotdot);

    entry_init(&entry, raw, ATTR_DIRECTORY, cluster);
    if (!dir_add(cwd_cluster, &entry)) {
        free_chain(cluster);
        printf("Error: could not add '%s' to the current directory.\n", tokens->items[1]);
    }
}

/* creat FILENAME: adds an empty file (no clusters, size 0). */
void cmd_creat(tokenlist *tokens, const char *line)
{
    uint8_t raw[DIR_NAME_LEN];
    DirEntry entry;

    (void)line;
    if (!check_args(tokens, 2, "creat [FILENAME]") || !check_new_name(tokens->items[1], raw))
        return;

    entry_init(&entry, raw, ATTR_ARCHIVE, 0);
    if (!dir_add(cwd_cluster, &entry))
        printf("Error: could not add '%s' to the current directory.\n", tokens->items[1]);
}
