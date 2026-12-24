/* SSH server of TCPIPS.386, see ssh.c */
#ifndef SSH_H
#define SSH_H

#include <stdbool.h>
#include <stdint.h>

/* aps: bit k = AP k may be used, 0: no shell at all. sftp: SFTP may be used (sftp.c), which
 * needs no AP. False: no memory. Call it before anything else uses
 * wolfSSL, which gets its memory from here then. It refuses everyone until there are
 * random numbers and ssh_hostkey() was called. */
bool ssh_start(uint16_t port, uint32_t aps, bool sftp);
/* The host key as wolfSSL wants it, with the private half. It is copied. */
bool ssh_hostkey(const uint8_t *der, unsigned len);
/* Once per turn of the main loop. True: there was something to do, so there may be
 * more at once. */
bool ssh_poll(void);
void ssh_counts(void);
/* Close every connection and wipe the host key. sessions_stop() of session.h then gives
 * the consoles back. */
void ssh_stop(void);
/* Only wipe the keys, without a word to anyone. Nothing here can be used after it. */
void ssh_forget(void);

/* For sftp.c: the data of its channel. Both return how much, and 0 for now nothing. */
struct ssh;
unsigned ssh_read(struct ssh *c, uint8_t *to, unsigned len);
unsigned ssh_write(struct ssh *c, const uint8_t *from, unsigned len);

#endif
