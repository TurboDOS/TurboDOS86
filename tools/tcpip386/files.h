/* Files and directories of all drives, for the servers of TCPIP.386: see files.c */
#ifndef FILES_H
#define FILES_H

#include <stdbool.h>
#include <stdint.h>

#define FILE_PATH 120           /* the longest path, with its NUL */
#define FILE_REC  128
#define FILE_NAMES 1024         /* files of a drive without directories that a list can have */

/* What went wrong. FILE_END is not an error. */
enum { FILE_OK, FILE_END, FILE_NONE, FILE_NAME, FILE_EXISTS, FILE_ISDIR, FILE_READONLY, FILE_DENIED, FILE_FULL, FILE_ERROR };
const char *file_error(int error);

struct file_info {
    char name[13];
    bool dir, readonly;
    uint32_t length;
    uint16_t date, time;        /* as DOS has them; date 0: the drive keeps none */
};

struct file {
    uint8_t fcb[36];
    uint32_t length;
    uint8_t rec[FILE_REC];      /* writing: the last record while it is not full */
    char path[FILE_PATH];
    int number, step;           /* writing: of the temporary name; and to the next try */
#ifdef TCPIPS
    bool aside;                 /* file_aside() has moved the old file */
#endif
};

struct file_list {
    int kind;
    uint8_t drive;
    unsigned base, next, dir;   /* the position on a drive with directories */
    bool first;                 /* found has the first entry already */
    bool hide;                  /* the root of a tdfsd drive: not the user areas */
    struct file_info found;
#ifdef TCPIPS
    bool secrets;               /* the root of a FAT drive: leave them out */
#endif
    unsigned count;             /* a drive without: all names, read at the start */
    uint8_t names[FILE_NAMES][11];
};

/* A path is "/" (the list of drives) or like "/A/DIR/NAME.EXT", in capitals.
 * Make one of what a user typed in the directory from. */
int file_path(char path[FILE_PATH], const char *from, const char *typed);

int file_info(const char *path, struct file_info *info);
int file_list(struct file_list *l, const char *path);
int file_next(struct file_list *l, struct file_info *info);     /* FILE_END: that was all */

int file_open(struct file *f, const char *path);
/* At most one record. *got = 0 at the end of the file. */
int file_read(struct file *f, uint32_t at, uint8_t buf[FILE_REC], unsigned *got);
void file_close(struct file *f);

/* Write a new file. It has a temporary name until file_commit, which puts it in
 * the place of an old one; file_abandon deletes it. slot: not the same for two files
 * at once. 0 and 1 are FTP's, and SFTP has the FILE_MORE from 10 on. */
#define FILE_MORE 16
int file_create(struct file *f, const char *path, int slot);
int file_write(struct file *f, const uint8_t *data, unsigned len);
int file_commit(struct file *f);
void file_abandon(struct file *f);
#ifdef TCPIPS
/* While f is written: move the file that it will replace out of the way, for a client
 * that deletes it first. file_commit deletes it, file_abandon puts it back. */
int file_aside(struct file *f);
/* The name that it has meanwhile */
void file_temporary(const struct file *f, char name[13]);
#endif

int file_delete(const char *path);
int file_rename(const char *from, const char *to);
int file_mkdir(const char *path);
int file_rmdir(const char *path);

#ifdef TCPIPS
/* The files with the host key and the seed. All functions above refuse them. */
enum { FILE_KEY, FILE_SEED, FILE_SECRETS };
#define FILE_SECRET_MAX 2048
int file_secret(int which, const char *name);   /* "B:NAME.EXT"; EXISTS: the other one has it */
/* DENIED: that is not a FAT drive. NONE: there is no such file. FULL: over max. */
int file_read_secret(int which, uint8_t *buf, unsigned max, unsigned *len);
/* Put one record in place of what the file has. OK: it is on the disk and was read
 * again from there. After a crash in the middle the file has the old or the new
 * record, or, if the disk did not finish the sector, neither. */
int file_put_secret(int which, const uint8_t rec[FILE_REC]);
/* Make the file, which must not exist yet. It has its name only when all is there. */
int file_new_secret(int which, const uint8_t *data, unsigned len);
#endif

#endif
