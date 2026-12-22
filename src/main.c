#include "shell.h"

/* The shell loop owns input storage and returns its final status to the OS. */
int main(void)
{
    return shell_run();
}
