#ifndef DIR_MANAGER_H
#define DIR_MANAGER_H

/* Sorted names with type suffixes. Symlinks are classified with lstat. */
int cmd_myls(int argc, char **argv);

/* -n counts every regular-file name but still tracks visited directories. */
int cmd_mydu(int argc, char **argv);

#endif
