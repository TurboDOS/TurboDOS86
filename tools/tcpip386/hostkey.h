/* The host key of TCPIPS.386, with which SSH proves who this machine is: see
 * hostkey.c */
#ifndef HOSTKEY_H
#define HOSTKEY_H

#include <stdbool.h>
#include <stdint.h>

/* The file is in the config file and file_secret() has taken it: read the key.
 * use: gets it with the private half, now or when it has been made, and copies it.
 * NULL: nobody needs it. */
void hostkey_start(const char *file, bool (*use)(const uint8_t *der, unsigned len));
/* Once per turn of the main loop: make the key if there is none, once there are
 * random numbers */
void hostkey_poll(void);
void hostkey_counts(void);

#endif
