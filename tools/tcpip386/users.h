/* The users who may log in over Telnet and FTP, see users.c */
#ifndef USERS_H
#define USERS_H

#include <stdbool.h>

#define USER_MAX 8              /* characters in a user id and in a password */

enum { USERS_NOFILE, USERS_NONE, USERS_UNKNOWN, USERS_PASSWORD, USERS_OK, USERS_LATER };

/* Use this file: D:NAME.EXT. False: that is not a file name. */
bool users_file(const char *name);
/* Read the file and look for the user. OK: the password is right, or the user has
 * none; user is then in capitals, and *privileged is set. PASSWORD: it is not
 * right, or NULL and one is needed. UNKNOWN: no such user. NONE: the file has no
 * users at all. NOFILE: it cannot be read. */
int users_check(char user[USER_MAX + 1], const char *password, bool *privileged);
/* The same for a login from the network, or LATER: the file was read just now. */
int users_login(char user[USER_MAX + 1], const char *password, bool *privileged);
unsigned users_slowest(void);       /* ms that such a check took */

#endif
