#ifndef REDIRECTION_H
#define REDIRECTION_H

#include <stddef.h>

typedef enum {
    REDIR_INPUT,
    REDIR_OUTPUT,
    REDIR_APPEND,
    REDIR_DUP_FD
} RedirectionType;

typedef struct {
    RedirectionType type;
    int target_fd;
    int source_fd;
    char *path;
} Redirection;

int redirection_apply(
    const Redirection *redirections,
    size_t count
);

#endif
