#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>

#include "redirection.h"

static int is_valid_fd(int fd)
{
    long max_fd = sysconf(_SC_OPEN_MAX);
    if (max_fd <= 0) {
        max_fd = 1024;
    }
    return (fd >= 0 && (long)fd < max_fd);
}

static int apply_single_redirection(const Redirection *redir)
{
    if (!is_valid_fd(redir->target_fd)) {
        errno = EBADF;
        perror("redirection target fd");
        return -1;
    }

    if (redir->type == REDIR_DUP_FD) {
        if (!is_valid_fd(redir->source_fd)) {
            errno = EBADF;
            perror("redirection source fd");
            return -1;
        }
        /* A self-duplication still requires an open source descriptor. */
        if (redir->source_fd == redir->target_fd) {
            if (fcntl(redir->source_fd, F_GETFD) < 0) {
                perror("dup2");
                return -1;
            }
            return 0;
        }
        /* Duplicate the current destination, even if a later operator changes it. */
        if (dup2(redir->source_fd, redir->target_fd) < 0) {
            perror("dup2");
            return -1;
        }
        return 0;
    }

    if (redir->path == NULL) {
        errno = EINVAL;
        perror("redirection path");
        return -1;
    }

    int flags = 0;
    switch (redir->type) {
        case REDIR_INPUT:
            flags = O_RDONLY;
            break;
        case REDIR_OUTPUT:
            flags = O_WRONLY | O_CREAT | O_TRUNC;
            break;
        case REDIR_APPEND:
            flags = O_WRONLY | O_CREAT | O_APPEND;
            break;
        default:
            errno = EINVAL;
            perror("redirection type");
            return -1;
    }

    /* The process umask filters the requested 0666 mode on creation. */
    int fd = (flags & O_CREAT)
                 ? open(redir->path, flags, 0666)
                 : open(redir->path, flags);
    if (fd < 0) {
        perror(redir->path);
        return -1;
    }

    /* open may already have returned the target. Closing it would undo the redirect. */
    if (fd != redir->target_fd) {
        if (dup2(fd, redir->target_fd) < 0) {
            perror("dup2");
            close(fd);
            return -1;
        }
        if (close(fd) < 0) {
            perror("close");
            return -1;
        }
    }

    return 0;
}

int redirection_apply(
    const Redirection *redirections,
    size_t count)
{
    if (count == 0) {
        return 0;
    }
    if (redirections == NULL) {
        errno = EINVAL;
        perror("redirections");
        return -1;
    }

    /* Stop at the first failed operator. The caller handles rollback or child exit. */
    for (size_t i = 0; i < count; ++i) {
        if (apply_single_redirection(&redirections[i]) < 0) {
            return -1;
        }
    }

    return 0;
}
