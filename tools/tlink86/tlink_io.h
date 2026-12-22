/*
 * tlink_io.h - Minimal platform I/O & memory abstraction for tlink86.
 * Implemented by io_posix.c (Linux/Unix host) and io_cpm386.c (CP/M-386 .386).
 */
#ifndef TLINK_IO_H
#define TLINK_IO_H

#ifndef NULL
#define NULL ((void *)0)
#endif

typedef unsigned char  u8;
typedef unsigned short u16;
typedef unsigned int   u32;
typedef int            i32;

/* Console output */
void tl_puts(const char *s);
void tl_putc(char c);
void tl_puthex16(u16 v);
void tl_putdec(u32 v);

/* Read entire file into a newly allocated buffer (returns 0 on failure). */
u8  *tl_read_file(const char *path, u32 *out_len);

/* Write entire buffer to file (returns 0 on success, -1 on failure). */
int  tl_write_file(const char *path, const u8 *buf, u32 len);

/* Simple bump/heap allocator (never needs fine-grained free during link). */
void *tl_alloc(u32 size);

/* Core entry point called by host main() or CP/M-386 _start(). */
int tlink_main(int argc, char **argv);

#endif /* TLINK_IO_H */
