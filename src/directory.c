/*
 * directory.c - helpers for walking directory clusters, converting short
 * names, and adding/removing directory entries.
 */

#include "directory.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define NAME_BASE_LEN 8
#define NAME_EXT_LEN 3
#define KANJI_E5_SUBSTITUTE 0x05

uint32_t cwd_cluster;
char cwd_path[MAX_PATH_LEN];

/* ---------- current working directory ---------- */

uint32_t root_cluster(void)
{
    return fs.bpb.BPB_RootClus;
}

void cwd_init(void)
{
    cwd_cluster = root_cluster();
    cwd_path[0] = '\0';
}

/* ".." entries store 0 when the parent is the root directory. */
uint32_t normalize_dir_cluster(uint32_t cluster)
{
    return cluster == 0 ? root_cluster() : cluster;
}

/* ---------- names ---------- */

/* Characters allowed in a short name (FAT spec section 6.1). */
static bool is_legal_name_char(unsigned char c)
{
    if (c <= 0x20 || c >= 0x7F)
        return false;
    return strchr("\"*+,./:;<=>?[\\]|", c) == NULL;
}

/* Copies len characters of src into dst in upper case, validating each one. */
static bool copy_name_part(uint8_t *dst, const char *src, size_t len)
{
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)src[i];

        if (!is_legal_name_char(c))
            return false;
        dst[i] = (uint8_t)toupper(c);
    }
    return true;
}

/*
 * Converts user input such as "red" or "foo.txt" into the space-padded,
 * upper-case 11-byte form stored in DIR_Name. Returns false if the name is
 * empty, too long, or contains characters FAT does not allow.
 */
bool name_to_fat(const char *input, uint8_t out[DIR_NAME_LEN])
{
    const char *dot;
    size_t base_len, ext_len;

    memset(out, ' ', DIR_NAME_LEN);
    if (strcmp(input, ".") == 0 || strcmp(input, "..") == 0) {
        memcpy(out, input, strlen(input));
        return true;
    }

    dot = strchr(input, '.');
    base_len = dot ? (size_t)(dot - input) : strlen(input);
    ext_len = dot ? strlen(dot + 1) : 0;

    if (base_len == 0 || base_len > NAME_BASE_LEN || ext_len > NAME_EXT_LEN)
        return false;
    if (!copy_name_part(out, input, base_len))
        return false;
    return dot == NULL || copy_name_part(out + NAME_BASE_LEN, dot + 1, ext_len);
}

/* Trims the padding from a DIR_Name field and adds the implied '.'. */
void fat_to_name(const uint8_t raw[DIR_NAME_LEN], char out[DISPLAY_NAME_LEN])
{
    size_t len = 0;
    int base_end = NAME_BASE_LEN;
    int ext_end = DIR_NAME_LEN;

    while (base_end > 0 && raw[base_end - 1] == ' ')
        base_end--;
    while (ext_end > NAME_BASE_LEN && raw[ext_end - 1] == ' ')
        ext_end--;

    for (int i = 0; i < base_end; i++)
        out[len++] = (char)raw[i];
    if (len > 0 && (unsigned char)out[0] == KANJI_E5_SUBSTITUTE)
        out[0] = (char)DIR_ENTRY_FREE;
    if (ext_end > NAME_BASE_LEN) {
        out[len++] = '.';
        for (int i = NAME_BASE_LEN; i < ext_end; i++)
            out[len++] = (char)raw[i];
    }
    out[len] = '\0';
}

bool name_is_dot(const uint8_t raw[DIR_NAME_LEN])
{
    return memcmp(raw, ".          ", DIR_NAME_LEN) == 0 ||
           memcmp(raw, "..         ", DIR_NAME_LEN) == 0;
}

/* ---------- entry classification ---------- */

bool entry_is_end(const DirEntry *e)
{
    return e->DIR_Name[0] == DIR_ENTRY_END;
}

bool entry_is_deleted(const DirEntry *e)
{
    return e->DIR_Name[0] == DIR_ENTRY_FREE;
}

