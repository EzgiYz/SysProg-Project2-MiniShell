#ifndef FILE_OPS_H
#define FILE_OPS_H

/* Built-ins borrow argv and return zero on success. They never exit the shell. */
int cmd_mylink(int argc, char **argv);

int cmd_mysymlink(int argc, char **argv);

int cmd_myreadlink(int argc, char **argv);

int cmd_mychmod(int argc, char **argv);

/* Run in the parent so future commands inherit the creation mask. */
int cmd_myumask(int argc, char **argv);

int cmd_myunlink(int argc, char **argv);

#endif
