#pragma once

/*
 * directory.h - directory entries, short names, and the current working
 * directory of the shell.
 */

#include "fat32.h"

#define MAX_PATH_LEN 4096
#define DISPLAY_NAME_LEN 13 /* "NAMEXXXX.EXT" + '\0' */

/* Current working directory inside the image. */
extern uint32_t cwd_cluster;
extern char cwd_path[MAX_PATH_LEN]; /* "" for root, otherwise "/RED/SUB" */

void cwd_init(void);
uint32_t root_cluster(void);
uint32_t normalize_dir_cluster(uint32_t cluster);

/* Name conversion between user input and the 11-byte DIR_Name field. */
bool name_to_fat(const char *input, uint8_t out[DIR_NAME_LEN]);
void fat_to_name(const uint8_t raw[DIR_NAME_LEN], char out[DISPLAY_NAME_LEN]);
bool name_is_dot(const uint8_t raw[DIR_NAME_LEN]);

/* Entry classification */
bool entry_is_end(const DirEntry *e);
bool entry_is_deleted(const DirEntry *e);
bool entry_is_long_name(const DirEntry *e);
bool entry_is_visible(const DirEntry *e);
bool entry_is_dir(const DirEntry *e);

/* Entry fields */
uint32_t entry_cluster(const DirEntry *e);
void entry_set_cluster(DirEntry *e, uint32_t cluster);
void entry_init(DirEntry *e, const uint8_t name[DIR_NAME_LEN], uint8_t attr,
                uint32_t cluster);
void entry_touch(DirEntry *e);

/* Reading/writing a single entry at an absolute image offset */
bool entry_read(long offset, DirEntry *e);
bool entry_write(long offset, const DirEntry *e);

/* Directory-level operations */
long *dir_slot_offsets(uint32_t dir_cluster, size_t *count);
bool dir_find(uint32_t dir_cluster, const uint8_t name[DIR_NAME_LEN], DirEntry *out,
              long *offset);
bool dir_add(uint32_t dir_cluster, const DirEntry *e);
void dir_remove(uint32_t dir_cluster, long offset);
bool dir_is_empty(uint32_t dir_cluster);
