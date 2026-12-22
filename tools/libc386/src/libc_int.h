/* Internal interfaces between libc386 modules (not installed in include/). */
#ifndef LIBC_INT_H
#define LIBC_INT_H

/* Size of the file if fd was opened with O_APPEND, otherwise -1. */
long __libc_append_end(int fd);

#endif /* LIBC_INT_H */