bool entry_is_long_name(const DirEntry *e)
{
    return (e->DIR_Attr & ATTR_LONG_NAME_MASK) == ATTR_LONG_NAME;
}

/* True for live short-name entries that name a file or directory. */
bool entry_is_visible(const DirEntry *e)
{
    if (entry_is_end(e) || entry_is_deleted(e) || entry_is_long_name(e))
        return false;
    return (e->DIR_Attr & ATTR_VOLUME_ID) == 0;
}

bool entry_is_dir(const DirEntry *e)
{
    return (e->DIR_Attr & ATTR_DIRECTORY) != 0;
}

/* ---------- entry fields ---------- */

uint32_t entry_cluster(const DirEntry *e)
{
    return ((uint32_t)e->DIR_FstClusHI << 16) | e->DIR_FstClusLO;
}

void entry_set_cluster(DirEntry *e, uint32_t cluster)
{
    e->DIR_FstClusHI = (uint16_t)(cluster >> 16);
    e->DIR_FstClusLO = (uint16_t)(cluster & 0xFFFF);
}

/* Current local time in FAT date/time format (FAT spec section 6.3). */
static void current_fat_time(uint16_t *date, uint16_t *time_of_day)
{
    time_t now = time(NULL);
    struct tm *t = localtime(&now);

    *date = (uint16_t)(((t->tm_year - 80) << 9) | ((t->tm_mon + 1) << 5) | t->tm_mday);
    *time_of_day = (uint16_t)((t->tm_hour << 11) | (t->tm_min << 5) | (t->tm_sec / 2));
}

/* Fills in a fresh entry with creation and modification times set to now. */
void entry_init(DirEntry *e, const uint8_t name[DIR_NAME_LEN], uint8_t attr,
                uint32_t cluster)
{
    uint16_t date, time_of_day;

    memset(e, 0, sizeof(*e));
    memcpy(e->DIR_Name, name, DIR_NAME_LEN);
    e->DIR_Attr = attr;
    entry_set_cluster(e, cluster);
    current_fat_time(&date, &time_of_day);
    e->DIR_CrtDate = e->DIR_WrtDate = e->DIR_LstAccDate = date;
    e->DIR_CrtTime = e->DIR_WrtTime = time_of_day;
}

/* Marks an entry as modified now (write time, access date, archive bit). */
void entry_touch(DirEntry *e)
{
    uint16_t date, time_of_day;

    current_fat_time(&date, &time_of_day);
    e->DIR_WrtDate = e->DIR_LstAccDate = date;
    e->DIR_WrtTime = time_of_day;
    if (!entry_is_dir(e))
        e->DIR_Attr |= ATTR_ARCHIVE;
}

bool entry_read(long offset, DirEntry *e)
{
    return read_bytes(offset, e, sizeof(*e));
}

bool entry_write(long offset, const DirEntry *e)
{
    return write_bytes(offset, e, sizeof(*e));
}

/* ---------- directory-level operations ---------- */

/*
 * Returns a malloc'd array with the image offset of every 32-byte slot in
 * the directory, following its whole cluster chain. Caller frees it.
 */
long *dir_slot_offsets(uint32_t dir_cluster, size_t *count)
{
    uint32_t per_cluster = fs.bytes_per_cluster / DIR_ENTRY_SIZE;
    uint32_t cluster = normalize_dir_cluster(dir_cluster);
    size_t capacity = per_cluster;
    size_t n = 0;
    uint32_t steps = 0;
    long *slots = malloc(capacity * sizeof(long));

    while (slots != NULL && is_valid_cluster(cluster) && steps++ < fs.data_clusters) {
        long base = cluster_to_offset(cluster);

        if (n + per_cluster > capacity) {
            long *grown;

            capacity *= 2;
            grown = realloc(slots, capacity * sizeof(long));
            if (grown == NULL) {
                free(slots);
                slots = NULL;
                break;
            }
            slots = grown;
        }
        for (uint32_t i = 0; i < per_cluster; i++)
            slots[n++] = base + (long)i * DIR_ENTRY_SIZE;
        cluster = chain_next(cluster);
    }

    *count = slots ? n : 0;
    return slots;
}

