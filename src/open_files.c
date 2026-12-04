/*
 * open_files.c - the open file table. Files are identified by the directory
 * they live in plus their short name, so two files with the same name in
 * different directories can both be open.
 */

#include "open_files.h"

#include <string.h>

OpenFile open_files[MAX_OPEN_FILES];

void of_init(void)
{
    memset(open_files, 0, sizeof(open_files));
}

/* Converts "-r", "-w", "-rw" or "-wr" to a mode mask; 0 if invalid. */
int of_parse_mode(const char *flag)
{
    if (strcmp(flag, "-r") == 0)
        return MODE_READ;
    if (strcmp(flag, "-w") == 0)
        return MODE_WRITE;
    if (strcmp(flag, "-rw") == 0 || strcmp(flag, "-wr") == 0)
        return MODE_READ | MODE_WRITE;
    return 0;
}

const char *of_mode_string(int mode)
{
    if (mode == (MODE_READ | MODE_WRITE))
        return "-rw";
    return mode == MODE_READ ? "-r" : "-w";
}

/* Index of the open file with this name in this directory, or -1. */
int of_find(uint32_t dir_cluster, const uint8_t raw_name[DIR_NAME_LEN])
{
    for (int i = 0; i < MAX_OPEN_FILES; i++) {
        if (open_files[i].in_use && open_files[i].dir_cluster == dir_cluster &&
            memcmp(open_files[i].raw_name, raw_name, DIR_NAME_LEN) == 0)
            return i;
    }
    return -1;
}

/* Puts the file in the lowest free slot; returns its index or -1 if full. */
int of_add(uint32_t dir_cluster, const uint8_t raw_name[DIR_NAME_LEN], int mode)
{
    for (int i = 0; i < MAX_OPEN_FILES; i++) {
        OpenFile *f = &open_files[i];

        if (f->in_use)
            continue;
        f->in_use = true;
        memcpy(f->raw_name, raw_name, DIR_NAME_LEN);
        fat_to_name(raw_name, f->name);
        f->mode = mode;
        f->offset = 0;
        f->dir_cluster = dir_cluster;
        snprintf(f->path, sizeof(f->path), "%s", cwd_path);
        return i;
    }
    return -1;
}

void of_remove(int index)
{
    memset(&open_files[index], 0, sizeof(open_files[index]));
}

bool of_any_open(void)
{
    for (int i = 0; i < MAX_OPEN_FILES; i++) {
        if (open_files[i].in_use)
            return true;
    }
    return false;
}

bool of_any_in_dir(uint32_t dir_cluster)
{
    for (int i = 0; i < MAX_OPEN_FILES; i++) {
        if (open_files[i].in_use && open_files[i].dir_cluster == dir_cluster)
            return true;
    }
    return false;
}

/* True if any open file lives in dir_path or one of its subdirectories. */
bool of_any_under_path(const char *dir_path)
{
    size_t len = strlen(dir_path);

    for (int i = 0; i < MAX_OPEN_FILES; i++) {
        const char *p = open_files[i].path;

        if (open_files[i].in_use && strncmp(p, dir_path, len) == 0 &&
            (p[len] == '\0' || p[len] == '/'))
            return true;
    }
    return false;
}

/*
 * Shared lookup for lseek/read/write: finds FILENAME in the current
 * directory, checks it is a regular file that is open with required_mode,
 * and prints a descriptive error otherwise. Returns the table index or -1.
 */
int of_resolve(const char *name, int required_mode, DirEntry *entry, long *offset)
{
    uint8_t raw[DIR_NAME_LEN];
    int index;

    if (!name_to_fat(name, raw)) {
        printf("Error: '%s' is not a valid file name.\n", name);
        return -1;
    }
    if (!dir_find(cwd_cluster, raw, entry, offset)) {
        printf("Error: file '%s' does not exist.\n", name);
        return -1;
    }
    if (entry_is_dir(entry)) {
        printf("Error: '%s' is a directory.\n", name);
        return -1;
    }
    index = of_find(cwd_cluster, raw);
    if (index < 0) {
        printf("Error: file '%s' is not open.\n", name);
        return -1;
    }
    if ((open_files[index].mode & required_mode) != required_mode) {
        printf("Error: file '%s' is not open for %s.\n", name,
               required_mode == MODE_READ ? "reading" : "writing");
        return -1;
    }
    return index;
}
