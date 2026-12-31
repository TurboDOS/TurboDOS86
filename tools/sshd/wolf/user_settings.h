/* wolfSSL and wolfSSH options for SSHD: those of TCPIPS.386, and what differs on RV64,
 * RV32 and x86-64. */
#ifndef SSHD_USER_SETTINGS_H
#define SSHD_USER_SETTINGS_H

#include "../../tcpip386/wolf/user_settings.h"

#undef SIZEOF_LONG
#define SIZEOF_LONG __SIZEOF_LONG__

/* Random numbers come from the system, function 267 (RNDMGR). It has a generator of its
 * own, so wolfSSL needs none. */
#undef HAVE_HASHDRBG
#undef WC_RNG_SEED_CB
#define WC_NO_HASHDRBG
int sshd_random(unsigned char *to, unsigned len);
#define CUSTOM_RAND_GENERATE_BLOCK sshd_random

#endif
