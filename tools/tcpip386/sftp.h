/* SFTP server of TCPIPS.386, see sftp.c */
#ifndef SFTP_H
#define SFTP_H

#include <stdbool.h>
#include <stdint.h>

#define SFTP_USERS 4            /* at once */

struct ssh;
struct sftp;

/* For a channel of ssh.c. NULL: all are in use. */
struct sftp *sftp_begin(struct ssh *c);
enum { SFTP_NOTHING, SFTP_SOME, SFTP_OVER };
/* Once per turn. eof: no more input will come. OVER: close the channel. */
int sftp_serve(struct sftp *s, bool eof);
/* It is over, for whatever reason. Uploads that the client has not closed are gone. */
void sftp_end(struct sftp *s);
void sftp_counts(void);

#endif
