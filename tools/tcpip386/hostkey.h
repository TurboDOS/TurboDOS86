/* The host key of TCPIPS.386, with which SSH will prove who this machine is: see
 * hostkey.c */
#ifndef HOSTKEY_H
#define HOSTKEY_H

#include <stdbool.h>

/* The file is in the config file and file_secret() has taken it: read the key */
void hostkey_start(const char *file);
/* Once per turn of the main loop: make the key if there is none, once there are
 * random numbers */
void hostkey_poll(void);
void hostkey_counts(void);

#endif
