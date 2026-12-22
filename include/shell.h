#ifndef SHELL_H
#define SHELL_H

#include <stddef.h>
#include "redirection.h"

/* A parsed command owns its argument strings, paths and both arrays. */
typedef struct {
    char **argv;
    size_t argc;
    Redirection *redirections;
    size_t redirection_count;
} Command;

int shell_run(void);

/* On success, release the result with shell_free_command, including blank lines. */
int shell_parse(const char *line, Command *command);

/* Borrows the command. Returns its status without freeing caller storage. */
int shell_execute(const Command *command);

void shell_free_command(Command *command);

#endif
