/*
 * main.c - mounts the image given on the command line and runs the shell
 * loop, dispatching each input line to its command function.
 */

#include "commands.h"
#include "open_files.h"

#include <stdio.h>
#include <string.h>

typedef struct {
    const char *name;
    command_fn run;
} Command;

static const Command COMMANDS[] = {
    {"info", cmd_info},   {"cd", cmd_cd},       {"ls", cmd_ls},
    {"mkdir", cmd_mkdir}, {"creat", cmd_creat}, {"open", cmd_open},
    {"close", cmd_close}, {"lsof", cmd_lsof},   {"lseek", cmd_lseek},
    {"read", cmd_read},   {"write", cmd_write}, {"mv", cmd_mv},
    {"rm", cmd_rm},       {"rmdir", cmd_rmdir},
};

#define COMMAND_COUNT (sizeof(COMMANDS) / sizeof(COMMANDS[0]))

/* Runs one command line. Returns false when the shell should exit. */
static bool dispatch(tokenlist *tokens, const char *line)
{
    const char *name = tokens->items[0];

    if (strcmp(name, "exit") == 0)
        return !cmd_exit(tokens);

    for (size_t i = 0; i < COMMAND_COUNT; i++) {
        if (strcmp(name, COMMANDS[i].name) == 0) {
            COMMANDS[i].run(tokens, line);
            return true;
        }
    }
    printf("Error: unknown command '%s'.\n", name);
    return true;
}

int main(int argc, char *argv[])
{
    bool running = true;

    if (argc != 2) {
        printf("Usage: %s [FAT32 IMAGE]\n", argv[0]);
        return 1;
    }
    if (!fs_mount(argv[1]))
        return 1;
    cwd_init();
    of_init();

    while (running) {
        char *input;
        tokenlist *tokens;

        printf("%s%s/> ", fs.image_name, cwd_path);
        fflush(stdout);

        input = get_input();
        if (input == NULL) { /* end of input behaves like exit */
            printf("\n");
            fs_unmount();
            break;
        }
        tokens = get_tokens(input);
        if (tokens->size > 0)
            running = dispatch(tokens, input);
        free(input);
        free_tokens(tokens);
    }
    return 0;
}
