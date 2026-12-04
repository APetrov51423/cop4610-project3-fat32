/*
 * cmd_update.c - Part 5: write and mv.
 */

#include "commands.h"
#include "file_io.h"
#include "open_files.h"

#include <stdio.h>
#include <string.h>

/* UTF-8 curly quotes, accepted in addition to the ASCII '"'. */
#define LEFT_CURLY_QUOTE "\xE2\x80\x9C"
#define RIGHT_CURLY_QUOTE "\xE2\x80\x9D"
#define CURLY_QUOTE_LEN 3

/* Length of the quote character at p (1 or 3 bytes), or 0 if none. */
static size_t quote_len_at(const char *p, bool opening)
{
    if (*p == '"')
        return 1;
    if (strncmp(p, opening ? LEFT_CURLY_QUOTE : RIGHT_CURLY_QUOTE, CURLY_QUOTE_LEN) == 0)
        return CURLY_QUOTE_LEN;
    return 0;
}

/*
 * Finds the quoted STRING in "write FILENAME "STRING"". The opening quote
 * must start the third token and the closing quote must end the line.
 */
static bool extract_quoted(const char *line, const char **start, size_t *len)
{
    const char *p = line;
    const char *end;
    size_t open_len, close_len = 0;

    /* Skip the command word and FILENAME. */
    for (int token = 0; token < 2; token++) {
        p += strspn(p, " \t");
        p += strcspn(p, " \t");
    }
    p += strspn(p, " \t");

    open_len = quote_len_at(p, true);
    if (open_len == 0)
        return false;
    p += open_len;

    end = p + strlen(p);
    while (end > p && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r'))
        end--;
    if (end > p && end[-1] == '"')
        close_len = 1;
    else if (end - p >= CURLY_QUOTE_LEN &&
             quote_len_at(end - CURLY_QUOTE_LEN, false) == CURLY_QUOTE_LEN)
        close_len = CURLY_QUOTE_LEN;
    if (close_len == 0)
        return false;

    *start = p;
    *len = (size_t)(end - close_len - p);
    return true;
}

/* write FILENAME "STRING": writes STRING at the file's offset. */
void cmd_write(tokenlist *tokens, const char *line)
{
    DirEntry entry;
    long entry_offset;
    const char *text;
    size_t text_len;
    uint32_t first, offset, written, end;
    int index;

    if (tokens->size < 3 || !extract_quoted(line, &text, &text_len)) {
        printf("Error: usage: write [FILENAME] \"[STRING]\"\n");
        return;
    }
    index = of_resolve(tokens->items[1], MODE_WRITE, &entry, &entry_offset);
    if (index < 0)
        return;

    offset = open_files[index].offset;
    if (text_len > 0xFFFFFFFFUL - offset) {
        printf("Error: write would exceed the maximum FAT32 file size.\n");
        return;
    }

    first = entry_cluster(&entry);
    written = file_write_data(&first, offset, (const uint8_t *)text, (uint32_t)text_len);

    /* Record the (possibly new) first cluster, the new size, and the time. */
    end = offset + written;
    entry_set_cluster(&entry, is_valid_cluster(first) ? first : 0);
    if (end > entry.DIR_FileSize)
        entry.DIR_FileSize = end;
    entry_touch(&entry);
    entry_write(entry_offset, &entry);

    open_files[index].offset = end;
    if (written < text_len)
        printf("Error: image is full; only %u of %lu bytes were written.\n", written,
               (unsigned long)text_len);
}

/* Points the ".." entry of a moved directory at its new parent. */
static void update_dotdot(uint32_t dir_cluster, uint32_t new_parent)
{
    long offset = cluster_to_offset(dir_cluster) + DIR_ENTRY_SIZE;
    DirEntry dotdot;

    if (!entry_read(offset, &dotdot) || memcmp(dotdot.DIR_Name, "..         ", 11) != 0)
        return;
    entry_set_cluster(&dotdot, new_parent == root_cluster() ? 0 : new_parent);
    entry_write(offset, &dotdot);
}

/* Refuses to move/rename an open file, or a directory containing one. */
static bool check_not_open(const char *name, const uint8_t raw[DIR_NAME_LEN],
                           const DirEntry *entry)
{
    char dir_path[MAX_PATH_LEN + DISPLAY_NAME_LEN];
    char display[DISPLAY_NAME_LEN];

    if (!entry_is_dir(entry)) {
        if (of_find(cwd_cluster, raw) < 0)
            return true;
        printf("Error: file '%s' must be closed first.\n", name);
        return false;
    }
    fat_to_name(raw, display);
    snprintf(dir_path, sizeof(dir_path), "%s/%s", cwd_path, display);
    if (!of_any_under_path(dir_path))
        return true;
    printf("Error: directory '%s' contains open files; close them first.\n", name);
    return false;
}

/* Moves the entry at src_offset into the directory starting at dest_cluster. */
static void move_into_dir(const char *name, const DirEntry *src, long src_offset,
                          uint32_t dest_cluster)
{
    if (dir_find(dest_cluster, src->DIR_Name, NULL, NULL)) {
        printf("Error: destination already contains '%s'.\n", name);
        return;
    }
    if (!dir_add(dest_cluster, src)) {
        printf("Error: could not add '%s' to the destination directory.\n", name);
        return;
    }
    dir_remove(cwd_cluster, src_offset);
    if (entry_is_dir(src))
        update_dotdot(entry_cluster(src), dest_cluster);
}

/*
 * mv SOURCE DEST: if DEST is an existing directory, SOURCE is moved into it;
 * if DEST does not exist, SOURCE is renamed to DEST.
 */
void cmd_mv(tokenlist *tokens, const char *line)
{
    uint8_t src_raw[DIR_NAME_LEN], dst_raw[DIR_NAME_LEN];
    const char *src_name, *dst_name;
    DirEntry src, dst, renamed;
    long src_offset;

    (void)line;
    if (!check_args(tokens, 3, "mv [FILENAME/DIRNAME] [NEW_FILENAME/DIRECTORY]"))
        return;
    src_name = tokens->items[1];
    dst_name = tokens->items[2];
    if (!parse_name_arg(src_name, src_raw) || !parse_name_arg(dst_name, dst_raw))
        return;
    if (name_is_dot(src_raw)) {
        printf("Error: cannot move '%s'.\n", src_name);
        return;
    }
    if (!dir_find(cwd_cluster, src_raw, &src, &src_offset)) {
        printf("Error: '%s' does not exist.\n", src_name);
        return;
    }
    if (!check_not_open(src_name, src_raw, &src))
        return;
    if (memcmp(src_raw, dst_raw, DIR_NAME_LEN) == 0 || strcmp(dst_name, ".") == 0) {
        printf("Error: '%s' is already there.\n", src_name);
        return;
    }

    if (dir_find(cwd_cluster, dst_raw, &dst, NULL)) {
        if (!entry_is_dir(&dst)) {
            printf("Error: '%s' is a file, not a directory.\n", dst_name);
            return;
        }
        move_into_dir(src_name, &src, src_offset, normalize_dir_cluster(entry_cluster(&dst)));
        return;
    }
    if (name_is_dot(dst_raw)) {
        printf("Error: directory '%s' does not exist.\n", dst_name);
        return;
    }

    /* Rename: write a fresh entry, then delete the old one (and its long name). */
    renamed = src;
    memcpy(renamed.DIR_Name, dst_raw, DIR_NAME_LEN);
    entry_touch(&renamed);
    if (!dir_add(cwd_cluster, &renamed)) {
        printf("Error: could not rename '%s'.\n", src_name);
        return;
    }
    dir_remove(cwd_cluster, src_offset);
}
