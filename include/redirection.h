#ifndef REDIRECTION_H
#define REDIRECTION_H

#include <stddef.h>

typedef enum {
    REDIR_INPUT,
    REDIR_OUTPUT,
    REDIR_APPEND,
    REDIR_DUP_FD
} RedirectionType;

/* REDIR_DUP_FD uses source_fd. File operations use the parser-owned path. */
typedef struct {
    RedirectionType type;
    int target_fd;
    int source_fd;
    char *path;
} Redirection;

/* Apply in order. A failure can leave earlier descriptor changes in place. */
int redirection_apply(
    const Redirection *redirections,
    size_t count
);

#endif
