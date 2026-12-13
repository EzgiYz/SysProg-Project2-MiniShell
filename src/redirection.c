#include <stdio.h>

#include "redirection.h"

int redirection_apply(
    const Redirection *redirections,
    size_t count)
{
    (void)redirections;

    if (count == 0) {
        return 0;
    }

    /* TODO(Ezgi): Implement ordered redirections. */

    fprintf(stderr, "Redirection not implemented.\n");
    return 1;
}
