/* The users who may log in over Telnet and FTP, see users.c */
#ifndef USERS_H
#define USERS_H

#include <stdbool.h>
#include <stdint.h>

#define USER_MAX 8              /* characters in a user id and in a password */

enum { USERS_NOFILE, USERS_NONE, USERS_UNKNOWN, USERS_PASSWORD, USERS_KEY, USERS_OK, USERS_LATER };

/* The start of an FCB (drive, name, type) from D:NAME.EXT. False: that is no file name. */
bool users_name(const char *name, uint8_t file[12]);
/* Read a text file of at most 16 KB, and nothing of it stays in memory. each gets its
 * lines, or NULL for one that is over 255 characters or has a NUL in it, until it
 * returns false. False: it cannot be read. */
bool users_lines(const uint8_t file[12], bool (*each)(const char *line));
/* Use this file: D:NAME.EXT. False: that is not a file name. */
bool users_file(const char *name);
/* Read the file and look for the user. OK: the password is right, or the user has
 * none; user is then in capitals, and *privileged is set. PASSWORD: it is not
 * right, or NULL and one is needed. UNKNOWN: no such user. NONE: the file has no
 * users at all. NOFILE: it cannot be read. */
int users_check(char user[USER_MAX + 1], const char *password, bool *privileged);
/* The same for a login from the network, or LATER: the file was read just now. */
int users_login(char user[USER_MAX + 1], const char *password, bool *privileged);
#ifdef TCPIPS
/* The same with an SSH key instead of the password. KEY: that is not a key of the user. */
int users_login_key(char user[USER_MAX + 1], const uint8_t key[32], bool *privileged);
#endif
unsigned users_slowest(void);       /* ms that such a check took */

#endif
