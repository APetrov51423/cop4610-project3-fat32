#pragma once

/*
 * open_files.h - the shell's open file table (at most 10 open files).
 */

#include "directory.h"

#define MAX_OPEN_FILES 10

#define MODE_READ 0x1
#define MODE_WRITE 0x2

typedef struct {
    bool in_use;
    uint8_t raw_name[DIR_NAME_LEN]; /* name as stored in DIR_Name */
    char name[DISPLAY_NAME_LEN];    /* name for display */
    int mode;                       /* MODE_READ and/or MODE_WRITE */
    uint32_t offset;                /* current read/write position in bytes */
    uint32_t dir_cluster;           /* first cluster of the containing directory */
    char path[MAX_PATH_LEN];        /* path of the containing directory */
} OpenFile;

extern OpenFile open_files[MAX_OPEN_FILES];

void of_init(void);
int of_parse_mode(const char *flag);
const char *of_mode_string(int mode);
int of_find(uint32_t dir_cluster, const uint8_t raw_name[DIR_NAME_LEN]);
int of_add(uint32_t dir_cluster, const uint8_t raw_name[DIR_NAME_LEN], int mode);
void of_remove(int index);
bool of_any_open(void);
bool of_any_in_dir(uint32_t dir_cluster);
bool of_any_under_path(const char *dir_path);

int of_resolve(const char *name, int required_mode, DirEntry *entry, long *offset);