/* Looks up a live short-name entry by its 11-byte name. */
bool dir_find(uint32_t dir_cluster, const uint8_t name[DIR_NAME_LEN], DirEntry *out,
              long *offset)
{
    size_t count;
    long *slots = dir_slot_offsets(dir_cluster, &count);
    bool found = false;

    for (size_t i = 0; slots != NULL && i < count; i++) {
        DirEntry e;

        if (!entry_read(slots[i], &e) || entry_is_end(&e))
            break;
        if (!entry_is_visible(&e) || memcmp(e.DIR_Name, name, DIR_NAME_LEN) != 0)
            continue;
        if (out != NULL)
            *out = e;
        if (offset != NULL)
            *offset = slots[i];
        found = true;
        break;
    }
    free(slots);
    return found;
}

/* Offset of the first unused slot, growing the directory by a cluster if full. */
static long dir_free_slot(uint32_t dir_cluster)
{
    uint32_t first = normalize_dir_cluster(dir_cluster);
    size_t count;
    long *slots = dir_slot_offsets(first, &count);
    long result = -1;
    uint32_t added;

    for (size_t i = 0; slots != NULL && i < count; i++) {
        DirEntry e;

        if (entry_read(slots[i], &e) && (entry_is_end(&e) || entry_is_deleted(&e))) {
            result = slots[i];
            break;
        }
    }
    free(slots);
    if (result >= 0)
        return result;

    /* No room left: chain a new zeroed cluster onto the directory. */
    added = alloc_cluster(chain_last(first));
    return added ? cluster_to_offset(added) : -1;
}

bool dir_add(uint32_t dir_cluster, const DirEntry *e)
{
    long offset = dir_free_slot(dir_cluster);

    return offset >= 0 && entry_write(offset, e);
}

/*
 * Deletes the entry at offset along with any long-name entries directly in
 * front of it. The entry becomes 0x00 if nothing follows it, else 0xE5.
 */
void dir_remove(uint32_t dir_cluster, long offset)
{
    size_t count;
    long *slots = dir_slot_offsets(dir_cluster, &count);
    size_t index = 0;
    DirEntry e;

    if (slots == NULL)
        return;
    while (index < count && slots[index] != offset)
        index++;
    if (index == count) {
        free(slots);
        return;
    }

    /* Long-name entries are stored immediately before their short entry. */
    for (size_t j = index; j > 0; j--) {
        if (!entry_read(slots[j - 1], &e) || !entry_is_long_name(&e) ||
            entry_is_deleted(&e) || entry_is_end(&e))
            break;
        e.DIR_Name[0] = DIR_ENTRY_FREE;
        entry_write(slots[j - 1], &e);
    }

    entry_read(offset, &e);
    e.DIR_Name[0] = DIR_ENTRY_FREE;
    if (index + 1 == count) {
        e.DIR_Name[0] = DIR_ENTRY_END;
    } else {
        DirEntry next;

        if (entry_read(slots[index + 1], &next) && entry_is_end(&next))
            e.DIR_Name[0] = DIR_ENTRY_END;
    }
    entry_write(offset, &e);
    free(slots);
}

/* True if the directory holds nothing besides "." and "..". */
bool dir_is_empty(uint32_t dir_cluster)
{
    size_t count;
    long *slots = dir_slot_offsets(dir_cluster, &count);
    bool empty = true;

    for (size_t i = 0; slots != NULL && i < count; i++) {
        DirEntry e;

        if (!entry_read(slots[i], &e) || entry_is_end(&e))
            break;
        if (entry_is_visible(&e) && !name_is_dot(e.DIR_Name)) {
            empty = false;
            break;
        }
    }
    free(slots);
    return empty;
}
