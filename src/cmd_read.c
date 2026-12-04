/*
 * cmd_read.c - Part 4: open, close, lsof, lseek and read.
 */

#include "commands.h"
#include "file_io.h"
#include "open_files.h"

#include <stdio.h>
#include <stdlib.h>

/* open FILENAME FLAGS: adds a file in the cwd to the open file table. */
void cmd_open(tokenlist *tokens, const char *line)
{
    uint8_t raw[DIR_NAME_LEN];
    const char *name;
    DirEntry entry;
    int mode;

    (void)line;
    if (!check_args(tokens, 3, "open [FILENAME] [-r|-w|-rw|-wr]"))
        return;
    name = tokens->items[1];
    mode = of_parse_mode(tokens->items[2]);
    if (mode == 0) {
        printf("Error: invalid mode '%s' (use -r, -w, -rw or -wr).\n", tokens->items[2]);
        return;
    }
    if (!parse_name_arg(name, raw))
        return;
    if (!dir_find(cwd_cluster, raw, &entry, NULL)) {
        printf("Error: file '%s' does not exist.\n", name);
        return;
    }
    if (entry_is_dir(&entry)) {
        printf("Error: '%s' is a directory.\n", name);
        return;
    }
    if (of_find(cwd_cluster, raw) >= 0) {
        printf("Error: file '%s' is already open.\n", name);
        return;
    }
    if (of_add(cwd_cluster, raw, mode) < 0)
        printf("Error: too many open files (limit is %d).\n", MAX_OPEN_FILES);
}

/* close FILENAME: removes a file in the cwd from the open file table. */
void cmd_close(tokenlist *tokens, const char *line)
{
    uint8_t raw[DIR_NAME_LEN];
    const char *name;
    int index;

    (void)line;
    if (!check_args(tokens, 2, "close [FILENAME]"))
        return;
    name = tokens->items[1];
    if (!parse_name_arg(name, raw))
        return;
    if (!dir_find(cwd_cluster, raw, NULL, NULL)) {
        printf("Error: file '%s' does not exist.\n", name);
        return;
    }
    index = of_find(cwd_cluster, raw);
    if (index < 0) {
        printf("Error: file '%s' is not open.\n", name);
        return;
    }
    of_remove(index);
}

/* lsof: lists index, name, mode, offset and path of every open file. */
void cmd_lsof(tokenlist *tokens, const char *line)
{
    (void)line;
    if (!check_args(tokens, 1, "lsof"))
        return;
    if (!of_any_open()) {
        printf("No files are currently open.\n");
        return;
    }

    printf("%-6s %-12s %-5s %-10s %s\n", "INDEX", "NAME", "MODE", "OFFSET", "PATH");
    for (int i = 0; i < MAX_OPEN_FILES; i++) {
        const OpenFile *f = &open_files[i];

        if (!f->in_use)
            continue;
        printf("%-6d %-12s %-5s %-10u %s%s/\n", i, f->name, of_mode_string(f->mode),
               f->offset, fs.image_name, f->path);
    }
}

/* lseek FILENAME OFFSET: sets the stored offset of an open file. */
void cmd_lseek(tokenlist *tokens, const char *line)
{
    DirEntry entry;
    uint32_t offset;
    int index;

    (void)line;
    if (!check_args(tokens, 3, "lseek [FILENAME] [OFFSET]"))
        return;
    index = of_resolve(tokens->items[1], 0, &entry, NULL);
    if (index < 0)
        return;
    if (!parse_uint32(tokens->items[2], &offset)) {
        printf("Error: '%s' is not a valid offset.\n", tokens->items[2]);
        return;
    }
    if (offset > entry.DIR_FileSize) {
        printf("Error: offset %u is larger than the size of '%s' (%u bytes).\n", offset,
               tokens->items[1], entry.DIR_FileSize);
        return;
    }
    open_files[index].offset = offset;
}

/* read FILENAME SIZE: prints up to SIZE bytes from the file's offset. */
void cmd_read(tokenlist *tokens, const char *line)
{
    DirEntry entry;
    uint32_t size, offset, available, got;
    uint8_t *buf;
    int index;

    (void)line;
    if (!check_args(tokens, 3, "read [FILENAME] [SIZE]"))
        return;
    index = of_resolve(tokens->items[1], MODE_READ, &entry, NULL);
    if (index < 0)
        return;
    if (!parse_uint32(tokens->items[2], &size)) {
        printf("Error: '%s' is not a valid size.\n", tokens->items[2]);
        return;
    }

    /* Clamp the request to the end of the file. */
    offset = open_files[index].offset;
    available = offset < entry.DIR_FileSize ? entry.DIR_FileSize - offset : 0;
    if (size > available)
        size = available;

    buf = malloc(size > 0 ? size : 1);
    if (buf == NULL) {
        printf("Error: out of memory.\n");
        return;
    }
    got = file_read_data(entry_cluster(&entry), offset, buf, size);
    fwrite(buf, 1, got, stdout);
    printf("\n");
    free(buf);

    open_files[index].offset = offset + got;
}
