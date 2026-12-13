#ifndef SHELL_H
#define SHELL_H

#include <stddef.h>
#include "redirection.h"

typedef struct {
    char **argv;
    size_t argc;
    Redirection *redirections;
    size_t redirection_count;
} Command;

int shell_run(void);

int shell_parse(const char *line, Command *command);

int shell_execute(const Command *command);

void shell_free_command(Command *command);

#endif
