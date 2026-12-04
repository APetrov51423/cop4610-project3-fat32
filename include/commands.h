#pragma once

/*
 * commands.h - one function per shell command. Every command receives the
 * tokenized input and the raw input line (needed for quoted strings).
 */

#include "directory.h"
#include "lexer.h"

typedef void (*command_fn)(tokenlist *tokens, const char *line);

/* Shared argument helpers (command_utils.c) */
bool check_args(tokenlist *tokens, size_t expected, const char *usage);
bool parse_name_arg(const char *input, uint8_t raw[DIR_NAME_LEN]);
bool parse_uint32(const char *text, uint32_t *value);

/* Part 1: mounting (cmd_mount.c) */
void cmd_info(tokenlist *tokens, const char *line);
bool cmd_exit(tokenlist *tokens);

/* Part 2: navigation (cmd_navigation.c) */
void cmd_cd(tokenlist *tokens, const char *line);
void cmd_ls(tokenlist *tokens, const char *line);

/* Part 3: create (cmd_create.c) */
void cmd_mkdir(tokenlist *tokens, const char *line);
void cmd_creat(tokenlist *tokens, const char *line);

/* Part 4: read (cmd_read.c) */
void cmd_open(tokenlist *tokens, const char *line);
void cmd_close(tokenlist *tokens, const char *line);
void cmd_lsof(tokenlist *tokens, const char *line);
void cmd_lseek(tokenlist *tokens, const char *line);
void cmd_read(tokenlist *tokens, const char *line);

/* Part 5: update (cmd_update.c) */
void cmd_write(tokenlist *tokens, const char *line);
void cmd_mv(tokenlist *tokens, const char *line);

/* Part 6: delete (cmd_delete.c) */
void cmd_rm(tokenlist *tokens, const char *line);
void cmd_rmdir(tokenlist *tokens, const char *line);
