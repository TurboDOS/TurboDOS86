/* The SSH keys with which users may log on without a password, see keys.c */
#ifndef KEYS_H
#define KEYS_H

#include <stdbool.h>
#include <stdint.h>

#define KEY_BYTES 32            /* a public Ed25519 key */

/* Use this file: D:NAME.EXT. False: that is not a file name. */
bool keys_file(const char *name);
/* Has there been one? Without it nobody logs on with a key. */
bool keys_on(void);
/* Read the file: is this a key of the user? */
bool keys_has(const char *user, const uint8_t key[KEY_BYTES]);
/* The key in the form that SSH sends and that is in the file before base64.
 * False: it is another kind of key. */
bool keys_unpack(const uint8_t *blob, unsigned len, uint8_t key[KEY_BYTES]);
/* On the console: how many keys there are, and which lines are wrong */
void keys_show(void);

#endif
