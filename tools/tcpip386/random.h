/* The random numbers of TCPIPS.386: see random.c */
#ifndef RANDOM_H
#define RANDOM_H

#include <stdbool.h>

#include <wolfssl/wolfcrypt/settings.h>
#include <wolfssl/wolfcrypt/random.h>

enum { EVENT_CARD, EVENT_DISK, EVENT_KEY, EVENTS };

/* seed: the config file names a seed file. mac: of the card. config: a file that
 * can be read again and again. */
void random_start(bool seed, const unsigned char mac[6], const char *config);
/* A frame, an answer of the disk or a key has just come */
void random_event(int kind);
/* Once per turn of the main loop. True: there is more to do at once. */
bool random_poll(void);
/* The generator, or NULL as long as it is not ready. Always ask again: do not keep
 * it. If wolfSSL returns an error for it, there is no random number. */
WC_RNG *random_rng(void);
/* Before something important, like a key exchange: what has happened until now goes into
 * the generator, and from there into another one if there is one (wolfSSH's). False:
 * there are no random numbers. */
bool random_fresh(WC_RNG *other);
void random_counts(void);
void random_stop(void);

#endif
