/* ssh.h - wolfSSH for sshd.zig: the SSH protocol of one connection.
 *
 * ssh.c calls the functions sshd_...() at the end, which are in Zig.
 */
#ifndef SSHD_SSH_H
#define SSHD_SSH_H

#include <stdint.h>

#define SSH_KEY_BYTES 32

struct ssh;

enum { SSH_NOTHING, SSH_SOME, SSH_OVER };       /* ssh_step() */
enum { SSH_WAIT, SSH_YES, SSH_NO };             /* sshd_password(), sshd_key() */
#define SSH_AGAIN  (-1)                         /* sshd_receive(), sshd_send() */
#define SSH_CLOSED (-2)

/* The Ed25519 host key, once. Returns 1, or 0 for an error. */
int ssh_host_key(const uint8_t seed[SSH_KEY_BYTES], const uint8_t public_key[SSH_KEY_BYTES]);

/* A connection. `link` is given back to the functions below. NULL: no memory, or no
 * random numbers. */
struct ssh *ssh_new(void *link);
void ssh_free(struct ssh *c);

/* Goes on by one packet at most. SSH_NOTHING: it waits for the network, or for an answer
 * to a password. SSH_OVER: the connection has ended. */
int ssh_step(struct ssh *c);

int ssh_keyed(const struct ssh *c);             /* the first key exchange is done */
int ssh_shell(const struct ssh *c);             /* the user is known and wants a session */
int ssh_window(struct ssh *c, unsigned *cols, unsigned *rows);  /* 1: it has changed */

unsigned ssh_read(struct ssh *c, uint8_t *to, unsigned len);
/* What the client's window and the network take now. 0: nothing, or it is over. */
unsigned ssh_write(struct ssh *c, const uint8_t *from, unsigned len);
int ssh_sending(const struct ssh *c);           /* wolfSSH has more for the network */
/* After the last output: the exit status, and the end of the channel */
void ssh_exit(struct ssh *c, int status);
void ssh_disconnect(struct ssh *c);

/* ---- in sshd.zig --------------------------------------------------------- */

int sshd_receive(void *link, uint8_t *to, unsigned len);
int sshd_send(void *link, const uint8_t *from, unsigned len);
/* May this user in with it? After SSH_WAIT the same question comes again. */
int sshd_password(void *link, const uint8_t *user, unsigned user_len, const uint8_t *password, unsigned len);
int sshd_key(void *link, const uint8_t *user, unsigned user_len, const uint8_t key[SSH_KEY_BYTES]);
/* The signature with the key that sshd_key() has said yes to: right (1) or not (0) */
void sshd_signature(void *link, int right);
int sshd_random(unsigned char *to, unsigned len);

#endif
