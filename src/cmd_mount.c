/*
 * cmd_mount.c - Part 1: info and exit.
 */

#include "commands.h"
#include "open_files.h"

#include <stdio.h>

/* info: prints the boot sector values requested by the assignment. */
void cmd_info(tokenlist *tokens, const char *line)
{
    (void)line;
    if (!check_args(tokens, 1, "info"))
        return;

    printf("Position of root cluster: %u\n", fs.bpb.BPB_RootClus);
    printf("Bytes per sector: %u\n", fs.bpb.BPB_BytsPerSec);
    printf("Sectors per cluster: %u\n", fs.bpb.BPB_SecPerClus);
    printf("Total # of clusters in data region: %u\n", fs.data_clusters);
    printf("# of entries in one FAT: %u\n", fs.fat_entries);
    printf("Size of image (in bytes): %ld\n", fs.image_size);
}

/*
 * exit: closes every open file and the image. Returns true if the shell
 * should terminate (false if the arguments were wrong).
 */
bool cmd_exit(tokenlist *tokens)
{
    if (!check_args(tokens, 1, "exit"))
        return false;
    of_init();
    fs_unmount();
    return true;
}
